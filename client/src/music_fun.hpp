#pragma once
// Música 5.7.7: visualizador, modo karaoke (letra sincronizada), modo fiesta (pedidos pelo celular),
// reto musical do dia e contadores de artistas. Incluído no main depois do progress_ui (usa ui::, hsv e hint).
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "music_dsp.hpp"

namespace musicfun {

// ---------------------------------------------------------------- visualizador
struct Visual {
  float bands[musicdsp::BANDS] = {}, peaks[musicdsp::BANDS] = {}, hold[musicdsp::BANDS] = {};
  float level = 0, bass = 0, avgBass = 0, beat = 0, hue = 0, ring = 0;
  uint64_t lastBeat = 0; int beats = 0;
  float raw[musicdsp::BANDS] = {}, samples[musicdsp::FFT_N] = {};
  // end: quadro (contador do Analyzer) que está saindo da caixa agora.
  void update(uint64_t end, bool playing, uint64_t now, float dt) {
    bool got = playing && musicdsp::analyzer().snapshot(end, samples, musicdsp::FFT_N);
    if (got) musicdsp::bands(samples, raw);
    float lv = 0, bs = 0;
    for (int b = 0; b < musicdsp::BANDS; ++b) {
      const float v = got ? raw[b] : 0;
      // sobe rápido, desce devagar (60 Hz = dt 1)
      bands[b] = v > bands[b] ? bands[b] + (v - bands[b]) * std::min(1.f, .55f * dt) : bands[b] + (v - bands[b]) * std::min(1.f, .16f * dt);
      if (bands[b] >= peaks[b]) { peaks[b] = bands[b]; hold[b] = 18; }
      else if ((hold[b] -= dt) <= 0) peaks[b] = std::max(bands[b], peaks[b] - .012f * dt);
      lv += bands[b]; if (b < 6) bs += bands[b];
    }
    level = lv / musicdsp::BANDS; bs /= 6;
    bass += (bs - bass) * std::min(1.f, .5f * dt);
    avgBass += (bass - avgBass) * std::min(1.f, .03f * dt);
    if (got && bass > avgBass * 1.18f + .04f && bass > .32f && now - lastBeat > 260) { lastBeat = now; beat = 1; ++beats; ring = 0; }
    beat = std::max(0.f, beat - .07f * dt);
    ring = std::min(1.f, ring + .035f * dt);
    hue = std::fmod(hue + (.0009f + level * .004f) * dt, 1.f);
  }
};

// ---------------------------------------------------------------- letra sincronizada (LRCLIB)
// Pedido em segundo plano a lrclib.net com o título, o artista e a duração da faixa. Só o que a pessoa está ouvindo
// no modo karaoke; nada mais é enviado. Sem letra sincronizada, o karaoke usa a letra normal do YouTube Music.
struct LyricLine { double t = 0; std::string text; };
struct LyricsJob { std::string id, title, artist; double duration = 0; };
struct LyricsResult { std::string id; bool ok = false; std::vector<LyricLine> lines; };

inline std::string cleanTitle(std::string s) {
  // tira "(Official Video)", "[Lyrics]", "| ..." e similares, que atrapalham a busca
  auto cutAt = [&](const char* open, const char* close) {
    for (size_t a; (a = s.find(open)) != std::string::npos;) {
      size_t b = s.find(close, a + 1); if (b == std::string::npos) break;
      std::string inner = s.substr(a, b - a + 1), low = inner;
      for (auto& c : low) c = char(std::tolower((unsigned char)c));
      static const char* junk[] = {"official", "oficial", "video", "vídeo", "lyric", "letra", "audio", "áudio", "visualizer", "hd", "4k", "remaster", "en vivo", "live"};
      bool drop = false; for (const char* j : junk) if (low.find(j) != std::string::npos) drop = true;
      if (!drop) break;
      s.erase(a, b - a + 1);
    }
  };
  cutAt("(", ")"); cutAt("[", "]");
  if (size_t p = s.find(" | "); p != std::string::npos) s.resize(p);
  while (!s.empty() && s.back() == ' ') s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(0, 1);
  return s;
}
inline std::string cleanArtist(std::string s) {
  for (const char* tail : {" - Topic", " - Tema", " - Tópico", "VEVO"}) {
    size_t n = std::strlen(tail);
    if (s.size() > n && s.compare(s.size() - n, n, tail) == 0) s.resize(s.size() - n);
  }
  if (size_t p = s.find(" & "); p != std::string::npos) s.resize(p);
  if (size_t p = s.find(", "); p != std::string::npos) s.resize(p);
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}
inline std::vector<LyricLine> parseLrc(const std::string& lrc) {
  std::vector<LyricLine> out;
  size_t a = 0;
  while (a < lrc.size()) {
    size_t e = lrc.find('\n', a); if (e == std::string::npos) e = lrc.size();
    std::string line = lrc.substr(a, e - a); a = e + 1;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<double> times; size_t p = 0;
    while (p < line.size() && line[p] == '[') {
      size_t q = line.find(']', p); if (q == std::string::npos) break;
      int mm = 0; double ss = 0;
      if (std::sscanf(line.c_str() + p + 1, "%d:%lf", &mm, &ss) == 2) times.push_back(mm * 60 + ss);
      p = q + 1;
    }
    std::string text = p < line.size() ? line.substr(p) : std::string();
    while (!text.empty() && text.front() == ' ') text.erase(0, 1);
    for (double t : times) out.push_back({t, text});
  }
  std::sort(out.begin(), out.end(), [](const LyricLine& x, const LyricLine& y) { return x.t < y.t; });
  return out;
}

struct LyricsWorker {
  SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition(); SDL_Thread* thread = nullptr;
  std::deque<LyricsJob> jobs; std::deque<LyricsResult> results; bool quit = false;
  std::atomic_bool cancel{false};
  void start() { thread = yt::worker([](void* p) { static_cast<LyricsWorker*>(p)->run(); return 0; }, "lyrics-sync", this); }
  void add(LyricsJob j) { SDL_LockMutex(mu); jobs.clear(); jobs.push_back(std::move(j)); SDL_SignalCondition(cv); SDL_UnlockMutex(mu); }
  bool pop(LyricsResult& r) { SDL_LockMutex(mu); bool got = !results.empty(); if (got) { r = std::move(results.front()); results.pop_front(); } SDL_UnlockMutex(mu); return got; }
  void close() {
    if (!thread) return;
    SDL_LockMutex(mu); quit = true; cancel = true; SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    SDL_WaitThread(thread, nullptr); thread = nullptr;
  }
  ~LyricsWorker() { close(); }
  static std::string enc(const std::string& s) { return net::urlEncode(s); }
  static bool pick(const picojson::value& v, double duration, std::string& lrc) {
    if (!v.is<picojson::object>()) return false;
    const auto& o = v.get<picojson::object>();
    auto it = o.find("syncedLyrics");
    if (it == o.end() || !it->second.is<std::string>() || it->second.get<std::string>().empty()) return false;
    auto d = o.find("duration");
    if (duration > 0 && d != o.end() && d->second.is<double>() && std::fabs(d->second.get<double>() - duration) > 6) return false;
    lrc = it->second.get<std::string>(); return true;
  }
  void run() {
    for (;;) {
      SDL_LockMutex(mu);
      while (!quit && jobs.empty()) SDL_WaitCondition(cv, mu);
      if (quit) { SDL_UnlockMutex(mu); return; }
      LyricsJob job = std::move(jobs.front()); jobs.pop_front();
      SDL_UnlockMutex(mu);
      LyricsResult r; r.id = job.id;
      auto net = yt::https(&cancel);
      const std::string title = cleanTitle(job.title), artist = cleanArtist(job.artist);
      auto fetch = [&](const std::string& url, std::string& body) {
        yt::Request q; q.url = url; q.publicCa = true; q.maxBytes = 512 * 1024; q.connectTimeoutMs = 6000; q.timeoutMs = 12000;
        q.agent = "Tube360 (https://github.com/samueljoseramosgomez/tube360-ultra)";
        auto res = net->send(q); body = std::move(res.body); return res.status;
      };
      std::string body, lrc;
      if (!title.empty() && !artist.empty()) {
        long st = fetch("https://lrclib.net/api/get?track_name=" + enc(title) + "&artist_name=" + enc(artist) +
                        (job.duration > 0 ? "&duration=" + std::to_string(int(job.duration + .5)) : std::string()), body);
        picojson::value v;
        if (st == 200 && picojson::parse(v, body).empty()) r.ok = pick(v, 0, lrc);
      }
      if (!r.ok && !title.empty() && !cancel) {
        long st = fetch("https://lrclib.net/api/search?q=" + enc(title + " " + artist), body);
        picojson::value v;
        if (st == 200 && picojson::parse(v, body).empty() && v.is<picojson::array>())
          for (const auto& item : v.get<picojson::array>()) if (pick(item, job.duration, lrc)) { r.ok = true; break; }
      }
      if (r.ok) { r.lines = parseLrc(lrc); r.ok = r.lines.size() >= 3; }
      SDL_Log("karaoke: letra sincronizada %s (%zu linhas)", r.ok ? "ok" : "nao encontrada", r.lines.size());
      SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
    }
  }
};

// ---------------------------------------------------------------- artistas já ouvidos (logros e reto do dia)
// Arquivo por conta na pasta da app: uma linha por artista (em minúsculas) e o dia com os artistas de hoje.
struct Artists {
  std::string path; std::set<std::string> ever, today; int day = -1; bool dirty = false;
  static std::string key(std::string s) { s = cleanArtist(s); for (auto& c : s) c = char(std::tolower((unsigned char)c)); return s; }
  void open(const std::string& file) {
    if (file == path) return;
    save(); path = file; ever.clear(); today.clear(); day = -1; dirty = false;
    if (path.empty()) return;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
      char buf[512];
      while (std::fgets(buf, sizeof buf, f)) {
        std::string l(buf); while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        if (l.rfind("d\t", 0) == 0) day = std::atoi(l.c_str() + 2);
        else if (l.rfind("t\t", 0) == 0) today.insert(l.substr(2));
        else if (l.rfind("a\t", 0) == 0) ever.insert(l.substr(2));
      }
      std::fclose(f);
    }
  }
  void save() {
    if (!dirty || path.empty()) return;
    const std::string tmp = path + ".tmp";
    if (FILE* f = std::fopen(tmp.c_str(), "wb")) {
      std::fprintf(f, "d\t%d\n", day);
      for (const auto& a : today) std::fprintf(f, "t\t%s\n", a.c_str());
      for (const auto& a : ever) std::fprintf(f, "a\t%s\n", a.c_str());
      if (std::fclose(f) == 0) { std::remove(path.c_str()); std::rename(tmp.c_str(), path.c_str()); }
    }
    dirty = false;
  }
  // Devolve {nuevo para siempre, nuevo hoy}.
  std::pair<bool, bool> heard(const std::string& artist, int todayNum) {
    const std::string k = key(artist);
    if (k.empty() || k.size() > 120) return {false, false};
    if (day != todayNum) { day = todayNum; today.clear(); dirty = true; }
    const bool e = ever.insert(k).second, t = today.insert(k).second;
    if (e || t) dirty = true;
    return {e, t};
  }
};

