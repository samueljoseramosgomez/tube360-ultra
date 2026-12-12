#pragma once
// Cache em disco (até ~700 MB no total): arquivos "anel" de tamanho fixo ao lado do app. Cada registro grava
// [hash da chave][tamanho] antes dos dados; o índice (texto) aponta para os registros e é conferido na leitura, então
// queda de energia ou índice antigo só causam "não achou", nunca dados trocados. Quando o anel dá a volta, os
// registros mais antigos são sobrescritos (o que foi usado há mais tempo sai primeiro).
// Usos: miniaturas já decodificadas (thumbs), pedaços de 512 KiB de vídeo/áudio (media) e respostas do player
// pré-carregadas (memória, MediaMemo).
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include "yt/client.hpp"

namespace diskcache {
inline uint32_t hash(const std::string& s) { uint32_t h = 2166136261u; for (unsigned char c : s) h = (h ^ c) * 16777619u; return h ? h : 1; }

struct Ring {
  struct Entry { long long off = 0; uint32_t size = 0; };
  std::string dataPath, indexPath;
  long long capacity = 0, head = 0;
  std::unordered_map<std::string, Entry> map;
  std::map<long long, std::string> byOffset;
  std::FILE* f = nullptr;
  SDL_Mutex* mu = nullptr;
  unsigned dirty = 0;
  uint64_t hits = 0, misses = 0;

