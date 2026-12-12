#pragma once
// Vista previa al adelantar y "lo más visto" (5.7.2).
// - Miniaturas: o /player traz um "spec" das folhas de miniaturas do YouTube (storyboard). Usa o nível de até 160x90
//   (folhas de 5x5 = 800x450) e baixa só as folhas que a busca pede; até SHEETS folhas ficam na GPU.
// - Mapa de calor: o /next do WEB traz ~100 intensidades (0..1) do quanto cada parte é repetida.
// O trabalho de rede e JPEG fica numa thread; a GPU só recebe a folha pronta no laço principal.
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "gfx.hpp"
#include "net.hpp"
// stb_image: já vem do main.cpp (com a implementação)
#include "yt/client.hpp"
#include "yt/thread.hpp"

namespace seekprev {

struct Level { std::string url, name, sigh; int index = -1, w = 0, h = 0, count = 0, cols = 0, rows = 0, intervalMs = 0; };

// spec: "URL|w#h#quadros#colunas#linhas#intervalo_ms#nome#sigh|..." (um nível por parte, do menor ao maior).
inline bool parseSpec(const std::string& spec, Level& out, int maxW = 180, int maxH = 120) {
  auto parts = net::split(spec, '|');
  if (parts.size() < 2 || parts[0].rfind("https://i.ytimg.com/", 0) != 0) return false;
  Level best;
  for (size_t i = 1; i < parts.size(); ++i) {
    auto f = net::split(parts[i], '#');
    if (f.size() < 8) continue;
    Level L; L.url = parts[0]; L.index = int(i - 1);
    L.w = std::atoi(f[0].c_str()); L.h = std::atoi(f[1].c_str()); L.count = std::atoi(f[2].c_str());
    L.cols = std::atoi(f[3].c_str()); L.rows = std::atoi(f[4].c_str()); L.intervalMs = std::atoi(f[5].c_str());
    L.name = f[6]; L.sigh = f[7];
    if (L.w < 40 || L.w > maxW || L.h < 20 || L.h > maxH || L.w * L.cols > 2048 || L.h * L.rows > 2048 || L.cols < 1 || L.cols > 10 || L.rows < 1 || L.rows > 10 || L.count < 1 || L.count > 20000) continue;
    if (L.w > best.w) best = L;
  }
  if (best.index < 0) return false;
  out = best; return true;
}
inline int perSheet(const Level& L) { return std::max(1, L.cols * L.rows); }
inline int frameAt(const Level& L, double sec, double dur) {
  int f = L.intervalMs > 0 ? int(sec * 1000.0 / L.intervalMs) : dur > 0 ? int(sec / dur * L.count) : 0;
  return std::clamp(f, 0, std::max(0, L.count - 1));
}
inline void replaceAll(std::string& s, const std::string& from, const std::string& to) {
  for (size_t p = s.find(from); p != std::string::npos; p = s.find(from, p + to.size())) s.replace(p, from.size(), to);
}
inline std::string sheetUrl(const Level& L, int sheet) {
  std::string name = L.name, u = L.url;
  replaceAll(name, "$M", std::to_string(sheet));
  replaceAll(u, "$L", std::to_string(L.index)); replaceAll(u, "$N", name);
  return u + (u.find('?') == std::string::npos ? "?" : "&") + "sigh=" + L.sigh;
}

struct Worker {
  struct Job { int kind = 0; std::string id, url, lang; int sheet = 0, w = 0, h = 0; uint64_t ticket = 0; };  // kind 0 calor, 1 folha
  struct Result { int kind = 0; int sheet = 0, w = 0, h = 0; uint64_t ticket = 0; bool ok = false; std::vector<float> heat; std::vector<uint8_t> rgba; std::vector<std::pair<double, std::string>> chapters; };
  SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition(); SDL_Thread* thread = nullptr;
  std::deque<Job> jobs; std::deque<Result> results; bool quit = false;
  void add(Job j) {
    SDL_LockMutex(mu);
    if (jobs.size() >= 8) jobs.pop_front();
    jobs.push_back(std::move(j)); SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    if (!thread) thread = yt::worker([](void* p) -> int { ((Worker*)p)->loop(); return 0; }, "busca-previa", this);
  }
  void drop() { SDL_LockMutex(mu); jobs.clear(); SDL_UnlockMutex(mu); }
  bool pop(Result& r) {
    SDL_LockMutex(mu); bool ok = !results.empty();
    if (ok) { r = std::move(results.front()); results.pop_front(); }
    SDL_UnlockMutex(mu); return ok;
  }
  void stop() {
    SDL_LockMutex(mu); quit = true; SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    if (thread) SDL_WaitThread(thread, nullptr);
    thread = nullptr;
  }
  ~Worker() { if (!quit) stop(); SDL_DestroyCondition(cv); SDL_DestroyMutex(mu); }
  void loop() {
#ifdef __XSDK__
    xsdk_thread_move(5);
#endif
    std::unique_ptr<yt::Transport> https; std::unique_ptr<yt::Client> youtube;
    for (;;) {
      SDL_LockMutex(mu);
      while (jobs.empty() && !quit) SDL_WaitCondition(cv, mu);
      if (quit) { SDL_UnlockMutex(mu); return; }
      Job j = std::move(jobs.front()); jobs.pop_front();
      SDL_UnlockMutex(mu);
      if (!https) { https = yt::https(); youtube = std::make_unique<yt::Client>(*https); }
      Result r; r.kind = j.kind; r.sheet = j.sheet; r.ticket = j.ticket;
      if (j.kind == 0) {
        youtube->setLanguage(j.lang);
        r.ok = youtube->heatmap(j.id, r.heat, &r.chapters);
        LOG("lo mas visto: %s %s (%u pontos, %u capitulos)", j.id.c_str(), r.ok ? "ok" : "sem dados", (unsigned)r.heat.size(), (unsigned)r.chapters.size());
      } else {
        auto img = https->request(j.url);
        int w = 0, h = 0, n = 0;
        if (img.status == 200 && img.error.empty() && img.body.size() < (4u << 20) &&
            stbi_info_from_memory((const unsigned char*)img.body.data(), int(img.body.size()), &w, &h, &n) &&
            w > 0 && h > 0 && w <= j.w && h <= j.h) {
          unsigned char* px = stbi_load_from_memory((const unsigned char*)img.body.data(), int(img.body.size()), &w, &h, &n, 4);
          if (px) {  // a última folha pode ser menor: completa com transparente até o tamanho fixo da vaga
            r.w = j.w; r.h = j.h; r.rgba.assign(size_t(j.w) * j.h * 4, 0);
            for (int y = 0; y < h; ++y) std::memcpy(r.rgba.data() + size_t(y) * j.w * 4, px + size_t(y) * w * 4, size_t(w) * 4);
            stbi_image_free(px); r.ok = true;
          }
        }
        if (!r.ok) LOG("busca previa: folha %d falhou (HTTP %ld %s)", j.sheet, img.status, img.error.c_str());
      }
      SDL_LockMutex(mu);
      if (results.size() >= 8) results.pop_front();
      results.push_back(std::move(r));
      SDL_UnlockMutex(mu);
    }
  }
};

struct State {
  static constexpr int SHEETS = 4;
  struct Sheet { gfx::Tex tex; int index = -1, w = 0, h = 0; uint64_t used = 0; bool made = false; };
  std::string id; Level level; bool hasLevel = false; double dur = 0;
  std::vector<float> heat; bool keepHeat = false;
  std::vector<std::pair<double, std::string>> chapters;  // capítulos do /next (o caminho direto não traz pelas legendas)
  Sheet sheets[SHEETS];
  // Miniaturas próprias dos capítulos: recortadas da folha quando ela chega. A lista mostra até 6 capítulos de folhas
  // diferentes e só há 4 vagas de folha; sem isto elas se substituíam em ciclo (piscava e baixava sem parar).
  struct Thumb { gfx::Tex tex; bool made = false; };
  static constexpr size_t MAX_THUMBS = 64;
  std::vector<double> thumbStarts; Thumb thumbs[MAX_THUMBS]; int thumbW = 0, thumbH = 0; std::string thumbFor;
  void wantThumbs(const std::vector<double>& starts) { if (starts != thumbStarts) { thumbStarts = starts; for (auto& t : thumbs) t.made = false; } }
  const gfx::Tex* chapterThumb(size_t i) const { return i < MAX_THUMBS && thumbs[i].made && thumbFor == id ? &thumbs[i].tex : nullptr; }
  void cutThumbs(gfx::Gfx& g, int sheet, const std::vector<uint8_t>& rgba) {
    if (!hasLevel || thumbStarts.empty()) return;
    if (thumbW != level.w || thumbH != level.h || thumbFor != id) {  // vídeo ou tamanho novo: refaz as vagas
      bool any = false; for (auto& t : thumbs) any = any || t.tex.img;
      if (any) gfx::quiesce(g, "capitulos");
      for (auto& t : thumbs) { if (t.tex.img) release(g, t.tex); t.tex = gfx::Tex{}; t.made = false; }
      thumbW = level.w; thumbH = level.h; thumbFor = id;
    }
    std::vector<uint8_t> px(size_t(thumbW) * thumbH * 4);
    for (size_t i = 0; i < thumbStarts.size() && i < MAX_THUMBS; ++i) {
      if (thumbs[i].made) continue;
      const int f = frameAt(level, thumbStarts[i] + 1, dur);
      if (f / perSheet(level) != sheet) continue;
      const int cell = f % perSheet(level), cx = (cell % level.cols) * level.w, cy = (cell / level.cols) * level.h;
      for (int y = 0; y < thumbH; ++y) std::memcpy(px.data() + size_t(y) * thumbW * 4, rgba.data() + (size_t(cy + y) * sheetW + cx) * 4, size_t(thumbW) * 4);
      if (!thumbs[i].tex.img) thumbs[i].tex = gfx::makeImage(g, thumbW, thumbH, VK_FORMAT_R8G8B8A8_UNORM, true);
      gfx::upload(g, thumbs[i].tex, px.data(), px.size()); thumbs[i].made = true;
    }
  }
  std::set<int> pending; std::map<int, uint64_t> retryAt;
  uint64_t ticket = 0;
  int sheetW = 0, sheetH = 0;

