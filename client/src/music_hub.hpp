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
  // 7.1.5: retos de la semana (días escuchados como bits lun..dom, aciertos, ánimos abiertos, premios cobrados: bits 0-3 retos, 4 cofre)
  int wDays = 0, wQuiz = 0, wClaim = 0, gold = 0; std::set<std::string> wMoods;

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
      else if (v[0] == "c") { wDays = num(1); wQuiz = num(2); wClaim = num(3); gold = num(4); }
      else if (v[0] == "e" && v.size() >= 2) wMoods.insert(str(1));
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
      std::fprintf(f, "c\t%d\t%d\t%d\t%d\n", wDays, wQuiz, wClaim, gold);
      for (const auto& m : wMoods) std::fprintf(f, "e\t%s\n", m.c_str());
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
    wDays = wQuiz = wClaim = 0; wMoods.clear();
  }
  // Retos de la semana: 0 canciones distintas, 1 ánimos/géneros abiertos, 2 aciertos en Adivina, 3 días escuchando.
  static constexpr int WEEK_GOAL[4] = {25, 3, 10, 5}, WEEK_XP[4] = {60, 40, 50, 80}, CHEST_XP = 150;
  int weekVal(int i) const {
    int v = i == 0 ? (int)songs.size() : i == 1 ? (int)wMoods.size() : i == 2 ? wQuiz : 0;
    if (i == 3) for (int b = 0; b < 7; ++b) v += (wDays >> b) & 1;
    return std::min(v, WEEK_GOAL[i]);
  }
  int weekDone() const { int n = 0; for (int i = 0; i < 4; ++i) n += weekVal(i) >= WEEK_GOAL[i]; return n; }
  int weekXpLeft() const { int n = (wClaim & 16) ? 0 : CHEST_XP; for (int i = 0; i < 4; ++i) if (!((wClaim >> i) & 1)) n += WEEK_XP[i]; return n; }
  // Premios recién ganados: bits 0-3 retos, 4 cofre (pegatina dorada).
  int claim() {
    int got = 0;
    for (int i = 0; i < 4; ++i) if (!((wClaim >> i) & 1) && weekVal(i) >= WEEK_GOAL[i]) { wClaim |= 1 << i; got |= 1 << i; }
    if ((wClaim & 15) == 15 && !(wClaim & 16)) { wClaim |= 16; ++gold; got |= 16; }
    if (got) dirty = true;
    return got;
  }
  void explore(const std::string& mood, int day) { roll(day); if (!mood.empty() && mood.size() < 80 && wMoods.size() < 64 && wMoods.insert(clean(mood)).second) dirty = true; }
  // Racha de días escuchando que sigue viva (ayer o hoy).
  int liveStreak(int day) const { return lastDay == day || lastDay == day - 1 ? streak : 0; }
  int liveCombo(uint64_t now) const { return lastSongAt && now - lastSongAt <= 15 * 60 * 1000 ? combo : 1; }
  int liveComboSongs(uint64_t now) const { return lastSongAt && now - lastSongAt <= 15 * 60 * 1000 ? comboSongs : 0; }

  struct Heard { bool sticker = false, newDay = false; int comboUp = 0; std::string artist; };
  Heard heard(const std::string& id, const std::string& title, const std::string& artist, const std::string& image,
              const std::string& key, int day, uint64_t now) {
    Heard h; roll(day); wDays |= 1 << ((day + 3) % 7);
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
enum Mode { NONE, DISCOVER, QUIZ, BOARD, WEEKLY };  // BOARD: panel Top 5 y Álbum; WEEKLY: retos de la semana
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
// Foco dentro del centro: fila 0 la mezcla del día, 1 los cuatro accesos. En el panel Top 5 y Álbum: col 0 Top, 1 Álbum.
struct Ring { float x = -1, y = 0, w = 0, h = 0; };
struct Hub {
  int row = 0, game = 0, col = 0, topSel = 0, albumSel = 0, mixShift = 0;
  float open = 1, lift[4] = {}; Ring ring, boardRing; uint64_t bumpAt = 0;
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

// Banda compacta (7.1.1): a la izquierda la mezcla del día; a la derecha (o debajo en 4:3 / texto grande) cuatro accesos.
struct BandLayout { float heroH, tileH, gap = 12; bool stacked; float stripH = 0;  // stripH: franja de retos de la semana (7.1.5)
  float heroW(float w) const { return stacked ? w : (w - gap) * 1.15f / 2.15f; }
  float stripY() const { return (stacked ? heroH + gap + tileH : heroH) + gap; }
  float total() const { return stripH > 0 ? stripY() + stripH : stripY() - gap; } };
inline bool simple = false;     // 8.0.1: progresso desligado: sem racha, combo, EXP nem retos da semana
inline bool guestMode = false;  // 7.1.3: sin sesión, el centro muestra "Inicia sesión para guardar tu EXP" (Y)
inline float tileIconH() { return ui::large ? 26.f : 22.f; }
inline int tileFont(bool stacked) { return stacked && ui::large ? ui::F_SMALL : ui::F_BODY; }
inline BandLayout bandLayout(gfx::Gfx& g) {
  BandLayout L; L.stacked = ui::narrow || ui::large;
  const float chipH = std::ceil(g.fonts[ui::F_BADGE].lineH) + 6, lb = g.fonts[tileFont(L.stacked)].lineH;
  L.tileH = std::ceil(12 + tileIconH() + 6 + 2 * lb + 4 + chipH + 12);
  const float lh = g.fonts[ui::F_TINY].lineH + 3 + g.fonts[ui::F_H2].lineH + 10 + std::ceil(g.fonts[ui::F_SMALL].lineH) + 14 + (guestMode ? g.fonts[ui::F_TINY].lineH + 8 : 0.f);
  L.heroH = std::max(ui::large ? 132.f : 118.f, std::ceil(lh + 28));
  if (!L.stacked) L.heroH = L.tileH = std::max(L.heroH, L.tileH);
  L.stripH = simple ? 0.f : std::max(54.f, std::ceil(g.fonts[ui::F_KEY].lineH + g.fonts[ui::F_TINY].lineH + 18));
  return L;
}
inline float hubHeight(gfx::Gfx& g) { return bandLayout(g).total(); }

inline void flame(gfx::Gfx& g, float cx, float cy, float s, double t) {
  const float k = ui::reduced() ? 0.f : float(std::sin(t * 9)) * .08f;
  progui::circle(g, cx, cy + s * .15f, s * .5f, rgb(0xff7a00));
  progui::circle(g, cx, cy - s * (.18f + k), s * .32f, rgb(0xff9f0a));
  progui::circle(g, cx, cy + s * .22f, s * .27f, rgb(0xffd23f));
}
// Trofeo de los retos: cuadro naranja con una copa blanca.
inline void trophy(gfx::Gfx& g, float x, float y, float s) {
  gfx::vgrad(g, x, y, s, s, rgb(0xffb23f), rgb(0xff5a36), s * .24f);
  const float cx = x + s / 2;
  gfx::rect(g, cx - s * .24f, y + s * .2f, s * .48f, s * .3f, ui::TEXT, s * .12f);
  progui::circle(g, cx - s * .25f, y + s * .3f, s * .08f, ui::TEXT); progui::circle(g, cx + s * .25f, y + s * .3f, s * .08f, ui::TEXT);
  gfx::rect(g, cx - s * .05f, y + s * .48f, s * .1f, s * .16f, ui::TEXT);
  gfx::rect(g, cx - s * .18f, y + s * .64f, s * .36f, s * .1f, ui::TEXT, s * .04f);
}
inline const uint32_t WEEK_COLOR[4] = {0xff6a3d, 0x7c6cff, 0x3fd38a, 0xffcf3f};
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
inline void ringTo(gfx::Gfx& g, Hub& hub, Ring& R, uint64_t now, float rx, float ry, float rw, float rh, float rad) {  // anillo de foco con resorte
  if (R.x < 0 || ui::fxOff()) { R.x = rx; R.y = ry; R.w = rw; R.h = rh; }
  const float k = ui::ease(.32f);
  R.x += (rx - R.x) * k; R.y += (ry - R.y) * k; R.w += (rw - R.w) * k; R.h += (rh - R.h) * k;
  const float sh = !ui::reduced() && now - hub.bumpAt < 260 ? std::sin(float(now - hub.bumpAt) * .08f) * 6 * (1 - float(now - hub.bumpAt) / 260.f) : 0.f;
  gfx::rect(g, R.x - 3 + sh, R.y - 3, R.w + 6, R.h + 6, ui::TEXT, rad + 3);
}

// Fila 0 la mezcla; fila 1 los accesos (hub.game 0 Descubrir, 1 Adivina, 2 Radio sin fin, 3 Top 5 y Álbum).
inline void drawHub(gfx::Gfx& g, Hub& hub, const HubInfo& in, const Stats& st, float x, float y, float w, bool focus, const Cover& cover) {
  auto tr = [&](K k) { return i18n::get(in.lang, k); };
  char buf[192];
  const BandLayout L = bandLayout(g);
  const Color gold = rgb(0xffd23f), white = ui::TEXT;
  const float heroW = L.heroW(w);
  // ---------------- Tu mezcla de hoy
  {
    const float h = L.heroH, pad = 18;
    if (focus && hub.row == 0) ringTo(g, hub, hub.ring, in.now, x, y, heroW, h, 16);
    gfx::hgrad(g, x, y, heroW, h, rgb(0x1a1027), rgb(0x0f1b2e), 16);
    const float d = h - 24, vx = x + pad, vcx = vx + d / 2, vcy = y + h / 2;
    progui::circle(g, vcx + 3, vcy + 6, d / 2, ui::alpha(rgb(0x000000), .45f), 8);
    progui::circle(g, vcx, vcy, d / 2, rgb(0x121212));
    for (int k = 0; k < 9; ++k) gfx::arc(g, vcx, vcy, d / 2 * (.42f + .062f * k), 1, 1, rgb(k % 2 ? 0x1b1b1b : 0x161616), rgb(k % 2 ? 0x1b1b1b : 0x161616));
    const float sp = ui::reduced() ? 0.f : float(std::fmod(in.t * 1.6, 6.2832));
    for (int k = 0; k < 2; ++k) { const float a = sp + k * 3.1416f; progui::circle(g, vcx + std::cos(a) * d * .36f, vcy + std::sin(a) * d * .36f, d * .05f, ui::alpha(white, .07f), d * .05f); }
    const float lr = d * .2f;
    if (!in.mixCover.empty()) cover(in.mixCover, vcx - lr, vcy - lr, 2 * lr, 2 * lr, true);
    else { progui::circle(g, vcx, vcy, lr, ui::A1); progui::circle(g, vcx + lr * .3f, vcy - lr * .3f, lr * .55f, rgb(0x7c3aed)); }
    progui::circle(g, vcx, vcy, 3, rgb(0x121212));
    const float tx = vx + d + 20;
    // racha y combo arriba a la derecha
    float right = x + heroW - 12;
    const float ph = std::ceil(g.fonts[ui::F_TINY].lineH) + 8, py = y + 10;
    auto pill = [&](const std::string& s, Color bg, Color fg, bool fire) {
      const float pw = gfx::textWidth(g, ui::F_TINY, s) + 20 + (fire ? 16 : 0);
      right -= pw; gfx::rect(g, right, py, pw, ph, bg, ph / 2);
      if (fire) flame(g, right + 15, py + ph / 2, 12, in.t);
      gfx::text(g, ui::F_TINY, s, right + 10 + (fire ? 16 : 0), py + 4, fg);
      right -= 6;
    };
    if (!simple && in.streak > 0) { std::snprintf(buf, sizeof buf, tr(K::MusicDays), in.streak); pill(buf, rgb(0x1c1c22), white, true); }
    std::snprintf(buf, sizeof buf, tr(K::MusicCombo), in.combo);
    if (!simple && right - gfx::textWidth(g, ui::F_TINY, buf) - 20 > tx + 200) pill(buf, rgb(0x2e0c14), gold, false);
    const float pillsLeft = right;
    static const K mixes[6] = {K::MusicMix0, K::MusicMix1, K::MusicMix2, K::MusicMix3, K::MusicMix4, K::MusicMix5};
    std::snprintf(buf, sizeof buf, tr(K::MusicMixRenew), in.mixHours);
    const std::string kick = std::string(tr(K::MusicMixToday)) + " · " + buf;
    const float tW = x + heroW - pad - tx;
    const float lh1 = g.fonts[ui::F_TINY].lineH, lh2 = g.fonts[ui::F_H2].lineH, bh = std::ceil(g.fonts[ui::F_SMALL].lineH) + 14;
    const float gl = guestMode ? lh1 + 8 : 0.f;
    float ty = y + (h - (lh1 + 3 + lh2 + 10 + gl + bh)) / 2;
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, kick, std::max(60.f, std::min(tW, pillsLeft - tx - 10))), tx, ty, rgb(0xc4b5fd)); ty += lh1 + 3;
    gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(mixes[in.mixIndex % 6]), tW), tx, ty, white); ty += lh2 + (guestMode ? 2 : 10);
    if (guestMode) {  // sin sesión: la EXP espera a la cuenta; Y abre el inicio de sesión
      const float gs = lh1 + 4; gfx::rect(g, tx, ty, gs, gs, rgb(0x222222), gs / 2);
      gfx::text(g, ui::F_TINY, "Y", tx + gs / 2, ty + 2, XY, 1);
      gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(K::MusicGuestSave), tW - gs - 8), tx + gs + 7, ty + 2, gold);
      ty += gl;
    }
    float bx = tx;
    auto button = [&](const char* glyph, Color gc, const char* label, bool primary) {
      const float lw = gfx::textWidth(g, ui::F_SMALL, label), gw = std::max(24.f, gfx::textWidth(g, ui::F_KEY, glyph) + 12), bw = 8 + gw + 7 + lw + 14;
      if (bx + bw > x + heroW - 10) return;
      gfx::rect(g, bx, ty, bw, bh, primary ? white : ui::alpha(white, .11f), bh / 2);
      const float gw2 = buttonGlyph(g, bx + 8, ty + (bh - gw) / 2, glyph, gc);
      gfx::text(g, ui::F_SMALL, label, bx + 8 + std::max(gw, gw2) + 7, ty + (bh - g.fonts[ui::F_SMALL].lineH) / 2, primary ? rgb(0x111111) : white);
      bx += bw + 8;
    };
    button("A", XA, tr(K::MusicListen), true);
    button("X", XX, tr(K::MusicOtherMix), false);
  }
  // ---------------- cuatro accesos
  {
    const float ax = L.stacked ? x : x + heroW + L.gap, ay = L.stacked ? y + L.heroH + L.gap : y, aw = L.stacked ? w : w - heroW - L.gap;
    const float cg = 10, cw = (aw - 3 * cg) / 4, h = L.tileH, pad = 12, ic = tileIconH();
    static const K titles[4] = {K::MusicDiscover, K::MusicQuiz, K::MusicRadio, K::MusicTopAlbum};
    static const K chips[3] = {K::MusicXp30, K::MusicXpHit, K::MusicXpHour};
    if (focus && hub.row == 1) ringTo(g, hub, hub.ring, in.now, ax + hub.game * (cw + cg), ay - 3 * hub.lift[hub.game], cw, h, 14);
    for (int i = 0; i < 4; ++i) {
      hub.lift[i] += ((focus && hub.row == 1 && hub.game == i ? 1.f : 0.f) - hub.lift[i]) * ui::ease(.3f);
      const float cx = ax + i * (cw + cg), cy = ay - 3 * hub.lift[i];
      gfx::rect(g, cx, cy, cw, h, rgb(0x16161b), 14);
      const float ix = cx + pad, iy = cy + 12;
      if (i == 0) {  // corazón
        const float r = ic * .27f;
        progui::circle(g, ix + r, iy + r + 2, r, rgb(0xff3d6e)); progui::circle(g, ix + 3 * r, iy + r + 2, r, rgb(0xff3d6e));
        for (int k = 0; k < 7; ++k) { const float hw = 2 * r * (1 - k / 7.f); gfx::rect(g, ix + 2 * r - hw, iy + r + 2 + k * (ic - r - 2) / 7.f, 2 * hw, (ic - r - 2) / 7.f + 1, rgb(0xff3d6e)); }
      } else if (i == 1) {
        progui::circle(g, ix + ic / 2, iy + ic / 2, ic / 2, rgb(0x7c3aed));
        gfx::text(g, ui::F_SMALL, "?", ix + ic / 2, iy + (ic - g.fonts[ui::F_SMALL].lineH) / 2, white, 1);
      } else if (i == 2) {
        for (int k = 0; k < 4; ++k) {
          const float v = ui::reduced() ? .6f : .3f + .7f * float(std::fabs(std::sin(in.t * (2.4 + k * .5) + k * 1.9)));
          gfx::vgrad(g, ix + k * (ic / 4 + 1), iy + ic - ic * v, ic / 4 - 1, ic * v, rgb(0xff8a3d), rgb(0xff3d6e), 2);
        }
      } else {
        progui::circle(g, ix + ic / 2, iy + ic / 2, ic / 2, gold);
        gfx::text(g, ui::F_SMALL, "5", ix + ic / 2, iy + (ic - g.fonts[ui::F_SMALL].lineH) / 2, rgb(0x2a1a00), 1);
      }
      if (i == 0 && !L.stacked) {
        const std::string nw = tr(K::MusicNewEntry); const float nwW = gfx::textWidth(g, ui::F_BADGE, nw) + 10, nh = std::ceil(g.fonts[ui::F_BADGE].lineH) + 4;
        if (nwW < cw - 2 * pad - ic - 6) { gfx::rect(g, cx + cw - 8 - nwW, cy + 8, nwW, nh, rgb(0xff3d6e), 5); gfx::text(g, ui::F_BADGE, nw, cx + cw - 8 - nwW + 5, cy + 10, white); }
      }
      float ty = iy + ic + 6;
      const int tf = tileFont(L.stacked);
      for (const auto& line : gfx::wrap(g, tf, tr(titles[i]), cw - 2 * pad, 2)) { gfx::text(g, tf, line, cx + pad, ty, white); ty += g.fonts[tf].lineH; }
      const float sy = cy + h - 12 - (std::ceil(g.fonts[ui::F_BADGE].lineH) + 6) + 3;
      if (i < 3) { if (!simple) gfx::text(g, ui::F_BADGE, gfx::ellipsize(g, ui::F_BADGE, tr(chips[i]), cw - 2 * pad), cx + pad, sy, gold); }
      else {
        std::snprintf(buf, sizeof buf, tr(K::MusicStickersN), st.stickers(), std::max(ALBUM_SLOTS, (int)st.artists.size()));
        gfx::text(g, ui::F_BADGE, gfx::ellipsize(g, ui::F_BADGE, buf, cw - 2 * pad), cx + pad, sy, ui::MUTED);
      }
    }
  }
  // ---------------- retos de la semana (7.1.5): trofeo, título, avance y 4 barritas con la EXP que queda
  if (!simple) {
    const float sy = y + L.stripY(), h = L.stripH, pad = 14, ic = h - 20;
    if (focus && hub.row == 2) ringTo(g, hub, hub.ring, in.now, x, sy, w, h, 14);
    gfx::rect(g, x, sy, w, h, rgb(0x16161b), 14);
    trophy(g, x + pad, sy + 10, ic);
    const float tx = x + pad + ic + 14;
    const int done = st.weekDone();
    float right = x + w - pad;
    std::string xp;
    if (st.wClaim & 16) xp = tr(K::MusicWeeklyAll); else { std::snprintf(buf, sizeof buf, "+%d %s", st.weekXpLeft(), tr(K::ProgXp)); xp = buf; }
    const float xw = gfx::textWidth(g, ui::F_SMALL, xp), bw = ui::large ? 30.f : 34.f, bars = 4 * bw + 3 * 6;
    if (right - xw - 18 - bars - tx > 250) {
      gfx::text(g, ui::F_SMALL, xp, right, sy + (h - g.fonts[ui::F_SMALL].lineH) / 2, (st.wClaim & 16) ? rgb(0x4ade80) : gold, 2);
      right -= xw + 18;
      for (int i = 0; i < 4; ++i) {
        const float bx = right - bars + i * (bw + 6), by = sy + h / 2 - 4;
        const float f = float(st.weekVal(i)) / Stats::WEEK_GOAL[i];
        gfx::rect(g, bx, by, bw, 8, rgb(0x2c2c33), 4);
        if (f > 0) gfx::rect(g, bx, by, std::max(8.f, bw * f), 8, f >= 1 ? rgb(0x3fd38a) : rgb(WEEK_COLOR[i]), 4);
      }
      right -= bars + 16;
    }
    const float tw = right - tx, lk = g.fonts[ui::F_KEY].lineH, lt = g.fonts[ui::F_TINY].lineH, ty = sy + (h - lk - lt) / 2;
    gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::MusicWeekly), tw), tx, ty, white);
    std::snprintf(buf, sizeof buf, tr(K::MusicWeeklySub), done, in.weekLeft);
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, buf, tw), tx, ty + lk, ui::MUTED);
  }
}

