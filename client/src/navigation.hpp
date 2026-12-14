#pragma once
#include "music_shortcut_art.hpp"

// Lado do cartão quadrado das prateleiras da Música: o maior (190 em 720p, menor em texto grande e em 4:3) com que duas
// prateleiras de cartões cabem inteiras abaixo dos chips até o pé (646). Com 190 fixo só uma cabia e o resto da tela ficava vazio.
// As alturas repetem as do início da Música (drawMusicPage): título da prateleira, cartão, título, artista e vão.
inline float musicCardSize(gfx::Gfx& g) {
  const float most = ui::narrow ? 112 : ui::large ? 160 : 190, top = (ui::narrow ? 150 : 96) + (ui::large ? 46 : 38) + 30;
  const float head = std::max(30.f, std::ceil(g.fonts[ui::F_KEY].lineH) + 8);
  const float text = 4 + g.fonts[ui::F_SMALL].lineH + 2 + g.fonts[ui::F_TINY].lineH + 2 + 14;
  return std::clamp(std::floor((646 - top) / 2 - head - text), 96.f, most);
}

struct NavItem {
  std::string type, id, title, channel, image, channelId, section;
  int duration = 0;
  yt::Membership members = yt::Membership::None;
  std::vector<std::string> titleLines; std::string byline;
  bool shortForm = false, listStyle = false;  // listStyle: linha de lista da Música (Escolhas rápidas)
  Video video() const { Video v; v.id = id; v.title = title; v.channel = channel; v.dur = duration; v.members = members; v.shortForm = shortForm; return v; }
  bool pill() const { return type == "chip" && image.empty(); }  // chip de clima ou botão do Explorar (os atalhos da Biblioteca são "chip" com capa)
};
struct NavPage : ItemGrid {
  yt::search::Filters filters;
  std::string filterLabel;
  std::vector<std::string> filterLines;
  std::string kind, id, query, tab = "videos", title, subtitle, image, channelId, error, displayTitle, displaySub, banner, historyVideo, laterVideo;
  std::vector<NavItem> items, channels;
  bool music = false, direct = false, native = false, loading = true, more = false, subscribed = false;
  std::string musicSource, musicLabel, description, displayDesc;
  bool verified = false, sortable = false;  // canal: insignia de verificado y fila de orden (Vídeos/En directo)
  int sel = 0, channelSel = 0, zone = 3, tabSel = 0, offset = 0, sort = 0;
  struct Shelf { int first, end, selected; std::string title; };
  std::vector<Shelf> shelves;
  int shelf = 0;
  bool tiles = false, forYou = false;  // 7.1.4: Ánimo y géneros en mosaicos; estante 0 = "Para ti ahora"
  bool musicHome() const { return kind == "music" || kind == "chip"; }
  void grid(int cols, bool hide) { ItemGrid::build(items,sel,cols,hide && !(kind == "channel" && tab == "shorts"),kind == "history"); }
  int gridRow() const { return ItemGrid::gridRow(sel); }
  int gridPosition() const { return ItemGrid::gridPosition(sel); }
  bool moveGrid(int horizontal, int vertical) { return ItemGrid::moveGrid(sel,horizontal,vertical); }
  float scroll = 0;
  uint64_t stamp = 0;
  std::string path() const {
    return "/api/nav?kind=" + kind + "&id=" + net::urlEncode(id) + "&q=" + net::urlEncode(query) + "&tab=" + tab + "&sort=" + std::to_string(sort) + "&filter=" + std::to_string(tabSel) + (kind=="search" ? "&params="+net::urlEncode(filters.params()) : "");
  }
};
// Línea verde de miembros bajo el texto de una tarjeta o fila de la Música (en lugar de la etiqueta sobre la portada).
static void memberLine(gfx::Gfx& g, yt::Membership members, i18n::Lang lang, float x, float y, float w) {
  if (members == yt::Membership::None) return;
  const Color green = rgb(0x6fdc9a);
  const char* label = i18n::get(lang, members == yt::Membership::Accessible ? K::Member : K::MusicMembersOnly);
  float r = std::max(3.f, g.fonts[ui::F_TINY].size * .22f);
  std::string shown = gfx::ellipsize(g, ui::F_TINY, label, w - 2 * r - 8);
  gfx::rect(g, x, y + g.fonts[ui::F_TINY].lineH / 2 - r, 2 * r, 2 * r, green, r);
  gfx::text(g, ui::F_TINY, shown, x + 2 * r + 6, y, green);
}

// Estilo de cada estante del inicio de la Música: tarjetas cuadradas, filas compactas ("Selecciones rápidas"), tarjetas anchas
// (mixes) o píldoras (chips de ánimo y botones de Explorar). Lo decide el contenido, no el título; dibujo y control usan esta función.
enum MusicShelfStyle { SHELF_CARDS, SHELF_ROWS, SHELF_WIDE, SHELF_PILLS, SHELF_TILES, SHELF_BIG };
// Columnas de los mosaicos de Ánimo y géneros: tarjetas grandes de "Para ti ahora" y mosaicos de color.
static int tileColumns(bool big) { return big ? (ui::narrow ? 2 : 4) : (ui::narrow ? 3 : 5); }
static MusicShelfStyle musicShelfStyle(const NavPage& p, int row) {
  const auto& shelf = p.shelves[(size_t)row];
  if (shelf.first >= shelf.end) return SHELF_CARDS;
  if (p.tiles) return row == 0 && p.forYou ? SHELF_BIG : SHELF_TILES;
  if (p.items[(size_t)shelf.first].pill()) return SHELF_PILLS;
  bool songs = true, mixes = true;
  for (int i = shelf.first; i < shelf.end; i++) {
    const auto& item = p.items[(size_t)i];
    songs = songs && item.type == "video" && item.listStyle;
    mixes = mixes && item.type == "playlist" && (item.id.rfind("RD", 0) == 0 || item.id.rfind("VLRD", 0) == 0);
  }
  if (songs && shelf.end - shelf.first >= 3) return SHELF_ROWS;
  return mixes ? SHELF_WIDE : SHELF_CARDS;
}

// Inicio de la Música con la fila de categorías (Relax, Energía...) arriba de todo, como estante 0.
static bool musicTopChips(const NavPage& p) {
  return !p.shelves.empty() && !p.items.empty() && p.items[(size_t)p.shelves[0].first].pill() && p.items[(size_t)p.shelves[0].first].section == "chips";
}

// Estantes del inicio: izquierda/derecha andan por la estante, arriba/abajo cambian de estante (arriba de la primera sube a las pestañas).
// En las filas compactas (2 filas por columna) arriba/abajo andan entre las dos filas e izquierda/derecha saltan de columna.
static void musicHomeMove(NavPage& p, bool left, bool right, bool up, bool down) {
  auto& shelf = p.shelves[(size_t)p.shelf];
  const bool rows = musicShelfStyle(p, p.shelf) == SHELF_ROWS;
  const int count = shelf.end - shelf.first, rel = shelf.selected - shelf.first, stepX = rows ? 2 : 1;
  if (left && rel - stepX >= 0) shelf.selected -= stepX;
  if (right && rel + stepX < count) shelf.selected += stepX;
  if (rows && up && rel % 2 == 1) { shelf.selected--; up = false; }
  if (rows && down && rel % 2 == 0 && rel + 1 < count) { shelf.selected++; down = false; }
  const int was = p.shelf;
  if (up && p.shelf == 0) { if (p.kind == "music") p.zone = 1; }
  else if (up) p.shelf--;
  if (down && p.shelf + 1 < (int)p.shelves.size()) p.shelf++;
  if (p.tiles && p.shelf != was) { auto& to = p.shelves[(size_t)p.shelf]; to.selected = std::min(to.first + rel, to.end - 1); }  // misma columna
  p.sel = p.shelves[(size_t)p.shelf].selected;
}