// ---------------------------------------------------------------- fiesta
struct PartyRequest { std::string who, query; };
struct PartyEntry { std::string who, title, id; uint64_t at = 0; };

// ---------------------------------------------------------------- desenho
inline float ease(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }

// Barras verticais com tampa de pico; mirror: refletidas para baixo (fraco).
inline void drawBars(gfx::Gfx& g, const Visual& v, float x, float y, float w, float h, float alpha, bool mirror, bool caps = true) {
  const int n = musicdsp::BANDS;
  const float gap = std::max(2.f, w / n * .28f), bw = (w - gap * (n - 1)) / n;
  for (int i = 0; i < n; ++i) {
    const float val = std::max(.025f, v.bands[i]), bh = val * h, bx = x + i * (bw + gap);
    const Color top = hsv(std::fmod(v.hue + i * .012f, 1.f), .78f, 1, alpha), bot = hsv(std::fmod(v.hue + .08f + i * .012f, 1.f), .85f, .75f, alpha * .85f);
    gfx::vgrad(g, bx, y + h - bh, bw, bh, top, bot, std::min(bw / 2, 4.f));
    if (mirror) gfx::vgrad(g, bx, y + h + 3, bw, bh * .45f, ui::alpha(bot, alpha * .35f), ui::alpha(bot, 0), std::min(bw / 2, 4.f));
    if (caps) gfx::rect(g, bx, y + h - v.peaks[i] * h - 5, bw, 3, ui::alpha(rgb(0xffffff), alpha * .9f), 1.5f);
  }
}
// Barras em volta de um círculo (anel), saindo do centro.
inline void drawRadial(gfx::Gfx& g, const Visual& v, float cx, float cy, float r, float len, float alpha) {
  const int n = musicdsp::BANDS * 2;
  for (int i = 0; i < n; ++i) {
    const int b = i < musicdsp::BANDS ? i : n - 1 - i;  // espelhado: graves embaixo dos dois lados
    const float a = float(i) / n * 6.2831853f - 1.5707963f, val = std::max(.04f, v.bands[b]);
    const float c = std::cos(a), s = std::sin(a), r0 = r + 6, r1 = r + 6 + val * len;
    gfx::strokeSegment(g, cx + c * r0, cy + s * r0, cx + c * r1, cy + s * r1, 5.f, hsv(std::fmod(v.hue + float(b) * .015f, 1.f), .75f, 1, alpha));
  }
}
// Brilho atrás da capa que respira com os graves.
inline void drawAura(gfx::Gfx& g, const Visual& v, float x, float y, float w, float h, float alpha) {
  const float grow = 8 + v.bass * 26 + v.beat * 14;
  const Color c = hsv(v.hue, .8f, 1, (.12f + v.bass * .22f + v.beat * .16f) * alpha);
  gfx::rect(g, x - grow, y - grow, w + 2 * grow, h + 2 * grow, c, 40 + grow, 40 + grow);
}
// Ícone de "tocando": 3 barrinhas que pulam.
inline void drawEq(gfx::Gfx& g, const Visual& v, float x, float y, float h, Color c, double t) {
  for (int i = 0; i < 3; ++i) {
    const float k = v.level > .02f ? std::clamp(v.bands[2 + i * 7] * 1.25f, .15f, 1.f) : .25f + .2f * float(std::sin(t * 6 + i));
    gfx::rect(g, x + i * 6, y + h - h * k, 4, h * k, c, 2);
  }
}

