#pragma once
// Música 7.1: centro de la Música. Franja en el Inicio de la Música con la mezcla del día, Modo Descubrir,
// Adivina la canción, Radio sin fin, Tu Top 5 de la semana y el Álbum de artistas; además combo de escucha
// y racha de días escuchando. Datos por cuenta en "musichub-<perfil>" en la carpeta de la app.
// Incluido en el main después de progress_ui.hpp (usa ui::, progui::circle, hint y Navigation::artwork por callback).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <tuple>
#include <string>
#include <vector>

namespace musichub {

constexpr int STICKER_AT = 5;      // canciones de un artista para ganar su pegatina
constexpr int DAY_GAME_XP = 150;   // tope diario de EXP de los juegos de Música
constexpr int LIKES_GOAL = 5;      // Modo Descubrir: favoritas para armar la lista
constexpr uint64_t PREVIEW_MS = 15000, QUIZ_MS = 10000;

// Semanas de lunes a domingo (el día 0 del calendario fue jueves).
inline int weekOf(int day) { return (day + 3) / 7; }
inline int weekDaysLeft(int day) { return 7 - (day + 3) % 7; }

struct Song { std::string id, title, artist, image; int plays = 0; };
struct Artist { std::string name, songId, image; int plays = 0; bool sticker = false; };

inline std::vector<std::string> splitTabs(const std::string& l) {
  std::vector<std::string> out; size_t a = 0;
  for (;;) { size_t b = l.find('\t', a); out.push_back(l.substr(a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 1; }
  return out;
}
inline std::string clean(std::string s) { for (auto& c : s) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return s.size() > 200 ? s.substr(0, 200) : s; }

struct Stats {
  std::string path; bool dirty = false;
  int week = -1, streak = 0, lastDay = -1, best = 0;
  int combo = 1, comboSongs = 0; uint64_t lastSongAt = 0;
  int xpDay = -1, xpToday = 0, discoverDay = -1;
  std::vector<Song> songs, liked;
  std::map<std::string, int> prevRank;
  std::map<std::string, Artist> artists;

  void open(const std::string& file) {
    if (file == path) return;
    save();
    const uint64_t keepAt = lastSongAt;
    *this = Stats{}; path = file; lastSongAt = keepAt;
    if (path.empty()) return;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;
    char buf[1024];
    while (std::fgets(buf, sizeof buf, f)) {
      std::string l(buf); while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
      auto v = splitTabs(l);
      if (v.empty()) continue;
      auto num = [&](size_t i) { return i < v.size() ? std::atoi(v[i].c_str()) : 0; };
      auto str = [&](size_t i) { return i < v.size() ? v[i] : std::string(); };
      if (v[0] == "w") { week = num(1); streak = num(2); lastDay = num(3); best = num(4); xpDay = num(5); xpToday = num(6); discoverDay = num(7); }
      else if (v[0] == "s" && v.size() >= 5) songs.push_back({str(2), str(3), str(4), str(5), num(1)});
      else if (v[0] == "l" && v.size() >= 4) liked.push_back({str(1), str(2), str(3), str(4), 0});
      else if (v[0] == "r" && v.size() >= 3) prevRank[str(2)] = num(1);
      else if (v[0] == "a" && v.size() >= 5) { Artist a; a.plays = num(1); a.sticker = num(2) != 0; a.name = str(4); a.songId = str(5); a.image = str(6); artists[str(3)] = a; }
    }
    std::fclose(f);
  }
  void save() {
    if (!dirty || path.empty()) return;
    const std::string tmp = path + ".tmp";
    if (FILE* f = std::fopen(tmp.c_str(), "wb")) {
      std::fprintf(f, "w\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", week, streak, lastDay, best, xpDay, xpToday, discoverDay);
      for (const auto& s : songs) std::fprintf(f, "s\t%d\t%s\t%s\t%s\t%s\n", s.plays, s.id.c_str(), s.title.c_str(), s.artist.c_str(), s.image.c_str());
      for (const auto& s : liked) std::fprintf(f, "l\t%s\t%s\t%s\t%s\n", s.id.c_str(), s.title.c_str(), s.artist.c_str(), s.image.c_str());
      for (const auto& r : prevRank) std::fprintf(f, "r\t%d\t%s\n", r.second, r.first.c_str());
      for (const auto& a : artists) std::fprintf(f, "a\t%d\t%d\t%s\t%s\t%s\t%s\n", a.second.plays, a.second.sticker ? 1 : 0, a.first.c_str(), a.second.name.c_str(), a.second.songId.c_str(), a.second.image.c_str());
      if (std::fclose(f) == 0) { std::remove(path.c_str()); std::rename(tmp.c_str(), path.c_str()); }
    }
    dirty = false;
  }
  std::vector<Song> top(size_t n) const {
    std::vector<Song> t = songs;
    std::stable_sort(t.begin(), t.end(), [](const Song& a, const Song& b) { return a.plays > b.plays; });
    if (t.size() > n) t.resize(n);
    return t;
  }
  // Cambio de puesto frente a la semana pasada: >0 subió, <0 bajó, 0 igual; 99 = entrada nueva.
  int delta(const std::string& id, int rank) const { auto it = prevRank.find(id); return it == prevRank.end() ? 99 : it->second - rank; }
  void roll(int day) {
    const int w = weekOf(day);
    if (week == w) return;
    prevRank.clear();
    if (week == w - 1) { const auto t = top(5); for (size_t i = 0; i < t.size(); ++i) prevRank[t[i].id] = int(i) + 1; }
    songs.clear(); week = w; dirty = true;
  }
  // Racha de días escuchando que sigue viva (ayer o hoy).
  int liveStreak(int day) const { return lastDay == day || lastDay == day - 1 ? streak : 0; }
  int liveCombo(uint64_t now) const { return lastSongAt && now - lastSongAt <= 15 * 60 * 1000 ? combo : 1; }
  int liveComboSongs(uint64_t now) const { return lastSongAt && now - lastSongAt <= 15 * 60 * 1000 ? comboSongs : 0; }

  struct Heard { bool sticker = false, newDay = false; int comboUp = 0; std::string artist; };
  Heard heard(const std::string& id, const std::string& title, const std::string& artist, const std::string& image,
              const std::string& key, int day, uint64_t now) {
    Heard h; roll(day);
    if (lastDay != day) { streak = lastDay == day - 1 ? streak + 1 : 1; lastDay = day; h.newDay = true; }
    auto it = std::find_if(songs.begin(), songs.end(), [&](const Song& s) { return s.id == id; });
    if (it == songs.end()) { songs.push_back({id, clean(title), clean(artist), clean(image), 0}); it = songs.end() - 1; }
    ++it->plays; if (!title.empty()) it->title = clean(title); if (!image.empty()) it->image = clean(image);
    if (songs.size() > 400) {  // la semana guarda las 400 más escuchadas
      std::stable_sort(songs.begin(), songs.end(), [](const Song& a, const Song& b) { return a.plays > b.plays; });
      songs.resize(400);
    }
    if (!key.empty() && key.size() < 120) {
      Artist& a = artists[key]; a.name = clean(artist); a.songId = id; if (!image.empty()) a.image = clean(image); ++a.plays;
      if (!a.sticker && a.plays >= STICKER_AT) { a.sticker = true; h.sticker = true; h.artist = a.name; }
    }
    if (!lastSongAt || now - lastSongAt > 15 * 60 * 1000) { combo = 1; comboSongs = 0; }
    lastSongAt = now;
    if (++comboSongs >= 3) { comboSongs = 0; if (combo < 3) ++combo; h.comboUp = combo; }
    dirty = true; return h;
  }
  // EXP de los juegos con tope diario: devuelve lo que se puede dar.
  int grant(int want, int day) {
    if (xpDay != day) { xpDay = day; xpToday = 0; }
    const int g = std::clamp(want, 0, DAY_GAME_XP - xpToday);
    xpToday += g; dirty = true; return g;
  }
  void like(const Song& s) {
    liked.erase(std::remove_if(liked.begin(), liked.end(), [&](const Song& o) { return o.id == s.id; }), liked.end());
    liked.insert(liked.begin(), s); if (liked.size() > 50) liked.resize(50); dirty = true;
  }
  // Álbum: pegatinas primero (más escuchadas antes), luego las que están en camino.
  std::vector<std::pair<std::string, Artist>> album() const {
    std::vector<std::pair<std::string, Artist>> v(artists.begin(), artists.end());
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
      if (a.second.sticker != b.second.sticker) return a.second.sticker;
      return a.second.plays > b.second.plays;
    });
    return v;
  }
  int stickers() const { int n = 0; for (const auto& a : artists) n += a.second.sticker; return n; }
};

// ---------------------------------------------------------------- estado de la interfaz
enum Mode { NONE, DISCOVER, QUIZ };
struct Game {
  int mode = NONE; uint64_t at = 0; bool audio = false;  // audio: el juego usa el reproductor (vista previa)
  std::vector<Song> pool; size_t idx = 0; int likes = 0; std::vector<Song> picked; uint64_t cardAt = 0, playAt = 0;
  Song fly; int flyDir = 0; uint64_t flyAt = 0, likeAt = 0; bool done = false; int doneXp = 0;
  // Adivina
  int right = 0, sel = 0, streak = 0, picked4 = -1, gained = 0; std::vector<Song> opts; uint64_t answerAt = 0, shakeAt = 0; bool timeUp = false;
  // Top 5 / Álbum
  int row = 0, first = 0;
  // Radio sin fin
  bool endless = false; int endlessMs = 0;
  float played = 0;  // ms que la vista previa lleva sonando de verdad
};
// Foco dentro del centro: fila 0 la mezcla del día, 1 los tres juegos, 2 abajo (columna 0 Top 5, 1 Álbum).
struct Hub {
  int row = 0, game = 0, col = 0, topSel = 0, albumSel = 0, mixShift = 0;
  float scrollY = 0, open = 1, lift[3] = {}, ringX = -1, ringY = -1, ringW = 0, ringH = 0; uint64_t bumpAt = 0;
};

inline Color artistColor(const std::string& nm) {
  static const uint32_t pal[8] = {0xff3d6e, 0x22c55e, 0xf59e0b, 0xa855f7, 0x0ea5e9, 0xeab308, 0xf43f5e, 0x14b8a6};
  uint32_t h = 2166136261u; for (unsigned char c : nm) h = (h ^ c) * 16777619u;
  return rgb(pal[h % 8]);
}
inline std::string initial(const std::string& nm) {
  if (nm.empty()) return "?";
  size_t n = 1; const unsigned char c = (unsigned char)nm[0];
  if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
  std::string s = nm.substr(0, n);
  if (n == 1) s[0] = char(std::toupper((unsigned char)s[0]));
  return s;
}
inline float easeOut(float k) { k = std::clamp(k, 0.f, 1.f); return 1 - (1 - k) * (1 - k) * (1 - k); }
inline float backOut(float k) { k = std::clamp(k, 0.f, 1.f); const float c = 1.70158f; return 1 + (c + 1) * std::pow(k - 1, 3.f) + c * std::pow(k - 1, 2.f); }

using Cover = std::function<void(const std::string& id, float x, float y, float w, float h, bool round)>;

// Datos que la franja muestra y que vienen del main.
struct HubInfo {
  i18n::Lang lang{}; uint64_t now = 0; double t = 0;
  int streak = 0, combo = 1, comboSongs = 0;
  int chalVal = 0, chalTarget = 0, chalKind = 0; bool chalDone = false, chal = false;
  int mixIndex = 0, mixHours = 0; std::string mixCover;
  int weekLeft = 7;
};
constexpr int ALBUM_SLOTS = 8;

// Alturas de las tres filas (la tercera depende del texto grande).
struct HubLayout { float hero, games, bottom, gap = 14, rowH, head, albumD; int rows = 5; float total() const { return hero + gap + games + gap + bottom; } };
inline float hubMinTop() { return ui::narrow ? 70.f : 96.f; }  // hasta dónde sube el centro (tapa chips y, en 4:3, las pestañas)
inline HubLayout hubLayout(gfx::Gfx& g) {
  HubLayout L;
  L.hero = ui::large ? 172.f : 150.f; L.games = ui::large ? 152.f : 128.f;
  L.rowH = std::max(30.f, std::ceil(g.fonts[ui::F_SMALL].lineH) + 10);
  L.head = std::ceil(g.fonts[ui::F_KEY].lineH) + 10;
  // la fila de abajo se ajusta para caber entera sobre la barra de pistas (texto grande, 4:3)
  const float tip = std::ceil(g.fonts[ui::F_TINY].lineH);
  const float room = 640 - hubMinTop() - L.hero - L.games - 2 * L.gap;
  L.rows = std::clamp(int((room - 12 - L.head - 10) / L.rowH), 3, 5);
  L.albumD = std::clamp((room - 12 - L.head - 4 - tip - 10) / 2 - 16, 30.f, ui::large ? 52.f : 46.f);
  L.bottom = std::max(12 + L.head + L.rows * L.rowH + 10, 12 + L.head + 4 + 2 * (L.albumD + 16) + tip + 10);
  return L;
}
inline float hubHeight(gfx::Gfx& g) { return hubLayout(g).total(); }

inline void flame(gfx::Gfx& g, float cx, float cy, float s, double t) {
  const float k = ui::reduced() ? 0.f : float(std::sin(t * 9)) * .08f;
  progui::circle(g, cx, cy + s * .15f, s * .5f, rgb(0xff7a00));
  progui::circle(g, cx, cy - s * (.18f + k), s * .32f, rgb(0xff9f0a));
  progui::circle(g, cx, cy + s * .22f, s * .27f, rgb(0xffd23f));
}
inline void deltaMark(gfx::Gfx& g, int d, float rx, float y, i18n::Lang lang) {  // texto alineado a la derecha en rx
  const std::string ds = d == 99 ? std::string(i18n::get(lang, K::MusicNewEntry)) : d > 0 ? std::to_string(d) : d < 0 ? std::to_string(-d) : "=";
  const Color dc = d == 99 ? ui::A1 : d > 0 ? rgb(0x4ade80) : d < 0 ? rgb(0xf87171) : ui::FAINT;
  const float tw = gfx::textWidth(g, ui::F_TINY, ds);
  gfx::text(g, ui::F_TINY, ds, rx, y, dc, 2);
  if (d != 0 && d != 99) {  // triangulito ▲ / ▼
    const float ax = rx - tw - 8, ay = y + g.fonts[ui::F_TINY].lineH / 2;
    for (int k = 0; k < 4; ++k) { const float hw = d > 0 ? 1.f + k * 1.3f : 5.f - k * 1.3f; gfx::rect(g, ax - hw, ay - 3 + k * 1.6f, 2 * hw, 1.8f, dc); }
  }
}

// Centro de la Música, como la maqueta: mezcla del día (vinilo, reto, racha y combo), tres juegos, Top 5 y Álbum.
// minTop: hasta dónde puede subir para mostrar la fila enfocada (tapa los chips de ánimo, debajo del encabezado).
inline void drawHub(gfx::Gfx& g, Hub& hub, const HubInfo& in, const Stats& st, float x, float y0, float w, bool focus, float minTop, const Cover& cover) {
  auto tr = [&](K k) { return i18n::get(in.lang, k); };
  char buf[192];
  const HubLayout L = hubLayout(g);
  const Color gold = rgb(0xffd23f), white = ui::TEXT;
  const float r1 = L.hero + L.gap, r2 = r1 + L.games + L.gap;
  // desplazamiento vertical para que la fila enfocada quepa sobre la barra de pistas
  const float bottomOf = !focus || hub.row == 0 ? L.hero : hub.row == 1 ? r1 + L.games : L.total();
  const float want = std::clamp(y0 + bottomOf - 640, 0.f, std::max(0.f, y0 - minTop));
  hub.scrollY += (want - hub.scrollY) * ui::ease(.22f);
  if (hub.scrollY > .5f) gfx::rect(g, x - 14, minTop - 8, ui::W - x + 14, y0 - minTop + 8, ui::alpha(ui::BG, std::min(1.f, hub.scrollY / 16)));
  const float y = y0 - hub.scrollY;
  auto ringAt = [&](float rx, float ry, float rw, float rh, float rad) {  // anillo de foco con resorte (posición/tamaño)
    if (hub.ringX < 0 || ui::fxOff()) { hub.ringX = rx; hub.ringY = ry; hub.ringW = rw; hub.ringH = rh; }
    const float k = ui::ease(.32f);
    hub.ringX += (rx - hub.ringX) * k; hub.ringY += (ry - hub.ringY) * k; hub.ringW += (rw - hub.ringW) * k; hub.ringH += (rh - hub.ringH) * k;
    const float sh = !ui::reduced() && in.now - hub.bumpAt < 260 ? std::sin(float(in.now - hub.bumpAt) * .08f) * 6 * (1 - float(in.now - hub.bumpAt) / 260.f) : 0.f;
    gfx::rect(g, hub.ringX - 3 + sh, hub.ringY - 3, hub.ringW + 6, hub.ringH + 6, white, rad + 3);
  };

  // ---------------- fila 0: Tu mezcla de hoy
  {
    const float h = L.hero, pad = 24;
    if (focus && hub.row == 0) ringAt(x, y, w, h, 18);
    gfx::hgrad(g, x, y, w, h, rgb(0x1a1027), rgb(0x0f1b2e), 18);
    const float d = h - 30, vx = x + pad, vcx = vx + d / 2, vcy = y + h / 2;
    progui::circle(g, vcx + 4, vcy + 8, d / 2, ui::alpha(rgb(0x000000), .45f), 10);
    progui::circle(g, vcx, vcy, d / 2, rgb(0x121212));
    for (int k = 0; k < 9; ++k) gfx::arc(g, vcx, vcy, d / 2 * (.42f + .062f * k), 1, 1, rgb(k % 2 ? 0x1b1b1b : 0x161616), rgb(k % 2 ? 0x1b1b1b : 0x161616));
    const float sp = ui::reduced() ? 0.f : float(std::fmod(in.t * 1.6, 6.2832));
    for (int k = 0; k < 2; ++k) {  // brillos que giran: se nota que da vueltas
      const float a = sp + k * 3.1416f;
      progui::circle(g, vcx + std::cos(a) * d * .36f, vcy + std::sin(a) * d * .36f, d * .05f, ui::alpha(white, .07f), d * .05f);
    }
    const float lr = d * .2f;
    if (!in.mixCover.empty()) cover(in.mixCover, vcx - lr, vcy - lr, 2 * lr, 2 * lr, true);
    else { progui::circle(g, vcx, vcy, lr, ui::A1); progui::circle(g, vcx + lr * .3f, vcy - lr * .3f, lr * .55f, rgb(0x7c3aed)); }
    progui::circle(g, vcx, vcy, 3, rgb(0x121212));
    // derecha: racha y combo arriba, anillo del reto abajo, ecualizador a su izquierda
    float right = x + w - pad;
    const float ph = std::ceil(g.fonts[ui::F_SMALL].lineH) + 10, py = y + 14;
    auto pill = [&](const std::string& s, Color bg, Color fg, bool fire) {
      const float pw = gfx::textWidth(g, ui::F_SMALL, s) + 26 + (fire ? 20 : 0);
      right -= pw; gfx::rect(g, right, py, pw, ph, bg, ph / 2);
      if (fire) flame(g, right + 19, py + ph / 2, 15, in.t);
      gfx::text(g, ui::F_SMALL, s, right + 13 + (fire ? 20 : 0), py + 5, fg);
      right -= 10;
    };
    float pillsLeft = x + w - pad;
    if (in.streak > 0) { std::snprintf(buf, sizeof buf, tr(K::MusicDays), in.streak); pill(buf, rgb(0x1c1c22), white, true); }
    {
      const int c = in.combo, next = 3 - in.comboSongs;
      if (c >= 3) std::snprintf(buf, sizeof buf, tr(K::MusicComboMax), c);
      else std::snprintf(buf, sizeof buf, tr(K::MusicComboNext), c, next, c + 1);
      std::string cs = buf;
      if (right - gfx::textWidth(g, ui::F_SMALL, cs) - 26 < vx + d + 28 + 280) { std::snprintf(buf, sizeof buf, tr(K::MusicCombo), c); cs = buf; }
      if (right - gfx::textWidth(g, ui::F_SMALL, cs) - 26 >= vx + d + 28 + 160) pill(cs, rgb(0x2e0c14), gold, false);
    }
    pillsLeft = right;
    float textRight = x + w - pad;
    if (in.chal) {
      const float rr = std::min(42.f, (h - ph - 14 - 26) / 2), rcx = x + w - pad - rr - 6, rcy = y + h - 14 - rr;
      const float fr = float(in.chalVal) / float(std::max(1, in.chalTarget));
      gfx::arc(g, rcx, rcy, rr, 9, 1, rgb(0x2a2a33), rgb(0x2a2a33));
      gfx::arc(g, rcx, rcy, rr, 9, std::max(.02f, fr), in.chalDone ? gold : rgb(0xff3d6e), gold);
      std::snprintf(buf, sizeof buf, "%d", in.chalVal);
      const float ly = rcy - (g.fonts[ui::F_KEY].lineH + 2 * g.fonts[ui::F_TINY].lineH) / 2;
      gfx::text(g, ui::F_KEY, buf, rcx, ly, white, 1);
      static const K units[3] = {K::MusicRingMin, K::MusicRingSongs, K::MusicRingArtists};
      std::snprintf(buf, sizeof buf, tr(units[std::clamp(in.chalKind, 0, 2)]), in.chalTarget);
      gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, buf, rr * 1.7f), rcx, ly + g.fonts[ui::F_KEY].lineH, ui::MUTED, 1);
      gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, in.chalDone ? tr(K::MusicChalDone) : tr(K::MusicRingToday), rr * 1.7f), rcx, ly + g.fonts[ui::F_KEY].lineH + g.fonts[ui::F_TINY].lineH, in.chalDone ? gold : ui::MUTED, 1);
      textRight = rcx - rr - 20;
      const int bars = 14; const float bw = 8, bgp = 4, eqW = bars * (bw + bgp), eqH = std::min(60.f, h * .4f);
      if (!ui::narrow && textRight - eqW - 380 > vx + d) {  // ecualizador (sólo si sobra espacio)
        const float ex = textRight - eqW, eb = rcy + eqH / 2;
        for (int k = 0; k < bars; ++k) {
          const float v = ui::reduced() ? .5f : .12f + .88f * float(std::fabs(std::sin(in.t * (2.2 + (k * 37 % 11) * .21) + k * 1.7)));
          gfx::vgrad(g, ex + k * (bw + bgp), eb - eqH * v, bw, eqH * v, rgb(0xff8a3d), rgb(0xff3d6e), 4);
        }
        textRight = ex - 20;
      }
    }
    const float tx = vx + d + 28, tW = std::max(80.f, std::min(textRight, pillsLeft + 200) - tx);
    static const K mixes[6] = {K::MusicMix0, K::MusicMix1, K::MusicMix2, K::MusicMix3, K::MusicMix4, K::MusicMix5};
    std::snprintf(buf, sizeof buf, tr(K::MusicMixRenew), in.mixHours);
    const std::string kick = std::string(tr(K::MusicMixToday)) + " · " + buf;
    const float lh1 = g.fonts[ui::F_TINY].lineH, lh2 = g.fonts[ui::F_H2].lineH, lh3 = g.fonts[ui::F_SMALL].lineH, bh = std::ceil(lh3) + 14;
    float ty = y + (h - (lh1 + 4 + lh2 + 2 + lh3 + 12 + bh)) / 2;
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, kick, std::min(tW, pillsLeft - tx - 10)), tx, ty, rgb(0xc4b5fd)); ty += lh1 + 4;
    gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(mixes[in.mixIndex % 6]), tW), tx, ty, white); ty += lh2 + 2;
    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::MusicMixDesc), tW), tx, ty, ui::MUTED); ty += lh3 + 12;
    float bx = tx;
    auto button = [&](const char* glyph, Color gc, const char* label, bool primary) {
      const float lw = gfx::textWidth(g, ui::F_SMALL, label), gw = std::max(26.f, gfx::textWidth(g, ui::F_KEY, glyph) + 14), bw = 10 + gw + 8 + lw + 16;
      if (bx + bw > tx + tW + 40) return;
      gfx::rect(g, bx, ty, bw, bh, primary ? white : ui::alpha(white, .11f), bh / 2);
      const float gw2 = buttonGlyph(g, bx + 10, ty + (bh - gw) / 2, glyph, gc);
      gfx::text(g, ui::F_SMALL, label, bx + 10 + std::max(gw, gw2) + 8, ty + (bh - g.fonts[ui::F_SMALL].lineH) / 2, primary ? rgb(0x111111) : white);
      bx += bw + 10;
    };
    button("A", XA, tr(K::MusicListen), true);
    button("X", XX, tr(K::MusicOtherMix), false);
  }

  // ---------------- fila 1: los tres juegos
  {
    const float gy = y + r1, cg = 16, cw = (w - 2 * cg) / 3, h = L.games, pad = 16;
    if (focus && hub.row == 1) ringAt(x + hub.game * (cw + cg), gy - 4 * hub.lift[hub.game], cw, h, 16);
    for (int i = 0; i < 3; ++i) {
      hub.lift[i] += ((focus && hub.row == 1 && hub.game == i ? 1.f : 0.f) - hub.lift[i]) * ui::ease(.3f);
      const float cx = x + i * (cw + cg), cy = gy - 4 * hub.lift[i];
      gfx::rect(g, cx, cy, cw, h, rgb(0x16161b), 16);
      const float decoW = ui::narrow && i < 2 ? 0.f : i == 0 ? std::min(cw * .34f, h * .7f) : i == 1 ? std::min(cw * .28f, 96.f) : std::min(cw * .3f, 90.f);
      // decoración a la derecha
      if (ui::narrow && i < 2) {  // 4:3: sin dibujo, el título entero (como la maqueta)
      } else if (i == 0) {
        const float s = decoW * .8f, sx = cx + cw - pad - s, sy = cy + 16;
        const float wob = ui::reduced() ? 0.f : float(std::sin(in.t * 2.4)) * 4;
        gfx::hgrad(g, sx - 12, sy + 10, s, s * 1.08f, rgb(0x22c55e), rgb(0x0ea5e9), 12);
        gfx::hgrad(g, sx + 8, sy + 4, s, s * 1.08f, rgb(0xf59e0b), rgb(0xef4444), 12);
        gfx::hgrad(g, sx - 2, sy - wob, s, s * 1.08f, rgb(0xa855f7), rgb(0xec4899), 12);
      } else if (i == 1) {
        gfx::text(g, ui::F_HERO, "?", cx + cw - pad - 10, cy + 10, ui::alpha(white, .13f), 2);
        if (!ui::reduced()) for (int k = 0; k < 3; ++k) {
          const float p = float(std::fmod(in.t * .38 + k / 3.0, 1.0)), a = std::sin(p * 3.1416f) * .95f;
          const float nx = cx + cw - pad - decoW + 10 + k * 22, ny = cy + h * .78f - p * h * .55f;
          progui::circle(g, nx, ny, 4, ui::alpha(gold, a)); gfx::rect(g, nx + 3, ny - 13, 2, 13, ui::alpha(gold, a));
        }
      } else {
        const int bars = 8; const float bw = 9, bgp = 4, bh = std::min(46.f, h * .38f), bx = cx + cw - pad - bars * (bw + bgp) + bgp, by = cy + h - 14;
        for (int k = 0; k < bars; ++k) {
          const float v = ui::reduced() ? .5f : .15f + .85f * float(std::fabs(std::sin(in.t * (2.4 + k * .41) + k * 1.9)));
          gfx::vgrad(g, bx + k * (bw + bgp), by - bh * v, bw, bh * v, rgb(0xff8a3d), rgb(0xff3d6e), 4);
        }
      }
      static const K titles[3] = {K::MusicDiscover, K::MusicQuiz, K::MusicRadio};
      static const K descs[3] = {K::MusicDiscoverDesc, K::MusicQuizDesc, K::MusicRadioDesc};
      static const K chips[3] = {K::MusicXp30, K::MusicXpHit, K::MusicXpHour};
      const float tW = cw - 2 * pad - (i == 2 ? 0 : decoW);
      float ty = cy + 14;
      const int tf = gfx::textWidth(g, ui::F_KEY, tr(titles[i])) <= tW ? ui::F_KEY : ui::F_BODY;
      const std::string title = gfx::ellipsize(g, tf, tr(titles[i]), tW);
      const float ttw = gfx::text(g, tf, title, cx + pad, ty + (g.fonts[ui::F_KEY].lineH - g.fonts[tf].lineH) / 2, white);
      if (i == 0) {
        const std::string nw = tr(K::MusicNewEntry); const float nwW = gfx::textWidth(g, ui::F_BADGE, nw) + 14, nh = std::ceil(g.fonts[ui::F_BADGE].lineH) + 6;
        if (cx + pad + ttw + 10 + nwW < cx + cw - pad - decoW) {
          gfx::rect(g, cx + pad + ttw + 10, ty + (g.fonts[ui::F_KEY].lineH - nh) / 2, nwW, nh, rgb(0xff3d6e), 6);
          gfx::text(g, ui::F_BADGE, nw, cx + pad + ttw + 17, ty + (g.fonts[ui::F_KEY].lineH - nh) / 2 + 3, white);
        }
      }
      ty += g.fonts[ui::F_KEY].lineH + 4;
      const float chipH = std::ceil(g.fonts[ui::F_BADGE].lineH) + 8, chipY = cy + h - 12 - chipH;
      const int maxLines = std::max(1, int((chipY - 6 - ty) / g.fonts[ui::F_SMALL].lineH));
      for (const auto& line : gfx::wrap(g, ui::F_SMALL, tr(descs[i]), i == 2 ? tW - std::min(cw * .3f, 110.f) * 0 : tW, maxLines)) {
        gfx::text(g, ui::F_SMALL, line, cx + pad, ty, ui::MUTED); ty += g.fonts[ui::F_SMALL].lineH;
      }
      const std::string chip = tr(chips[i]); const float chw = std::min(cw - 2 * pad - (i == 2 ? std::min(46.f, h * .38f) * 0 + 8 * 13 : 0), gfx::textWidth(g, ui::F_BADGE, chip) + 18);
      gfx::rect(g, cx + pad, chipY, chw, chipH, ui::alpha(rgb(0x000000), .55f), 7);
      gfx::text(g, ui::F_BADGE, gfx::ellipsize(g, ui::F_BADGE, chip, chw - 14), cx + pad + 9, chipY + 4, gold);
    }
  }

  // ---------------- fila 2: Top 5 de la semana + Álbum de artistas
  {
    const float by = y + r2, h = L.bottom, gap = 16, topW = (w - gap) * 1.2f / 2.2f, alW = w - gap - topW, pad = 16;
    const auto top = st.top((size_t)L.rows);
    // Top 5
    const float tx = x, panelR = 16;
    gfx::rect(g, tx, by, topW, h, rgb(0x16161b), panelR);
    float hy = by + 12;
    float hw = gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::MusicTopTitle), topW - 2 * pad), tx + pad, hy, white);
    std::snprintf(buf, sizeof buf, tr(K::MusicTopEnds), in.weekLeft);
    if (hw + gfx::textWidth(g, ui::F_SMALL, buf) + 12 < topW - 2 * pad) gfx::text(g, ui::F_SMALL, buf, tx + pad + hw + 12, hy + (g.fonts[ui::F_KEY].lineH - g.fonts[ui::F_SMALL].lineH) / 2 + 1, ui::MUTED);
    float ry = by + 12 + L.head;
    if (top.empty()) {
      for (const auto& line : gfx::wrap(g, ui::F_SMALL, tr(K::MusicTopEmpty), topW - 2 * pad, 3)) { gfx::text(g, ui::F_SMALL, line, tx + pad, ry + 8, ui::MUTED); ry += g.fonts[ui::F_SMALL].lineH; }
      if (focus && hub.row == 2 && hub.col == 0) ringAt(tx, by, topW, h, panelR);
    }
    for (int i = 0; i < (int)top.size(); ++i) {
      const float yy = ry + i * L.rowH, rh = L.rowH - 2;
      const bool sel = focus && hub.row == 2 && hub.col == 0 && hub.topSel == i;
      if (sel) { ringAt(tx + 8, yy, topW - 16, rh, 9); gfx::rect(g, tx + 8, yy, topW - 16, rh, rgb(0x202028), 9); }
      std::snprintf(buf, sizeof buf, "%d", i + 1);
      gfx::text(g, ui::F_SMALL, buf, tx + pad + 4, yy + (rh - g.fonts[ui::F_SMALL].lineH) / 2, ui::MUTED);
      const float cs = rh - 6;
      cover(top[(size_t)i].image.empty() ? top[(size_t)i].id : top[(size_t)i].image, tx + pad + 24, yy + 3, cs, cs, false);
      std::snprintf(buf, sizeof buf, tr(K::MusicPlays), top[(size_t)i].plays);
      const bool plays = topW > 420;
      const float pr = tx + topW - pad - 4;
      if (plays) gfx::text(g, ui::F_TINY, buf, pr, yy + (rh - g.fonts[ui::F_TINY].lineH) / 2, ui::MUTED, 2);
      const float dr = plays ? pr - 78 : pr;
      deltaMark(g, st.delta(top[(size_t)i].id, i + 1), dr, yy + (rh - g.fonts[ui::F_TINY].lineH) / 2, in.lang);
      const float nx = tx + pad + 24 + cs + 12, nW = dr - 44 - nx;
      const std::string t1 = gfx::ellipsize(g, ui::F_SMALL, top[(size_t)i].title, nW);
      const float t1w = gfx::text(g, ui::F_SMALL, t1, nx, yy + (rh - g.fonts[ui::F_SMALL].lineH) / 2, white);
      if (t1w + 40 < nW) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, top[(size_t)i].artist, nW - t1w - 10), nx + t1w + 10, yy + (rh - g.fonts[ui::F_TINY].lineH) / 2 + 1, ui::MUTED);
    }
    // Álbum de artistas
    const float ax = x + topW + gap;
    gfx::rect(g, ax, by, alW, h, rgb(0x16161b), panelR);
    const auto al = st.album();
    const int got = st.stickers(), slots = std::max(ALBUM_SLOTS, std::min(int(al.size()), ALBUM_SLOTS));
    hw = gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::MusicAlbum), alW - 2 * pad - 70), ax + pad, hy, white);
    std::snprintf(buf, sizeof buf, tr(K::MusicAlbumCount), got, std::max(ALBUM_SLOTS, (int)al.size()));
    gfx::text(g, ui::F_SMALL, buf, ax + pad + hw + 12, hy + (g.fonts[ui::F_KEY].lineH - g.fonts[ui::F_SMALL].lineH) / 2 + 1, ui::MUTED);
    const float d = L.albumD, sg = std::min(22.f, (alW - 2 * pad - 4 * d) / 3), gy = by + 12 + L.head + 4;
    for (int i = 0; i < slots; ++i) {
      const float cx = ax + pad + d / 2 + (i % 4) * (d + sg), cy = gy + d / 2 + (i / 4) * (d + 16);
      const bool sel = focus && hub.row == 2 && hub.col == 1 && hub.albumSel == i;
      const float k = sel ? 1.15f : 1.f, rr = d / 2 * k;
      if (sel) { ringAt(cx - rr, cy - rr, 2 * rr, 2 * rr, rr); }
      if (i < (int)al.size() && al[(size_t)i].second.sticker) {
        const auto& a = al[(size_t)i].second;
        progui::circle(g, cx + 2, cy + 5, rr, ui::alpha(rgb(0x000000), .5f), 6);
        progui::circle(g, cx, cy, rr, artistColor(a.name));
        gfx::text(g, ui::F_KEY, initial(a.name), cx, cy - g.fonts[ui::F_KEY].lineH / 2, white, 1);
      } else {
        progui::circle(g, cx, cy, rr, rgb(0x1c1c22));
        for (int s = 0; s < 18; s += 2) gfx::arc(g, cx, cy, rr - 1, 2, .055f, rgb(0x3a3a48), rgb(0x3a3a48));  // borde punteado
        const float span = 1.f / 18;
        for (int s = 0; s < 18; s += 2) { const float a0 = s * span * 6.2832f; gfx::rect(g, cx + std::cos(a0) * (rr - 1) - 1.5f, cy + std::sin(a0) * (rr - 1) - 1.5f, 3, 3, rgb(0x3a3a48), 1.5f); }
        gfx::text(g, ui::F_KEY, "?", cx, cy - g.fonts[ui::F_KEY].lineH / 2, rgb(0x55556a), 1);
        if (i < (int)al.size()) {  // barra de lo que falta
          const float bw = rr * 1.6f, bx = cx - bw / 2, bby = cy + rr - 2;
          gfx::rect(g, bx, bby, bw, 5, ui::alpha(rgb(0x000000), .7f), 2.5f);
          gfx::rect(g, bx, bby, bw * std::clamp(float(al[(size_t)i].second.plays) / STICKER_AT, 0.f, 1.f), 5, gold, 2.5f);
        }
      }
    }
    // pista de la pegatina elegida
    std::string tip;
    if (focus && hub.row == 2 && hub.col == 1) {
      if (hub.albumSel < (int)al.size()) {
        const auto& a = al[(size_t)hub.albumSel].second;
        if (a.sticker) std::snprintf(buf, sizeof buf, tr(K::MusicStickerOk), a.name.c_str());
        else std::snprintf(buf, sizeof buf, tr(K::MusicStickerTip), a.name.c_str(), STICKER_AT - a.plays);
        tip = buf;
      } else tip = tr(K::MusicStickerSecret);
    } else tip = tr(K::MusicAlbumSub);
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tip, alW - 2 * pad), ax + pad, gy + 2 * (d + 16) - 4, ui::MUTED);
  }
}