// Fila de pestañas de la Música: si no caben (búsqueda con 6 filtros en 4:3 y texto grande) se desplaza para mantener la
// pestaña elegida a la vista y muestra un triángulo en el extremo que tiene más pestañas.
// 6.2: fileira de cápsulas no estilo das categorias do Início de vídeos: posições contínuas, a fileira rola suave,
// a cápsula branca desliza com mola e estica com a velocidade, borda RGB e sombra com foco, afunda ao apertar A,
// e o texto escurece conforme a cápsula passa por cima. Usada nos chips de Música e nas abas Início/Explorar/...
struct SlidePill { float x = -1, w = 0, v = 0, acc = 0, off = 0, shown = 0, hot[64] = {}; std::string key; };
template <class Label, class On>
static void slidePillRow(gfx::Gfx& g, SlidePill& s, const std::string& key, int count, int sel, bool focused, bool always,
                         float x0, float y, float h, float view, int font, float pad, Label label, On on) {
  count = std::min(count, 64);
  if (count <= 0) return;
  if (s.key != key) { s = SlidePill{}; s.key = key; }
  float pos[64], wid[64], total = 0;
  for (int c = 0; c < count; c++) { wid[c] = gfx::textWidth(g, font, label(c)) + pad; pos[c] = total; total += wid[c] + 10; }
  sel = std::clamp(sel, 0, count - 1);
  const float sx = pos[sel], sw = wid[sel];
  float wantOff = std::clamp(s.off, sx + sw - view, sx);  // mantém a escolhida inteira na tela
  wantOff = std::clamp(wantOff, 0.f, std::max(0.f, total - 10 - view));
  if (s.x < 0) s.off = wantOff;
  s.off += (wantOff - s.off) * ui::ease(0.22f);
  const float targetX = x0 + sx - s.off;
  if (s.x < 0) { s.x = targetX; s.w = sw; }
  for (s.acc += ui::dt60; s.acc >= 1; s.acc -= 1) { s.v = (s.v + (targetX - s.x) * 0.24f) * 0.6f; s.x += s.v; }
  if (ui::fxOff()) { s.x = targetX; s.v = 0; s.off = wantOff; }
  if (std::abs(targetX - s.x) < 0.05f && std::abs(s.v) < 0.05f) { s.x = targetX; s.v = 0; }
  s.w += (sw - s.w) * ui::ease(0.3f);
  s.shown += ((focused || always ? 1.f : 0.f) - s.shown) * ui::ease(0.25f);
  const float press = std::clamp((ui::cardNow - ui::cardPressAt) / 260.f, 0.f, 1.f), pulse = focused && press < 1 ? std::sin(3.1415926f * press) : 0.f;
  auto edgeFade = [&](float x, float w) {  // some aos poucos nas bordas da fileira
    const float l = std::clamp((x + w - x0 + 10) / 40, 0.f, 1.f), r = std::clamp((x0 + view + 10 - x) / 40, 0.f, 1.f);
    return std::min(l, r);
  };
  for (int c = 0; c < count; c++) {  // 1) fundos translúcidos (a ativa da página fica na cor de destaque)
    const float x = x0 + pos[c] - s.off, w = wid[c], a = edgeFade(x, w);
    if (a <= 0) continue;
    s.hot[c] += ((focused && c == sel ? 1.f : 0.f) - s.hot[c]) * ui::ease(0.25f);
    const float grow = 2 * s.hot[c];
    gfx::rect(g, x - grow, y - grow, w + 2 * grow, h + 2 * grow, on(c) ? ui::alpha(ui::A1, .85f * a) : ui::alpha(rgb(0xffffff), 0.09f * a), h / 2 + grow);
  }
  if (s.shown > .01f) {  // 2) cápsula deslizante
    const float stretch = std::min(std::abs(s.v) * 1.2f, 26.f), grow = focused ? 2.f : 0.f;
    const float px = s.x - stretch * 0.5f - grow + pulse * 3, pw = s.w + stretch + 2 * grow - pulse * 6;
    const float py = y - grow + pulse * 2, ph = h + 2 * grow - pulse * 4, a = edgeFade(px, pw) * s.shown;
    if (focused) {
      gfx::shadow(g, px, py + 5, pw, ph, 20, 14, 0.5f * a);
      if (ui::rgbSelector) rgbRing(g, px, py, pw, ph, ph / 2 - 4, a, 9999);
    }
    gfx::rect(g, px, py, pw, ph, ui::alpha(rgb(0xffffff), (focused ? 1.f : 0.9f) * a), ph / 2);
  }
  int last = -1;
  for (int c = 0; c < count; c++) {  // 3) textos: escurecem conforme a cápsula passa por cima
    const float x = x0 + pos[c] - s.off, w = wid[c], a = edgeFade(x, w);
    if (a <= 0) continue;
    const float ov = std::max(0.f, std::min(x + w, s.x + s.w) - std::max(x, s.x)) / w * s.shown;
    const float lift = 1.5f * s.hot[c] + (c == sel ? pulse * 2 : 0);
    gfx::text(g, font, label(c), x + w / 2, y + (h - g.fonts[font].size) / 2 - 1 - lift + (c == sel ? pulse * 2 : 0), ui::alpha(ui::mix(ui::TEXT, ui::INK, std::clamp(ov, 0.f, 1.f)), a), 1);
    if (x + w <= x0 + view + 1) last = c;
  }
  if (s.off > 1) gfx::triangle(g, x0 - 8, y + h / 2, x0 - 2, y + h / 2 - 6, x0 - 2, y + h / 2 + 6, ui::MUTED);
  if (last + 1 < count) gfx::triangle(g, x0 + view + 14, y + h / 2, x0 + view + 8, y + h / 2 - 6, x0 + view + 8, y + h / 2 + 6, ui::MUTED);
}

static void musicTabStrip(gfx::Gfx& g, SlidePill& pill, const NavPage& p, bool contentFocus, i18n::Lang lang, const K* keys, int count, float x, float tabY, float limit) {
  count = std::min(count, 8);
  slidePillRow(g, pill, p.kind + "/tabs", count, p.tabSel, contentFocus && p.zone == 1, true, x, tabY, 42, limit - x - 16, ui::F_KEY, 40,
               [&](int i) { return std::string(i18n::get(lang, keys[i])); }, [](int) { return false; });
}