// Linha de karaoke: palavras já cantadas em cor, a atual enchendo pela fração, o resto em branco fraco. Centralizada em cx.
inline float karaokeLine(gfx::Gfx& g, int font, const std::string& text, float cx, float y, float fill, Color on, Color off) {
  const float w = gfx::textWidth(g, font, text);
  float x = cx - w / 2;
  if (fill <= 0) { gfx::text(g, font, text, x, y, off); return w; }
  if (fill >= 1) { gfx::text(g, font, text, x, y, on); return w; }
  // por palavras (espaço), proporcional aos caracteres
  std::vector<std::string> words; size_t a = 0;
  while (a <= text.size()) { size_t b = text.find(' ', a); if (b == std::string::npos) b = text.size(); words.push_back(text.substr(a, b - a)); a = b + 1; }
  size_t total = 0; for (auto& wd : words) total += wd.size() + 1;
  const float space = gfx::textWidth(g, font, " ");
  size_t done = 0;
  for (size_t i = 0; i < words.size(); ++i) {
    const float f0 = float(done) / float(total), f1 = float(done + words[i].size() + 1) / float(total);
    const float k = std::clamp((fill - f0) / std::max(1e-4f, f1 - f0), 0.f, 1.f);
    const Color c = {off.r + (on.r - off.r) * k, off.g + (on.g - off.g) * k, off.b + (on.b - off.b) * k, off.a + (on.a - off.a) * k};
    x += gfx::text(g, font, words[i], x, y - (k > 0 && k < 1 ? 3 * std::sin(k * 3.14159f) : 0), c) + space;
    done += words[i].size() + 1;
  }
  return w;
}

