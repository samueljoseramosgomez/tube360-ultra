#pragma once
// Descargas: guarda o vídeo H.264 e o áudio que o próprio player usaria (mesma escolha de formatos) em arquivos
// ao lado do app, para tocar depois sem internet. Um worker baixa um por vez em pedaços Range de 1 MiB, retoma do
// ponto onde parou (inclusive depois de fechar o app), renova a URL quando o YouTube a expira e fica parado enquanto
// um vídeo toca (rede e CPU do Xenon ficam para o decodificador).
// Arquivos: dl-<id>.v (vídeo, ou vídeo+áudio quando o formato é único), dl-<id>.a (áudio) e downloads.txt (índice).
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <cstdio>
#include <string>
#include <vector>
#include "boot_log.h"
#include "playback_mode.hpp"
#include "yt/client.hpp"
#include "yt/media.hpp"
#include "yt/thread.hpp"

struct DownloadEntry {
  enum State { QUEUED, ACTIVE, DONE, FAILED };
  std::string id, title, channel, error;
  int duration = 0, height = 0, itag = 0, state = QUEUED;
  double fps = 0;
  bool muxed = false;
  long long videoTotal = 0, videoDone = 0, audioTotal = 0, audioDone = 0;
  float progress() const {
    long long total = videoTotal + audioTotal, done = videoDone + audioDone;
    return state == DONE ? 1.f : total > 0 ? float(double(done) / double(total)) : 0.f;
  }
  long long bytes() const { return videoDone + audioDone; }
};

struct Downloads {
  std::atomic<int> mode{playback::AUTO};                  // Configurações → Calidad: baixa o que o player tocaria
  static constexpr long long fileLimit = 1900LL << 20;   // fseek com long de 32 bits no console
  static constexpr int maxEntries = 60;
  std::string dir, cacheBase;
  std::vector<DownloadEntry> list;
  SDL_Mutex* mu = SDL_CreateMutex();
  SDL_Thread* thread = nullptr;
  std::atomic_bool stop{false}, hold{false};
  std::atomic<unsigned> revision{1};
  std::string cancelId;  // pedido de cancelar o item que está baixando