  void start(Worker& w, const std::string& vid, const std::string& spec, double duration, const std::string& lang, bool wantHeat, bool live, bool heatJob = true, int maxW = 180, int maxH = 120) {
    if (vid == id) { if (duration > 0) dur = duration; return; }
    id = vid; ++ticket; heat.clear(); chapters.clear(); keepHeat = wantHeat; pending.clear(); retryAt.clear(); w.drop();
    for (auto& s : sheets) s.index = -1;
    hasLevel = !live && parseSpec(spec, level, maxW, maxH); dur = duration;
    LOG("busca previa: %s %s (spec %u bytes, %dx%d em %dx%d)", vid.c_str(), hasLevel ? "miniaturas ok" : live ? "ao vivo" : "sem miniaturas", (unsigned)spec.size(), level.w, level.h, level.cols, level.rows);
    sheetW = hasLevel ? level.w * level.cols : 0; sheetH = hasLevel ? level.h * level.rows : 0;
    if (!live && heatJob) { Worker::Job j; j.kind = 0; j.id = vid; j.lang = lang; j.ticket = ticket; w.add(j); }
  }
  void clear(Worker& w) { if (id.empty()) return; id.clear(); ++ticket; heat.clear(); hasLevel = false; pending.clear(); w.drop(); for (auto& s : sheets) s.index = -1; }
  bool hasHeat() const { return heat.size() >= 10 && dur > 0; }
  double peak() const {
    if (!hasHeat()) return -1;
    // o começo sempre tem muita audiência (todo mundo começa ali): o pico é procurado depois dos primeiros 5%
    const size_t from = std::min(heat.size() - 1, std::max<size_t>(1, heat.size() / 20));
    size_t best = from; for (size_t i = from + 1; i < heat.size(); ++i) if (heat[i] > heat[best]) best = i;
    return std::clamp((best + 0.5) / heat.size() * dur, 0.0, std::max(0.0, dur - 3));
  }
  // Intensidade suavizada (0..1) na fração f do vídeo.
  float heatAt(float f) const {
    if (heat.empty()) return 0;
    const float x = std::clamp(f, 0.f, 1.f) * heat.size() - 0.5f;
    const int i0 = std::clamp(int(std::floor(x)), 0, int(heat.size()) - 1), i1 = std::min(i0 + 1, int(heat.size()) - 1);
    const float k = std::clamp(x - std::floor(x), 0.f, 1.f), s = (1 - std::cos(k * 3.14159265f)) * 0.5f;
    return heat[size_t(i0)] * (1 - s) + heat[size_t(i1)] * s;
  }
  // A folha do quadro em `sec`, se já está na GPU (e pede a que falta). cell = quadro dentro da folha.
  const Sheet* frame(Worker& w, double sec, int& cell, uint64_t now) {
    if (!hasLevel) return nullptr;
    const int f = frameAt(level, sec, dur), sh = f / perSheet(level);
    cell = f % perSheet(level);
    for (auto& s : sheets) if (s.made && s.index == sh) { s.used = now; return &s; }
    auto rt = retryAt.find(sh);
    if (!pending.count(sh) && pending.size() < 2 && (rt == retryAt.end() || now >= rt->second)) {
      pending.insert(sh);
      Worker::Job j; j.kind = 1; j.id = id; j.url = sheetUrl(level, sh); j.sheet = sh; j.w = sheetW; j.h = sheetH; j.ticket = ticket; w.add(j);
    }
    return nullptr;
  }
  static void release(gfx::Gfx& g, gfx::Tex& t) {
    vkFreeDescriptorSets(g.dev, g.pool, 1, &t.set);
    vkDestroyImageView(g.dev, t.view, nullptr); vkDestroyImage(g.dev, t.img, nullptr); vkFreeMemory(g.dev, t.mem, nullptr);
  }
  void poll(gfx::Gfx& g, Worker& w, uint64_t now) {
    Worker::Result r;
    while (w.pop(r)) {
      if (r.ticket != ticket) continue;
      if (r.kind == 0) { if (r.ok && keepHeat) heat = std::move(r.heat); chapters = std::move(r.chapters); continue; }
      pending.erase(r.sheet);
      if (!r.ok || r.w != sheetW || r.h != sheetH || r.rgba.size() != size_t(sheetW) * sheetH * 4) { retryAt[r.sheet] = now + 20000; continue; }
      Sheet* s = &sheets[0];
      for (auto& c : sheets) { if (!c.made || c.index < 0) { s = &c; break; } if (c.used < s->used) s = &c; }
      if (s->made && (s->w != sheetW || s->h != sheetH)) { gfx::quiesce(g, "busca previa"); release(g, s->tex); s->made = false; }
      if (!s->made) { s->tex = gfx::makeImage(g, sheetW, sheetH, VK_FORMAT_R8G8B8A8_UNORM, true); s->made = true; s->w = sheetW; s->h = sheetH; }
      gfx::upload(g, s->tex, r.rgba.data(), r.rgba.size());
      cutThumbs(g, r.sheet, r.rgba);
      s->index = r.sheet; s->used = now;
    }
  }
  // Desenha o quadro `cell` da folha em (x, y, w, h).
  void draw(gfx::Gfx& g, const Sheet& s, int cell, float x, float y, float w, float h, float radius, gfx::Color tint) const {
    const int col = cell % level.cols, row = cell / level.cols;
    const float u0 = float(col * level.w) / sheetW, v0 = float(row * level.h) / sheetH;
    const float u1 = float((col + 1) * level.w) / sheetW, v1 = float((row + 1) * level.h) / sheetH;
    (void)radius;
    gfx::imagePart(g, s.tex, x, y, w, h, u0, v0, u1, v1, tint);
  }
};
}  // namespace seekprev