// ---------------------------------------------------------------- escenario (karaoke)
struct StageInfo {
  std::string title, artist;
  const std::vector<LyricLine>* synced = nullptr;   // letra com tempo (LRCLIB)
  const std::vector<std::string>* plain = nullptr;  // letra normal já quebrada (sem tempo): rola pela posição
  bool searching = false;
  double pos = 0, duration = 0; bool paused = false;
  int sung = 0;
  i18n::Lang lang = i18n::Lang::EN;
  uint64_t now = 0, openAt = 0;
};
// Tela cheia: fundo que muda de cor com a música, capa com anel de barras e pulso no ritmo, letra grande no centro-direita
// (a linha atual enche palavra por palavra), barras na base e o tempo. cover(x, y, s) desenha a capa.
inline void drawStage(gfx::Gfx& g, const Visual& v, const StageInfo& st, const std::function<void(float, float, float)>& cover) {
  auto tr = [&](i18n::Key k) { return i18n::get(st.lang, k); };
  const float open = std::min(1.f, (st.now - st.openAt) / 350.f), t = st.now / 1000.f;
  const Color white = rgb(0xffffff);
  // fundo
  gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x07070a), open), 0);
  gfx::rectGrad(g, 0, 0, ui::W, ui::H, hsv(v.hue, .7f, .30f, open), hsv(std::fmod(v.hue + .15f, 1.f), .7f, .16f, open),
                hsv(std::fmod(v.hue + .3f, 1.f), .8f, .10f, open), hsv(std::fmod(v.hue + .5f, 1.f), .6f, .22f, open));
  if (!ui::reduced()) {
    for (int i = 0; i < 26; ++i) {  // partículas que sobem mais rápido com a energia
      const float sp = 18 + (i % 5) * 9 + v.level * 60, px = std::fmod(i * 197.f + 31, (float)ui::W), py = ui::H - std::fmod(t * sp + i * 83.f, (float)ui::H + 60);
      const float r = 3 + (i % 4) * 2 + v.beat * 3;
      gfx::rect(g, px, py, r, r, hsv(std::fmod(v.hue + i * .04f, 1.f), .5f, 1, (.10f + v.beat * .18f) * open), r / 2);
    }
    if (v.ring < 1) {  // onda que sai da capa a cada batida
      const float rr = 150 + v.ring * 260, a = (1 - v.ring) * .35f * open;
      gfx::rectHollow(g, 250 - rr, 330 - rr, rr * 2, rr * 2, hsv(v.hue, .6f, 1, a), rr, 1.5f, 250 - rr + 5, 330 - rr + 5, 250 + rr - 5, 330 + rr - 5);
    }
  }
  // barras da base
  drawBars(g, v, 0, ui::H - 150, ui::W, 110, .30f * open, false, false);
  // capa com anel
  const float cs = 220 * (1 + .03f * v.beat), cx = 250, cy = 330;
  drawAura(g, v, cx - cs / 2, cy - cs / 2, cs, cs, open);
  drawRadial(g, v, cx, cy, cs * .72f, 70, .85f * open);
  gfx::shadow(g, cx - cs / 2, cy - cs / 2 + 10, cs, cs, cs / 2, 30, .5f * open);
  cover(cx - cs / 2, cy - cs / 2, cs);
  // selo KARAOKE + contador
  {
    const std::string tag = tr(i18n::Key::Karaoke);
    const float tw = gfx::textWidth(g, ui::F_SMALL, tag) + 44;
    gfx::rectGrad(g, 64, 34, tw, 34, hsv(v.hue, .85f, 1, open), hsv(std::fmod(v.hue + .2f, 1.f), .85f, 1, open), hsv(std::fmod(v.hue + .2f, 1.f), .85f, 1, open), hsv(v.hue, .85f, 1, open), 17);
    // microfone
    gfx::rect(g, 78, 40, 10, 14, ui::alpha(white, open), 5);
    gfx::rect(g, 82, 54, 2, 6, ui::alpha(white, open), 1);
    gfx::text(g, ui::F_SMALL, tag, 96, 40, ui::alpha(white, open));
    char buf[96]; std::snprintf(buf, sizeof buf, tr(i18n::Key::KaraokeSung), st.sung);
    gfx::text(g, ui::F_SMALL, buf, 64 + tw + 16, 40, ui::alpha(white, .8f * open));
  }
  // título e artista embaixo da capa
  gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, st.title, 340), cx, cy + 190, ui::alpha(white, open), 1);
  gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, st.artist, 340), cx, cy + 226, ui::alpha(white, .7f * open), 1);
  // letra
  const float lx = 520, lw = ui::W - lx - 60, mid = lx + lw / 2;
  const Color on = hsv(std::fmod(v.hue + .12f, 1.f), .55f, 1, open), off = ui::alpha(white, .92f * open), dim = ui::alpha(white, .38f * open);
  auto big = [&](const std::string& s) { return gfx::textWidth(g, ui::F_CODE, s) <= lw ? ui::F_CODE : gfx::textWidth(g, ui::F_HERO, s) <= lw ? ui::F_HERO : ui::F_BIG; };
  if (st.synced && !st.synced->empty()) {
    const auto& L = *st.synced;
    int cur = -1; for (int i = 0; i < (int)L.size(); ++i) if (L[i].t <= st.pos + .15) cur = i;
    const double t0 = cur >= 0 ? L[cur].t : 0, t1 = cur + 1 < (int)L.size() ? L[cur + 1].t : t0 + 6;
    const float fill = cur >= 0 ? float(std::clamp((st.pos - t0) / std::max(.4, std::min(t1 - t0, 8.0) * .92), 0.0, 1.0)) : 0;
    auto lineText = [&](int i) { return i >= 0 && i < (int)L.size() ? (L[i].text.empty() ? std::string("\xE2\x99\xAA") : L[i].text) : std::string(); };
    // anterior (pequena, fraca), atual (grande), duas seguintes
    if (cur - 1 >= 0) { const auto s = gfx::ellipsize(g, ui::F_H2, lineText(cur - 1), lw); gfx::text(g, ui::F_H2, s, mid, 168, dim, 1); }
    if (cur >= 0) {
      const std::string s = lineText(cur); const int f = big(s);
      const float rise = (1 - std::min(1.f, float(st.pos - t0) / .25f)) * 14;
      if (gfx::textWidth(g, f, s) <= lw) karaokeLine(g, f, s, mid, 250 + rise, fill, on, off);
      else {  // não coube nem pequena: duas linhas
        const auto& w2 = gfx::wrap(g, ui::F_BIG, s, lw, 2); float yy = 236 + rise;
        size_t chars = 0, total = 0; for (auto& x : w2) total += x.size();
        for (auto& x : w2) { const float f0 = float(chars) / std::max<size_t>(1, total), f1 = float(chars + x.size()) / std::max<size_t>(1, total);
          karaokeLine(g, ui::F_BIG, x, mid, yy, std::clamp((fill - f0) / std::max(1e-3f, f1 - f0), 0.f, 1.f), on, off); yy += g.fonts[ui::F_BIG].lineH; chars += x.size(); }
      }
    } else {
      gfx::text(g, ui::F_HERO, "\xE2\x99\xAA  \xE2\x99\xAA  \xE2\x99\xAA", mid, 250 + 6 * std::sin(t * 4), ui::alpha(white, .8f * open), 1);
    }
    for (int k = 1; k <= 2; ++k) {
      const auto s = gfx::ellipsize(g, ui::F_H2, lineText(cur + k), lw);
      gfx::text(g, ui::F_H2, s, mid, 350 + (k - 1) * 50, ui::alpha(white, (k == 1 ? .66f : .42f) * open), 1);
    }
    gfx::text(g, ui::F_TINY, tr(i18n::Key::KaraokeSource), ui::W - 60, ui::H - 64, ui::alpha(white, .45f * open), 2);
  } else if (st.plain && !st.plain->empty()) {
    // sem tempo: a letra desce no ritmo da faixa (estimado), a linha do meio destacada
    const auto& P = *st.plain;
    const double frac = st.duration > 0 ? std::clamp((st.pos - st.duration * .06) / (st.duration * .86), 0.0, 1.0) : 0;
    const double at = frac * std::max<size_t>(1, P.size() - 1);
    const int c = int(at); const float sub = float(at - c);
    for (int k = -3; k <= 4; ++k) {
      const int i = c + k; if (i < 0 || i >= (int)P.size()) continue;
      const float y = 250 + (k - sub) * 48, d = std::fabs(k - sub);
      const float a = std::max(0.f, 1 - d * .28f) * open;
      gfx::text(g, d < .5f ? ui::F_BIG : ui::F_H2, gfx::ellipsize(g, ui::F_BIG, P[(size_t)i], lw), mid, y, d < .5f ? ui::alpha(on, a) : ui::alpha(white, a * .7f), 1);
    }
    const std::string tag = st.searching ? tr(i18n::Key::KaraokeSearching) : tr(i18n::Key::KaraokeUnsynced);
    gfx::text(g, ui::F_TINY, tag, ui::W - 60, ui::H - 64, ui::alpha(white, .55f * open), 2);
  } else {
    const std::string msg = st.searching ? tr(i18n::Key::KaraokeSearching) : tr(i18n::Key::KaraokeNoLyrics);
    float yy = 250;
    for (const auto& l : gfx::wrap(g, ui::F_BIG, msg, lw, 3)) { gfx::text(g, ui::F_BIG, l, mid, yy + 4 * std::sin(t * 2.5f), ui::alpha(white, .9f * open), 1); yy += g.fonts[ui::F_BIG].lineH + 4; }
  }
  // tempo
  const float bx = 120, bw = ui::W - 240, by = ui::H - 30;
  const float f = st.duration > 0 ? float(std::clamp(st.pos / st.duration, 0.0, 1.0)) : 0;
  gfx::rect(g, bx, by, bw, 5, ui::alpha(white, .18f * open), 2.5f);
  if (f > 0) gfx::rectGrad(g, bx, by, bw * f, 5, hsv(v.hue, .8f, 1, open), hsv(std::fmod(v.hue + .25f, 1.f), .8f, 1, open), hsv(std::fmod(v.hue + .25f, 1.f), .8f, 1, open), hsv(v.hue, .8f, 1, open), 2.5f);
  gfx::rect(g, bx + bw * f - 7, by - 4.5f, 14, 14, ui::alpha(white, open), 7);
  auto mmss = [](double s) { char b[16]; int x = std::max(0, int(s)); std::snprintf(b, sizeof b, "%d:%02d", x / 60, x % 60); return std::string(b); };
  gfx::text(g, ui::F_DETAIL, mmss(st.pos), bx - 14, by - 9, ui::alpha(white, .7f * open), 2);
  gfx::text(g, ui::F_DETAIL, mmss(st.duration), bx + bw + 14, by - 9, ui::alpha(white, .7f * open));
  if (st.paused) {
    gfx::rect(g, 250 - 34, 330 - 34, 68, 68, ui::alpha(rgb(0x000000), .55f * open), 34);
    gfx::rect(g, 250 - 12, 330 - 15, 8, 30, ui::alpha(white, open), 2); gfx::rect(g, 250 + 4, 330 - 15, 8, 30, ui::alpha(white, open), 2);
  }
}