// ---------------------------------------------------------------- pantallas de los juegos
inline void backdrop(gfx::Gfx& g, Color tint, float in) {
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .86f * in});
  gfx::vgrad(g, 0, 0, ui::W, ui::H * .6f, ui::alpha(tint, .22f * in), ui::alpha(tint, 0));
}
inline float titleBar(gfx::Gfx& g, const char* title, const std::string& sub, float y) {
  gfx::text(g, ui::F_H2, title, ui::W / 2, y, ui::TEXT, 1);
  y += g.fonts[ui::F_H2].lineH + 2;
  if (!sub.empty()) { gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, sub, ui::W - 120), ui::W / 2, y, ui::MUTED, 1); y += g.fonts[ui::F_SMALL].lineH; }
  return y;
}
inline void hints(gfx::Gfx& g, std::initializer_list<std::tuple<const char*, Color, const char*>> hs) {
  float tw = 0;
  for (const auto& h : hs) tw += gfx::textWidth(g, ui::F_KEY, std::get<0>(h)) + 34 + gfx::textWidth(g, ui::F_SMALL, std::get<2>(h)) + 26;
  float x = (ui::W - tw + 26) / 2; const float y = ui::H - 54 - (ui::large ? 10 : 0);
  for (const auto& h : hs) x = hint(g, x, y, std::get<0>(h), std::get<1>(h), std::get<2>(h));
}
inline void check(gfx::Gfx& g, float cx, float cy, float s, Color c) {
  gfx::strokeSegment(g, cx - s * .45f, cy, cx - s * .1f, cy + s * .35f, s * .16f, c);
  gfx::strokeSegment(g, cx - s * .1f, cy + s * .35f, cx + s * .5f, cy - s * .35f, s * .16f, c);
}
inline void cross(gfx::Gfx& g, float cx, float cy, float s, Color c) {
  gfx::strokeSegment(g, cx - s * .38f, cy - s * .38f, cx + s * .38f, cy + s * .38f, s * .14f, c);
  gfx::strokeSegment(g, cx - s * .38f, cy + s * .38f, cx + s * .38f, cy - s * .38f, s * .14f, c);
}