  bool open(const std::string& dir, const char* name, long long bytes) {
    if (!mu) mu = SDL_CreateMutex();
    dataPath = dir + "cache-" + name + ".bin"; indexPath = dir + "cache-" + name + ".idx"; capacity = bytes;
    f = std::fopen(dataPath.c_str(), "r+b");
    if (!f) f = std::fopen(dataPath.c_str(), "w+b");
    if (!f) return false;
    if (std::FILE* x = std::fopen(indexPath.c_str(), "rb")) {
      char line[4096];
      if (std::fgets(line, sizeof line, x)) head = std::atoll(line);
      while (std::fgets(line, sizeof line, x)) {
        long long off = 0; unsigned size = 0; char key[3600];
        if (std::sscanf(line, "%lld\t%u\t%3599[^\n]", &off, &size, key) != 3) continue;
        if (off < 0 || size == 0 || off + 8 + size > capacity) continue;
        map[key] = {off, size}; byOffset[off] = key;
      }
      std::fclose(x);
    }
    if (head < 0 || head >= capacity) head = 0;
    return true;
  }
  bool ready() const { return f != nullptr; }
  void saveIndex() {  // com mu travado
    std::string tmp = indexPath + ".tmp";
    std::FILE* x = std::fopen(tmp.c_str(), "wb");
    if (!x) return;
    bool ok = std::fprintf(x, "%lld\n", head) > 0;
    for (const auto& [key, e] : map) ok = ok && std::fprintf(x, "%lld\t%u\t%s\n", e.off, e.size, key.c_str()) > 0;
    ok = std::fclose(x) == 0 && ok;
    if (ok) { std::remove(indexPath.c_str()); ok = std::rename(tmp.c_str(), indexPath.c_str()) == 0; }
    if (!ok) std::remove(tmp.c_str());
    std::fflush(f); dirty = 0;
  }
  bool has(const std::string& key) {
    if (!f) return false;
    SDL_LockMutex(mu); bool found = map.count(key) != 0; SDL_UnlockMutex(mu); return found;
  }
  bool get(const std::string& key, std::string& out) {
    if (!f) return false;
    SDL_LockMutex(mu);
    bool ok = false;
    auto it = map.find(key);
    if (it != map.end()) {
      uint32_t hdr[2] = {};
      if (std::fseek(f, long(it->second.off), SEEK_SET) == 0 && std::fread(hdr, 1, 8, f) == 8 && hdr[0] == hash(key) && hdr[1] == it->second.size) {
        out.resize(it->second.size);
        ok = std::fread(out.data(), 1, out.size(), f) == out.size();
      }
      if (!ok) { byOffset.erase(it->second.off); map.erase(it); ++dirty; }  // registro sobrescrito ou estragado
    }
    if (ok) ++hits; else ++misses;
    SDL_UnlockMutex(mu);
    return ok;
  }
  void put(const std::string& key, const void* data, size_t size) {
    if (!f || size == 0 || (long long)size + 8 > capacity / 8 || key.size() > 3000 || key.find_first_of("\t\n") != std::string::npos) return;
    SDL_LockMutex(mu);
    long long need = (long long)size + 8;
    if (head + need > capacity) head = 0;  // dá a volta no anel
    // Remove o que for sobrescrito (registros que começam dentro da faixa ou que a atravessam).
    for (auto it = byOffset.lower_bound(head - 4 * 1024 * 1024); it != byOffset.end() && it->first < head + need;) {
      auto e = map.find(it->second);
      long long end = e == map.end() ? it->first : it->first + 8 + e->second.size;
      if (end > head) { if (e != map.end()) map.erase(e); it = byOffset.erase(it); }
      else ++it;
    }
    auto old = map.find(key);
    if (old != map.end()) { byOffset.erase(old->second.off); map.erase(old); }
    uint32_t hdr[2] = {hash(key), uint32_t(size)};
    bool ok = std::fseek(f, long(head), SEEK_SET) == 0 && std::fwrite(hdr, 1, 8, f) == 8 && std::fwrite(data, 1, size, f) == size;
    if (ok) { map[key] = {head, uint32_t(size)}; byOffset[head] = key; head += need; }
    if (++dirty >= 48) saveIndex();
    SDL_UnlockMutex(mu);
  }
  // 6.6.1: apaga tudo que começa com prefix (ex. "m:<id>:" = os pedaços de um vídeo que chegaram estragados).
  unsigned dropPrefix(const std::string& prefix) {
    if (!f || !mu) return 0;
    SDL_LockMutex(mu);
    unsigned n = 0;
    for (auto it = map.begin(); it != map.end();) {
      if (it->first.compare(0, prefix.size(), prefix) == 0) { byOffset.erase(it->second.off); it = map.erase(it); ++n; }
      else ++it;
    }
    if (n) saveIndex();
    SDL_UnlockMutex(mu);
    return n;
  }
  long long used() {
    if (!f) return 0;
    SDL_LockMutex(mu); long long n = 0; for (const auto& [k, e] : map) n += e.size + 8; SDL_UnlockMutex(mu); return n;
  }
  void clear() {
    if (!mu) return;
    SDL_LockMutex(mu);
    map.clear(); byOffset.clear(); head = 0;
    if (f) std::fclose(f);
    f = std::fopen(dataPath.c_str(), "w+b");  // trunca: libera o espaço no disco
    saveIndex();
    SDL_UnlockMutex(mu);
  }
  void close() {
    if (!mu) return;
    SDL_LockMutex(mu);
    if (f) { if (dirty) saveIndex(); std::fclose(f); f = nullptr; }
    SDL_UnlockMutex(mu);
  }
};

// Miniaturas e banners já decodificados em RGBA (sem rede nem JPEG na volta).
inline Ring thumbs;
// Pedaços alinhados de 512 KiB de vídeo e áudio: começos pré-carregados e os vídeos vistos por último.
inline Ring media;

// Respostas do player (URLs dos formatos) pré-carregadas: valem até expirar, só na memória.
struct MediaMemo {
  struct Item { yt::Video video; uint64_t until = 0; };
  SDL_Mutex* mu = SDL_CreateMutex();
  std::map<std::string, Item> items;
  static std::string key(const std::string& id, int quality, int mode, const std::string& audio) {
    return id + "|" + std::to_string(quality) + "|" + std::to_string(mode) + "|" + audio;
  }
  void put(const std::string& k, const yt::Video& v, uint64_t until) {
    SDL_LockMutex(mu);
    if (items.size() >= 12) items.erase(items.begin());
    items[k] = {v, until};
    SDL_UnlockMutex(mu);
  }
  void drop(const std::string& id) {  // 6.6.1: esquece as URLs pré-carregadas de um vídeo (YouTube recusou)
    SDL_LockMutex(mu);
    for (auto it = items.begin(); it != items.end();) { if (it->first.compare(0, id.size() + 1, id + "|") == 0) it = items.erase(it); else ++it; }
    SDL_UnlockMutex(mu);
  }
  bool get(const std::string& k, yt::Video& out, uint64_t now, uint64_t& until) {
    SDL_LockMutex(mu);
    auto it = items.find(k);
    bool ok = it != items.end() && now + 60000 < it->second.until;
    if (ok) { out = it->second.video; until = it->second.until; }
    SDL_UnlockMutex(mu);
    return ok;
  }
};
inline MediaMemo memo;
}  // namespace diskcache