  std::string videoPath(const std::string& id) const { return dir + "dl-" + id + ".v"; }
  std::string audioPath(const std::string& id) const { return dir + "dl-" + id + ".a"; }
  static std::string clean(std::string s) {
    for (auto& c : s) if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    if (s.size() > 300) s.resize(300);
    return s;
  }
  static bool validId(const std::string& id) {
    return id.size() == 11 && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
  }
  void load() {
    std::FILE* f = std::fopen((dir + "downloads.txt").c_str(), "rb");
    if (!f) return;
    char line[2048];
    while (std::fgets(line, sizeof line, f) && (int)list.size() < maxEntries) {
      std::string s = line; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
      std::vector<std::string> p; size_t at = 0;
      for (int k = 0; k < 13; ++k) { size_t tab = k < 12 ? s.find('\t', at) : std::string::npos; p.push_back(s.substr(at, tab == std::string::npos ? std::string::npos : tab - at)); if (tab == std::string::npos) break; at = tab + 1; }
      if (p.size() < 13 || !validId(p[0])) continue;
      DownloadEntry e; e.id = p[0]; e.state = std::clamp(std::atoi(p[1].c_str()), 0, 3); e.height = std::atoi(p[2].c_str());
      e.fps = std::atof(p[3].c_str()); e.itag = std::atoi(p[4].c_str()); e.muxed = p[5] == "1";
      e.videoTotal = std::atoll(p[6].c_str()); e.videoDone = std::atoll(p[7].c_str()); e.audioTotal = std::atoll(p[8].c_str());
      e.audioDone = std::atoll(p[9].c_str()); e.duration = std::atoi(p[10].c_str()); e.channel = p[11]; e.title = p[12];
      if (e.state == DownloadEntry::ACTIVE) e.state = DownloadEntry::QUEUED;  // retoma na próxima abertura
      // O que está no disco manda: um arquivo apagado à mão volta para a fila do zero.
      e.videoDone = std::min(e.videoDone, fileSize(videoPath(e.id))); if (!e.muxed) e.audioDone = std::min(e.audioDone, fileSize(audioPath(e.id)));
      if (e.state == DownloadEntry::DONE && (e.videoDone < e.videoTotal || (!e.muxed && e.audioDone < e.audioTotal))) e.state = DownloadEntry::QUEUED;
      list.push_back(e);
    }
    std::fclose(f);
  }
  // Chamado com mu travado.
  void save() const {
    std::string tmp = dir + "downloads.tmp";
    std::FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return;
    bool ok = true;
    for (const auto& e : list)
      ok = ok && std::fprintf(f, "%s\t%d\t%d\t%.3f\t%d\t%d\t%lld\t%lld\t%lld\t%lld\t%d\t%s\t%s\n", e.id.c_str(), e.state, e.height, e.fps, e.itag,
                              e.muxed ? 1 : 0, e.videoTotal, e.videoDone, e.audioTotal, e.audioDone, e.duration, clean(e.channel).c_str(), clean(e.title).c_str()) > 0;
    ok = std::fclose(f) == 0 && ok;
    if (ok) { std::remove((dir + "downloads.txt").c_str()); ok = std::rename(tmp.c_str(), (dir + "downloads.txt").c_str()) == 0; }
    if (!ok) std::remove(tmp.c_str());
  }
  static long long fileSize(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return 0;
    std::fseek(f, 0, SEEK_END); long long n = std::ftell(f); std::fclose(f); return std::max(0LL, n);
  }
  // Cópia segura para a interface.
  std::vector<DownloadEntry> snapshot() { SDL_LockMutex(mu); auto out = list; SDL_UnlockMutex(mu); return out; }
  bool find(const std::string& id, DownloadEntry& out) {
    SDL_LockMutex(mu); bool found = false;
    for (const auto& e : list) if (e.id == id) { out = e; found = true; break; }
    SDL_UnlockMutex(mu); return found;
  }
  bool complete(const std::string& id, DownloadEntry& out) { return find(id, out) && out.state == DownloadEntry::DONE; }
  bool add(const std::string& id, const std::string& title, const std::string& channel, int duration) {
    if (!validId(id)) return false;
    SDL_LockMutex(mu);
    bool ok = false, known = false;
    for (auto& e : list) if (e.id == id) {  // já na lista: falhou -> tenta de novo
      if (e.state == DownloadEntry::FAILED) { e.state = DownloadEntry::QUEUED; e.error.clear(); }
      known = ok = true; break;
    }
    if (!known && (int)list.size() < maxEntries) {
      DownloadEntry e; e.id = id; e.title = title; e.channel = channel; e.duration = duration; list.insert(list.begin(), e); ok = true;
    }
    save(); ++revision; SDL_UnlockMutex(mu);
    return ok;
  }
  void remove(const std::string& id) {
    SDL_LockMutex(mu);
    cancelId = id;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const DownloadEntry& e) { return e.id == id; }), list.end());
    save(); ++revision;
    SDL_UnlockMutex(mu);
    // O worker larga o arquivo antes de apagar: espera um pouco se for o item ativo.
    for (int i = 0; i < 40; ++i) { SDL_LockMutex(mu); bool busy = cancelId == id && activeId == id; SDL_UnlockMutex(mu); if (!busy) break; SDL_Delay(25); }
    std::remove(videoPath(id).c_str()); std::remove(audioPath(id).c_str());
  }
  void start() { thread = yt::worker([](void* p) { static_cast<Downloads*>(p)->run(); return 0; }, "download", this); }
  void close() {
    stop = true;
    if (thread) SDL_WaitThread(thread, nullptr);
    thread = nullptr;
    if (mu) { SDL_DestroyMutex(mu); mu = nullptr; }
  }
  ~Downloads() { close(); }

