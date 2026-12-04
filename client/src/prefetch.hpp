#pragma once
// Pré-carga: antes de você apertar play, resolve a resposta do player (URLs) e baixa o começo do vídeo e do áudio
// para o cache em disco. O player acha tudo pronto (diskcache::memo e diskcache::media) e começa quase na hora.
// Dispara no "A continuación" e quando um vídeo fica em foco na Home. Thread de fundo (HW 5, prioridade baixa) que
// para enquanto um vídeo toca.
#include <SDL3/SDL.h>
#include <atomic>
#include <deque>
#include <memory>
#include <set>
#include <string>
#include "boot_log.h"
#include "disk_cache.hpp"
#include "yt/client.hpp"
#include "yt/media.hpp"
#include "yt/thread.hpp"

struct Prefetch {
  struct Job { std::string id; int quality = 720, mode = 0; std::string audio = "original"; };
  static constexpr int videoChunks = 6, audioChunks = 1;  // ~3 MiB de vídeo e 512 KiB de áudio: os primeiros segundos
  std::string cacheBase;
  SDL_Mutex* mu = SDL_CreateMutex();
  std::deque<Job> jobs;
  std::set<std::string> recent;  // já pré-carregados nesta sessão
  SDL_Thread* thread = nullptr;
  std::atomic_bool stop{false}, hold{false};
  std::atomic<unsigned> done{0};

  void want(const Job& j) {
    if (j.id.size() != 11 || !diskcache::media.ready()) return;
    std::string key = diskcache::MediaMemo::key(j.id, j.quality, j.mode, j.audio);
    SDL_LockMutex(mu);
    bool known = recent.count(key) != 0;
    for (const auto& q : jobs) if (q.id == j.id) known = true;
    if (!known) { jobs.push_front(j); while (jobs.size() > 4) jobs.pop_back(); }
    SDL_UnlockMutex(mu);
  }
  void start() { thread = yt::worker([](void* p) { static_cast<Prefetch*>(p)->run(); return 0; }, "prefetch", this); }
  void close() {
    stop = true;
    if (thread) SDL_WaitThread(thread, nullptr);
    thread = nullptr;
  }
  ~Prefetch() { close(); }

private:
  static bool chunk(yt::Transport& net, std::string& url, const std::string& key, int64_t offset, int64_t& total) {
    std::string cacheKey = key + ":" + std::to_string(offset);
    if (diskcache::media.has(cacheKey)) return true;
    int64_t end = offset + yt::RangeFile::chunk - 1;
    if (total > 0) { if (offset >= total) return false; end = std::min(end, total - 1); }
    auto r = yt::mediaGet(net, url, {"Range: bytes=" + std::to_string(offset) + "-" + std::to_string(end)});
    long long first = 0, last = 0, size = 0;
    if (r.status != 206 || !r.error.empty() || std::sscanf(r.contentRange.c_str(), " bytes %lld-%lld/%lld", &first, &last, &size) != 3 ||
        first != offset || int64_t(r.body.size()) != last - first + 1) return false;
    total = size;
    if (int64_t(r.body.size()) != std::min<int64_t>(yt::RangeFile::chunk, total - offset)) return false;  // só pedaços completos
    std::string blob(8, '\0'); int64_t t = total; std::memcpy(blob.data(), &t, 8); blob += r.body;
    diskcache::media.put(cacheKey, blob.data(), blob.size());
    return true;
  }
  void run() {
    std::unique_ptr<yt::Transport> net; std::unique_ptr<yt::Client> client;
    while (!stop) {
      Job j; bool have = false;
      SDL_LockMutex(mu);
      if (!jobs.empty() && !hold) { j = jobs.front(); jobs.pop_front(); have = true; }
      SDL_UnlockMutex(mu);
      if (!have) { SDL_Delay(150); continue; }
      std::string key = diskcache::MediaMemo::key(j.id, j.quality, j.mode, j.audio);
      SDL_LockMutex(mu); recent.insert(key); if (recent.size() > 200) recent.clear(); SDL_UnlockMutex(mu);
      if (!net) { net = yt::https(&stop); client = std::make_unique<yt::Client>(*net, cacheBase); }
      uint64_t began = SDL_GetTicks();
      yt::Video media; uint64_t until = 0;
      if (!diskcache::memo.get(key, media, SDL_GetTicks(), until)) {
        media = client->player(j.id, j.quality, nullptr, j.mode, j.audio);
        if (stop) break;
        if (media.status != "OK" || media.video.url.empty() || media.live || media.ttl <= 60) {
          LOG("pre-carga: %s sem formatos (%s)", j.id.c_str(), media.status.c_str()); continue;
        }
        until = SDL_GetTicks() + 1000ULL * (media.ttl - std::min(30, media.ttl / 10));
        diskcache::memo.put(key, media, until);
      }
      int got = 0; int64_t total = -1;
      std::string vurl = media.video.url, vkey = "m:" + j.id + ":" + std::to_string(media.video.itag);
      for (int k = 0; k < videoChunks && !stop && !hold; ++k) if (chunk(*net, vurl, vkey, int64_t(k) * yt::RangeFile::chunk, total)) ++got; else break;
      if (!media.muxed && !media.audio.url.empty()) {
        std::string aurl = media.audio.url, akey = "m:" + j.id + ":" + std::to_string(media.audio.itag); int64_t atotal = -1;
        for (int k = 0; k < audioChunks && !stop && !hold; ++k) if (chunk(*net, aurl, akey, int64_t(k) * yt::RangeFile::chunk, atotal)) ++got; else break;
      }
      ++done;
      LOG("pre-carga: %s %dp itag %d/%d, %d pedacos em %llu ms", j.id.c_str(), media.video.height, media.video.itag, media.audio.itag, got,
          (unsigned long long)(SDL_GetTicks() - began));
    }
  }
};