struct Navigation {
  local::Library* local = nullptr;
  bool signedIn = false, bandGuest = false;  // bandGuest: centro de la Música sin sesión (Y = iniciar sesión)
  uint64_t localRevision = 0;
  i18n::Lang localLang = i18n::Lang::Count;
  std::vector<NavPage> pages;
  uint64_t serial = 0, actionStamp = 0;
  bool ownsQueue = false, cancelQueue = false, busy = false, musicSession = false, musicNow = false, lyricsOpen = false, unsubscribe = false;
  std::string actionPath, lyrics, lyricsId;
  std::vector<std::string> lyricLines; int lyricScroll = 0;
  std::vector<NavItem> queue;
  std::string nowId, nowImage, nowTitle, nowArtist, nowError, noLyrics;
  std::vector<std::string> nextTitles;
  K nowErrorKey = K::None;
  int nowSel = 0, nowZone = 0, menuSel = 0;
  bool menu = false;
  NavItem menuItem;
  std::string menuDownload;  // rótulo da linha de descarga (preenchido pelo main a cada quadro)
  NavPage& page() { return pages.back(); }
  // 6.2: inicio de Música: las filas entran escalonadas al abrir la página y se deslizan al cambiar de fila
  const NavPage* animPage = nullptr; std::string animId; uint64_t pageAt = 0, shelfAt = 0; int animFirst = -1, shelfDir = 0;
  // 6.2: anillo RGB que corre hasta la tarjeta enfocada (como en el Inicio de vídeos) y filas que se deslizan de lado
  float ring[4] = {-1, 0, 0, 0}, ringT[4] = {}, ringR = 12; bool ringSeen = false; std::map<int, float> shelfScroll, pillScroll;
  // 6.3: sin sesión, la franja del regalo de bienvenida (la misma del Inicio) bajo las categorías del inicio de la
  // Música; zona 4 de la página. main.cpp pone el dibujo y la altura en cada cuadro (0 = no se muestra).
  std::function<void(gfx::Gfx&, float, float, float, bool)> guestBand; float guestBandH = 0;
  bool bandHere(const NavPage& p) const { return guestBand && guestBandH > 0 && p.kind == "music" && p.query.empty() && !p.shelves.empty(); }
  SlidePill tabPill; std::map<int, SlidePill> chipPills;  // abas e chips no estilo do Início de vídeos
  void ringTarget(float x, float y, float w, float h, float r) { ringT[0] = x; ringT[1] = y; ringT[2] = w; ringT[3] = h; ringR = r; ringSeen = true; }
  void drawRing(gfx::Gfx& g, float clipTop, float clipBottom) {  // desenhado antes dos cartões, com o alvo do quadro anterior
    if (!ringSeen) { ring[0] = -1; return; }
    for (int k = 0; k < 4; ++k) {
      if (ring[0] < 0 || ui::fxOff()) ring[k] = ringT[k];
      else { ring[k] += (ringT[k] - ring[k]) * ui::ease(.3f); if (std::abs(ringT[k] - ring[k]) < .05f) ring[k] = ringT[k]; }
    }
    if (ring[1] - 24 >= clipTop && ring[1] + ring[3] + 32 <= clipBottom) gfx::shadow(g, ring[0], ring[1] + 10, ring[2], ring[3], 14, 22, .6f);
    rgbRing(g, ring[0], ring[1], ring[2], ring[3], ringR, 1, clipBottom);
    ringSeen = false;
  }
  void load(Worker& worker, i18n::Lang lang, bool fresh = false, bool append = false) {
    auto& p = page(); p.loading = true; p.error.clear(); p.stamp = ++serial;
    p.more = false;
    if (!append) { p.offset = 0; p.items.clear(); p.channels.clear(); p.channelSel = p.shelf = 0; p.shelves.clear(); p.gridSize = -1; }
    if (p.kind == "local_later" || p.kind == "local_history" || (p.kind == "library" && !signedIn)) { p.loading=false; localRevision=0; return; }
    std::string path = p.path() + "&lang=" + i18n::code(lang) + "&offset=" + std::to_string(p.offset) + "&fresh=" + (fresh ? "1" : "0");
    Job job{6, path, p.stamp};
    job.query = p.query; job.lang = lang; worker.add(job, true);
  }
  void open(Worker& worker, i18n::Lang lang, std::string kind, std::string id = "", std::string query = "", bool music = false, yt::search::Filters filters = {}) {
    // As telas guardam seleção e rolagem; B não refaz a consulta de onde o usuário veio.
    if (pages.size() >= 12) pages.erase(pages.begin() + 1);
    NavPage p; p.kind = kind; p.id = id; p.query = query; p.music = music; p.filters=filters;
    if (kind == "music") p.tabSel = query == "explore" || query == "charts" ? 1 : query == "library" ? 2 : 0;
    pages.push_back(std::move(p)); load(worker, lang);
  }
  void channelFromVideo(Worker& worker, i18n::Lang lang, const std::string& id) {
    NavPage p; p.kind = "channel"; p.stamp = ++serial; pages.push_back(std::move(p));
    worker.add({6, "/api/nav/channel?id=" + id + "&lang=" + i18n::code(lang), page().stamp}, true);
  }
  static bool parse(const std::string& body, NavPage& p, bool append = false) {
    auto lines = net::split(body, '\n'); auto h = net::split(lines[0], '\t');
    if (h.empty() || h[0] != "ok" || h.size() < 7) { p.error = h.size() > 1 ? h[1] : ""; return false; }
    if (!append) { p.title = h[1]; p.subtitle = h[2]; p.image = h[3]; p.subscribed = h[4] == "1"; p.channelId = h[6];
      p.banner = h.size() > 7 ? h[7] : ""; p.historyVideo = h.size() > 8 ? h[8] : ""; p.laterVideo = h.size() > 9 ? h[9] : "";
      p.musicSource = h.size() > 10 ? h[10] : "";
      p.verified = h.size() > 11 && h[11] == "1"; p.description = h.size() > 12 ? h[12] : ""; p.sortable = h.size() > 13 && h[13] == "1";
    }
    if (p.kind == "channel" && p.id.empty()) p.id = p.channelId;
    p.more = h[5] == "1";
    for (size_t i = 1; i < lines.size(); i++) {
      auto f = net::split(lines[i], '\t'); if (f.size() < 8 || f[1].empty()) continue;
      NavItem item{f[0], f[1], f[2], f[3], f[5], f[6], f[7], std::atoi(f[4].c_str())};
      if (f.size() > 8) item.members = yt::membershipWire(f[8]);
      if (f.size() > 9) { item.shortForm = f[9] == "short"; item.listStyle = f[9] == "row"; }
      p.offset++;
      if (p.kind == "subscriptions" && item.type == "channel") p.channels.push_back(item);
      else p.items.push_back(item);
    }
    return true;
  }
  void arrived(const Result& r, gfx::Gfx& g, i18n::Lang lang) {
    for (auto& p : pages) if (p.stamp == r.stamp) {
      p.loading = false;
      if (r.feed.error != K::None) { p.error = i18n::get(lang, K::NoResponse); return; }
      bool first = p.offset == 0;
      p.native = r.catalog || r.localAccount;
      size_t start = p.items.size();
      p.direct = r.feed.direct;
      if (p.direct) {
        p.title = p.query; p.subtitle = i18n::get(lang, K::Console); p.more = false;
        for (const auto& v : r.feed.items) {
          NavItem item{"video",v.id,v.title,v.channel,v.id,"","",v.dur,v.members};
          item.shortForm=v.shortForm; p.items.push_back(std::move(item));
        }
        p.offset = (int)p.items.size();
      } else if (!parse(r.feed.title, p, !first) && p.error.empty()) p.error = i18n::get(lang, K::BadResponse);
      if (p.error=="account_music_unavailable") p.error=i18n::get(lang,K::MusicAccountUnavailable);
      if (p.error=="signed_out") p.error=i18n::get(lang,p.kind=="music" && p.query=="library" ? K::MusicLibrarySignIn : K::AccountRequired);
      if (p.musicHome()) p.musicLabel=p.musicSource.empty() ? "" : gfx::ellipsize(g,ui::F_TINY,
          i18n::get(lang,p.musicSource=="public" ? K::PublicMusic : K::YourMusic),ui::narrow ? ui::W-364 : 480);
      if (first && p.kind == "music" && p.query == "library" && p.error.empty() && (p.musicSource=="web" || p.musicSource=="tv")) {
        std::vector<NavItem> shortcuts;
        for (auto entry : {std::pair<const char*,K>{"music_recent",K::MusicRecent},{"music_library",K::Playlists},{"music_playlist",K::MusicLiked},
                           {"music_songs",K::Songs},{"music_albums",K::Albums},{"music_artists",K::Artists}}) {
          NavItem item; item.type=entry.first; item.id=item.type=="music_playlist" ? "VLLM" : "ACCOUNT";
          // Biblioteca (músicas, álbuns, artistas): páginas do tipo chip, com o browseId da conta e o rótulo no id
          const std::string label=i18n::get(lang,entry.second);
          if (item.type=="music_songs") { item.type="chip"; item.id="FEmusic_liked_videos||"+label; }
          else if (item.type=="music_albums") { item.type="chip"; item.id="FEmusic_liked_albums||"+label; }
          else if (item.type=="music_artists") { item.type="chip"; item.id="FEmusic_library_corpus_track_artists||"+label; }
          item.image="local:"+std::string(entry.first);
          item.title=label; item.section=i18n::get(lang,K::YourMusic);
          shortcuts.push_back(std::move(item));
        }
        auto after = p.items.begin();
        while (after != p.items.end() && after->pill()) ++after;
        p.items.insert(after,shortcuts.begin(),shortcuts.end());
      }
      if (p.kind=="library") localRevision=0;
      if (first && p.kind == "library" && p.error.empty()) {
        NavItem history; history.type = "history"; history.id = "HISTORY"; history.title = i18n::get(lang, K::History);
        NavItem later; later.type = "later"; later.id = "WL"; later.title = i18n::get(lang, K::WatchLater);
        NavItem uploads; uploads.type = "uploads"; uploads.id = "UPLOADS"; uploads.title = i18n::get(lang, K::YourVideos); uploads.image = "local:uploads";
        NavItem mixes; mixes.type = "mixes"; mixes.id = "MIXES"; mixes.title = i18n::get(lang, K::Mixes);
        history.image = p.historyVideo; later.image = p.laterVideo;
        for (const auto& item : p.items) if (item.id.starts_with("RD") || item.id.starts_with("VLRD")) { mixes.image = item.image; break; }
        p.items.insert(p.items.begin(), {history, later, uploads, mixes});
      }
      if (first && p.kind == "chip" && p.error.empty() && !p.items.empty() &&
          std::all_of(p.items.begin(), p.items.end(), [](const NavItem& i) { return i.pill(); }) &&
          std::any_of(p.items.begin(), p.items.end(), [](const NavItem& i) { return i.section != "chips"; })) { p.tiles = true; forYouNow(p, lang); }
      format(p,g,lang,start);
      // A Home da Música abre no conteúdo, não nos chips do topo
      if (first && !p.tiles && p.musicHome() && p.shelves.size() > 1 && p.items[(size_t)p.shelves[0].first].pill()) { p.shelf = 1; p.sel = p.shelves[1].selected; }
      return;
    }
  }
  // 7.1.4: "Para ti ahora": ánimos del primer grupo según la hora (mañana, tarde, noche, madrugada).
  static void forYouNow(NavPage& p, i18n::Lang lang) {
    const std::time_t tt = std::time(nullptr); const std::tm* lt = std::localtime(&tt); const int h = lt ? lt->tm_hour : 12;
    const int slot = h >= 5 && h < 12 ? 0 : h < 18 && h >= 12 ? 1 : h >= 18 && h < 22 ? 2 : 3;
    static const std::vector<std::vector<const char*>> words = {
      {"energ", "sentir", "feel", "bem", "concentr", "focus", "foco", "ejerc", "workout", "entren", "malh", "exerc"},
      {"concentr", "focus", "foco", "ejerc", "workout", "entren", "malh", "exerc", "sentir", "feel", "bem", "fiest", "party", "festa"},
      {"fiest", "party", "festa", "relax", "calm", "chill", "romanc", "romant", "sentir", "feel", "bem"},
      {"dormir", "sleep", "calm", "relax", "chill", "romanc", "romant", "trist", "sad"}};
    const K sub[] = {K::MusicNowMorning, K::MusicNowAfternoon, K::MusicNowEvening, K::MusicNowNight};
    std::vector<int> group;
    for (int i = 0; i < (int)p.items.size() && p.items[(size_t)i].section == p.items[0].section; i++) group.push_back(i);
    const size_t want = (size_t)tileColumns(true);
    if (group.size() < want) return;
    std::vector<int> picked;
    auto lower = [](std::string t) { for (auto& c : t) c = (char)std::tolower((unsigned char)c); return t; };
    for (const char* w : words[(size_t)slot]) for (int i : group)
      if (picked.size() < want && lower(p.items[(size_t)i].title).find(w) != std::string::npos && std::find(picked.begin(), picked.end(), i) == picked.end()) { picked.push_back(i); break; }
    for (int i : group) if (picked.size() < want && std::find(picked.begin(), picked.end(), i) == picked.end()) picked.push_back(i);
    std::vector<NavItem> cards;
    for (int i : picked) { NavItem c = p.items[(size_t)i]; c.section = i18n::get(lang, K::MusicForYouNow); c.channel = i18n::get(lang, sub[slot]); cards.push_back(std::move(c)); }
    p.items.insert(p.items.begin(), cards.begin(), cards.end()); p.forYou = true;
  }
  void format(NavPage& p, gfx::Gfx& g, i18n::Lang lang, size_t start=0) {
      for (size_t i = start; i < p.items.size(); i++) {
        auto& item = p.items[i];
        if (p.musicHome()) {
          const bool newGroup = p.shelves.empty() || (i && item.section != p.items[i-1].section);
          if (newGroup || (p.tiles && (int)i - p.shelves.back().first >= tileColumns(p.forYou && p.shelves.size() == 1))) {  // mosaicos: una fila por estante
            const std::string heading = !newGroup ? std::string() : item.section.empty() ? i18n::get(lang, K::Music) : item.section;
            p.shelves.push_back({(int)i, (int)i, (int)i, gfx::ellipsize(g, ui::F_KEY, heading, 1056)});
          }
          p.shelves.back().end = (int)i + 1;
          const float cardText = musicCardSize(g) + 18;  // largura do cartão da prateleira (drawMusicPage)
          item.titleLines = {gfx::ellipsize(g, ui::F_SMALL, item.title, cardText)};
          item.byline = gfx::ellipsize(g, ui::F_TINY, item.channel, cardText);
          continue;
        }
        float width = std::floor((ui::W-200-(ui::columns(4)-1)*24)/ui::columns(4));
        if (item.shortForm) width = std::min(width*.5f,112.f);
        item.titleLines = gfx::wrap(g, item.shortForm ? ui::F_SMALL : ui::F_KEY, item.title, width-(p.kind=="library" && !item.shortForm ? 24 : 0), 2);
        std::string by = item.type == "album" ? std::string(i18n::get(lang, K::Album)) + (item.channel.empty() ? "" : " · " + item.channel) :
            item.type == "artist" ? i18n::get(lang, K::Artist) : item.channel;
        if (item.section == "top" && p.kind == "music_search") by = std::string(i18n::get(lang, K::MusicTopResult)) + (by.empty() ? "" : " · " + by);
        item.byline = gfx::ellipsize(g, item.shortForm ? ui::F_TINY : ui::F_CHAN, by, width);
      }
      for (auto& item : p.channels) item.byline = gfx::ellipsize(g, ui::F_CHAN, item.title, 142);
      int font = p.music && !p.musicHome() ? ui::F_HERO : ui::F_BIG;
      std::string title = p.kind == "music" || p.kind == "library" || p.kind == "subscriptions" || p.kind == "later" || p.kind == "history" || p.kind == "uploads" || p.title.empty() ? i18n::get(lang, titleKey(p)) : p.title;
      p.displayTitle = gfx::ellipsize(g, font, title, ui::W-200-(p.kind=="channel" || p.kind=="playlist" || p.kind=="album" || p.kind=="music_playlist" ? 280 : 0)-(p.image.empty() ? 0 : p.music ? 110 : 96)-(p.verified ? 44 : 0));
      std::string sub = p.subtitle;
      if (p.kind == "playlist" || p.kind == "music_playlist" || p.kind == "album" || p.kind == "later" || p.kind == "radio")
        sub = std::string(i18n::get(lang, K::QueueLimit)) + (sub.empty() ? "" : " · " + sub);
      p.displaySub = gfx::ellipsize(g, ui::F_CHAN, sub, 680);
      p.displayDesc = p.kind == "channel" ? gfx::ellipsize(g, ui::F_SMALL, p.description, 680) : std::string{};
      LOG("navegação %s: %u itens, %u canais, foco %d, zona %d", p.kind.c_str(), (unsigned)p.items.size(), (unsigned)p.channels.size(), p.sel, p.zone);
  }
  void refreshLocal(gfx::Gfx& g, i18n::Lang lang) {
    if (!local || pages.empty()) return;
    auto& p=page();
    bool list=p.kind=="local_later" || p.kind=="local_history", library=p.kind=="library";
    if ((!list && !library) || (localRevision==local->revision && localLang==lang)) return;
    localRevision=local->revision; localLang=lang;
    if (list) {
      p.items.clear(); p.loading=p.more=false; p.direct=true; p.image.clear();
      p.subtitle=i18n::get(lang,K::LocalOnly);
      for (const auto& e:p.kind=="local_later"?local->later:local->history) p.items.push_back({"video",e.id,e.title,e.channel,e.id,"","",e.duration});
    } else {
      p.items.erase(std::remove_if(p.items.begin(),p.items.end(),[](const NavItem& i){return i.type=="local_later" || i.type=="local_history";}),p.items.end());
      NavItem later,history; later.type="local_later";later.id="LOCAL_LATER";later.title=i18n::get(lang,K::LocalLater);
      history.type="local_history";history.id="LOCAL_HISTORY";history.title=i18n::get(lang,K::LocalHistory);
      if(!local->later.empty())later.image=local->later.front().id;
      if(!local->history.empty())history.image=local->history.front().id;
      p.items.insert(p.items.begin(),{later,history});
      if(!signedIn){p.loading=p.more=false;p.direct=true;p.error.clear();p.subtitle=i18n::get(lang,K::LocalOnly);}
    }
    if(!p.items.empty())p.sel=std::clamp(p.sel,0,int(p.items.size())-1);else p.sel=0;
    format(p,g,lang);
  }
  void action(Worker& worker, const std::string& path) {
    if (busy) return;
    busy = true; actionPath = path; actionStamp = ++serial; worker.add({6, path, actionStamp}, true);
  }
  static void artwork(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, const std::string& id, uint64_t frame, float x, float y, float w, float h, bool square = false, bool round = false, bool direct = false, bool portrait = false, float bottom = 1e9f) {
    float visibleH=std::min(h,bottom-y);
    if (visibleH <= 0) return;
    if (visibleH == h && musicShortcutArt(g,id,x,y,w,h)) return;
    float radius = round ? w / 2 : square ? 6 : 12;
    const auto* s = id.empty() ? nullptr : thumbs.get(worker, id, frame, direct);
    if (s) {
      float crop = portrait ? (float)thumbs.height / thumbs.width * 9/16 : square ? (float)thumbs.height / thumbs.width : 1;
      if (visibleH < h) gfx::imagePart(g,s->tex,x,y,w,visibleH,.5f-crop/2,0,.5f+crop/2,visibleH/h,{1,1,1,1});
      else gfx::image(g, s->tex, x, y, w, h, radius, {1,1,1,1}, crop);
    } else gfx::rect(g, x, y, w, visibleH, ui::SURFACE2, radius);
  }
  static K titleKey(const NavPage& p) {
    if (p.kind == "local_later") return K::LocalLater;
    if (p.kind == "local_history") return K::LocalHistory;
    if (p.kind == "library") return K::Library;
    if (p.kind == "subscriptions") return K::Subscriptions;
    if (p.kind == "history") return K::History;
    if (p.kind == "later") return K::WatchLater;
    if (p.kind == "uploads") return K::YourVideos;
    if (p.kind == "music" || p.kind == "chip") return K::Music;
    if (p.kind == "music_recent") return K::MusicRecent;
    if (p.kind == "music_library") return K::Playlists;
    if (p.kind == "radio") return K::Radio;
    if (p.kind == "search" || p.kind == "music_search") return K::Results;
    if (p.kind == "playlist" || p.kind == "music_playlist") return K::Playlists;
    if (p.kind == "album") return K::Album;
    if (p.kind == "artist") return K::Artist;
    return K::Channel;
  }
  void draw(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, uint64_t frame, uint64_t now, i18n::Lang lang, bool contentFocus, bool hideShorts = false) {
    if (pages.empty()) return;
    refreshLocal(g,lang);
    auto tr = [&](K k) { return i18n::get(lang, k); };
    auto& p = page();
    bool home = p.musicHome();
    bool hasBanner = !p.banner.empty();
    if (hasBanner) {
      if (const auto* cover = thumbs.get(worker, p.banner, frame, p.direct, true)) {
        gfx::image(g, cover->tex, 96, 0, Thumbs::bannerWidth, Thumbs::bannerHeight);
        gfx::hgrad(g, 96, 0, 780, Thumbs::bannerHeight, {0,0,0,0.55f}, {0,0,0,0});
        gfx::vgrad(g, 96, 0, Thumbs::bannerWidth, Thumbs::bannerHeight, {0,0,0,0.10f}, ui::BG);
      }
    }
    if (p.music && !home) gfx::hgrad(g, 96, 0, 1184, 224, rgb(0x32161f), ui::BG);
    float tx = 136;
    if (!home && !p.image.empty()) { artwork(g, thumbs, worker, p.image, frame, tx, p.music ? 46 : 28, p.music ? 86 : 72, p.music ? 86 : 72, true, p.kind == "channel" || p.kind == "artist"); tx += p.music ? 110 : 96; }

    int titleFont = p.music && !p.musicHome() ? ui::F_HERO : ui::F_BIG;
    gfx::textBox(g, titleFont, p.displayTitle.empty() ? tr(titleKey(p)) : p.displayTitle, tx, p.music && !home ? 42 : 28, home ? (ui::narrow ? 150 : 480) : ui::W-tx-64, ui::TEXT);
    if (home && !p.musicLabel.empty()) {
      // 7.1.4: en 4:3 va a la derecha del título; si el título es largo (página de un chip), debajo de él
      const bool below = ui::narrow && tx + gfx::textWidth(g, titleFont, p.displayTitle.empty() ? tr(titleKey(p)) : p.displayTitle) + 24 > 300;
      const float lx = ui::narrow && !below ? 300 : tx, ly = !ui::narrow ? 69 : below ? 28 + g.fonts[titleFont].lineH : 32;
      gfx::textBox(g, ui::F_TINY, p.musicLabel, lx, ly, ui::W-lx-64, ui::MUTED);
    }
    if (!home) gfx::text(g, ui::F_CHAN, p.displaySub, tx, p.music ? 103 : 82, ui::MUTED);
    if (!home && p.kind == "channel" && p.verified) {
      // Insignia de verificado: círculo con una marca, centrado en la altura de las mayúsculas del nombre.
      const auto& f = g.fonts[(size_t)titleFont];
      float d = std::max(14.f, 2 * std::round(f.size * .35f)), shown = gfx::textWidth(g, titleFont, p.displayTitle);
      float bx = std::round(tx + shown + 12), by = std::round(28 + f.ascent - f.size * .36f - d / 2), w = std::max(1.8f, d * .14f);
      gfx::rect(g, bx, by, d, d, ui::MUTED, d / 2);
      gfx::strokeSegment(g, bx + d * .28f, by + d * .52f, bx + d * .44f, by + d * .67f, w, ui::BG);
      gfx::strokeSegment(g, bx + d * .44f, by + d * .67f, bx + d * .73f, by + d * .35f, w, ui::BG);
    }
    if (!home && !p.displayDesc.empty()) gfx::text(g, ui::F_SMALL, p.displayDesc, tx, 82 + g.fonts[ui::F_CHAN].lineH + 4, rgb(0xa1a1aa));
    // La descripción empuja las pestañas y la cuadrícula hacia abajo (crece con el texto grande).
    const float descShift = !home && !p.displayDesc.empty() ? std::max(0.f, 82 + g.fonts[ui::F_CHAN].lineH + 4 + g.fonts[ui::F_SMALL].lineH + 10 - 120) : 0.f;
    bool channel = p.kind == "channel", playlist = p.kind == "playlist" || p.kind == "album" || p.kind == "music_playlist" || p.kind == "music_recent" || p.kind == "later" || p.kind == "radio";
    if (channel || playlist) {
      bool f = contentFocus && p.zone == 0;
      gfx::rect(g, ui::W-316, p.music ? 64 : 32, 252, 54, f ? ui::TEXT : ui::SURFACE2, 27);
      gfx::text(g, ui::F_KEY, tr(channel ? p.subscribed ? K::Subscribed : K::Subscribe : K::PlayAll), ui::W-190, p.music ? 80 : 48, f ? ui::INK : ui::TEXT, 1);
    }
    if (p.kind=="search") {
      float hx=hint(g,136,126,"LB",XG,tr(K::SearchFilters));
      for (size_t row=0;row<p.filterLines.size();++row) gfx::textBox(g,ui::F_CHAN,p.filterLines[row],hx,122+row*30,ui::W-hx-64,ui::A2);
    }
    bool tabs = channel || p.kind == "music" || p.kind == "music_search";
    if (tabs) {
      const K channelTabs[] = {K::Videos,K::ChannelShorts,K::ChannelLive,K::Playlists};
      const K musicTabs[] = {K::Home,K::MusicExplore,K::Library,K::Search};
      const K searchTabs[] = {K::AllResults,K::Videos,K::Channel};
      const K songTabs[] = {K::AllResults,K::Songs,K::Albums,K::Artists,K::Videos,K::MusicFeatured};
      float x = home && !ui::narrow ? 650 : 136;
      float tabY = home ? (ui::narrow ? 88 : 32) : p.music ? 166 : 120 + descShift;
      if (p.kind == "music" || p.kind == "music_search")
        musicTabStrip(g, tabPill, p, contentFocus, lang, p.kind == "music" ? musicTabs : songTabs, p.kind == "music" ? 4 : 6, x, tabY, ui::W - 48);
      else for (int i = 0; i < (channel ? 4 : 3); i++) {
        K key = channel ? channelTabs[i] : searchTabs[i];
        float w = gfx::textWidth(g, ui::F_KEY, tr(key)) + 40;
        bool active = i == p.tabSel, focus = contentFocus && active && p.zone == 1;
        gfx::rect(g, x, tabY, w, 42, focus ? ui::TEXT : active ? ui::SURFACE2 : ui::BG, 23);
        gfx::text(g, ui::F_KEY, tr(key), x + w / 2, tabY + 11, focus ? ui::INK : ui::TEXT, 1);
        if (active && !focus) gfx::hgrad(g, x + 20, tabY + 43, w - 40, 3, ui::A1, ui::A2, 1.5f);
        x += w + 14;
      }
    }
    float top = p.kind == "library" ? 120 : p.kind=="search" ? 210 : p.music ? 246 : 178;
    top += descShift;
    if (channel && p.sortable && (p.tab == "videos" || p.tab == "live")) {
      // Orden: Más recientes, Populares, Más antiguos (LB/RB).
      const K sorts[3] = {K::SortRecent, K::SortPopular, K::SortOldest};
      float cx = 136, ch = std::max(34.f, g.fonts[ui::F_SMALL].lineH + 12);
      for (int i = 0; i < 3; ++i) {
        float w = gfx::textWidth(g, ui::F_SMALL, tr(sorts[i])) + 32; bool on = i == p.sort;
        gfx::rect(g, cx, top - 4, w, ch, on ? ui::TEXT : ui::SURFACE2, ch / 2);
        gfx::text(g, ui::F_SMALL, tr(sorts[i]), cx + w / 2, top - 4 + (ch - g.fonts[ui::F_SMALL].lineH) / 2, on ? ui::INK : ui::TEXT, 1);
        cx += w + 10;
      }
      float lbw = buttonGlyph(g, cx + 10, top - 4 + (ch - 24) / 2, "LB", XG);
      hint(g, cx + 14 + lbw, top - 4 + (ch - 24) / 2, "RB", XG, tr(K::SortOrder));
      top += ch + 14;
    }
    if (p.kind == "subscriptions" && !p.channels.empty()) {
      int channelCount=ui::narrow ? 4 : ui::large ? 5 : 7;
      int first = std::max(0, p.channelSel-channelCount+1);
      for (int c = first; c < std::min(first+channelCount, (int)p.channels.size()); c++) {
        float x = 136 + (c - first) * 154; const auto& item = p.channels[(size_t)c];
        bool f = contentFocus && p.zone == 2 && c == p.channelSel;
        if (f) gfx::rect(g, x - 5, 166 - 5, 106, 106, ui::TEXT, 53);
        artwork(g, thumbs, worker, item.image, frame, x, 166, 96, 96, true, true);
        gfx::text(g, ui::F_CHAN, item.byline, x, 276, f ? ui::TEXT : ui::MUTED);
      }
      top = 342;
    }
    int cols=ui::columns(4); float cw=std::floor((ui::W-200-(cols-1)*24)/cols), art=p.music ? std::min(cw,246.f) : cw, h=p.music ? art : cw*9/16, rowH=h+(p.kind=="library" ? 28 : ui::large ? 114 : 100);
    p.grid(cols,hideShorts);
    float shortW=std::min(cw*.5f,112.f), shortH=shortW*16/9, shortHeading=std::max(30.f,g.fonts[ui::F_KEY].lineH+8), shortRowH=shortHeading+shortH+(ui::large ? 124 : 100);
    const float groupH = g.fonts[ui::F_KEY].lineH + 14;  // título do dia no Histórico
    auto rowHeight = [&](const ItemGrid::GridRow& r) { return (r.shorts ? shortRowH : rowH) + (r.heading.empty() ? 0.f : groupH); };
    float want = 0;
    if (p.zone == 3) for (int row=0; row<p.gridRow(); ++row) want += rowHeight(p.rows[row]);
    p.scroll += (want - p.scroll) * ui::ease(0.24f);
    if (home) {
      auto chipShelf = [&](int row) { return !p.items.empty() && p.items[(size_t)p.shelves[(size_t)row].first].pill(); };
      const bool topChips = !p.shelves.empty() && chipShelf(0) && p.items[(size_t)p.shelves[0].first].section == "chips";
      const float card = musicCardSize(g), gapX = 24, titleH = g.fonts[ui::F_SMALL].lineH + 2, bylineH = g.fonts[ui::F_TINY].lineH + 2, pillH = ui::large ? 46 : 38;
      const float head = std::max(30.f, std::ceil(g.fonts[ui::F_KEY].lineH) + 8);
      const float cardRow = head + card + 4 + titleH + bylineH + 14, pillRow = head + pillH + 18, bottom = 646, availW = ui::W - 136 - 48;
      // fila de píldoras (chips de ánimo, botones de Explorar): se desplaza para mantener la elegida a la vista
      auto drawPills = [&](int row, float y) {
        const auto& shelf = p.shelves[(size_t)row];
        const bool rowFocus = contentFocus && p.zone == 3 && p.shelf == row;
        const int sel = (rowFocus ? p.sel : shelf.selected) - shelf.first;
        slidePillRow(g, chipPills[row], p.id + "/" + std::to_string(row), shelf.end - shelf.first, sel, rowFocus, false, 136, y, pillH, availW, ui::F_SMALL, 34,
                     [&](int c) { return gfx::ellipsize(g, ui::F_SMALL, p.items[(size_t)(shelf.first + c)].title, 220); },
                     [&](int c) { return p.items[(size_t)(shelf.first + c)].id == p.id; });
      };
      float top0 = ui::narrow ? 150 : 96;
      if (topChips) { drawPills(0, top0 - 4); top0 += pillH + 30; }
      if (bandHere(p)) {  // franja del regalo de bienvenida; entra deslizando junto con la página
        const float eb = ui::fxOff() ? 1.f : std::clamp(float(now - pageAt) / 380.f, 0.f, 1.f), ebs = eb * eb * (3 - 2 * eb);
        gfx::Shift bandIn(g, 0, (1 - ebs) * 24, ebs);
        guestBand(g, 136, top0 - 6, availW, contentFocus && p.zone == 4);
        top0 += guestBandH + 22;
      }
      const int base = topChips ? 1 : 0, count = (int)p.shelves.size();
      const float rowPitch = std::max(60.f, 10 + g.fonts[ui::F_SMALL].lineH + 2 * g.fonts[ui::F_TINY].lineH), wideH = std::max(76.f, 20 + g.fonts[ui::F_SMALL].lineH + 2 * g.fonts[ui::F_TINY].lineH);
      const float rowsRow = head + 2 * rowPitch + 14, wideRow = head + wideH + 18;
      auto members = [&](int row) { const auto& s = p.shelves[(size_t)row]; for (int i = s.first; i < s.end; i++) if (p.items[(size_t)i].members != yt::Membership::None) return true; return false; };
      const float tileH = ui::large ? 60 : 54, bigH = ui::large ? 116 : 104;
      auto heightOf = [&](int row) { auto st = musicShelfStyle(p, row);
        if (st == SHELF_TILES) return (p.shelves[(size_t)row].title.empty() ? 0.f : head) + tileH + 12;
        if (st == SHELF_BIG) return head + bigH + 20;
        return st == SHELF_PILLS ? pillRow : st == SHELF_ROWS ? rowsRow : st == SHELF_WIDE ? wideRow : cardRow + (members(row) ? g.fonts[ui::F_TINY].lineH : 0); };
      int firstShelf = std::clamp(p.shelf, base, std::max(base, count - 1));
      float usedH = count > base ? heightOf(firstShelf) : 0;
      while (firstShelf - 1 >= base && usedH + heightOf(firstShelf - 1) <= bottom - top0) { --firstShelf; usedH += heightOf(firstShelf); }
      const int columns = std::max(2, (int)((availW + gapX) / (card + gapX)));
      float y = top0;
      if (&p != animPage || p.id != animId) { animPage = &p; animId = p.id; pageAt = now; animFirst = -1; shelfScroll.clear(); chipPills.clear(); ring[0] = -1; }
      if (contentFocus && p.zone == 3) drawRing(g, top0 - 10, 646); else { ringSeen = false; ring[0] = -1; }
      if (animFirst >= 0 && firstShelf != animFirst) { shelfAt = now; shelfDir = firstShelf > animFirst ? 1 : -1; }
      animFirst = firstShelf;
      auto anim = [&](uint64_t at, float delay, float len) {
        if (ui::fxOff() || !at) return 1.f;
        float x = std::clamp((float(now - at) - delay) / len, 0.f, 1.f); return x * x * (3 - 2 * x);
      };
      const float travel = ui::reduced() ? .4f : 1.f, eShelf = anim(shelfAt, 0, 300);
      // 7.1.2: el estante que no cabe entero también se dibuja: asoma abajo y se desvanece antes de las pistas
      for (int row = firstShelf; row < count && (y + heightOf(row) <= bottom + 40 || y + head + 24 < bottom); row++) {
        const auto& shelf = p.shelves[(size_t)row];
        const float er = anim(pageAt, (row - firstShelf) * 70.f, 380);
        gfx::Shift shelfIn(g, 0, ((1 - er) * 30 + shelfDir * (1 - eShelf) * 70) * travel, er * (.35f + .65f * eShelf));
        gfx::text(g, ui::F_KEY, shelf.title, 136, y, ui::TEXT);
        const MusicShelfStyle style = musicShelfStyle(p, row);
        if (style == SHELF_PILLS) { drawPills(row, y + head); y += pillRow; continue; }
        if (style == SHELF_TILES || style == SHELF_BIG) {  // 7.1.4: tarjetas de color de "Para ti ahora" y mosaicos con franja de color
          const bool big = style == SHELF_BIG; const int cols = tileColumns(big);
          const float gap = big ? 16 : 12, w = std::floor((availW - (cols - 1) * gap) / cols), th = big ? bigH : tileH;
          const float yy = y + (shelf.title.empty() ? 0 : head);
          static const uint32_t spare[] = {0xff6a3d, 0x5ec8e5, 0x7c6cff, 0xe84fd0, 0x2fd38a, 0xf0a43a, 0xff3b5c, 0x3a4fb8};
          for (int i = shelf.first; i < shelf.end; i++) {
            const auto& item = p.items[(size_t)i]; const float x = 136 + (i - shelf.first) * (w + gap);
            const bool f = contentFocus && p.zone == 3 && i == p.sel;
            const Color c = rgb(item.duration > 0 ? (uint32_t)item.duration : spare[(size_t)(i - shelf.first) % 8]);
            if (f) ringTarget(x + g.shiftX, yy + g.shiftY, w, th, big ? 14 : 10);
            if (big) {
              gfx::vgrad(g, x, yy, w, th, Color{c.r * .72f, c.g * .72f, c.b * .72f, 1}, Color{c.r * .28f, c.g * .28f, c.b * .28f, 1}, 14);  // oscuro abajo: el texto blanco se lee
              const float subH = g.fonts[ui::F_TINY].lineH, ty = yy + th - 14 - subH - g.fonts[ui::F_H2].lineH;
              gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, item.title, w - 32), x + 16, ty, ui::TEXT);
              gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, item.channel, w - 32), x + 16, ty + g.fonts[ui::F_H2].lineH, Color{1, 1, 1, .85f});
            } else {
              gfx::rect(g, x, yy, w, th, f ? ui::SURFACE2 : ui::SURFACE, 10);
              gfx::rect(g, x + 10, yy + 12, 5, th - 24, c, 2.5f);
              gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, item.title, w - 40), x + 26, yy + (th - g.fonts[ui::F_SMALL].lineH) / 2, ui::TEXT);
            }
          }
          y += heightOf(row); continue;
        }
        if (style == SHELF_ROWS) {  // 2 filas x 3 columnas (2 en 4:3): miniatura 52, título, artista y la línea de miembros
          const int cols = ui::narrow ? 2 : 3; const float colW = availW / cols, thumb = 52;
          int rel = shelf.selected - shelf.first, firstCol = std::max(0, rel / 2 - cols + 1);
          for (int c = 0; c < cols; c++) for (int r = 0; r < 2; r++) {
            int i = shelf.first + (firstCol + c) * 2 + r; if (i >= shelf.end) continue;
            const auto& item = p.items[(size_t)i]; float x = 136 + c * colW, yy = y + head + r * rowPitch, tx = x + thumb + 12, tw = colW - thumb - 28;
            bool f = contentFocus && p.zone == 3 && i == p.sel;
            if (f) { ringTarget(x - 2 + g.shiftX, yy - 2 + g.shiftY, colW - 16, rowPitch - 8, 12); gfx::rect(g, x - 2, yy - 2, colW - 16, rowPitch - 8, ui::SURFACE2, 12); }
            artwork(g, thumbs, worker, item.image, frame, x, yy, thumb, thumb, true);
            float ty = yy + 2;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, item.title, tw), tx, ty, ui::TEXT); ty += g.fonts[ui::F_SMALL].lineH;
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, item.channel, tw), tx, ty, ui::MUTED); ty += g.fonts[ui::F_TINY].lineH;
            memberLine(g, item.members, lang, tx, ty, tw);
          }
          y += rowsRow; continue;
        }
        if (style == SHELF_WIDE) {  // tarjetas anchas: miniatura 56, título, subtítulo y la línea de miembros
          const float w = ui::narrow ? 240 : 250; const int cols = std::max(1, (int)((availW + 18) / (w + 18)));
          int first = std::max(shelf.first, shelf.selected - cols + 1);
          for (int i = first; i < std::min(shelf.end, first + cols); i++) {
            const auto& item = p.items[(size_t)i]; float x = 136 + (i - first) * (w + 18), yy = y + head, tx = x + 78, tw = w - 56 - 34;
            bool f = contentFocus && p.zone == 3 && i == p.sel;
            if (f) ringTarget(x + g.shiftX, yy + g.shiftY, w, wideH, 12);
            gfx::rect(g, x, yy, w, wideH, ui::SURFACE, 12);
            artwork(g, thumbs, worker, item.image, frame, x + 10, yy + 10, 56, 56, true);
            float ty = yy + 8;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, item.title, tw), tx, ty, ui::TEXT); ty += g.fonts[ui::F_SMALL].lineH;
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, item.channel, tw), tx, ty, ui::MUTED); ty += g.fonts[ui::F_TINY].lineH;
            memberLine(g, item.members, lang, tx, ty, tw);
          }
          y += wideRow; continue;
        }
        int first = std::max(shelf.first, shelf.selected-columns+1);
        // a fila corre de lado até mostrar a tarjeta escolhida (em colunas, com fração); as que saem pelas bordas esmaecem
        auto it = shelfScroll.find(row);
        if (it == shelfScroll.end() || ui::fxOff()) it = shelfScroll.insert_or_assign(row, float(first)).first;
        else { it->second += (float(first) - it->second) * ui::ease(.25f); if (std::abs(it->second - first) < .002f) it->second = float(first); }
        const float sf = it->second; const float step = card + gapX, rightEdge = 136 + availW;
        for (int i = std::max(shelf.first, (int)std::floor(sf) - 1); i < std::min(shelf.end, (int)std::ceil(sf) + columns + 1); i++) {
          const auto& item = p.items[(size_t)i]; float x = 136 + (i - sf) * step;
          const float out = std::max((136 - x) / 90.f, (x + card - rightEdge) / 90.f);  // some em 90 px: não invade o menu lateral
          if (out >= 1) continue;
          gfx::Shift edgeFade(g, 0, 0, out > 0 ? 1 - out : 1.f);
          bool f = contentFocus && p.zone == 3 && i == p.sel;
          if (f) ringTarget(x + g.shiftX, y + head + g.shiftY, card, card, item.type == "artist" ? card / 2 : 12);
          artwork(g, thumbs, worker, item.image, frame, x, y + head, card, card, true, item.type == "artist");
          gfx::textBox(g, ui::F_SMALL, item.titleLines.empty() ? item.title : item.titleLines[0], x, y + head + card + 4, card + gapX - 6, ui::TEXT);
          gfx::textBox(g, ui::F_TINY, item.byline, x, y + head + card + 4 + titleH, card + gapX - 6, ui::MUTED);
          memberLine(g, item.members, lang, x, y + head + card + 4 + titleH + bylineH, card);
        }
        y += heightOf(row);
      }
      if (y > bottom + 40) gfx::vgrad(g, 96, bottom - 64, ui::W - 96, 64, ui::alpha(ui::BG, 0), ui::BG);
    } else {
    if (contentFocus && p.zone == 3) drawRing(g, top - 10, 646); else { ringSeen = false; ring[0] = -1; }
    float rowY = top-p.scroll;
    for (const auto& row : p.rows) {
      float y=rowY, artW=row.shorts ? shortW : art, artH=row.shorts ? shortH : h;
      rowY += rowHeight(row);
      if (y < top-2 || y >= 646) continue;
      if (!row.heading.empty()) {
        if (y+g.fonts[ui::F_KEY].lineH <= 646) gfx::textBox(g,ui::F_KEY,gfx::ellipsize(g,ui::F_KEY,row.heading,ui::W-200),136,y,ui::W-200,ui::TEXT);
        y += groupH;
      }
      if (p.kind == "library" && !row.shorts && y+h > 656) continue;
      int first=0, visible=(int)row.items.size();
      if (row.shorts) {
        if (y+g.fonts[ui::F_KEY].lineH <= 646) gfx::text(g,ui::F_KEY,tr(K::ChannelShorts),136,y,ui::TEXT);
        y+=shortHeading;
        visible=std::max(1,(int)((ui::W-200+24)/(shortW+24)));
        int selected=p.gridRow()>=0 && p.rows[p.gridRow()].shorts ? p.gridPosition() : p.shortColumn;
        first=std::clamp(selected-visible+1,0,std::max(0,(int)row.items.size()-visible));
      }
      for (int col=first; col<std::min((int)row.items.size(),first+visible); ++col) {
      int i=row.items[col];
      const auto& item = p.items[i];
      float x = 136 + (col-first) * ((row.shorts ? shortW : cw) + 24);
      bool f = contentFocus && p.zone == 3 && (int)i == p.sel;
      if (f) ringTarget(x, y, artW, artH, row.shorts ? 8 : 12);  // o anel corre até aqui (desenhado antes da grade)
      artwork(g, thumbs, worker, item.image, frame, x, y, artW, artH, p.music || item.type == "channel" || item.type == "artist", item.type == "channel" || item.type == "artist", p.direct, row.shorts, 646);
      if (y+7+(ui::large ? std::max(36.f,g.fonts[ui::F_TINY].size+8) : 20) <= 646) memberBadge(g, item.members, lang, x + 7, y + 7);
      const auto* saved=local && (!signedIn || p.kind=="local_later" || p.kind=="local_history")?local::Library::find(local->history,item.id):nullptr;
      double pos=saved?saved->position:0,duration=saved?saved->duration:item.duration;
      if(item.type=="video" && pos>0 && duration>0 && y+artH <= 646){gfx::rect(g,x+4,y+artH-6,artW-8,4,ui::SURFACE2,2);gfx::rect(g,x+4,y+artH-6,(artW-8)*float(std::clamp(pos/duration,0.0,1.0)),4,ui::A1,2);}
      if (p.kind == "library" && !row.shorts) {
        gfx::vgrad(g, x, y, art, h, {0,0,0,0}, {0,0,0,0.94f}, 12);
        float labelY = y + h - 12 - 27 * item.titleLines.size();
        for (const auto& line : item.titleLines) { gfx::textBox(g, ui::F_KEY, line, x + 12, labelY, art-24, ui::TEXT); labelY += 27; }
        continue;
      }
      if (item.image.empty()) {
        K k = item.type == "history" ? K::History : item.type == "later" ? K::WatchLater : item.type == "mixes" ? K::Mixes : item.type == "uploads" ? K::YourVideos : K::Playlists;
        if (y+h/2-12+g.fonts[ui::F_H2].lineH <= 646) gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(k), art - 32), x + 16, y + h / 2 - 12, ui::MUTED);
      }
      float ty = y + artH + 16, textW=row.shorts ? shortW : cw;
      int titleFont=row.shorts ? ui::F_SMALL : ui::F_KEY, bylineFont=row.shorts ? ui::F_TINY : ui::F_CHAN;
      for (const auto& line : item.titleLines) {
        if (ty+g.fonts[titleFont].lineH <= 646) gfx::textBox(g, titleFont, line, x, ty, textW, ui::TEXT);
        ty += ui::large ? 34 : 27;
      }
      if (ty+4+g.fonts[bylineFont].lineH <= 646) gfx::textBox(g, bylineFont, item.byline, x, ty + 4, textW, ui::MUTED);
      }
    }
    }
    if ((home ? p.items.empty() : p.rows.empty()) && !p.loading && !p.more) {
      std::string msg = !p.error.empty() ? p.error : tr(channel && p.tab == "live" ? K::NoLive : p.kind == "uploads" ? K::NoUploads : K::Empty);
      float y = top + 42;
      for (const auto& line : gfx::wrap(g, ui::F_H2, msg, ui::W-200, 3)) { gfx::textBox(g, ui::F_H2, line, 136, y, ui::W-200, ui::MUTED); y += 34; }
    }
    gfx::rect(g, 96, 646, ui::W-96, 74, ui::BG);
    if (p.loading) { spinner(g, ui::W-64, 146, 12, now / 1000.0); gfx::text(g, ui::F_CHAN, tr(p.offset ? K::MoreLoading : K::Loading), ui::W-324, 130, ui::MUTED); }
    float hx = hint(g, 136, 676, "A", XA, tr(p.zone == 0 ? channel ? p.subscribed ? K::Subscribed : K::Subscribe : playlist ? K::PlayAll : K::Open : K::Open));
    hx = hint(g, hx, 676, "B", XB, tr(K::Back));
    bool videoMenu=p.zone == 3 && (home ? !p.items.empty() : !p.rows.empty()) && p.sel < (int)p.items.size() && p.items[(size_t)p.sel].type == "video";
    // Reserva a dica de salvar no rodapé curto; X/Y continuam disponíveis.
    if (!videoMenu || (!ui::narrow && !ui::large)) {
      hx = hint(g, hx, 676, "X", XX, tr(K::Refresh));
      hx = hint(g, hx, 676, "Y", XY, tr(bandGuest && p.zone == 4 && bandHere(p) ? K::ProgSignInBtn : K::Search));
    }
    if (videoMenu) hint(g, hx, 676, "Menu", XG, tr(K::MoreOptions));
  }
  void drawMenu(gfx::Gfx& g, i18n::Lang lang) {
    auto tr = [&](K k) { return i18n::get(lang, k); };
    gfx::rect(g, 0, 0, ui::W, 720, {0,0,0,0.8f});
    float left=(ui::W-740)/2;
    gfx::rect(g, left, 150, 740, 480, ui::SURFACE, 28);
    gfx::text(g, ui::F_BIG, tr(K::CardMenu), left+38, 180, ui::TEXT);
    gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, menuItem.title, 662), left+38, 235, ui::TEXT);
    gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, menuItem.channel + " · " + fmtTime(menuItem.duration), 662), left+38, 272, ui::MUTED);
    const K keys[] = {K::GoChannel, !signedIn ? (local && local->contains(menuItem.id) ? K::RemoveLocalLater : K::LocalLater) : K::WatchLater, K::Radio, local && local->contains(menuItem.id) ? K::RemoveLocalLater : K::LocalLater};
    int rows = (signedIn ? 4 : 3) + 1;  // a última é a descarga
    for (int i = 0; i < rows; i++) {
      float ry = 312 + i * 53;
      gfx::rect(g, left+34, ry, 672, 45, i == menuSel ? ui::TEXT : ui::SURFACE2, 15);
      std::string label = i == rows - 1 ? menuDownload : std::string(tr(keys[i]));
      gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, label, 630), left+58, ry + (45 - g.fonts[ui::F_KEY].size) / 2 - 1, i == menuSel ? ui::INK : ui::TEXT);
    }
    float hx = hint(g, left+38, 584, "A", XA, tr(K::Open)); hint(g, hx, 584, "B", XB, tr(K::Back));
  }
};