// Panel "Top 5 y Álbum": tu Top 5 de la semana al lado del álbum de pegatinas (hub.col 0 Top, 1 Álbum).
inline void drawBoard(gfx::Gfx& g, Hub& hub, const HubInfo& in, const Stats& st, uint64_t openAt, const Cover& cover) {
  auto tr = [&](K k) { return i18n::get(in.lang, k); };
  char buf[192];
  const float kin = ui::reduced() ? 1.f : easeOut(float(in.now - openAt) / 260.f);
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .9f * kin});
  gfx::vgrad(g, 0, 0, ui::W, ui::H * .6f, ui::alpha(rgb(0x7c3aed), .2f * kin), ui::alpha(rgb(0x7c3aed), 0));
  gfx::Shift sh(g, 0, (1 - kin) * 24, kin);
  const Color gold = rgb(0xffd23f), white = ui::TEXT;
  const float rowH = std::max(34.f, std::ceil(g.fonts[ui::F_SMALL].lineH) + 14), head = std::ceil(g.fonts[ui::F_KEY].lineH) + 12, tip = std::ceil(g.fonts[ui::F_TINY].lineH);
  const float d = ui::large ? 54.f : 48.f;
  const float h = std::max(14 + head + 5 * rowH + 14, 14 + head + 6 + 2 * (d + 18) + tip + 14);
  const float x = ui::narrow ? 36.f : 90.f, w = ui::W - 2 * x, gap = 16, topW = (w - gap) * 1.2f / 2.2f, alW = w - gap - topW, pad = 18;
  const float hintsTop = ui::H - 54 - (ui::large ? 10 : 0) - 10;
  const float by = std::max(40.f, (hintsTop - h) / 2);
  const auto top = st.top(5);
  const float panelR = 16;
  // Top 5
  if (top.empty() && hub.col == 0) ringTo(g, hub, hub.boardRing, in.now, x, by, topW, h, panelR);
  gfx::rect(g, x, by, topW, h, rgb(0x16161b), panelR);
  const float hy = by + 14;
  float hw = gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::MusicTopTitle), topW - 2 * pad), x + pad, hy, white);
  std::snprintf(buf, sizeof buf, tr(K::MusicTopEnds), in.weekLeft);
  if (hw + gfx::textWidth(g, ui::F_SMALL, buf) + 12 < topW - 2 * pad) gfx::text(g, ui::F_SMALL, buf, x + pad + hw + 12, hy + (g.fonts[ui::F_KEY].lineH - g.fonts[ui::F_SMALL].lineH) / 2 + 1, ui::MUTED);
  float ry = by + 14 + head;
  if (top.empty()) {
    for (const auto& line : gfx::wrap(g, ui::F_SMALL, tr(K::MusicTopEmpty), topW - 2 * pad, 4)) { gfx::text(g, ui::F_SMALL, line, x + pad, ry + 8, ui::MUTED); ry += g.fonts[ui::F_SMALL].lineH; }
  }
  for (int i = 0; i < (int)top.size(); ++i) {
    const float yy = ry + i * rowH, rh = rowH - 4;
    const bool sel = hub.col == 0 && hub.topSel == i;
    if (sel) { ringTo(g, hub, hub.boardRing, in.now, x + 8, yy, topW - 16, rh, 9); gfx::rect(g, x + 8, yy, topW - 16, rh, rgb(0x202028), 9); }
    std::snprintf(buf, sizeof buf, "%d", i + 1);
    gfx::text(g, ui::F_SMALL, buf, x + pad + 4, yy + (rh - g.fonts[ui::F_SMALL].lineH) / 2, ui::MUTED);
    const float cs = rh - 6;
    cover(top[(size_t)i].image.empty() ? top[(size_t)i].id : top[(size_t)i].image, x + pad + 24, yy + 3, cs, cs, false);
    std::snprintf(buf, sizeof buf, tr(K::MusicPlays), top[(size_t)i].plays);
    const bool plays = topW > 420;
    const float pr = x + topW - pad - 4;
    if (plays) gfx::text(g, ui::F_TINY, buf, pr, yy + (rh - g.fonts[ui::F_TINY].lineH) / 2, ui::MUTED, 2);
    const float dr = plays ? pr - gfx::textWidth(g, ui::F_TINY, buf) - 18 : pr;
    deltaMark(g, st.delta(top[(size_t)i].id, i + 1), dr, yy + (rh - g.fonts[ui::F_TINY].lineH) / 2, in.lang);
    const float nx = x + pad + 24 + cs + 12, nW = dr - gfx::textWidth(g, ui::F_TINY, tr(K::MusicNewEntry)) - 14 - nx;
    const std::string t1 = gfx::ellipsize(g, ui::F_SMALL, top[(size_t)i].title, nW);
    const float t1w = gfx::text(g, ui::F_SMALL, t1, nx, yy + (rh - g.fonts[ui::F_SMALL].lineH) / 2, white);
    if (t1w + 40 < nW) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, top[(size_t)i].artist, nW - t1w - 10), nx + t1w + 10, yy + (rh - g.fonts[ui::F_TINY].lineH) / 2 + 1, ui::MUTED);
  }
  // Álbum de artistas
  const float ax = x + topW + gap;
  gfx::rect(g, ax, by, alW, h, rgb(0x16161b), panelR);
  const auto al = st.album();
  const int got = st.stickers(), slots = ALBUM_SLOTS;
  std::snprintf(buf, sizeof buf, tr(K::MusicAlbumCount), got, std::max(ALBUM_SLOTS, (int)al.size()));
  const float cntW = gfx::textWidth(g, ui::F_SMALL, buf);
  hw = gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::MusicAlbum), alW - 2 * pad - cntW - 12), ax + pad, hy, white);
  gfx::text(g, ui::F_SMALL, buf, ax + pad + hw + 12, hy + (g.fonts[ui::F_KEY].lineH - g.fonts[ui::F_SMALL].lineH) / 2 + 1, ui::MUTED);
  const float sg = std::min(26.f, (alW - 2 * pad - 4 * d) / 3), gy = by + 14 + head + 6;
  for (int i = 0; i < slots; ++i) {
    const float cx = ax + pad + d / 2 + (i % 4) * (d + sg), cy = gy + d / 2 + (i / 4) * (d + 18);
    const bool sel = hub.col == 1 && hub.albumSel == i;
    const float rr = d / 2 * (sel ? 1.12f : 1.f);
    if (sel) ringTo(g, hub, hub.boardRing, in.now, cx - rr, cy - rr, 2 * rr, 2 * rr, rr);
    if (i < (int)al.size() && al[(size_t)i].second.sticker) {
      const auto& a = al[(size_t)i].second;
      progui::circle(g, cx + 2, cy + 5, rr, ui::alpha(rgb(0x000000), .5f), 6);
      progui::circle(g, cx, cy, rr, artistColor(a.name));
      gfx::text(g, ui::F_KEY, initial(a.name), cx, cy - g.fonts[ui::F_KEY].lineH / 2, white, 1);
    } else {
      progui::circle(g, cx, cy, rr, rgb(0x1c1c22));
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
  std::string tipS;
  if (hub.col == 1) {
    if (hub.albumSel < (int)al.size()) {
      const auto& a = al[(size_t)hub.albumSel].second;
      if (a.sticker) std::snprintf(buf, sizeof buf, tr(K::MusicStickerOk), a.name.c_str());
      else std::snprintf(buf, sizeof buf, tr(K::MusicStickerTip), a.name.c_str(), STICKER_AT - a.plays);
      tipS = buf;
    } else tipS = tr(K::MusicStickerSecret);
  } else tipS = tr(K::MusicAlbumSub);
  for (const auto& line : gfx::wrap(g, ui::F_TINY, tipS, alW - 2 * pad, 2)) { gfx::text(g, ui::F_TINY, line, ax + pad, by + h - 14 - tip * 2 + 2, ui::MUTED); break; }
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

// Panel "Retos de la semana" (7.1.5): 4 retos con barra y premio, y el cofre semanal (hub.col = reto elegido).
inline void drawWeekly(gfx::Gfx& g, Hub& hub, const HubInfo& in, const Stats& st, uint64_t openAt) {
  auto tr = [&](K k) { return i18n::get(in.lang, k); };
  char buf[192];
  const float kin = ui::reduced() ? 1.f : easeOut(float(in.now - openAt) / 260.f);
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .9f * kin});
  gfx::vgrad(g, 0, 0, ui::W, ui::H * .6f, ui::alpha(rgb(0xffb23f), .14f * kin), ui::alpha(rgb(0xffb23f), 0));
  gfx::Shift sh(g, 0, (1 - kin) * 24, kin);
  const Color gold = rgb(0xffd23f), white = ui::TEXT, green = rgb(0x4ade80);
  const float x = ui::narrow ? 36.f : 150.f, w = ui::W - 2 * x, pad = ui::narrow ? 22.f : 28.f;
  const float hintsTop = ui::H - 54 - (ui::large ? 10 : 0) - 10;
  const float titleH = g.fonts[ui::F_H2].lineH, subH = g.fonts[ui::F_SMALL].lineH, nameH = g.fonts[ui::F_BODY].lineH, howH = g.fonts[ui::F_TINY].lineH;
  float rowH = std::max(60.f, std::ceil(nameH + howH + 6 + 8 + 18));
  const float chestH = std::max(56.f, std::ceil(g.fonts[ui::F_SMALL].lineH + howH + 22)), headH = 26 + titleH + subH + 14, gap = 10;
  float h = headH + 4 * (rowH + gap) + chestH + pad;
  const float maxH = hintsTop - 16;
  if (h > maxH) { rowH = std::max(nameH + howH + 14, rowH - (h - maxH) / 4); h = headH + 4 * (rowH + gap) + chestH + pad; }
  const float py = std::max(12.f, (hintsTop - h) / 2);
  gfx::rect(g, x, py, w, h, rgb(0x1b1b1f), 22);
  gfx::rect(g, x + pad, py + 16, 48, 4, ui::A1, 2);
  const float hy = py + 26;
  std::snprintf(buf, sizeof buf, tr(K::MusicWeeklyEnds), in.weekLeft);
  const float endsW = gfx::textWidth(g, ui::F_SMALL, buf);
  const float tw = gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(K::MusicWeekly), w - 2 * pad), x + pad, hy, white);
  if (tw + endsW + 24 < w - 2 * pad) gfx::text(g, ui::F_SMALL, buf, x + w - pad, hy + (titleH - subH) / 2 + 2, gold, 2);
  gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::MusicWeeklyHint), w - 2 * pad), x + pad, hy + titleH, ui::MUTED);
  static const K names[4] = {K::MusicW0, K::MusicW1, K::MusicW2, K::MusicW3}, hows[4] = {K::MusicW0How, K::MusicW1How, K::MusicW2How, K::MusicW3How};
  float ry = py + headH;
  for (int i = 0; i < 4; ++i, ry += rowH + gap) {
    const int val = st.weekVal(i), goal = Stats::WEEK_GOAL[i]; const bool done = val >= goal;
    const float rx = x + pad, rw = w - 2 * pad;
    if (hub.col == i) ringTo(g, hub, hub.boardRing, in.now, rx, ry, rw, rowH, 14);
    gfx::rect(g, rx, ry, rw, rowH, done ? rgb(0x1b2a22) : rgb(0x232328), 14);
    const float ic = std::min(46.f, rowH - 16), ix = rx + 14, iy = ry + (rowH - ic) / 2;
    const Color c = rgb(WEEK_COLOR[i]);
    gfx::vgrad(g, ix, iy, ic, ic, c, Color{c.r * .55f, c.g * .55f, c.b * .55f, 1}, 11);
    if (i == 0) for (int k = 0; k < 3; ++k) { const float bh = ic * (.25f + .15f * ((k * 2 + 1) % 3)); gfx::rect(g, ix + ic * (.26f + k * .18f), iy + ic * .72f - bh, ic * .1f, bh, white, 2); }
    else if (i == 1) for (int k = 0; k < 4; ++k) progui::circle(g, ix + ic * (k % 2 ? .64f : .36f), iy + ic * (k / 2 ? .64f : .36f), ic * .11f, k == 0 ? white : k == 1 ? rgb(0xffd23f) : k == 2 ? rgb(0x5ec8e5) : rgb(0xff7aa8));
    else if (i == 2) gfx::text(g, ui::F_KEY, "?", ix + ic / 2, iy + (ic - g.fonts[ui::F_KEY].lineH) / 2, white, 1);
    else { gfx::rect(g, ix + ic * .22f, iy + ic * .26f, ic * .56f, ic * .5f, white, 4); gfx::rect(g, ix + ic * .22f, iy + ic * .26f, ic * .56f, ic * .14f, rgb(0xff5a36), 3); }
    // derecha: premio y avance
    if (done) std::snprintf(buf, sizeof buf, tr(K::MusicWeeklyWon), Stats::WEEK_XP[i]); else std::snprintf(buf, sizeof buf, "+%d %s", Stats::WEEK_XP[i], tr(K::ProgXp));
    const float chipH = std::ceil(g.fonts[ui::F_BADGE].lineH) + 8, chipW = gfx::textWidth(g, ui::F_BADGE, buf) + 18, cxr = rx + rw - 14 - chipW;
    gfx::rect(g, cxr, ry + (rowH - chipH) / 2, chipW, chipH, done ? rgb(0x1f4a32) : rgb(0x3a2f10), chipH / 2);
    gfx::text(g, ui::F_BADGE, buf, cxr + 9, ry + (rowH - chipH) / 2 + 4, done ? green : gold);
    std::snprintf(buf, sizeof buf, "%d / %d", val, goal);
    const float numW = std::max(gfx::textWidth(g, ui::F_SMALL, "25 / 25"), 30.f), nr = cxr - 14;
    if (done) check(g, nr - numW / 2, ry + rowH / 2, 18, green);
    else gfx::text(g, ui::F_SMALL, buf, nr, ry + (rowH - g.fonts[ui::F_SMALL].lineH) / 2, white, 2);
    const float tx = ix + ic + 16, tW = nr - numW - 18 - tx;
    std::snprintf(buf, sizeof buf, tr(names[i]), goal);
    const float ty = ry + (rowH - (nameH + howH + 6 + 8)) / 2;
    gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, buf, tW), tx, ty, white);
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(hows[i]), tW), tx, ty + nameH, ui::MUTED);
    const float by = ty + nameH + howH + 6;
    gfx::rect(g, tx, by, tW, 8, rgb(0x34343b), 4);
    if (val > 0) gfx::rect(g, tx, by, std::max(8.f, tW * val / goal), 8, done ? green : c, 4);
  }
  // cofre semanal
  {
    const float rx = x + pad, rw = w - 2 * pad, cy = ry;
    gfx::hgrad(g, rx, cy, rw, chestH, rgb(0x3a2a0e), rgb(0x2a1530), 14);
    const float ic = chestH - 22, ix = rx + 14, iy = cy + 11;
    gfx::rect(g, ix, iy + ic * .3f, ic, ic * .7f, rgb(0xd99a1e), 5); gfx::rect(g, ix - 2, iy + ic * .18f, ic + 4, ic * .22f, gold, 4);
    gfx::rect(g, ix + ic * .42f, iy + ic * .18f, ic * .16f, ic * .82f, rgb(0xff3d6e));
    const int done = st.weekDone(); const bool open = st.wClaim & 16;
    std::snprintf(buf, sizeof buf, tr(K::MusicWeeklyLeft), done);
    const float lw = gfx::textWidth(g, ui::F_SMALL, buf);
    gfx::text(g, ui::F_SMALL, buf, rx + rw - 14, cy + (chestH - g.fonts[ui::F_SMALL].lineH) / 2, open ? green : gold, 2);
    const float tx = ix + ic + 16, tW = rx + rw - 14 - lw - 18 - tx;
    std::snprintf(buf, sizeof buf, tr(K::MusicWeeklyChest), Stats::CHEST_XP);
    const float ty = cy + (chestH - g.fonts[ui::F_SMALL].lineH - howH) / 2;
    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, buf, tW), tx, ty, white);
    if (open || st.gold > 0) std::snprintf(buf, sizeof buf, tr(K::MusicWeeklyGold), st.gold); else std::snprintf(buf, sizeof buf, "%s", tr(K::MusicWeeklyHint));
    gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, buf, tW), tx, ty + g.fonts[ui::F_SMALL].lineH, rgb(0xd8c9a0));
  }
}

}  // namespace musichub