inline void eqBars(gfx::Gfx& g, float cx, float baseY, int n, float bw, float h, double t, bool still) {
  const float gap = bw * .55f, x0 = cx - (n * bw + (n - 1) * gap) / 2;
  for (int k = 0; k < n; ++k) {
    const float v = still || ui::reduced() ? .3f : .15f + .85f * float(std::fabs(std::sin(t * (3.2 + (k * 7 % 5) * .45) + k * 1.3)));
    gfx::rect(g, x0 + k * (bw + gap), baseY - h * v, bw, h * v, ui::TEXT, bw / 2);
  }
}

// Modo Descubrir, como la maqueta: medidor de 5 favoritas, portada con la barra de 15 s y el título encima, barras, pistas.
inline void drawDiscover(gfx::Gfx& g, const Game& m, i18n::Lang lang, uint64_t now, float playedMs, bool loading, double t, const Cover& cover) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  const float in = ui::fxOff() ? 1.f : easeOut(float(now - m.at) / 260.f);
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .9f * in});
  gfx::Shift fade(g, 0, (1 - in) * 20, in);
  const float hintsH = 70 + (ui::large ? 10 : 0), barsH = 50;
  const float cs = std::clamp(ui::H - hintsH - barsH - 36 - 40 - 60, 160.f, 300.f);
  const float block = 8 + 18 + cs + 18 + barsH, top = std::max(24.f, (ui::H - hintsH - block) / 2);
  // medidor
  const float mw = 28, mg = 6, mx = ui::W / 2 - (LIKES_GOAL * mw + (LIKES_GOAL - 1) * mg) / 2;
  for (int i = 0; i < LIKES_GOAL; ++i) {
    const bool on = i < m.likes;
    if (on && !ui::reduced()) gfx::rect(g, mx + i * (mw + mg) - 4, top - 4, mw + 8, 16, ui::alpha(rgb(0xff3d6e), .35f), 8, 6);
    gfx::rect(g, mx + i * (mw + mg), top, mw, 8, on ? rgb(0xff3d6e) : rgb(0x333333), 4);
  }
  const float y = top + 8 + 18, cx = ui::W / 2 - cs / 2;
  if (m.done) {
    const int n = (int)m.picked.size(); const float s = std::min(cs * .5f, (ui::W - 160) / std::max(1, n) - 14);
    const float rowW = n * s + (n - 1) * 14, rx = ui::W / 2 - rowW / 2;
    for (int i = 0; i < n; ++i) {
      const float k = ui::fxOff() ? 1.f : backOut(float(now - m.flyAt - i * 90) / 420.f);
      gfx::Shift pop(g, 0, (1 - k) * 40, std::clamp(k, 0.f, 1.f));
      cover(m.picked[(size_t)i].image.empty() ? m.picked[(size_t)i].id : m.picked[(size_t)i].image, rx + i * (s + 14), y + 10, s, s, false);
    }
    float ty = y + s + 40;
    gfx::text(g, ui::F_H2, tr(K::MusicListReady), ui::W / 2, ty, ui::TEXT, 1); ty += g.fonts[ui::F_H2].lineH + 6;
    if (m.doneXp > 0) { char b[32]; std::snprintf(b, sizeof b, "+%d EXP", m.doneXp); gfx::text(g, ui::F_KEY, b, ui::W / 2, ty, rgb(0xffd23f), 1); }
    hints(g, {{"A", XA, tr(K::MusicPlayNow)}, {"B", XB, tr(K::Close)}});
    return;
  }
  if (m.idx >= m.pool.size()) {
    gfx::text(g, ui::F_KEY, tr(K::MusicNoSongs), ui::W / 2, y + cs / 2, ui::MUTED, 1);
    hints(g, {{"B", XB, tr(K::Back)}});
    return;
  }
  auto card = [&](const Song& s, float x, float yy, float played) {
    gfx::rect(g, x + 6, yy + 14, cs, cs, ui::alpha(rgb(0x000000), .55f), 22, 18);
    cover(s.image.empty() ? s.id : s.image, x, yy, cs, cs, false);
    gfx::vgrad(g, x, yy + cs * .45f, cs, cs * .55f, {0, 0, 0, 0}, {0, 0, 0, .75f}, 0);
    gfx::rect(g, x + 16, yy + 16, cs - 32, 5, ui::alpha(ui::TEXT, .27f), 2.5f);
    gfx::rect(g, x + 16, yy + 16, (cs - 32) * std::clamp(played / float(PREVIEW_MS), 0.f, 1.f), 5, ui::TEXT, 2.5f);
    const float aH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_KEY].lineH;
    gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, s.title, cs - 40), x + 20, yy + cs - 20 - aH - tH, ui::TEXT);
    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, s.artist, cs - 40), x + 20, yy + cs - 20 - aH, ui::alpha(ui::TEXT, .85f));
  };
  if (m.flyDir && now - m.flyAt < 380 && !ui::fxOff()) {  // la anterior sale volando y girando hacia su lado
    const float k = float(now - m.flyAt) / 380.f, e = k * k;
    gfx::Shift out(g, m.flyDir * e * 420, -e * 40, 1 - e);
    card(m.fly, cx, y, float(PREVIEW_MS));
  }
  const float k = ui::fxOff() ? 1.f : backOut(float(now - m.cardAt) / 360.f);
  {
    gfx::Shift enter(g, 0, (1 - k) * 26, std::clamp(k * 1.4f, 0.f, 1.f));
    card(m.pool[m.idx], cx, y, playedMs);
  }
  if (m.likeAt && now - m.likeAt < 600 && !ui::fxOff()) {  // corazón: dos círculos y un rombo que crecen y suben
    const float tt = float(now - m.likeAt) / 600.f, sc = (tt < .4f ? .3f + 2.25f * tt : 1.2f + .75f * (tt - .4f)) * 40, a = tt < .4f ? tt / .4f : 1 - (tt - .4f) / .6f;
    const float hx = ui::W / 2, hy = y + cs / 2 - tt * 40;
    const Color c = ui::alpha(rgb(0xff3d6e), a);
    progui::circle(g, hx - sc * .5f, hy - sc * .2f, sc * .55f, c);
    progui::circle(g, hx + sc * .5f, hy - sc * .2f, sc * .55f, c);
    for (int r = 0; r < 12; ++r) { const float f = r / 11.f, hw = sc * (1.05f - f * 1.05f); gfx::rect(g, hx - hw, hy - sc * .05f + f * sc * 1.05f, 2 * hw, sc * .1f + 1, c); }
  }
  eqBars(g, ui::W / 2, y + cs + 18 + barsH, 12, 9, barsH, t, loading);
  hints(g, {{"X", XX, tr(K::MusicSkip)}, {"A", XA, tr(K::MusicLike)}, {"B", XB, tr(K::Back)}});
}