// Painel do modo fiesta: QR grande, como funciona, quantos pedidos e os últimos (quem pediu e o quê).
inline void drawParty(gfx::Gfx& g, const Visual& v, const qr::Code& code, const std::string& url, const std::vector<PartyEntry>& log, int total,
                      i18n::Lang lang, uint64_t now, uint64_t openAt) {
  auto tr = [&](i18n::Key k) { return i18n::get(lang, k); };
  const float k = ease(std::min(1.f, (now - openAt) / 280.f)), w = 470, x = ui::W - 40 - w + (1 - k) * 60, y = 40, h = 640;
  const Color white = rgb(0xffffff);
  gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x000000), .45f * k), 0);
  gfx::shadow(g, x, y + 12, w, h, 26, 40, .6f * k);
  gfx::rectGrad(g, x - 3, y - 3, w + 6, h + 6, hsv(v.hue, .8f, 1, k), hsv(std::fmod(v.hue + .3f, 1.f), .8f, 1, k), hsv(std::fmod(v.hue + .6f, 1.f), .8f, 1, k), hsv(std::fmod(v.hue + .9f, 1.f), .8f, 1, k), 28);
  gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x121217), k), 26);
  // confete
  if (!ui::reduced()) for (int i = 0; i < 16; ++i) {
    const float px = x + 20 + std::fmod(i * 61.f, w - 40), py = y + std::fmod(now / 1000.f * (30 + i % 4 * 12) + i * 47.f, 140.f);
    gfx::rect(g, px, py, 6, 10, hsv(std::fmod(i * .13f, 1.f), .7f, 1, .7f * k), 2);
  }
  gfx::text(g, ui::F_HERO, tr(i18n::Key::PartyMode), x + w / 2, y + 28, ui::alpha(white, k), 1);
  float yy = y + 92;
  for (const auto& l : gfx::wrap(g, ui::F_SMALL, tr(i18n::Key::PartyScan), w - 60, 2)) { gfx::text(g, ui::F_SMALL, l, x + w / 2, yy, ui::alpha(white, .75f * k), 1); yy += g.fonts[ui::F_SMALL].lineH + 2; }
  if (code.size) {
    const int quiet = 3; const float mod = std::floor(220.f / (code.size + 2 * quiet)), box = (code.size + 2 * quiet) * mod, qx = x + (w - box) / 2, qy = yy + 12;
    gfx::rect(g, qx - 6, qy - 6, box + 12, box + 12, ui::alpha(hsv(v.hue, .7f, 1), (.5f + .5f * v.beat) * k), 14);
    gfx::rect(g, qx, qy, box, box, ui::alpha(white, k), 10);
    for (int r = 0; r < code.size; ++r)
      for (int c = 0; c < code.size;) {
        if (!code.at(c, r)) { ++c; continue; }
        int run = c; while (run < code.size && code.at(run, r)) ++run;
        gfx::rect(g, qx + (quiet + c) * mod, qy + (quiet + r) * mod, (run - c) * mod, mod, ui::alpha(rgb(0x0b0b0e), k));
        c = run;
      }
    yy = qy + box + 14;
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, url.size() > 7 ? url.substr(7) : url, w - 40), x + w / 2, yy, ui::alpha(white, .45f * k), 1);
    yy += 26;
  } else {
    for (const auto& l : gfx::wrap(g, ui::F_H2, tr(i18n::Key::PartyNoNetwork), w - 60, 3)) { gfx::text(g, ui::F_H2, l, x + w / 2, yy + 30, ui::alpha(white, k), 1); yy += 34; }
    yy += 60;
  }
  char buf[64]; std::snprintf(buf, sizeof buf, tr(i18n::Key::PartyRequests), total);
  gfx::text(g, ui::F_KEY, buf, x + 30, yy, ui::alpha(rgb(0xffd23f), k));
  yy += 36;
  if (log.empty()) {
    for (const auto& l : gfx::wrap(g, ui::F_SMALL, tr(i18n::Key::PartyNoRequests), w - 60, 2)) { gfx::text(g, ui::F_SMALL, l, x + 30, yy, ui::alpha(white, .6f * k)); yy += g.fonts[ui::F_SMALL].lineH + 2; }
  }
  for (size_t i = 0; i < log.size() && i < 4 && yy < y + h - 40; ++i) {
    const auto& e = log[log.size() - 1 - i];
    const float pop = std::min(1.f, (now - e.at) / 400.f), a = k * pop;
    gfx::rect(g, x + 24, yy - 4, w - 48, 40, ui::alpha(white, (i == 0 ? .10f : .05f) * a), 12);
    gfx::rect(g, x + 36, yy + 6, 20, 20, ui::alpha(hsv(std::fmod(float(std::hash<std::string>{}(e.who) % 97) / 97.f, 1.f), .65f, 1), a), 10);
    const std::string who = gfx::ellipsize(g, ui::F_SMALL, e.who, 110);
    gfx::text(g, ui::F_SMALL, who, x + 66, yy + 5, ui::alpha(rgb(0xffd23f), a));
    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, e.title, w - 66 - 48 - gfx::textWidth(g, ui::F_SMALL, who) - 12), x + 66 + gfx::textWidth(g, ui::F_SMALL, who) + 10, yy + 5, ui::alpha(white, a));
    yy += 46;
  }
}

// JSON do estado para a página do celular.
inline std::string jsonEsc(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += char(c); }
    else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += char(c);
  }
  return o;
}

}  // namespace musicfun