private:
  std::string activeId;
  void update(const std::string& id, const std::function<void(DownloadEntry&)>& fn, bool persist = false) {
    SDL_LockMutex(mu);
    for (auto& e : list) if (e.id == id) { fn(e); break; }
    if (persist) save();
    ++revision; SDL_UnlockMutex(mu);
  }
  bool cancelled(const std::string& id) {
    SDL_LockMutex(mu); bool c = cancelId == id; SDL_UnlockMutex(mu); return c || stop;
  }
  // Baixa url para path a partir de "done" bytes; atualiza o total e o progresso. 1 = completo, 0 = parar, -1 = renovar URL.
  int fetchFile(yt::Transport& net, std::string& url, const std::string& path, const std::string& id, bool video) {
    long long done = fileSize(path), total = -1;
    std::FILE* f = std::fopen(path.c_str(), done ? "ab" : "wb");
    if (!f) { update(id, [](DownloadEntry& e) { e.error = "write"; e.state = DownloadEntry::FAILED; }, true); return 0; }
    int failures = 0; uint64_t savedAt = SDL_GetTicks();
    while (!cancelled(id)) {
      while (hold && !cancelled(id)) SDL_Delay(200);  // vídeo tocando: rede e CPU ficam com o player
      if (cancelled(id)) break;
      long long end = done + (1 << 20) - 1;
      if (total > 0) end = std::min(end, total - 1);
      auto r = yt::mediaGet(net, url, {"Range: bytes=" + std::to_string(done) + "-" + std::to_string(end)});
      long long first = 0, last = 0, size = 0;
      bool valid = r.status == 206 && std::sscanf(r.contentRange.c_str(), " bytes %lld-%lld/%lld", &first, &last, &size) == 3 && first == done && size > 0;
      if (!valid) {
        if (r.status == 416 && done > 0) { total = done; break; }  // já estava completo no disco
        if (r.status == 403 || r.status == 410) { std::fclose(f); return -1; }  // URL vencida
        if (++failures > 6) { std::fclose(f); update(id, [&](DownloadEntry& e) { e.error = "http " + std::to_string(r.status); e.state = DownloadEntry::FAILED; }, true); return 0; }
        net.backoff(500u << std::min(failures, 4)); continue;
      }
      failures = 0; total = size;
      if (total > fileLimit) { std::fclose(f); update(id, [](DownloadEntry& e) { e.error = "too_large"; e.state = DownloadEntry::FAILED; }, true); return 0; }
      if (!r.body.empty() && std::fwrite(r.body.data(), 1, r.body.size(), f) != r.body.size()) {
        std::fclose(f); update(id, [](DownloadEntry& e) { e.error = "disk_full"; e.state = DownloadEntry::FAILED; }, true); return 0;
      }
      done += (long long)r.body.size();
      bool persist = SDL_GetTicks() - savedAt > 4000;
      if (persist) { std::fflush(f); savedAt = SDL_GetTicks(); }
      update(id, [&](DownloadEntry& e) { if (video) { e.videoDone = done; e.videoTotal = total; } else { e.audioDone = done; e.audioTotal = total; } }, persist);
      if (done >= total) break;
    }
    std::fclose(f);
    return total > 0 && done >= total ? 1 : 0;
  }
  void run() {
    std::unique_ptr<yt::Transport> net; std::unique_ptr<yt::Client> client;
    while (!stop) {
      std::string id; DownloadEntry entry;
      SDL_LockMutex(mu);
      cancelId.clear();
      for (auto& e : list) if (e.state == DownloadEntry::QUEUED || e.state == DownloadEntry::ACTIVE) { e.state = DownloadEntry::ACTIVE; entry = e; id = e.id; break; }
      activeId = id;
      if (!id.empty()) ++revision;
      SDL_UnlockMutex(mu);
      if (id.empty() || hold) { SDL_Delay(300); continue; }
      if (!net) { net = yt::https(&stop); client = std::make_unique<yt::Client>(*net, cacheBase); }
      int renewals = 0; bool finished = false;
      while (!cancelled(id) && !finished && renewals < 4) {
        // Mesmo pedido do player (qualidade configurada, áudio original): itags que o console sabe tocar.
        int m = mode;
        auto media = client->player(id, playback::ceiling(m), nullptr, m, "original");
        if (cancelled(id)) break;
        if (media.status != "OK" || media.video.url.empty() || (media.live && media.duration <= 0)) {
          LOG("descarga: %s indisponivel (%s %s)", id.c_str(), media.status.c_str(), media.reason.c_str());
          update(id, [&](DownloadEntry& e) { e.error = media.live ? "live" : "unavailable"; e.state = DownloadEntry::FAILED; }, true);
          break;
        }
        if (entry.itag && entry.itag != media.video.itag && entry.videoDone > 0) {
          // Formato mudou desde a última vez: recomeça do zero para não emendar arquivos diferentes.
          std::remove(videoPath(id).c_str()); std::remove(audioPath(id).c_str());
          update(id, [](DownloadEntry& e) { e.videoDone = e.audioDone = 0; });
        }
        update(id, [&](DownloadEntry& e) {
          e.itag = media.video.itag; e.height = media.video.height; e.fps = media.video.fps; e.muxed = media.muxed;
          if (!e.duration) e.duration = media.duration;
          if (e.title.empty()) e.title = media.title;
          if (e.channel.empty()) e.channel = media.channel;
        }, true);
        entry.itag = media.video.itag;
        LOG("descarga: %s %dp itag %d/%d%s", id.c_str(), media.video.height, media.video.itag, media.audio.itag, media.muxed ? " (muxed)" : "");
        std::string vurl = media.video.url, aurl = media.audio.url;
        int v = fetchFile(*net, vurl, videoPath(id), id, true);
        if (v < 0) { ++renewals; continue; }
        if (v == 0) break;
        if (!media.muxed) {
          if (aurl.empty()) { update(id, [](DownloadEntry& e) { e.error = "no_audio"; e.state = DownloadEntry::FAILED; }, true); break; }
          int a = fetchFile(*net, aurl, audioPath(id), id, false);
          if (a < 0) { ++renewals; continue; }
          if (a == 0) break;
        }
        finished = true;
      }
      if (finished) { update(id, [](DownloadEntry& e) { e.state = DownloadEntry::DONE; e.error.clear(); }, true); LOG("descarga: %s completa", id.c_str()); }
      else if (!cancelled(id) && renewals >= 4) update(id, [](DownloadEntry& e) { e.error = "expired"; e.state = DownloadEntry::FAILED; }, true);
      SDL_LockMutex(mu); activeId.clear(); SDL_UnlockMutex(mu);
    }
  }
};