// Adivina la canción, como la maqueta: temporizador, pregunta con la racha y barras en una fila; opciones 2x2 debajo.
inline void drawQuiz(gfx::Gfx& g, const Game& m, i18n::Lang lang, uint64_t now, float leftMs, bool loading, double t) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  char buf[96];
  const float in = ui::fxOff() ? 1.f : easeOut(float(now - m.at) / 260.f);
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .9f * in});
  gfx::Shift fade(g, 0, (1 - in) * 20, in);
  const float ow = std::min(300.f, (ui::W - 100 - 12) / 2), oh = std::ceil(g.fonts[ui::F_BODY].lineH) + (ui::large ? 30.f : 26.f);
  const float r = ui::large ? 48.f : 45.f, rowH = 2 * r, hintsH = 70 + (ui::large ? 10 : 0);
  const float block = rowH + 18 + 2 * oh + 12, top = std::max(24.f, (ui::H - hintsH - block) / 2);
  // fila: temporizador | pregunta + racha | barras
  const std::string ask = m.answerAt ? (m.picked4 == m.right ? tr(K::MusicRight) : m.timeUp ? tr(K::MusicTimeUp) : tr(K::MusicWrong)) : tr(K::MusicQuizAsk);
  std::snprintf(buf, sizeof buf, tr(K::MusicQuizStreak), m.streak);
  const std::string streak = buf;
  const float midW = std::max(gfx::textWidth(g, ui::F_SMALL, ask), gfx::textWidth(g, ui::F_H2, streak) + 30), barsW = 8 * 9 + 7 * 5;
  const float rowW = rowH + 30 + midW + 30 + barsW, rx = ui::W / 2 - rowW / 2, cy = top + r;
  const float frac = std::clamp(leftMs / float(QUIZ_MS), 0.f, 1.f);
  gfx::arc(g, rx + r, cy, r - 4, 8, 1, rgb(0x2a2a33), rgb(0x2a2a33));
  gfx::arc(g, rx + r, cy, r - 4, 8, std::max(.01f, frac), frac < .3f ? rgb(0xff5a52) : rgb(0xffd23f), frac < .3f ? rgb(0xff5a52) : rgb(0xffd23f));
  std::snprintf(buf, sizeof buf, "%d", int(std::ceil(leftMs / 1000.f)));
  gfx::text(g, ui::F_H2, loading ? "…" : buf, rx + r, cy - g.fonts[ui::F_H2].lineH / 2, ui::TEXT, 1);
  const float mx = rx + rowH + 30, lh = g.fonts[ui::F_SMALL].lineH + g.fonts[ui::F_H2].lineH;
  gfx::text(g, ui::F_SMALL, ask, mx, cy - lh / 2, m.answerAt ? (m.picked4 == m.right ? rgb(0x4ade80) : rgb(0xff8a80)) : ui::MUTED);
  const float sw = gfx::text(g, ui::F_H2, streak, mx, cy - lh / 2 + g.fonts[ui::F_SMALL].lineH, ui::TEXT);
  if (m.streak > 0) flame(g, mx + sw + 16, cy - lh / 2 + g.fonts[ui::F_SMALL].lineH + g.fonts[ui::F_H2].lineH / 2, 18, t);
  eqBars(g, mx + midW + 30 + barsW / 2, cy + 25, 8, 9, 50, t, loading);
  // opciones
  const float oy = top + rowH + 18, ox = ui::W / 2 - ow - 6;
  for (int i = 0; i < (int)m.opts.size(); ++i) {
    float x = ox + (i % 2) * (ow + 12), yy = oy + (i / 2) * (oh + 12);
    const bool sel = !m.answerAt && i == m.sel, right = m.answerAt && i == m.right, wrong = m.answerAt && i == m.picked4 && i != m.right;
    if (wrong && !ui::reduced() && now - m.shakeAt < 400) x += std::sin(float(now - m.shakeAt) * .05f * 3.1416f) * 8 * (1 - float(now - m.shakeAt) / 400.f);
    const float sc = sel && !ui::fxOff() ? 1.03f : 1.f, dx = (sc - 1) * ow / 2, dy = (sc - 1) * oh / 2;
    if (sel) gfx::rect(g, x - dx - 3, yy - dy - 3, ow * sc + 6, oh * sc + 6, ui::TEXT, 17);
    gfx::rect(g, x - dx, yy - dy, ow * sc, oh * sc, right ? rgb(0x14532d) : wrong ? rgb(0x7f1d1d) : rgb(0x202028), 14);
    gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, m.opts[(size_t)i].title, ow - 32), x + 16, yy + (oh - g.fonts[ui::F_BODY].lineH) / 2, ui::TEXT);
  }
  if (m.answerAt && m.gained > 0) {
    const float k = ui::fxOff() ? 1.f : backOut(float(now - m.answerAt) / 420.f);
    std::snprintf(buf, sizeof buf, "+%d EXP", m.gained);
    gfx::Shift up(g, 0, (1 - k) * 16, std::clamp(k, 0.f, 1.f));
    gfx::text(g, ui::F_KEY, buf, rx + rowW, cy - g.fonts[ui::F_KEY].lineH / 2 - r - 4, rgb(0xffd23f), 2);
  }
  hints(g, {{"A", XA, tr(K::MusicAnswer)}, {"B", XB, tr(K::Back)}});
}

}  // namespace musichub
