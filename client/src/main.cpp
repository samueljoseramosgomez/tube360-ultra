// Tube360: YouTube nativo no Xbox 360 (BadUpdate), servido pelo notebook (server/, docs/PROTOCOL.md).
// Um código só: no Fedora (janela do SDL, teclado ou controle) e no 360 (vulkan4xenon + SDL-xenon).
// Interface de TV: menu lateral, categorias, grade e configurações, com a cor do vídeo em foco no ambiente.
#include <SDL3/SDL.h>

#include <algorithm>
#include <climits>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <initializer_list>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#undef STB_TRUETYPE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
#undef PL_MPEG_IMPLEMENTATION

#include "gfx.hpp"
#include "startup.hpp"
#include "boot_log.h"
#include "connection_error.hpp"
#include "seek_hold.hpp"
#include "gfx_video_memory.hpp"
#include "net.hpp"
#include "player.hpp"
#include "music_player.hpp"
#include "player_ui.hpp"
#include "intro.hpp"
#include <ctime>
#include <functional>
#include "player_extras.hpp"
#include "downloads.hpp"
#include "disk_cache.hpp"
#include "prefetch.hpp"
#include "sponsorblock_worker.hpp"
#include "player_text.hpp"
#include "captions.hpp"
#include "seek_preview.hpp"
#include "year_stats.hpp"
#include "pad_image.hpp"
#include "settings.hpp"
#include "audio_track_label.hpp"
#include "account.hpp"
#include "progress.hpp"
#include "local_library.hpp"
#include "yt/console_account.hpp"
#include "sleep.hpp"
#include "icons.hpp"
#include "cast/receiver.hpp"
#include "ui_sound.hpp"
#include "phone_search.hpp"
#include "haptics.hpp"
#include "qr.hpp"
#include "android_icons.hpp"
#ifdef TUBE360_F33_BENCH
#include "../../bench/1080p/playback_probe.hpp"
#endif
#ifdef TUBE360_F40_BENCH
#include "../../bench/1080p-app/playback_probe.hpp"
#endif

#include "guide_watch.hpp"
#ifdef __XSDK__
#include "xsdk/net.h"
#include "xsdk/xam.h"
extern "C" int tube360_display_kernel;
#include "xsdk/xam.h"  // xsdk_launch: "Reiniciar ahora" relança default.xex
extern "C" void install_player_fault_handler();
// XAM começa com recepção de 16 KB por socket; 63 KB segura o fluxo de vídeo com folga (xsdk/net.h).
extern "C" const XsdkNetworkLimits xsdk_network_limits = {32, 8, 63, 16};
#endif

using gfx::Color;
using gfx::rgb;
using K = i18n::Key;

// ---------------------------------------------------------------- tema
namespace ui {
const Color BG = rgb(0x0b0b0e), SURFACE = rgb(0x18181d), SURFACE2 = rgb(0x24242b), TEXT = rgb(0xf5f5f7),
            MUTED = rgb(0xa1a1aa), FAINT = rgb(0x6b6b74), INK = rgb(0x0b0b0e);
inline Color A1 = rgb(0xff0f3c), A2 = rgb(0xff5a52);  // destaque: muda com Progreso → Objetos → Color de la app
enum { F_BODY, F_SMALL, F_CARD, F_H2, F_LOGO, F_BIG, F_KEY, F_TINY, F_HERO, F_CHAN, F_LOGOL, F_CODE, F_VIDEO_TITLE, F_META, F_DETAIL, F_CLOCK, F_BADGE };
inline float W = 1280;
constexpr float H = 720, RAIL = 96, X0 = 136;
inline bool large = false, narrow = false;
// Animações por tempo real: dt60 = quadros de 60 Hz decorridos desde o quadro anterior.
// A 60 fps vale 1 e tudo fica como antes; a 280 fps (PC) vale ~0,21 e a animação dura o mesmo.
inline float dt60 = 1;
// Configurações → Animações: 0 completas, 1 reduzidas, 2 desligadas. fxAuto liga o modo reduzido sozinho com vídeo
// tocando ou quadros lentos (o H.264 é decodificado na CPU do console).
inline int fxSetting = 1;
inline bool fxAuto = false;
// 0 completas (sempre, mesmo com vídeo), 1 automáticas (reduz com vídeo tocando ou quadros lentos), 2 reduzidas, 3 desligadas.
inline bool reduced() { return fxSetting >= 2 || (fxSetting == 1 && fxAuto); }  // sem brilho, estrelas, partículas
inline bool fxOff() { return fxSetting >= 3; }                                  // tudo vai direto ao destino
inline float ease(float k) { return fxOff() ? 1.f : 1 - std::pow(1 - k, dt60); }  // fator de aproximação por quadro
inline uint64_t cardPressAt = 0, cardNow = 0;
inline uint64_t frameStartNs = 0;  // começo do quadro (monitor: trabalho da interface)  // pulso do seletor de cartões ao apertar A
inline bool rgbSelector = true;  // Configurações → Estilo do seletor
inline int playerBar = 0;        // Configurações → Estilo da barra do player (barstyle::)
inline int androidColor = 0;     // Configurações → Cor da barra Android (barstyle::PINK..RAINBOW)
inline int columns(int preferred) { return narrow ? 2 : large ? std::min(3,preferred) : preferred; }
inline Color alpha(Color c, float a) { return {c.r, c.g, c.b, c.a * a}; }
inline Color mix(Color a, Color b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }
}  // namespace ui

struct ItemGrid {
  struct GridRow { std::vector<int> items; bool shorts = false; std::string heading; };  // heading: título do grupo (Histórico por dia), só na 1ª fileira do grupo
  std::vector<GridRow> rows;
  std::vector<int> itemRows;
  int gridSize = -1, gridCols = 0, gridColumn = 0, shortColumn = 0;
  bool gridHide = false, gridGrouped = false;
  int wideItem = -1, gridWide = -1;  // item que ocupa 2 colunas (só no começo de uma fileira); gridColumn guarda a coluna na tela
  bool hasWide(int row) const { return gridCols >= 2 && row >= 0 && row < (int)rows.size() && !rows[row].shorts && !rows[row].items.empty() && rows[row].items[0] == wideItem; }
  int visualCol(int row, int pos) const { return pos + (hasWide(row) && pos > 0 ? 1 : 0); }
  int posForCol(int row, int col) const { return hasWide(row) ? (col <= 1 ? 0 : col - 1) : col; }
  template<class Item> void build(const std::vector<Item>& items, int& sel, int cols, bool hide, bool grouped = false) {
    if (gridSize != (int)items.size() || gridCols != cols || gridHide != hide || gridGrouped != grouped || gridWide != wideItem) {
      gridSize = (int)items.size(); gridCols = cols; gridHide = hide; gridGrouped = grouped; gridWide = wideItem;
      rows.clear(); itemRows.assign(items.size(), -1);
      int shortRow = -1;
      for (int i = 0; i < gridSize; ++i) {
        if (items[i].shortForm) {
          if (hide) continue;
          if (shortRow < 0) { shortRow = (int)rows.size(); rows.push_back({{},true}); }
          rows[shortRow].items.push_back(i); itemRows[i] = shortRow;
        } else {
          bool newGroup = false;
          if constexpr (requires { items[i].section; }) newGroup = grouped && !items[i].section.empty() && (i == 0 || items[i].section != items[i-1].section);
          const bool wide = i == wideItem && cols >= 2 && (rows.empty() || rows.back().shorts || (int)rows.back().items.size() == cols);
          const int used = rows.empty() || rows.back().shorts ? 0 : (int)rows.back().items.size() + (hasWide((int)rows.size() - 1) ? 1 : 0);
          if (rows.empty() || rows.back().shorts || used >= cols || newGroup || wide) {
            rows.push_back({});
            if constexpr (requires { items[i].section; }) if (grouped && (newGroup || rows.size() == 1)) rows.back().heading = items[i].section;
          }
          rows.back().items.push_back(i); itemRows[i] = (int)rows.size()-1;
        }
      }
    }
    if (rows.empty()) { sel = 0; return; }
    if (sel < 0 || sel >= gridSize || itemRows[sel] < 0) {
      int next = std::clamp(sel, 0, std::max(0, gridSize-1));
      while (next < gridSize && itemRows[next] < 0) ++next;
      if (next == gridSize) { next = gridSize-1; while (next >= 0 && itemRows[next] < 0) --next; }
      sel = next;
    }
  }
  int gridRow(int sel) const { return sel >= 0 && sel < (int)itemRows.size() ? itemRows[sel] : -1; }
  int gridPosition(int sel) const {
    int row = gridRow(sel); if (row < 0) return 0;
    const auto& indices = rows[row].items;
    return (int)(std::find(indices.begin(),indices.end(),sel)-indices.begin());
  }
  bool moveGrid(int& sel, int horizontal, int vertical) {
    int row = gridRow(sel); if (row < 0) return false;
    int col = gridPosition(sel);
    if (horizontal) {
      col = std::clamp(col+horizontal,0,(int)rows[row].items.size()-1);
      sel = rows[row].items[col];
      if (rows[row].shorts) shortColumn = col; else gridColumn = visualCol(row,col);
    }
    if (vertical) {
      if (!rows[row].shorts && !(hasWide(row) && col == 0 && gridColumn <= 1)) gridColumn = visualCol(row,col);
      int next = row+vertical;
      if (next < 0 || next >= (int)rows.size()) return false;
      int column = rows[next].shorts ? shortColumn : posForCol(next,gridColumn);
      sel = rows[next].items[std::clamp(column,0,(int)rows[next].items.size()-1)];
    }
    return true;
  }
};

struct Video { std::string id, channel, views, title; int dur = -1; double pos = 0; yt::Membership members = yt::Membership::None; bool shortForm = false; };
struct Feed { std::string title; std::vector<Video> items; bool loading = false; K error = K::None; std::string errorDetail; bool more = true, loadingMore = false, direct = false; ItemGrid layout; };
struct Shelf { std::string title, query; Feed feed; int sel = 0; std::string kind = "search"; uint64_t stamp = 0; };

static std::string fmtTime(double s) {
  if (s < 0) s = 0;
  int t = (int)s, h = t / 3600, m = (t / 60) % 60, sec = t % 60;
  char b[32];
  if (h) std::snprintf(b, sizeof(b), "%d:%02d:%02d", h, m, sec); else std::snprintf(b, sizeof(b), "%d:%02d", m, sec);
  return b;
}

static void memberBadge(gfx::Gfx& g, yt::Membership members, i18n::Lang lang, float x, float y) {
  if (members == yt::Membership::None) return;
  bool access = members == yt::Membership::Accessible;
  const char* label = i18n::get(lang, access ? K::Member : K::Members);
  float w = gfx::textWidth(g, ui::F_TINY, label) + 12;
  float h=ui::large ? std::max(36.f,g.fonts[ui::F_TINY].size+8) : 20;
  gfx::rect(g, x, y, w, h, access ? rgb(0x20563f) : Color{0,0,0,0.86f}, 5);
  gfx::text(g, ui::F_TINY, label, x + w / 2, y + (ui::large ? (h-g.fonts[ui::F_TINY].size)/2 : 3), access ? rgb(0xb5f3cd) : ui::TEXT, 1);
}

// ---------------------------------------------------------------- trabalho em segundo plano
// kind: 0 home, 1 busca do usuário, 2 miniatura, 3 categoria, 5 controle/conta.
struct Job { int kind; std::string a; uint64_t stamp; bool fresh = false; int offset = 0; i18n::Lang lang = i18n::Lang::EN; std::string feedKind; int w = 320, h = 180; bool native = false; std::string query; uint64_t backend = 0, catalogBackend = 0; };
struct Result { int kind = -1; std::string key; Feed feed; std::vector<uint8_t> rgba; int w = 0, h = 0; uint64_t stamp = 0; int offset = 0; bool localAccount = false, accountRoute = false, catalog = false, catalogRoute = false; uint64_t backend = 0, catalogBackend = 0; };

static void parseFeed(const std::vector<uint8_t>& raw, Feed& feed) {
  std::string body(raw.begin(), raw.end());
  auto lines = net::split(body, '\n');
  auto head = lines.empty() ? std::vector<std::string>{} : net::split(lines[0], '\t');
  if (head.empty() || head[0] != "ok") { feed.error = K::BadResponse; return; }
  feed.title = head.size() > 2 ? head[2] : "";
  feed.more = head.size() > 3 && head[3] == "1";
  for (size_t i = 1; i < lines.size(); i++) {
    auto f = net::split(lines[i], '\t');
    if (f.size() < 5 || f[0].empty()) continue;
    Video v; v.id = f[0]; v.dur = std::atoi(f[1].c_str()); v.channel = f[2]; v.views = f[3]; v.title = f[4];
    if (f.size() > 5) { double pos = std::atof(f[5].c_str()); if (std::isfinite(pos)) v.pos = std::max(0.0, pos); }
    if (f.size() > 6) v.members = yt::membershipWire(f[6]);
    if (f.size() > 7) v.shortForm = f[7] == "short";
    feed.items.push_back(v);
  }
}

struct Worker {
  net::Server srv; std::shared_ptr<yt::ConsoleAccount> consoleAccount; SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition();
  std::deque<Job> jobs; std::deque<Result> results; bool quit = false, finishJobs = false; int hw = 5;
  std::string musicToken;
  std::atomic_uint64_t musicRevision{0};
  bool setMusicToken(const std::string& access) {
    if (access.size() > 8192 || access.find_first_of("\r\n\t ") != std::string::npos) return false;
    SDL_LockMutex(mu);
    if (musicToken != access) { musicToken = access; musicRevision.fetch_add(1); }
    SDL_UnlockMutex(mu); return true;
  }
  static int main(void* p) { ((Worker*)p)->loop(); return 0; }
  void add(Job j, bool front = false) { if (consoleAccount) j.backend = consoleAccount->revision(); SDL_LockMutex(mu); j.catalogBackend = musicRevision.load(); if (front) jobs.push_front(j); else jobs.push_back(j); SDL_SignalCondition(cv); SDL_UnlockMutex(mu); }
  void loop() {
    player::moveToHardwareThread(hw);
    auto https = yt::catalog::transport();
    yt::Client youtube(*https);
    yt::catalog::Client catalog(*https);
    catalog.setLogger([](const std::string& message) { LOG("%s",message.c_str()); });
    for (;;) {
      SDL_LockMutex(mu);
      while (jobs.empty() && !quit) SDL_WaitCondition(cv, mu);
      if (quit && (!finishJobs || jobs.empty())) { SDL_UnlockMutex(mu); return; }
      Job j = jobs.front(); jobs.pop_front();
      if (j.a.rfind("/api/",0)==0) {
        if (j.a.find("lang=ar") != std::string::npos) j.lang=i18n::Lang::AR;
        else if (j.a.find("lang=es") != std::string::npos) j.lang=i18n::Lang::ES;
        else if (j.a.find("lang=pt") != std::string::npos) j.lang=i18n::Lang::PT;
      }
      youtube.setLanguage(i18n::code(j.lang));
      std::string access = musicToken;
      SDL_UnlockMutex(mu);
      Result r; r.kind = j.kind; r.key = j.a; r.stamp = j.stamp; r.offset = j.offset;
      net::Response resp;
      if (j.kind == 6 && yt::catalog::supported(j.a)) {
        if (j.catalogBackend != musicRevision.load() || (consoleAccount && j.backend != consoleAccount->revision())) continue;
        r.catalogRoute = true; r.catalogBackend = j.catalogBackend;
        r.backend = j.backend;
        catalog.setToken(access);
        r.feed.title = catalog.handle(j.a);
        if (r.feed.title.rfind("ok\t",0) == 0) r.catalog = true;
        auto route=yt::catalog::query(j.a);
        if (route["kind"]=="search") {
          if (!r.catalog) r.feed.title=std::string("error\t")+i18n::get(j.lang,K::BadResponse)+"\n";
          r.catalog=true;
        }
        bool accountFallback = !r.catalog && consoleAccount && consoleAccount->active() && yt::ConsoleAccount::supports(j.a);
        // "signed_out" (Biblioteca de la Música sin cuenta) llega como pedido de inicio de sesión, no sigue al servidor
        const bool signedOut = !r.catalog && !accountFallback && r.feed.title == "error\tsigned_out\n";
        if (!r.catalog && !net::serverEnabled && !accountFallback && !signedOut) { r.feed.error = K::NoResponse; r.feed.title.clear(); }
        if (r.catalog || signedOut || (!net::serverEnabled && !accountFallback)) {
          LOG("catalogo console: %s, %u bytes, music=%s%s%s",j.a.substr(0,j.a.find('?')).c_str(),(unsigned)r.feed.title.size(),catalog.musicSource.c_str(),
              catalog.authError.empty() ? "" : ", conta recusada: ",catalog.authError.c_str());
          SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu); continue;
        }
        r.feed.title.clear();
      }
      std::string accountPath = j.a;
      bool feedJob = j.kind == 0 || j.kind == 1 || j.kind == 3;
      if (feedJob) accountPath = "/api/feed?kind=" + j.feedKind + "&offset=" + std::to_string(j.offset) +
          "&fresh=" + (j.fresh ? "1" : "0") + "&lang=" + i18n::code(j.lang);
      bool accountRoute = consoleAccount && yt::ConsoleAccount::supports(accountPath);
      if (accountRoute && j.backend != consoleAccount->revision()) continue;
      r.accountRoute = accountRoute; r.backend = j.backend;
      auto nativeAccount = [&]() {
        auto path = accountPath;
        if (path.find("lang=") == std::string::npos) path += (path.find('?') == std::string::npos ? "?lang=" : "&lang=") + std::string(i18n::code(j.lang));
        auto reply = consoleAccount->request(path);
        r.localAccount = true; r.backend = consoleAccount->revision();
        if (reply.ok()) {
          if (feedJob) {
            std::vector<uint8_t> raw(reply.body.begin(), reply.body.end()); parseFeed(raw, r.feed);
          } else r.feed.title = std::move(reply.body);
        } else if (j.kind == 6) {
          r.feed.title = std::string("erro\t") + i18n::get(j.lang,
              reply.error == "signed_out" ? K::AccountRequired : K::ActionFailed) + "\n";
        } else r.feed.error = K::BadResponse;
        if (j.kind == 7 && !reply.ok()) LOG("histórico nativo: %s", reply.error.c_str());
      };
      if (accountRoute && (!net::serverEnabled || consoleAccount->active()) && !(j.native && feedJob && j.feedKind == "home")) {
        nativeAccount();
        if (j.kind == 7) continue;
        SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
        continue;
      }
      if (j.native && j.kind != 2) {
        yt::Page page;
        if (j.kind == 5) page = youtube.next(j.a.substr(11,11));
        else if (j.feedKind == "home") page = youtube.home();
        else page = youtube.search(j.kind == 6 ? j.query : j.a);
        if (j.feedKind == "home" && page.error.empty() && page.cards.empty())
          page = youtube.search(i18n::get(j.lang, K::FootballQuery));
        if (page.error.empty() && (j.kind != 5 || !page.cards.empty())) {
          r.feed.direct = true;
          for (auto& card : page.cards) {
            Video v; v.id = std::move(card.id); v.title = std::move(card.title); v.members = card.members; v.shortForm = card.shortForm;
            v.channel = std::move(card.channel); v.dur = card.duration;
            v.views = card.views.empty() ? card.date : card.date.empty() ? card.views : card.views + "  \xC2\xB7  " + card.date;
            r.feed.items.push_back(std::move(v));
          }
          r.feed.title = j.kind == 6 ? j.query : j.a;
        } else if (!net::serverEnabled) {
          r.feed.error = connection::message(page.failure);
          if(page.failure==yt::Failure::TLS_DATE)r.feed.errorDetail=std::string(i18n::get(j.lang,K::ConsoleClock))+connection::clock();
          LOG("catalogo: falha %s%s%s",yt::failureName(page.failure),r.feed.errorDetail.empty()?"":" ",r.feed.errorDetail.c_str());
        }
      }
      if (r.feed.direct || r.feed.error != K::None) {
        SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
        continue;
      }
      if (j.kind == 6) {
        if (!net::get(srv, j.a, resp, 30000, 512 * 1024)) r.feed.error = K::NoResponse;
        r.feed.title.assign(resp.body.begin(), resp.body.end());
      } else if (j.kind == 5) {
        if (!net::get(srv, j.a, resp, 8000, 4096)) r.feed.error = K::NoResponse;
        r.feed.title.assign(resp.body.begin(), resp.body.end());
      } else if (j.kind == 0 || j.kind == 1 || j.kind == 3) {
        std::string path = "/api/feed?kind=" + j.feedKind + "&n=24&lang=" + i18n::code(j.lang);
        if (j.feedKind == "search") path += "&q=" + net::urlEncode(j.a);
        if (j.fresh) path += "&fresh=1";
        if (j.offset) path += "&offset=" + std::to_string(j.offset);
        if (!net::get(srv, path, resp, 30000)) r.feed.error = K::NoResponse;
        else parseFeed(resp.body, r.feed);
      } else {
        // Cache em disco: miniatura já decodificada volta sem rede nem JPEG (a foto da conta não entra).
        std::string thumbKey = "t:" + j.a + ":" + std::to_string(j.w) + "x" + std::to_string(j.h), cachedThumb;
        bool personal = j.a.rfind("~yt", 0) == 0;
        if (!personal && diskcache::thumbs.get(thumbKey, cachedThumb) && cachedThumb.size() == size_t(j.w) * j.h * 4) {
          r.w = j.w; r.h = j.h; r.rgba.assign(cachedThumb.begin(), cachedThumb.end());
        } else {
        std::string size = "?w=" + std::to_string(j.w) + "&h=" + std::to_string(j.h);
        bool native = false;
        if (consoleAccount && j.a.rfind("~yt", 0) == 0) {
          auto url = consoleAccount->pictureUrl(j.a);
          auto img = url.empty() ? yt::Response{} : https->request(url);
          native = img.status == 200 && img.error.empty();
          if (native) resp.body.assign(img.body.begin(), img.body.end());
        }
        bool markedBanner = !j.a.empty() && j.a.front() == '!';
        bool banner = markedBanner || (j.w == 1184 && j.h == 160);
        std::string address = markedBanner ? j.a.substr(1) : j.a;
        bool artwork = !yt::catalog::imageUrl(address).empty(), jpegTried=false;
        if (artwork && !banner) {  // portada del Music pedida al tamaño de la tarjeta (lh3/yt3 aceptan =wN-hN)
          auto sized = yt::catalog::sizedArt(address, std::max(j.w, j.h));
          if (!sized.empty()) { auto img = https->request(sized); native = img.status == 200 && img.error.empty(); if (native) resp.body.assign(img.body.begin(), img.body.end()); }
        }
        if (artwork && !native) {
          auto img = https->request(yt::catalog::imageUrl(address));
          native = img.status == 200 && img.error.empty();
          if (native) resp.body.assign(img.body.begin(),img.body.end());
          else {
            auto fallback=yt::catalog::jpegThumbnail(address);
            if(!fallback.empty() && fallback!=yt::catalog::imageUrl(address)){
              jpegTried=true;auto jpg=https->request(fallback);native=jpg.status==200 && jpg.error.empty();
              if(native)resp.body.assign(jpg.body.begin(),jpg.body.end());
            }
          }
        }
        if (!native && (j.native || !net::serverEnabled || (consoleAccount && consoleAccount->active())) && j.a.size() == 11 && j.a.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos) {
          auto img = https->request("https://i.ytimg.com/vi/" + j.a + "/mqdefault.jpg");
          native = img.status == 200 && img.error.empty();
          if (native) resp.body.assign(img.body.begin(), img.body.end());
        }
        if (native || (!artwork && net::get(srv, "/api/thumb/" + (j.a[0] == '~' ? "nav/" + j.a.substr(1) : j.a) + size, resp, 10000))) {
          int w, h, n;
          // Não decodifica dimensões arbitrárias recebidas pela rede.
          if (!stbi_info_from_memory(resp.body.data(), (int)resp.body.size(), &w, &h, &n) || (artwork || (native && j.a.rfind("~yt",0) == 0) ? (w < 1 || h < 1 || w > 2048 || h > 2048 || int64_t(w)*h > 2097152) : native ? (w != 320 || h != 180) : (w != j.w || h != j.h))) { w = h = 0; }
          if (!w && artwork && !jpegTried) {
            auto fallback=yt::catalog::jpegThumbnail(address);
            if(!fallback.empty() && fallback!=address){
              auto jpg=https->request(fallback);
              if(jpg.status==200 && jpg.error.empty()){
                resp.body.assign(jpg.body.begin(),jpg.body.end());
                if(!stbi_info_from_memory(resp.body.data(),int(resp.body.size()),&w,&h,&n) || w<1 || h<1 || w>2048 || h>2048 || int64_t(w)*h>2097152)w=h=0;
                LOG("miniatura: JPEG fallback ok=%d",w>0);
              }
            }
          }
          unsigned char* px = w ? stbi_load_from_memory(resp.body.data(), (int)resp.body.size(), &w, &h, &n, 4) : nullptr;
          if (px) {
            r.w = j.w; r.h = j.h;
            if (artwork || (native && j.a.rfind("~yt",0) == 0)) {
              r.rgba.assign((size_t)j.w*j.h*4,0);
              double scale = std::min(double(j.w)/w,double(j.h)/h);
              int dw = std::max(1,int(w*scale)), dh = std::max(1,int(h*scale));
              if (banner) { dw = j.w; dh = j.h; }
              int dx = (j.w-dw)/2, dy = (j.h-dh)/2;
              for (int y = 0; y < dh; ++y) for (int x = 0; x < dw; ++x)
                std::memcpy(r.rgba.data()+4*((y+dy)*j.w+x+dx),px+4*((y*h/dh)*w+x*w/dw),4);
            } else if (w == j.w && h == j.h) r.rgba.assign(px, px + (size_t)w*h*4);
            else {
              r.rgba.resize((size_t)j.w*j.h*4);
              for (int y=0; y<j.h; ++y) for (int x=0; x<j.w; ++x)
                std::memcpy(r.rgba.data() + 4*(y*j.w+x), px + 4*((y*h/j.h)*w + x*w/j.w), 4);
            }
            stbi_image_free(px);
          }
        }
        if (!personal && !r.rgba.empty() && r.w == j.w && r.h == j.h) diskcache::thumbs.put(thumbKey, r.rgba.data(), r.rgba.size());
        }
      }
      bool safeFallback = feedJob || accountPath == "/api/account" || accountPath == "/api/account/login" ||
          accountPath.rfind("/api/account/switch", 0) == 0 || accountPath.rfind("/api/account/add", 0) == 0 || accountPath.rfind("/api/account/remove", 0) == 0 ||
          accountPath.rfind("/api/nav?", 0) == 0 || accountPath.rfind("/api/nav/channel?", 0) == 0 || accountPath.ends_with("/next");
      if (accountRoute && safeFallback && r.feed.error == K::NoResponse) {
        consoleAccount->select(true);
        r.feed = {}; nativeAccount();
      }
      SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
    }
  }
  bool pop(Result& r) { SDL_LockMutex(mu); bool ok = !results.empty(); if (ok) { r = std::move(results.front()); results.pop_front(); } SDL_UnlockMutex(mu); return ok; }
};

// ---------------------------------------------------------------- controle pelo celular (poll a cada ~500 ms)
struct Remote {
  net::Server srv; SDL_Mutex* mu = SDL_CreateMutex(); std::deque<std::vector<std::string>> cmds; std::atomic_bool quit{false};
  std::string playing, ended; double pos = 0, dur = 0; bool paused = false; bool online = false;
  static int main(void* p) { ((Remote*)p)->loop(); return 0; }
  void loop() {
    player::moveToHardwareThread(5);
    while (!quit) {
      if (!net::serverEnabled) { SDL_Delay(100); continue; }
      SDL_LockMutex(mu);
      char q[256];
      std::snprintf(q, sizeof(q), "/api/remote/poll?playing=%s&pos=%.1f&dur=%.1f&paused=%d&ended=%s", playing.c_str(), pos, dur, paused ? 1 : 0, ended.c_str());
      ended.clear();
      SDL_UnlockMutex(mu);
      net::Response r;
      bool ok = net::get(srv, q, r, 3000, 4096);
      SDL_LockMutex(mu);
      ok = ok && net::serverEnabled; online = ok;
      if (ok) {
        std::string line(r.body.begin(), r.body.end());
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        if (!line.empty() && line != "none") cmds.push_back(net::split(line, '\t'));
      }
      SDL_UnlockMutex(mu);
      SDL_Delay(ok ? 450 : 2000);
    }
  }
};

// ---------------------------------------------------------------- miniaturas na GPU (vagas reaproveitadas) e cor média
struct Thumbs {
  struct Slot { gfx::Tex tex; std::string id; uint64_t used = 0; Color avg{0.2f, 0.2f, 0.25f, 1}; };
  std::map<std::string,uint64_t> retryAt;
  std::vector<Slot> slots; std::map<std::string, int> byId; std::map<std::string, Result> waiting;
  static constexpr size_t budgetBytes = 64u * 320 * 180 * 4;
  int maxSlots = 64, width = 320, height = 180; uint64_t generation = 1;
  static constexpr int bannerWidth = 1184, bannerHeight = 160;
  Slot bannerSlot;
  size_t bannerBytes = 0;
  static size_t allocation(gfx::Gfx& g, const gfx::Tex& tex) {
    VkMemoryRequirements req; vkGetImageMemoryRequirements(g.dev, tex.img, &req);
#ifdef __XSDK__
    return (req.size + 65535u) & ~size_t(65535u);
#else
    return req.size;
#endif
  }
  static void release(gfx::Gfx& g, Slot& s) {
    vkFreeDescriptorSets(g.dev, g.pool, 1, &s.tex.set);
    vkDestroyImageView(g.dev, s.tex.view, nullptr); vkDestroyImage(g.dev, s.tex.img, nullptr); vkFreeMemory(g.dev, s.tex.mem, nullptr);
  }
  size_t slotBytes = 0, peakPending = 0;
  void configure(gfx::Gfx& g, Worker& worker, int cols, bool cover = false, bool banner = false) {
    int w = cover ? 640 : cols == 3 ? 384 : 320, h = cover ? 360 : cols == 3 ? 216 : 180;
    if (w == width && h == height && banner == bool(bannerBytes)) return;
    gfx::quiesce(g,"thumbnail layout");
    for (auto& s : slots) release(g, s);
    if (bannerBytes) { release(g, bannerSlot); bannerSlot = {}; bannerBytes = 0; }
    if (banner) {
      bannerSlot.tex = gfx::makeImage(g, bannerWidth, bannerHeight, VK_FORMAT_R8G8B8A8_UNORM, true);
      bannerBytes = allocation(g, bannerSlot.tex);
    }
    slots.clear(); byId.clear(); waiting.clear(); retryAt.clear(); generation++;
    width = w; height = h; maxSlots = 64; slotBytes = peakPending = 0;
    SDL_LockMutex(worker.mu); worker.jobs.clear(); worker.results.clear(); SDL_UnlockMutex(worker.mu);
  }
  const Slot* get(Worker& w, const std::string& id, uint64_t frame, bool direct = false, bool banner = false) {
    if (banner && bannerSlot.id == id) return &bannerSlot;
    auto it = byId.find(id);
    if (it != byId.end()) { Slot& s = slots[(size_t)it->second]; s.used = frame; return &s; }
    auto failed = retryAt.find(id);
    if (failed != retryAt.end()) {
      if (SDL_GetTicks() < failed->second) return nullptr;
      retryAt.erase(failed);
    }
    if (!waiting.count(id) && waiting.size() < 8) {
      Job j{2, id, generation}; j.native = direct; j.w = banner ? bannerWidth : width; j.h = banner ? bannerHeight : height; w.add(j); waiting[id] = Result{};
    }
    return nullptr;
  }
  void arrived(Result&& r) {
    if (r.stamp != generation) return;
    waiting[r.key] = std::move(r);
    size_t bytes = 0; for (auto& it : waiting) bytes += it.second.rgba.size();
    peakPending = std::max(peakPending, bytes);
  }
  void upload(gfx::Gfx& g, uint64_t frame, int budget) {
    for (auto it = waiting.begin(); it != waiting.end() && budget > 0;) {
      Result& r = it->second;
      if (r.kind != 2) { ++it; continue; }
      if (!r.rgba.empty() && r.w == bannerWidth && r.h == bannerHeight && bannerBytes) {
        gfx::upload(g, bannerSlot.tex, r.rgba.data(), r.rgba.size());
        bannerSlot.id = r.key; it = waiting.erase(it); budget--; continue;
      }
      if (r.rgba.empty() || r.w != width || r.h != height) {
        if (retryAt.size() >= 64) retryAt.erase(retryAt.begin());
        retryAt[r.key] = SDL_GetTicks() + 30000; it = waiting.erase(it); continue;
      }
      int idx;
      if ((int)slots.size() < maxSlots) {
        slots.push_back({}); idx = (int)slots.size() - 1;
        slots[(size_t)idx].tex = gfx::makeImage(g, width, height, VK_FORMAT_R8G8B8A8_UNORM, true);
        if (!slotBytes) {
          slotBytes = allocation(g, slots[(size_t)idx].tex);
          maxSlots = std::min(64, (int)((budgetBytes - bannerBytes) / slotBytes));
          LOG("miniaturas %dx%d: RGBA %u, alocação %u bytes/vaga, limite %d vagas = %u bytes", width, height,
              (unsigned)(width * height * 4), (unsigned)slotBytes, maxSlots, (unsigned)(maxSlots * slotBytes));
        }
      }
      else {
        idx = 0; for (size_t i = 1; i < slots.size(); i++) if (slots[i].used < slots[(size_t)idx].used) idx = (int)i;
        if (slots[(size_t)idx].used + 2 >= frame) break;  // tudo em uso agora: espera
        byId.erase(slots[(size_t)idx].id);
        vkDeviceWaitIdle(g.dev);
      }
      Slot& s = slots[(size_t)idx];
      gfx::upload(g, s.tex, r.rgba.data(), r.rgba.size());
      // cor média (amostrada) para o ambiente: mais saturada e escura, para tingir o fundo sem brigar com o texto
      double ar = 0, ag = 0, ab = 0; int n = 0;
      for (size_t i = 0; i < r.rgba.size(); i += 4 * 37) { ar += r.rgba[i]; ag += r.rgba[i + 1]; ab += r.rgba[i + 2]; n++; }
      Color c{(float)(ar / n / 255), (float)(ag / n / 255), (float)(ab / n / 255), 1};
      float l = (c.r + c.g + c.b) / 3;
      c = {std::clamp(l + (c.r - l) * 1.8f, 0.f, 1.f), std::clamp(l + (c.g - l) * 1.8f, 0.f, 1.f), std::clamp(l + (c.b - l) * 1.8f, 0.f, 1.f), 1};
      s.avg = c; s.id = r.key; s.used = frame; byId[r.key] = idx;
      it = waiting.erase(it); budget--;
    }
  }
};

// ---------------------------------------------------------------- entrada com repetição
struct Input {
  enum { UP, DOWN, LEFT, RIGHT, A, B, X, Y, START, BACK, LB, RB, LT, RT, LS, RS, N };
  bool held[N] = {}; uint64_t since[N] = {}, lastRep[N] = {}; bool fired[N] = {};
  void set(int b, bool down, uint64_t now) {
    if (down && !held[b]) { fired[b] = true; since[b] = now; lastRep[b] = now; }
    held[b] = down;
  }
  void tick(uint64_t now) {
    // 6.7: mantendo a direção, acelera (90 ms, depois 65 e 48 ms entre passos)
    for (int b : {UP, DOWN, LEFT, RIGHT}) {
      const uint64_t held_ = now - since[b], gap = held_ > 1900 ? 48 : held_ > 1100 ? 65 : 90;
      if (held[b] && held_ > 380 && now - lastRep[b] > gap) { fired[b] = true; lastRep[b] = now; }
    }
  }
  bool hit(int b) { bool f = fired[b]; fired[b] = false; return f; }
  void clear() { for (auto& f : fired) f = false; }
};

// ---------------------------------------------------------------- peças de desenho
static const Color XA = rgb(0x7ed957), XB = rgb(0xff5a52), XX = rgb(0x4ea8ff), XY = rgb(0xffd23f), XG = rgb(0xd4d4d8);

// Botões do controle no estilo do Xbox One/Series (pedido do Pedro: nada do padrão colorido do 360): botão escuro com
// aro fino e a letra colorida; View e Menu como ícones; LB/RB, setas e afins numa pílula escura com texto branco.
static float buttonGlyph(gfx::Gfx& g, float x, float y, const char* label, Color c) {
  const Color body = rgb(0x18181b), ring = ui::alpha(rgb(0xffffff), 0.22f);
  float d=ui::large ? std::max(36.f,g.fonts[ui::F_TINY].size+10) : 24, k=d/24;
  float textY=y+(ui::large ? (d-g.fonts[ui::F_TINY].size)/2 : 5);
  std::string l = label;
  const K buttons[] = {K::BtnA, K::BtnB, K::BtnX, K::BtnY, K::BtnView, K::BtnMenu, K::BtnShoulders, K::BtnTriggers, K::BtnHorizontal, K::BtnVertical};
  for (K key : buttons) if (l == i18n::get(i18n::Lang::EN, key)) { label = i18n::get(i18n::Lang::EN, key); break; }
  if (l == i18n::get(i18n::Lang::EN, K::BtnHorizontal)) {
    gfx::rect(g, x, y, 40*k, d, ring, d/2);
    gfx::rect(g, x + 1.2f*k, y + 1.2f*k, 37.6f*k, 21.6f*k, body, 10.8f*k);
    gfx::triangle(g, x + 9*k, y + 12*k, x + 15*k, y + 7*k, x + 15*k, y + 17*k, XG);
    gfx::triangle(g, x + 31*k, y + 12*k, x + 25*k, y + 7*k, x + 25*k, y + 17*k, XG);
    return 40*k;
  }
  if (l == "A" || l == "B" || l == "X" || l == "Y") {
    gfx::rect(g, x, y, d, d, ring, d/2);
    gfx::rect(g, x + 1.2f*k, y + 1.2f*k, 21.6f*k, 21.6f*k, body, 10.8f*k);
    gfx::text(g, ui::F_TINY, label, x + d/2, textY, c, 1);
    return d;
  }
  if (l == "View" || l == "Menu") {
    gfx::rect(g, x, y, d, d, ring, d/2);
    gfx::rect(g, x + 1.2f*k, y + 1.2f*k, 21.6f*k, 21.6f*k, body, 10.8f*k);
    Color w = rgb(0xf4f4f5);
    if (l == "Menu") for (int i = 0; i < 3; i++) gfx::rect(g, x + 7*k, y + (7.5f+i*4)*k, 10*k, 1.6f*k, w, 0.8f*k);
    else { gfx::rect(g, x + 6*k, y + 6*k, 8*k, 7*k, w, 1.2f*k); gfx::rect(g, x + 7.3f*k, y + 7.3f*k, 5.4f*k, 4.4f*k, body, 0.5f*k);
           gfx::rect(g, x + 10*k, y + 10*k, 8*k, 7*k, w, 1.2f*k); gfx::rect(g, x + 11.3f*k, y + 11.3f*k, 5.4f*k, 4.4f*k, body, 0.5f*k); }
    return d;
  }
  float w = gfx::textWidth(g, ui::F_TINY, label) + 18;
  gfx::rect(g, x, y, w, d, ring, d/2);
  gfx::rect(g, x + 1.2f, y + 1.2f, w - 2.4f, d - 2.4f, body, d/2 - 1.2f);
  gfx::text(g, ui::F_TINY, label, x + w / 2, textY, rgb(0xf4f4f5), 1);
  return w;
}
static float hint(gfx::Gfx& g, float x, float y, const char* btn, Color bc, const char* label) {
  float w = buttonGlyph(g, x, y, btn, bc);
  return x + w + 8 + gfx::text(g, ui::F_SMALL, label, x + w + 8, y + 2, ui::MUTED) + 26;
}

// ---- Pistas do reprodutor com um mini controle (Configurações → Reprodução → Pistas do controle).
// estilo 0 clássico, 1 mini controle em cada pista, 2 um controle que aponta pista por pista (padrão), 3 o botão animado.
enum { HINTS_CLASSIC, HINTS_MINI, HINTS_POINTER, HINTS_ANIMATED, HINTS_STYLES };
struct PadHint { const char* btn; Color col; const char* label; int part; const char* where; };  // part: 0 Y, 1 analógico dir., 2 analógico esq.
// Controle (desenho do usuário, PNG transparente embutido em pad_image.hpp) escalado para a largura w.
// lit = parte acesa (-1 nenhuma); pulse 0..1 desenha uma onda saindo dela (-1 sem onda). Centros medidos no PNG.
static gfx::Tex padTex; static bool padTexTried = false, padTexOk = false;
static void loadPadTex(gfx::Gfx& g) {  // no começo do quadro, como as outras subidas de textura
  if (padTexTried) return;
  padTexTried = true;
  int w = 0, h = 0, n = 0;
  unsigned char* px = stbi_load_from_memory(padimg::PNG, int(sizeof padimg::PNG), &w, &h, &n, 4);
  if (!px) { LOG("pistas: imagem do controle invalida"); return; }
  padTex = gfx::makeImage(g, w, h, VK_FORMAT_R8G8B8A8_UNORM, true);
  gfx::upload(g, padTex, px, size_t(w) * h * 4); stbi_image_free(px); padTexOk = true;
}
struct PadSpot { float cx, cy, r, hole; };  // em pixels do PNG (256 de largura); hole = raio do furo do anel (0 = botão cheio)
static const PadSpot PAD_SPOTS[3] = {{197.4f, 33.0f, 10.3f, 0}, {156.1f, 90.1f, 18.3f, 11.6f}, {56.4f, 46.4f, 18.3f, 11.6f}};  // Y, RS, LS
static float padHeight(float w) { return w * padimg::H / padimg::W; }
static void miniPad(gfx::Gfx& g, float x, float y, float w, int lit, Color litCol, float a, float pulse) {
  if (!padTexOk) return;
  const float k = w / padimg::W;
  gfx::image(g, padTex, x, y, w, padHeight(w), 0, {1, 1, 1, a});
  if (lit < 0 || lit > 2) return;
  const PadSpot& p = PAD_SPOTS[lit];
  const float cx = x + p.cx * k, cy = y + p.cy * k, r = std::max(2.5f, p.r * k);
  auto circle = [&](float rr, Color c) { gfx::rect(g, cx - rr, cy - rr, 2 * rr, 2 * rr, ui::alpha(c, a), rr); };
  if (pulse >= 0) circle(r + 2 + pulse * 11, ui::alpha(litCol, .55f * (1 - pulse)));
  circle(r + 3.5f, ui::alpha(litCol, .35f));
  circle(r, litCol);
  if (p.hole > 0) { circle(p.hole * k, rgb(0x24242a)); circle(p.hole * k, ui::alpha(litCol, .3f)); }
}
// Centro da parte `id` no controle desenhado em (x, y) com largura w.
static void padPart(int id, float x, float y, float w, float& px, float& py) {
  const PadSpot& p = PAD_SPOTS[std::clamp(id, 0, 2)];
  px = x + p.cx * w / padimg::W; py = y + p.cy * w / padimg::W;
}
static float glyphWidth(gfx::Gfx& g, const char* l) {
  const float d = ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24;
  return std::strlen(l) == 1 ? d : gfx::textWidth(g, ui::F_TINY, l) + 18;
}
// Analógico visto de cima (estilo C): base escura e a tampa que afunda ao "clicar".
static float stickGlyph(gfx::Gfx& g, float x, float y, const char* l, float press, float arrow) {
  const float d = ui::large ? std::max(38.f, g.fonts[ui::F_TINY].size + 14) : 30, cy = y + 12 - d / 2 + (ui::large ? d / 2 - 12 : 0);
  gfx::rect(g, x, cy, d, d, ui::alpha(rgb(0xffffff), .22f), d / 2);
  gfx::rect(g, x + 1.2f, cy + 1.2f, d - 2.4f, d - 2.4f, rgb(0x18181b), d / 2 - 1.2f);
  const float s = 1 - .22f * press, cd = (d - 8) * s;
  if (press > 0) gfx::rect(g, x + d / 2 - cd / 2 - 3, cy + d / 2 - cd / 2 - 3, cd + 6, cd + 6, ui::alpha(rgb(0xffffff), .25f * press), cd / 2 + 3);
  gfx::rect(g, x + d / 2 - cd / 2, cy + d / 2 - cd / 2, cd, cd, rgb(0x45454d), cd / 2);
  gfx::rect(g, x + d / 2 - cd / 2 + 1, cy + d / 2 - cd / 2 + 1, cd - 2, cd - 2, rgb(0x303036), cd / 2 - 1);
  gfx::text(g, ui::F_TINY, l, x + d / 2, cy + d / 2 - g.fonts[ui::F_TINY].lineH / 2, rgb(0xffffff), 1);
  if (arrow > 0) {  // seta "aperte" descendo sobre o analógico
    const float ax = x + d / 2, ay = cy - 9 + 4 * arrow;
    gfx::triangle(g, ax - 5, ay - 6, ax + 5, ay - 6, ax, ay + 1, ui::alpha(rgb(0xffffff), std::min(1.f, arrow * 1.6f)));
  }
  return d;
}
static void padHints(gfx::Gfx& g, float x, float y, const PadHint* h, int n, int style, uint64_t now, uint64_t at) {
  const bool calm = ui::reduced();
  const float t = float(now - at);
  if (style == HINTS_MINI) {
    for (int i = 0; i < n; ++i) {
      const float e = calm ? 1 : std::clamp((t - 120.f * i) / 380, 0.f, 1.f);
      if (e <= 0) break;
      const float ease = 1 - (1 - e) * (1 - e) * (1 - e), dy = (1 - ease) * 10;
      const float pw = ui::large ? 50 : 42, gw = glyphWidth(g, h[i].btn), lw = gfx::textWidth(g, ui::F_SMALL, h[i].label);
      const float w = 6 + pw + 7 + gw + 8 + lw + 14, d = ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24;
      gfx::rect(g, x, y - 5 + dy, w, d + 10, ui::alpha(rgb(0x18181b), .8f * ease), (d + 10) / 2);
      gfx::rect(g, x, y - 5 + dy, w, 1.2f, ui::alpha(rgb(0xffffff), 0), 0);
      const float blink = calm ? 1 : .6f + .4f * std::cos(float(now % 1600) / 1600 * 6.2832f);
      miniPad(g, x + 8, y + d / 2 - padHeight(pw) / 2 + dy, pw, h[i].part, ui::alpha(h[i].col, blink), ease, -1);
      if (e >= .5f) buttonGlyph(g, x + 6 + pw + 7, y + dy, h[i].btn, h[i].col);
      gfx::text(g, ui::F_SMALL, h[i].label, x + 6 + pw + 7 + gw + 8, y + 2 + dy, ui::alpha(ui::MUTED, ease));
      x += w + 12;
    }
    return;
  }
  if (style == HINTS_POINTER) {
    const float pw = ui::large ? 104 : 92, ph = padHeight(pw), px = x, py = y + 26 - ph;
    const int steps = 3 * n, step = int(t / 1600);
    const bool done = calm || step >= steps;
    const int cur = done ? -1 : step % n;
    const float pulse = done ? -1 : float(std::fmod(t / 1200.0, 1.0));
    miniPad(g, px, py, pw, cur, cur >= 0 ? h[cur].col : rgb(0xffffff), 1, pulse);
    float hx = x + pw + 18;
    for (int i = 0; i < n; ++i) {
      const float gw = glyphWidth(g, h[i].btn);
      const bool on = cur == i;
      if (on) {  // brilho atrás do botão e linha tracejada que anda do controle até ele
        gfx::rect(g, hx - 4, y - 4, gw + 8, gw + 8 - (gw - 24 > 0 ? gw - 24 : 0), ui::alpha(h[i].col, .4f), (gw + 8) / 2);
        float sx, sy; padPart(h[i].part, px, py, pw, sx, sy);
        const float ex = hx + gw / 2, ey = y - 3, cx = (sx + ex) / 2, cy = std::min(sy, ey) - 34;
        // Tracejado por comprimento (traço 7 px, espaço 6 px) andando devagar e contínuo, 16 px/s, como na maqueta.
        constexpr int seg = 48; constexpr float dash = 7, gap = 6, period = dash + gap;
        float ptx[seg + 1], pty[seg + 1], len[seg + 1];
        for (int s2 = 0; s2 <= seg; ++s2) {
          const float u = float(s2) / seg;
          ptx[s2] = (1 - u) * (1 - u) * sx + 2 * (1 - u) * u * cx + u * u * ex; pty[s2] = (1 - u) * (1 - u) * sy + 2 * (1 - u) * u * cy + u * u * ey;
          len[s2] = s2 ? len[s2 - 1] + std::hypot(ptx[s2] - ptx[s2 - 1], pty[s2] - pty[s2 - 1]) : 0;
        }
        const float shift = calm ? 0 : float(std::fmod(t * 0.016, double(period)));
        auto at = [&](float d, float& ox, float& oy) {  // ponto a d px do começo da curva
          int j = 1; while (j < seg && len[j] < d) ++j;
          const float span = std::max(1e-3f, len[j] - len[j - 1]), u = std::clamp((d - len[j - 1]) / span, 0.f, 1.f);
          ox = ptx[j - 1] + (ptx[j] - ptx[j - 1]) * u; oy = pty[j - 1] + (pty[j] - pty[j - 1]) * u;
        };
        for (float d0 = shift - period; d0 < len[seg]; d0 += period) {
          const float a0 = std::max(0.f, d0), a1 = std::min(len[seg], d0 + dash);
          if (a1 <= a0) continue;
          float x0, y0, x1, y1, xm, ym; at(a0, x0, y0); at((a0 + a1) / 2, xm, ym); at(a1, x1, y1);
          gfx::strokeSegment(g, x0, y0, xm, ym, 2, ui::alpha(h[i].col, .9f));
          gfx::strokeSegment(g, xm, ym, x1, y1, 2, ui::alpha(h[i].col, .9f));
        }
      }
      buttonGlyph(g, hx, y, h[i].btn, h[i].col);
      const Color lc = done || on ? (on ? ui::TEXT : ui::MUTED) : ui::alpha(ui::MUTED, .55f);
      hx += gw + 8 + gfx::text(g, ui::F_SMALL, h[i].label, hx + gw + 8, y + 2 - (on ? 2 : 0), lc) + 26;
    }
    return;
  }
  if (style == HINTS_ANIMATED) {
    for (int i = 0; i < n; ++i) {
      const float ph = calm ? 0 : float(std::fmod((t + 900.0 * i) / 1800.0, 1.0));
      const float press = ph > .55f && ph < .8f ? std::sin((ph - .55f) / .25f * 3.14159f) : 0;
      const float arrow = ph > .35f && ph < .9f ? std::sin((ph - .35f) / .55f * 3.14159f) : 0;
      float w;
      if (h[i].part == 0) {
        if (press > 0) gfx::rect(g, x - 4, y - 4 + press * 2, 32, 32, ui::alpha(h[i].col, .35f * press), 16);
        w = buttonGlyph(g, x, y + press * 2, h[i].btn, h[i].col);
      } else w = stickGlyph(g, x, y, h[i].btn, press, arrow);
      const float lw = gfx::text(g, ui::F_SMALL, h[i].label, x + w + 8, y - 5, ui::TEXT);
      const float ww = gfx::text(g, ui::F_TINY, h[i].where, x + w + 8, y + 15, ui::MUTED);
      x += w + 8 + std::max(lw, ww) + 26;
    }
    return;
  }
  for (int i = 0; i < n; ++i) x = hint(g, x, y, h[i].btn, h[i].col, h[i].label);
}

// Marca: o logo "Órbita" (anel fino em degradê em volta do play) com o nome ao lado; o "360" no fim sai em peso leve.
// Padrão: "Tube360" com play em círculo. marca.txt ao lado do .xex troca: 1ª linha o nome, 2ª linha "retangulo" para o
// play num retângulo arredondado.
static bool brandRect = false;
static std::string brandName = "Replay 360";
static Color hsv(float h, float s, float v, float a);

// Selo "ULTRA" depois do nome (Configurações → Estilo de Ultra). Cada estilo tem entrada própria ao abrir (repete ao
// trocar o estilo) e um movimento leve depois; com animações reduzidas fica parado. Só retângulos, degradês e texto:
// o mesmo desenho na Xbox e no PC. Devolve a largura ocupada a partir de x0 (fim do nome).
enum { ULTRA_RAINBOW, ULTRA_RED, ULTRA_TYPE, ULTRA_GOLD, ULTRA_XBOX, ULTRA_WAVE, ULTRA_GLITCH, ULTRA_COUNT };
static int ultraStyle = ULTRA_RAINBOW;
static uint64_t ultraAt = 0;  // início da entrada; 0 = começa no próximo quadro
static Color mixColor(Color p, Color q, float k) { return {p.r + (q.r - p.r) * k, p.g + (q.g - p.g) * k, p.b + (q.b - p.b) * k, p.a + (q.a - p.a) * k}; }
static float ultraBadge(gfx::Gfx& g, float x0, float y, float d, float a, Color bg) {
  if (!ultraAt) ultraAt = ui::cardNow;
  const double t = ui::cardNow / 1000.0;
  const bool calm = ui::reduced();
  const float since = calm ? 1e9f : float(ui::cardNow - ultraAt);
  const char* L[] = {"U", "L", "T", "R", "A"};
  float lw[5];
  auto spell = [&](int font, float track) { float tot = 0; for (int i = 0; i < 5; ++i) { lw[i] = gfx::textWidth(g, font, L[i]); tot += lw[i] + (i < 4 ? track : 0); } return tot; };
  auto ease = [&](float delay, float dur) { return std::clamp((since - delay) / dur, 0.f, 1.f); };
  auto drop = [&](float u) { return (1 - u) * (1 - u) * -22 + std::sin(3.14159f * u) * 3 * (1 - u); };  // cai de cima e quica
  auto popScale = [&](float u) { return 1 + 2.2f * std::pow(u - 1, 3.f) + 1.2f * std::pow(u - 1, 2.f); };
  auto lineTop = [&](int font, float boxY, float boxH) { return boxY + (boxH - g.fonts[font].lineH) / 2; };
  const Color white = rgb(0xffffff);
  switch (ultraStyle) {
  case ULTRA_RED: {  // sello vermelho tipo "Premium": entra com salto, late e uma chispa brilha no canto
    const float tot = spell(ui::F_KEY, 2), pw = tot + 22, ph = 30, ux = x0 + 16, uy = y + (d - ph) / 2, cx = ux + pw / 2, cy = uy + ph / 2;
    const float u = ease(150, 450), s = popScale(u);
    if (u <= 0) return 16 + pw;
    const Color red = rgb(0xff0033);
    if (!calm && u >= 1) { float p = float(std::fmod(t / 2.4, 1.0)), e = 12 * p; gfx::rect(g, ux - e, uy - e, pw + 2 * e, ph + 2 * e, ui::alpha(red, .4f * (1 - p) * a), 7 + e); }
    gfx::rect(g, cx - pw * s / 2, cy - ph * s / 2, pw * s, ph * s, ui::alpha(red, std::min(1.f, u * 2) * a), 7 * s);
    float lx = ux + 11;
    for (int i = 0; i < 5; ++i) { gfx::text(g, ui::F_KEY, L[i], lx, lineTop(ui::F_KEY, uy, ph), ui::alpha(white, u * a)); lx += lw[i] + 2; }
    float tw = calm ? .6f : std::max(0.f, std::sin(float(std::fmod(t / 2.4, 1.0)) * 3.14159f * 4 - 2.1f));  // chispa: acende de vez em quando
    if (tw > 0.01f && u >= 1) {
      float sx = ux + pw - 1, sy = uy + 1, sz = 18 * tw;
      gfx::rect(g, sx - sz * .6f, sy - sz * .6f, sz * 1.2f, sz * 1.2f, ui::alpha(white, .25f * tw * a), sz * .6f);
      gfx::rect(g, sx - 1.2f, sy - sz / 2, 2.4f, sz, ui::alpha(white, tw * a), 1.2f);
      gfx::rect(g, sx - sz / 2, sy - 1.2f, sz, 2.4f, ui::alpha(white, tw * a), 1.2f);
    }
    return 16 + pw;
  }
  case ULTRA_TYPE: {  // escrito letra a letra com cursor verde de console, que some no fim
    const Color green = rgb(0x4ade80);
    const float tot = spell(ui::F_KEY, 3), ux = x0 + 18, ly = lineTop(ui::F_KEY, y, d);
    float lx = ux;
    for (int i = 0; i < 5; ++i) { if (since >= 300 + i * 260) gfx::text(g, ui::F_KEY, L[i], lx, ly, ui::alpha(green, a)); else break; lx += lw[i] + 3; }
    const bool done = since >= 300 + 5 * 260 + 1100;
    if (!done && std::fmod(t, .7) < .35) gfx::rect(g, lx + 1, ly + 3, 11, g.fonts[ui::F_KEY].lineH - 6, ui::alpha(green, a), 1);
    return 18 + tot + 16;
  }
  case ULTRA_GOLD: {  // pequeno e dourado, como edição especial, com um brilho que corre
    const float tot = spell(ui::F_BADGE, 3), pw = tot + 16, ph = 19, ux = x0 + 7;
    const float u = ease(150, 450), rise = (1 - u) * 14, uy = y - 3 + rise;
    if (u <= 0) return 7 + pw;
    const float sh = calm ? .25f : float(std::fmod(t / 3.0, 1.0));
    const Color mid = rgb(0xd4a017), light = rgb(0xfff3c4), dark = rgb(0xb8860b);
    auto gold = [&](float at) { float k = std::max(0.f, std::cos(6.2832f * (sh - at))); return ui::alpha(mixColor(mixColor(dark, mid, .6f), light, k * k), u * a); };
    gfx::rectGrad(g, ux - 5, uy - 5, pw + 10, ph + 10, ui::alpha(mid, .3f * u * a), ui::alpha(mid, .3f * u * a), ui::alpha(mid, .3f * u * a), ui::alpha(mid, .3f * u * a), ph / 2 + 5, 8);
    gfx::rectGrad(g, ux, uy, pw, ph, gold(0), gold(.18f), gold(.18f), gold(0), 6);
    float lx = ux + 8;
    for (int i = 0; i < 5; ++i) { gfx::text(g, ui::F_BADGE, L[i], lx, lineTop(ui::F_BADGE, uy, ph), ui::alpha(rgb(0x1c1404), u * a)); lx += lw[i] + 3; }
    return 7 + pw;
  }
  case ULTRA_XBOX: {  // píldora verde brilhante do dashboard da 360, com um satélite em órbita
    const float tot = spell(ui::F_KEY, 3), pw = tot + 28, ph = 30, ux = x0 + 20, uy = y + (d - ph) / 2, cx = ux + pw / 2, cy = uy + ph / 2;
    const float u = ease(150, 450), s = popScale(u);
    if (u <= 0) return 26 + pw;
    const float w = pw * s, h = ph * s, al = std::min(1.f, u * 2) * a;
    gfx::rectGrad(g, cx - w / 2 - 7, cy - h / 2 - 7, w + 14, h + 14, ui::alpha(rgb(0x50dc28), .3f * al), ui::alpha(rgb(0x50dc28), .3f * al), ui::alpha(rgb(0x50dc28), .3f * al), ui::alpha(rgb(0x50dc28), .3f * al), h / 2 + 7, 10);
    gfx::rectGrad(g, cx - w / 2, cy - h / 2, w, h, ui::alpha(rgb(0x8dfa5b), al), ui::alpha(rgb(0x5fd62a), al), ui::alpha(rgb(0x1b7f05), al), ui::alpha(rgb(0x2fa60f), al), h / 2);
    gfx::rect(g, cx - w / 2 + 9, cy - h / 2 + 3, w - 18, h * .36f, ui::alpha(white, .28f * al), h * .18f);  // reflexo
    float lx = ux + 14;
    for (int i = 0; i < 5; ++i) { gfx::text(g, ui::F_KEY, L[i], lx, lineTop(ui::F_KEY, uy, ph), ui::alpha(white, u * a)); lx += lw[i] + 3; }
    if (!calm && u >= 1) {
      const float rx = pw / 2 + 12, ry = ph / 2 + 8, th = float(t * 2.86);
      for (int j = 0; j < 7; ++j) {
        float an = th - j * .13f, px = cx + rx * std::cos(an), py = cy + ry * std::sin(an), sz = 6.5f - j * .7f;
        gfx::rect(g, px - sz / 2, py - sz / 2, sz, sz, ui::alpha(rgb(0xb4ff8c), (1 - j / 7.f) * .9f * a), sz / 2);
      }
    }
    return 26 + pw;
  }
  case ULTRA_WAVE: {  // só as letras, grandes, em arco-íris que muda e pula em ola
    const float tot = spell(ui::F_LOGO, 2), hue = calm ? 0.f : float(std::fmod(t * .33, 1.0));
    float lx = x0 + 16;
    for (int i = 0; i < 5; ++i) {
      float u = ease(200 + i * 90, 380), wave = calm ? 0.f : 5 * std::sin(float(t) * 3.9f - i * .7f);
      gfx::text(g, ui::F_LOGO, L[i], lx, y + 4 + drop(u) + wave * u, hsv(hue + i * .12f, .75f, 1, u * a));
      lx += lw[i] + 2;
    }
    return 16 + tot;
  }
  case ULTRA_GLITCH: {  // branco que de vez em quando "falha" em vermelho e ciano, como sinal digital
    const float tot = spell(ui::F_LOGO, 3), u = ease(0, 220), ux = x0 + 16;
    float p = calm ? 1.f : float(std::fmod(t, 2.6));
    const bool glitch = !calm && (p < .22f || since < 420);
    auto word = [&](float dx, float dy, Color c) { float lx = ux + dx; for (int i = 0; i < 5; ++i) { gfx::text(g, ui::F_LOGO, L[i], lx, y + 4 + dy, c); lx += lw[i] + 3; } };
    if (glitch) {
      float o = (std::fmod(t * 20, 2.0) < 1 ? 3.f : -3.f);
      word(-o, 1, ui::alpha(rgb(0xff0040), .85f * u * a));
      word(o, -1, ui::alpha(rgb(0x00e5ff), .85f * u * a));
    }
    word(0, 0, ui::alpha(white, u * a));
    return 16 + tot;
  }
  default: {  // pílula arco-íris: a pílula acende, as letras caem uma a uma; depois a borda gira e as letras mudam de cor
    const float tot = spell(ui::F_KEY, 3), ph = 32, pw = tot + 30, ux = x0 + 16, uy = y + (d - ph) / 2;
    const float hue = calm ? 0.f : float(std::fmod(t * 0.25, 1.0)), in = std::clamp(since / 450.f, 0.f, 1.f) * a;
    if (in > 0.01f) {
      gfx::rectGrad(g, ux - 6, uy - 6, pw + 12, ph + 12, hsv(hue, .85f, 1, .22f * in), hsv(hue + .25f, .85f, 1, .22f * in),
                    hsv(hue + .5f, .85f, 1, .22f * in), hsv(hue + .75f, .85f, 1, .22f * in), ph / 2 + 6, 10);  // brilho
      gfx::rectGrad(g, ux, uy, pw, ph, hsv(hue, .85f, 1, in), hsv(hue + .25f, .85f, 1, in), hsv(hue + .5f, .85f, 1, in), hsv(hue + .75f, .85f, 1, in), ph / 2);
      gfx::rect(g, ux + 2, uy + 2, pw - 4, ph - 4, bg, ph / 2 - 2);
    }
    float lx = ux + 15;
    for (int i = 0; i < 5; ++i) {
      float u = ease(200 + i * 90, 380), wave = calm ? 0.f : 2.2f * std::sin(float(t) * 3 - i * .7f);
      gfx::text(g, ui::F_KEY, L[i], lx, lineTop(ui::F_KEY, uy, ph) + drop(u) + wave * u, hsv(hue + .1f + i * .08f, .45f, 1, u * a));
      lx += lw[i] + 3;
    }
    return 16 + pw;
  }
  }
}
static float wordmark(gfx::Gfx& g, float x, float y, float a, Color bg) {
  const float d = 40;
  gfx::rectGrad(g, x, y, d, d, ui::alpha(rgb(0xffffff), 0.9f * a), ui::alpha(rgb(0xffffff), 0.12f * a), ui::alpha(rgb(0xff0033), 0.95f * a),
                ui::alpha(rgb(0xffffff), 0.12f * a), d / 2);
  gfx::rect(g, x + 1.5f, y + 1.5f, d - 3, d - 3, bg, d / 2 - 1.5f);
  if (brandRect) {
    float pw = 25, ph = 17.5f, px = x + (d - pw) / 2, py = y + (d - ph) / 2;
    gfx::rect(g, px, py, pw, ph, ui::alpha(rgb(0xff0033), a), 5);
    gfx::triangle(g, px + pw * 0.40f, py + ph * 0.28f, px + pw * 0.40f, py + ph * 0.72f, px + pw * 0.67f, py + ph * 0.5f, ui::alpha(rgb(0xffffff), a));
  } else {
    float c = 22, cx = x + (d - c) / 2, cy = y + (d - c) / 2;
    gfx::rectGrad(g, cx, cy, c, c, ui::alpha(ui::A2, a), ui::alpha(ui::A1, a), ui::alpha(ui::A1, a), ui::alpha(ui::A1, a), c / 2);
    gfx::triangle(g, cx + c * 0.38f, cy + c * 0.27f, cx + c * 0.38f, cy + c * 0.73f, cx + c * 0.75f, cy + c * 0.5f, ui::alpha(rgb(0xffffff), a));
  }
  float tx = x + d + 14;
  std::string main = brandName, tail;
  if (main.size() > 3 && main.compare(main.size() - 3, 3, "360") == 0) { tail = "360"; main.resize(main.size() - 3); }
  bool gap = !main.empty() && main.back() == ' ';
  while (!main.empty() && main.back() == ' ') main.pop_back();
  float w = gfx::text(g, ui::F_LOGO, main, tx, y + 4, ui::alpha(ui::TEXT, a));
  float w2 = tail.empty() ? 0 : gfx::text(g, ui::F_LOGOL, tail, tx + w + (gap ? 12 : 4), y + 4, ui::alpha(ui::TEXT, 0.85f * a), 0, gap ? 3 : 1);
  const float uw = ultraBadge(g, tx + w + (tail.empty() ? 0 : (gap ? 12 : 4) + w2), y, d, a, bg);  // selo ULTRA
  return d + 14 + w + 12 + w2 + uw;
}

// Ícones do Phosphor (icons.hpp): atlas branco com o alfa do SVG, tingido na hora. big = 48 px, senão 24 px; desenhados
// no tamanho exato do atlas e em pixel inteiro, para não borrar.
static gfx::Tex iconTex;
static void loadIcons(gfx::Gfx& g) {
  std::vector<unsigned char> rgba((size_t)icons::W * icons::H * 4, 255);
  for (int i = 0; i < icons::W * icons::H; i++) rgba[(size_t)i * 4 + 3] = icons::ALPHA[i];
  iconTex = gfx::makeImage(g, icons::W, icons::H, VK_FORMAT_R8G8B8A8_UNORM, true);
  gfx::upload(g, iconTex, rgba.data(), rgba.size());
}
static void glyph(gfx::Gfx& g, int which, bool big, float x, float y, Color c) {
  int row=(g.scale > 1 ? 2 : 0) + (big ? 0 : 1), top=0;
  for (int i=0;i<row;++i) top+=icons::SIZES[i];
  const float s = (float)icons::SIZES[row], u = (float)(which * icons::CELL), v = (float)top;
  gfx::imagePart(g, iconTex, std::round(x), std::round(y), s / std::max(1.f,g.scale), s / std::max(1.f,g.scale), u / icons::W, v / icons::H, (u + s) / icons::W, (v + s) / icons::H, c);
}

// O UV usa a linha do peso escolhido; o tamanho do quad é o da rasterização.
static Color hsv(float h, float s, float v, float a = 1) {
  h = h - std::floor(h);
  float r = std::abs(h * 6 - 3) - 1, gr = 2 - std::abs(h * 6 - 2), b = 2 - std::abs(h * 6 - 4);
  auto ch = [&](float c) { return v * (1 - s + s * std::clamp(c, 0.f, 1.f)); };
  return {ch(r), ch(gr), ch(b), a};
}
// Seletor estilo RGB: borda arco-íris que gira, halo da mesma cor e pulso ao apertar A.
// maxBottom recorta a borda inferior (área útil termina em 646).
static void rgbRing(gfx::Gfx& g, float x, float y, float w, float h, float radius, float alpha, float maxBottom = 646, bool hollow = false) {
  if (alpha <= 0.01f) return;
  // oco: o cartão opaco desenhado por cima esconde o miolo do anel e do brilho; não pinta esses pixels
  float hb = std::min(y + h, maxBottom) - radius;
  float hx0 = hollow ? x + radius : 0, hy0 = hollow ? y + radius : 0, hx1 = hollow ? x + w - radius : 0, hy1 = hollow ? hb : 0;
  double t = ui::cardNow / 1000.0;
  float press = std::clamp((ui::cardNow - ui::cardPressAt) / 300.f, 0.f, 1.f), pulse = press < 1 ? std::sin(3.1415926f * press) : 0.f;
  float hue = float(std::fmod(t * 0.35, 1.0)), thick = 4 + 3 * pulse;
  if (!ui::rgbSelector) {
    float rh = std::min(h + 2 * thick, maxBottom - (y - thick));
    if (rh > 0) gfx::rect(g, x - thick, y - thick, w + 2 * thick, rh, ui::alpha(rgb(0xffffff), alpha), radius + thick);
    return;
  }
  Color c0 = hsv(hue, .85f, 1, alpha), c1 = hsv(hue + .25f, .85f, 1, alpha), c2 = hsv(hue + .5f, .85f, 1, alpha), c3 = hsv(hue + .75f, .85f, 1, alpha);
  float glow = (0.35f + 0.45f * pulse) * alpha, gx = x - thick - 10, gy = y - thick - 10, gw = w + 2 * thick + 20, gh = std::min(h + 2 * thick + 20, maxBottom - gy);
  if (gh > 0 && !ui::reduced()) gfx::rectGradHollow(g, gx, gy, gw, gh, ui::alpha(c0, glow), ui::alpha(c1, glow), ui::alpha(c2, glow), ui::alpha(c3, glow), radius + 14, 16, hx0, hy0, hx1, hy1);
  float rh = std::min(h + 2 * thick, maxBottom - (y - thick));
  if (rh > 0) gfx::rectGradHollow(g, x - thick, y - thick, w + 2 * thick, rh, c0, c1, c2, c3, radius + thick, 1, hx0, hy0, hx1, hy1);
}
// Fundo de painel modal: véu escuro na tela + sombra + cartão. Com o cartão já opaco, o véu e a sombra pulam o
// miolo que ele cobre (a 1080p, quase 1 milhão de pixels a menos por camada).
static void panelBackdrop(gfx::Gfx& g, float dim, float x, float y, float w, float h, float radius, float sdx, float sdy, float blur, float shadowA, Color panel) {
  bool opaque = panel.a >= .999f;
  float hx0 = opaque ? x + radius : 0, hy0 = opaque ? y + radius : 0, hx1 = opaque ? x + w - radius : 0, hy1 = opaque ? y + h - radius : 0;
  if (dim > 0) { float p[4] = {1e6f, 1e6f, 0, 1}; Color c{0, 0, 0, dim}; gfx::quadHollow(g, p, 0, 0, ui::W, ui::H, c, c, c, c, hx0, hy0, hx1, hy1); }
  if (shadowA > 0) gfx::rectHollow(g, x + sdx, y + sdy, w, h, {0, 0, 0, shadowA}, radius, blur, hx0, hy0, hx1, hy1);
  gfx::rect(g, x, y, w, h, panel, radius);
}

// ---------------------------------------------------------------- painel de comentários animado
// Lista lateral à direita (o vídeo continua visível): cartões com avatar, insígnias de fixado e coração do autor,
// seletor com mola que abraça o cartão aberto, respostas em cascata, abas LB/RB com píldora deslizante,
// esqueleto pulsante ao carregar e próxima página automática perto do fim.
struct CommentsView {
  float open = 0, ringY = 0, ringH = 0, vy = 0, vh = 0, acc = 0, scroll = 0, scrollTarget = 0, tabX = 0, tabV = 0;
  float inner = 0, overflow = 0, step = 60;   // rolagem dentro de um comentário maior que a área
  std::vector<float> baseH, shownH;            // altura fechada (cache) e altura animada de cada cartão
  // Linhas já quebradas: o texto de cada comentário é quebrado uma vez, não a cada quadro.
  std::vector<std::vector<std::string>> shortLines, replyLines;
  std::vector<std::string> longLines; int longFor = -1; float longW = 0;
  std::string replyFor; size_t replyCount = 0; float replyW = 0;
  // As mesmas linhas já "armadas" (GlyphRun): desenhar não passa pelo texto de novo.
  std::vector<std::vector<gfx::GlyphRun>> shortRuns, replyRuns;
  std::vector<gfx::GlyphRun> longRuns;
  uint32_t runGeneration = 0;
  float layoutW = 0; uint64_t layoutPage = ~0ull; bool layoutNewest = false;
  int lastSel = -1; uint64_t selAt = 0, repliesAt = 0, pulseAt = 0;
  bool ringReady = false, wasRepliesLoading = false;
};
struct CommentsGeom { float x, y, w, h, tabsY, tabH, listTop, listBottom, cardX, cardW, pad, avatar, textX, textW; };
static CommentsGeom commentsGeom(gfx::Gfx& g, float open) {
  CommentsGeom c;
  c.w = ui::large ? std::min(ui::W - 80, 700.f) : std::min(ui::W - 80, 580.f);
  c.x = ui::W - c.w - 24 + (1 - open) * (c.w + 48);
  c.y = 24; c.h = ui::H - 48;
  c.tabsY = c.y + 22 + g.fonts[ui::F_BIG].lineH + 8;
  c.tabH = g.fonts[ui::F_SMALL].lineH + 14;
  c.listTop = c.tabsY + c.tabH + 16;
  c.listBottom = c.y + c.h - 60;
  c.cardX = c.x + 18; c.cardW = c.w - 36 - 10;
  c.pad = 14; c.avatar = ui::large ? 46 : 38;
  c.textX = c.cardX + c.pad + c.avatar + 12; c.textW = c.cardX + c.cardW - c.pad - c.textX;
  return c;
}
static void heartShape(gfx::Gfx& g, float cx, float cy, float s, Color c) {
  float r = s * 0.28f;
  gfx::rect(g, cx - s * 0.5f, cy - s * 0.36f, 2 * r, 2 * r, c, r);
  gfx::rect(g, cx + s * 0.5f - 2 * r, cy - s * 0.36f, 2 * r, 2 * r, c, r);
  gfx::triangle(g, cx - s * 0.5f + 0.4f, cy - s * 0.08f, cx + s * 0.5f - 0.4f, cy - s * 0.08f, cx, cy + s * 0.44f, c);
}
static std::string firstLetter(const std::string& name) {
  size_t i = !name.empty() && name[0] == '@' ? 1 : 0;
  if (i >= name.size()) return "?";
  unsigned char c = (unsigned char)name[i];
  size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
  std::string out = name.substr(i, n);
  if (n == 1 && out[0] >= 'a' && out[0] <= 'z') out[0] = char(out[0] - 32);
  return out;
}
static Color avatarColor(const std::string& name) {
  uint32_t h = 2166136261u; for (unsigned char c : name) h = (h ^ c) * 16777619u;
  return hsv((h % 360) / 360.f, .55f, .78f);
}
static void avatar(gfx::Gfx& g, const std::string& name, float x, float y, float d, float a) {
  gfx::rect(g, x, y, d, d, ui::alpha(avatarColor(name), a), d / 2);
  int f = d >= 40 ? ui::F_SMALL : ui::F_TINY;
  gfx::text(g, f, firstLetter(name), x + d / 2, y + (d - g.fonts[f].size) / 2 - 1, ui::alpha(rgb(0xffffff), a), 1);
}
// Avatar das respostas acompanha a fonte (texto grande) e define o recuo delas.
static float replyAvatar(gfx::Gfx& g) { return std::max(18.f, g.fonts[ui::F_TINY].lineH * .95f); }
static float replyIndent(gfx::Gfx& g) { return replyAvatar(g) + 16; }
// Altura de um cartão: cabeçalho, texto (3 linhas fechado, inteiro aberto), linha de curtidas e respostas abertas.
static float commentCardH(gfx::Gfx& g, const CommentsGeom& c, size_t bodyLines, const std::vector<std::vector<std::string>>* replies) {
  float head = g.fonts[ui::F_SMALL].lineH + g.fonts[ui::F_TINY].lineH + 4;
  float h = c.pad + head + 6 + bodyLines * g.fonts[ui::F_BODY].lineH + 8 + g.fonts[ui::F_SMALL].lineH + c.pad;
  if (replies) {
    h += 10;
    if (replies->empty()) h += g.fonts[ui::F_SMALL].lineH + 8;
    for (const auto& r : *replies) h += g.fonts[ui::F_TINY].lineH + 2 + r.size() * g.fonts[ui::F_SMALL].lineH + 12;
  }
  return h;
}
static void skeletonCard(gfx::Gfx& g, const CommentsGeom& c, float y, float h, double t, int i, float clipBot) {
  gfx::rect(g, c.cardX, y, c.cardW, std::min(h, clipBot - y), ui::alpha(rgb(0xffffff), .03f), 16);
  auto bar = [&](float bx, float by, float bw, float bh, float r) {
    if (by + bh > clipBot) return;
    float wave = .06f + .06f * (0.5f + 0.5f * std::sin(float(t) * 4.2f - (bx + by) / 90.f - i * 0.7f));
    gfx::rect(g, bx, by, bw, bh, ui::alpha(rgb(0xffffff), wave), r);
  };
  bar(c.cardX + c.pad, y + c.pad, c.avatar, c.avatar, c.avatar / 2);
  bar(c.textX, y + c.pad + 2, c.textW * .35f, 12, 6);
  bar(c.textX, y + c.pad + 24, c.textW * .95f, 12, 6);
  bar(c.textX, y + c.pad + 44, c.textW * .7f, 12, 6);
}

// Textos de los comentarios ya cortados en líneas y armados. Se hace una vez por comentario: con el panel abierto, todo
// lo que falte; con el panel cerrado, de "budget" en "budget" mientras la CPU descansa (8.1.3).
static void commentsLayout(gfx::Gfx& g, CommentsView& v, PlayerExtras& ex, const CommentsGeom& c, int budget) {
  const auto& items = ex.page.items; int count = (int)items.size();
  // Página nova, ordem nova ou largura nova: recalcula as alturas fechadas.
  if (v.layoutPage != ex.pageAt || v.layoutW != c.textW || v.layoutNewest != ex.newest || (int)v.baseH.size() > count || v.runGeneration != g.fontGeneration) {
    v.runGeneration = g.fontGeneration; v.shortRuns.clear(); v.replyFor = "\x01";
    v.baseH.clear(); v.shownH.clear(); v.shortLines.clear(); v.longFor = -1; v.layoutPage = ex.pageAt; v.layoutW = c.textW; v.layoutNewest = ex.newest;
    v.scroll = v.scrollTarget = 0; v.inner = 0; v.lastSel = -1;
  }
  for (; (int)v.baseH.size() < count && budget > 0; --budget) {
    v.shortLines.push_back(gfx::wrap(g, ui::F_BODY, items[v.baseH.size()].text, c.textW, 3));
    v.shortRuns.emplace_back(v.shortLines.back().size());
    for (size_t k = 0; k < v.shortLines.back().size(); ++k) gfx::makeRun(g, ui::F_BODY, v.shortLines.back()[k], v.shortRuns.back()[k]);
    float h = commentCardH(g, c, v.shortLines.back().size(), nullptr);
    v.baseH.push_back(h); v.shownH.push_back(h);
  }
}
// Texto entero del comentario seleccionado (el panel abre con el primero seleccionado).
static void commentsLong(gfx::Gfx& g, CommentsView& v, PlayerExtras& ex, const CommentsGeom& c, int sel) {
  v.longLines = gfx::wrap(g, ui::F_BODY, ex.page.items[(size_t)sel].text, c.textW, 60); v.longFor = sel; v.longW = c.textW;
  v.longRuns.assign(v.longLines.size(), {});
  for (size_t k = 0; k < v.longLines.size(); ++k) gfx::makeRun(g, ui::F_BODY, v.longLines[k], v.longRuns[k]);
}
static void drawComments(gfx::Gfx& g, CommentsView& v, PlayerExtras& ex, bool visible, i18n::Lang lang, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  v.open += ((visible ? 1.f : 0.f) - v.open) * ui::ease(visible ? .2f : .3f);
  if (!visible && v.open < 0.01f) { v.open = 0; v.ringReady = false; return; }
  auto c = commentsGeom(g, v.open);
  double t = now / 1000.0;
  // Sem recorte na GPU: nada da lista pode sair do painel (cabeçalho e rodapé cobrem o resto).
  const float clipTop = c.y + 6, clipBot = c.y + c.h - 6;
  float bodyH = g.fonts[ui::F_BODY].lineH, smallH = g.fonts[ui::F_SMALL].lineH, tinyH = g.fonts[ui::F_TINY].lineH;
  const auto& items = ex.page.items; int count = (int)items.size();
  int sel = std::clamp(ex.selected, 0, std::max(0, count - (ex.page.error.empty() ? 1 : 0)));
  ex.selected = sel;
  commentsLayout(g, v, ex, c, INT_MAX);
  if (sel != v.lastSel) { v.selAt = now; v.inner = 0; v.lastSel = sel; }
  if (sel < count && (v.longFor != sel || v.longW != c.textW)) commentsLong(g, v, ex, c, sel);
  if (v.replyFor != ex.repliesFor || v.replyCount != ex.replies.items.size() || v.replyW != c.textW) {
    v.replyLines.clear(); v.replyFor = ex.repliesFor; v.replyCount = ex.replies.items.size(); v.replyW = c.textW;
    v.replyRuns.clear();
    for (const auto& r : ex.replies.items) {
      v.replyLines.push_back(gfx::wrap(g, ui::F_SMALL, r.text, c.textW - replyIndent(g), 4));
      v.replyRuns.emplace_back(v.replyLines.back().size());
      for (size_t k = 0; k < v.replyLines.back().size(); ++k) gfx::makeRun(g, ui::F_SMALL, v.replyLines.back()[k], v.replyRuns.back()[k]);
    }
  }
  if (v.wasRepliesLoading && !ex.repliesLoading) v.repliesAt = now;
  v.wasRepliesLoading = ex.repliesLoading;
  // Altura alvo: o selecionado abre por inteiro (e com as respostas, se abertas).
  const float gap = 10, viewH = c.listBottom - c.listTop;
  float selTop = 0, selH = 0, total = 0;
  for (int i = 0; i < count; ++i) {
    bool isSel = i == sel;
    bool rep = isSel && !ex.repliesFor.empty() && ex.repliesFor == items[i].id;
    float target = isSel ? commentCardH(g, c, v.longLines.size(), rep ? &v.replyLines : nullptr) : v.baseH[i];
    if (isSel) { selTop = total; selH = target; }
    v.shownH[i] += (target - v.shownH[i]) * ui::ease(.22f);
    total += target + gap;
  }
  bool skeleton = ex.loading || (!ex.loaded && count == 0);
  int skeletons = ex.loading ? (count ? 2 : 4) : 0;
  float skeletonH = c.pad * 2 + c.avatar + 26;
  bool retryCard = !ex.page.error.empty() && count > 0;
  float tailH = skeletons ? skeletons * (skeletonH + gap) : retryCard ? smallH * 2 + 40 + gap : 0;
  if (sel == count && retryCard) { selTop = total; selH = smallH * 2 + 40; }
  total += tailH;
  // Rolagem: mantém o cartão selecionado inteiro na área; cartões longos rolam por dentro.
  v.step = bodyH * 3; v.overflow = std::max(0.f, selH - viewH);
  if (v.overflow > 0) v.scrollTarget = selTop + std::clamp(v.inner, 0.f, v.overflow);
  else {
    if (selTop < v.scrollTarget + 4) v.scrollTarget = selTop - 4;
    if (selTop + selH > v.scrollTarget + viewH - 4) v.scrollTarget = selTop + selH - viewH + 4;
  }
  v.scrollTarget = std::clamp(v.scrollTarget, 0.f, std::max(0.f, total - viewH));
  v.scroll += (v.scrollTarget - v.scroll) * ui::ease(.2f);
  // Próxima página automática perto do fim.
  if (!ex.loading && ex.page.error.empty() && !ex.page.continuation.empty() && count && count < 100 && sel >= count - 3) ex.request(true);

  // ---- fundo
  panelBackdrop(g, .38f * v.open, c.x, c.y, c.w, c.h, 24, -6, 10, 36, .6f * v.open, ui::SURFACE);
  gfx::vgrad(g, c.x, c.y, c.w, 140, ui::alpha(ui::A1, .07f), ui::alpha(ui::A1, 0), 24);

  // ---- lista (o cabeçalho e o rodapé são pintados por cima e fazem o recorte)
  float y = c.listTop - v.scroll, animTop = 0;
  // posição animada do selecionado, para a mola do seletor
  for (int i = 0; i < count; ++i) { if (i == sel) break; animTop += v.shownH[i] + gap; }
  float ringTY = c.listTop - v.scroll + animTop, ringTH = sel < count ? v.shownH[sel] : selH;
  if (sel == count) ringTY = c.listTop - v.scroll + selTop;
  if (!v.ringReady) { v.ringY = ringTY; v.ringH = ringTH; v.vy = v.vh = 0; v.ringReady = true; }
  float tabT = ex.newest ? 1.f : 0.f;
  for (v.acc += ui::dt60; v.acc >= 1; v.acc -= 1) {  // molas em passos fixos de 60 Hz
    v.vy = (v.vy + (ringTY - v.ringY) * .2f) * .7f; v.ringY += v.vy;
    v.vh = (v.vh + (ringTH - v.ringH) * .2f) * .7f; v.ringH += v.vh;
    v.tabV = (v.tabV + (tabT - v.tabX) * .2f) * .7f; v.tabX += v.tabV;
  }
  if (ui::fxOff()) { v.ringY = ringTY; v.ringH = ringTH; v.tabX = tabT; v.vy = v.vh = v.tabV = 0; }
  if (count || retryCard) {
    float ry = std::max(v.ringY, clipTop + 12), rh = v.ringY + std::max(20.f, v.ringH) - ry;
    if (rh > 8) rgbRing(g, c.cardX, ry, c.cardW, rh, 16, v.open, clipBot, true);
  }
  for (int i = 0; i < count; ++i) {
    float h = v.shownH[i];
    if (y > c.listBottom + 20) break;
    if (y + h < c.listTop - 20) { y += h + gap; continue; }
    const auto& cm = items[i]; bool isSel = i == sel;
    // entrada em cascata quando a página chega
    float k = std::clamp((float(now - ex.pageAt) - std::min(i, 10) * 45.f) / 320.f, 0.f, 1.f);
    if (ex.pageAt == 0) k = 1;
    float ek = 1 - (1 - k) * (1 - k) * (1 - k), a = ek * v.open, cx = c.cardX + 40 * (1 - ek);
    float flash = isSel ? std::max(0.f, 1 - float(now - v.selAt) / 350.f) : 0;
    float cy0 = std::max(y, clipTop), cy1 = std::min(y + h, clipBot);
    if (cy1 > cy0) {
      gfx::rect(g, cx, cy0, c.cardW, cy1 - cy0, isSel ? ui::alpha(ui::SURFACE2, a) : ui::alpha(rgb(0xffffff), .035f * a), 16);
      if (flash > 0) gfx::rect(g, cx, cy0, c.cardW, cy1 - cy0, ui::alpha(rgb(0xffffff), .10f * flash * a), 16);
    }
    float bottom = y + h - c.pad + 2;  // linhas além da altura animada ficam escondidas
    float tx = c.textX - c.cardX + cx, ty = y + c.pad;
    // avatar (o selecionado ganha um anel colorido girando)
    float ax = cx + c.pad, ay = y + c.pad;
    bool headIn = ay > clipTop && ay + c.avatar < clipBot;
    if (headIn) {
    if (isSel && ui::rgbSelector && !ui::reduced()) {
      float hue = float(std::fmod(t * .35, 1.0));
      gfx::rectGrad(g, ax - 3, ay - 3, c.avatar + 6, c.avatar + 6, hsv(hue, .85f, 1, a), hsv(hue + .25f, .85f, 1, a), hsv(hue + .5f, .85f, 1, a), hsv(hue + .75f, .85f, 1, a), c.avatar / 2 + 3);
    }
    avatar(g, cm.author, ax, ay, c.avatar, a);
    // autor (criador em pílula), insígnias e tempo
    float nameW = std::min(gfx::textWidth(g, ui::F_SMALL, cm.author), c.textW * .6f);
    if (cm.creator) gfx::rect(g, tx - 6, ty - 1, nameW + 12, smallH + 2, ui::alpha(rgb(0x3f3f46), a), (smallH + 2) / 2);
    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, cm.author, c.textW * .6f), tx, ty, ui::alpha(ui::TEXT, a));
    float bx = tx + nameW + (cm.creator ? 14 : 10), bh = smallH - 2;
    auto badge = [&](const char* label, Color fg, bool heart) {
      float lw = gfx::textWidth(g, ui::F_TINY, label), bw = lw + 18 + (heart ? 14 : 0);
      if (bx + bw > tx + c.textW) return;
      gfx::rect(g, bx, ty + 1, bw, bh, ui::alpha(fg, .16f * a), bh / 2);
      float lx = bx + 9;
      if (heart) { float beat = 1 + .18f * std::max(0.f, std::sin(float(t) * 6.f)) * (isSel ? 1 : 0); heartShape(g, lx + 5, ty + 1 + bh / 2, 10 * beat, ui::alpha(fg, a)); lx += 14; }
      gfx::text(g, ui::F_TINY, label, lx, ty + 1 + (bh - g.fonts[ui::F_TINY].size) / 2 - 1, ui::alpha(fg, a));
      bx += bw + 6;
    };
    if (cm.pinned) badge(tr(K::CommentPinned), rgb(0xffd23f), false);
    if (cm.hearted) badge(tr(K::CommentHearted), rgb(0xff5a7a), true);
    gfx::text(g, ui::F_TINY, cm.time, tx, ty + smallH + 2, ui::alpha(ui::FAINT, a));
    }
    ty += smallH + tinyH + 4 + 6;
    // texto
    const auto& lines = isSel ? v.longLines : v.shortLines[(size_t)i];
    const auto& runs = isSel ? v.longRuns : v.shortRuns[(size_t)i];
    for (size_t li = 0; li < lines.size(); ++li) {
      if (ty + bodyH > bottom - smallH - 8) break;
      if (ty + bodyH > c.listTop - 10 && ty < c.listBottom + 10) {
        Color lc = ui::alpha(isSel ? ui::TEXT : rgb(0xd4d4d8), a);
        if (li < runs.size() && runs[li].ok && !runs[li].glyphs.empty()) gfx::drawRun(g, runs[li], tx, ty, c.textW, lc);
        else gfx::textBox(g, ui::F_BODY, lines[li], tx, ty, c.textW, lc);
      }
      ty += bodyH;
    }
    // linha de curtidas e respostas
    float ly = std::min(ty + 8, bottom - smallH);
    if (ly + smallH <= bottom + 1) ty = ly + smallH;
    if (ly + smallH <= bottom + 1 && ly > clipTop && ly + smallH < clipBot) {
      heartShape(g, tx + 7, ly + smallH / 2, 13, ui::alpha(ui::MUTED, a));
      float lx = tx + 20 + gfx::text(g, ui::F_SMALL, cm.likes, tx + 20, ly, ui::alpha(ui::MUTED, a)) + 22;
      if (!cm.replies.empty()) {
        bool openR = isSel && ex.repliesFor == cm.id;
        Color rc = ui::alpha(XX, a); float ts = smallH * .32f, tcy = ly + smallH / 2;
        if (openR) gfx::triangle(g, lx, tcy - ts * .6f, lx + 2 * ts, tcy - ts * .6f, lx + ts, tcy + ts * .7f, rc);
        else gfx::triangle(g, lx + ts * .3f, tcy - ts, lx + ts * .3f, tcy + ts, lx + ts * 1.6f, tcy, rc);
        gfx::text(g, ui::F_SMALL, cm.replies + " " + tr(K::CommentReplies), lx + 2 * ts + 6, ly, rc);
      }
      ty = ly + smallH;
    }
    // respostas
    if (isSel && !ex.repliesFor.empty() && ex.repliesFor == cm.id) {
      float rd = replyAvatar(g), ry = ty + 10, rx = tx + replyIndent(g);
      float th0 = std::max(ry, clipTop), th1 = std::min({bottom, y + h - c.pad, clipBot}) - 4;
      if (th1 > th0) gfx::rect(g, tx + 2 + rd / 2 - 1, th0, 2, th1 - th0, ui::alpha(rgb(0x3f3f46), a), 1);
      if (ex.repliesLoading || ex.replies.items.empty()) {
        if (ry + smallH <= bottom && ry > clipTop && ry + smallH < clipBot) {
          if (ex.repliesLoading) for (int d = 0; d < 3; ++d) {
            float bounce = std::max(0.f, std::sin(float(t) * 7 - d * .8f)) * 5;
            gfx::rect(g, rx + d * 14, ry + smallH / 2 - 4 - bounce, 8, 8, ui::alpha(XX, a), 4);
          } else gfx::text(g, ui::F_SMALL, tr(!ex.replies.error.empty() ? K::CommentsFailed : K::CommentsEmpty), rx, ry, ui::alpha(ui::MUTED, a));
        }
      }
      int ri = 0;
      for (const auto& r : ex.replies.items) {
        float rk = std::clamp((float(now - v.repliesAt) - ri * 60.f) / 260.f, 0.f, 1.f), ra = a * rk, off = 16 * (1 - rk);
        if (ry + tinyH > bottom) break;
        if (ry > clipTop && ry + tinyH < clipBot) {
        avatar(g, r.author, tx + 2, ry, rd, ra);
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, r.author, c.textW - replyIndent(g) - 6) + (r.likes != "0" ? "   ·   " + r.likes : ""), rx + off, ry, ui::alpha(ui::MUTED, ra));
        }
        ry += tinyH + 2;
        const auto& rlines = v.replyLines[(size_t)ri];
        for (size_t li = 0; li < rlines.size(); ++li) {
          if (ry + smallH > bottom) break;
          if (ry + smallH > c.listTop - 10 && ry < c.listBottom + 10) {
            Color lc = ui::alpha(rgb(0xd4d4d8), ra);
            const auto* run = (size_t)ri < v.replyRuns.size() && li < v.replyRuns[(size_t)ri].size() ? &v.replyRuns[(size_t)ri][li] : nullptr;
            if (run && run->ok && !run->glyphs.empty()) gfx::drawRun(g, *run, rx + off, ry, c.textW - replyIndent(g), lc);
            else gfx::textBox(g, ui::F_SMALL, rlines[li], rx + off, ry, c.textW - replyIndent(g), lc);
          }
          ry += smallH;
        }
        ry += 12; ++ri;
      }
    }
    y += h + gap;
  }
  if (skeletons) for (int i = 0; i < skeletons; ++i) { if (y < c.listBottom + 20) { if (y > clipTop) skeletonCard(g, c, y, skeletonH, t, i, clipBot); } y += skeletonH + gap; }
  else if (retryCard && y < c.listBottom + 20) {
    float rh = smallH * 2 + 40;
    gfx::rect(g, c.cardX, y, c.cardW, rh, ui::alpha(rgb(0xffffff), .035f * v.open), 16);
    for (const auto& line : gfx::wrap(g, ui::F_SMALL, tr(K::CommentsFailed), c.cardW - 40, 2))
      { gfx::text(g, ui::F_SMALL, line, c.cardX + 20, y + 20, ui::alpha(ui::MUTED, v.open)); y += smallH; }
  }
  // estado vazio / erro inicial
  if (!count && !skeleton) {
    const char* message = tr(!ex.page.error.empty() ? K::CommentsFailed : K::CommentsEmpty);
    float my = c.listTop + 40;
    heartShape(g, c.x + c.w / 2, my + 20, 40 + 4 * std::sin(float(t) * 3), ui::alpha(ui::FAINT, v.open));
    my += 70;
    for (const auto& line : gfx::wrap(g, ui::F_BODY, message, c.w - 80, 3)) { gfx::text(g, ui::F_BODY, line, c.x + c.w / 2, my, ui::alpha(ui::MUTED, v.open), 1); my += bodyH; }
  }

  // ---- cabeçalho por cima (recorta a lista)
  gfx::rect(g, c.x, c.y, c.w, c.listTop - c.y, ui::SURFACE, 24);
  gfx::rect(g, c.x, c.y + 24, c.w, c.listTop - c.y - 24, ui::SURFACE);
  gfx::vgrad(g, c.x, c.y, c.w, 140, ui::alpha(ui::A1, .07f), ui::alpha(ui::A1, 0), 24);
  gfx::vgrad(g, c.x, c.listTop, c.w, 14, ui::SURFACE, ui::alpha(ui::SURFACE, 0));  // a lista some suave embaixo do cabeçalho
  gfx::text(g, ui::F_BIG, tr(K::Comments), c.x + 30, c.y + 22, ui::alpha(ui::TEXT, v.open));
  if (count) {
    std::string pos = std::to_string(sel + 1 > count ? count : sel + 1) + " / " + std::to_string(count) + (ex.page.continuation.empty() ? "" : "+");
    float pulse = std::max(0.f, 1 - float(now - v.selAt) / 300.f);
    gfx::text(g, ui::F_SMALL, pos, c.x + c.w - 30, c.y + 30, ui::alpha(ui::mix(ui::MUTED, ui::TEXT, pulse), v.open), 2);
  }
  // abas com píldora deslizante (mola)
  const char* tabs[2] = {tr(K::CommentsTop), tr(K::CommentsNewest)};
  float tw[2], tx0[2], txx = c.x + 30;
  for (int i = 0; i < 2; ++i) { tw[i] = gfx::textWidth(g, ui::F_SMALL, tabs[i]) + 32; tx0[i] = txx; txx += tw[i] + 8; }
  float px = tx0[0] + (tx0[1] - tx0[0]) * v.tabX, pw = tw[0] + (tw[1] - tw[0]) * std::clamp(v.tabX, 0.f, 1.f);
  gfx::rect(g, tx0[0] - 2, c.tabsY - 2, txx - tx0[0] - 4, c.tabH + 4, ui::alpha(rgb(0xffffff), .05f * v.open), (c.tabH + 4) / 2);
  gfx::rect(g, px, c.tabsY, pw, c.tabH, ui::alpha(rgb(0xf5f5f7), v.open), c.tabH / 2);
  for (int i = 0; i < 2; ++i) {
    float on = 1 - std::min(1.f, std::abs(v.tabX - i));
    gfx::text(g, ui::F_SMALL, tabs[i], tx0[i] + tw[i] / 2, c.tabsY + (c.tabH - g.fonts[ui::F_SMALL].size) / 2 - 1, ui::alpha(ui::mix(ui::MUTED, ui::INK, on), v.open), 1);
  }
  // ---- barra de rolagem
  if (total > viewH && count) {
    float th = std::max(30.f, viewH * viewH / total), ty = c.listTop + (viewH - th) * std::clamp(v.scroll / (total - viewH), 0.f, 1.f);
    gfx::rect(g, c.x + c.w - 14, c.listTop, 4, viewH, ui::alpha(rgb(0xffffff), .05f * v.open), 2);
    gfx::rect(g, c.x + c.w - 14, ty, 4, th, ui::alpha(ui::rgbSelector ? hsv(float(std::fmod(t * .35, 1.0)), .7f, 1) : rgb(0xa1a1aa), .8f * v.open), 2);
  }
  // ---- rodapé por cima
  gfx::rect(g, c.x, c.listBottom, c.w, c.y + c.h - c.listBottom, ui::SURFACE, 24);
  gfx::rect(g, c.x, c.listBottom, c.w, c.y + c.h - c.listBottom - 24, ui::SURFACE);
  gfx::vgrad(g, c.x, c.listBottom - 14, c.w, 14, ui::alpha(ui::SURFACE, 0), ui::SURFACE);
  float hy = c.y + c.h - 44, hx = hint(g, c.x + 30, hy, tr(K::BtnVertical), XG, tr(K::Scroll));
  if (sel < count && !items[sel].replyToken.empty()) hx = hint(g, hx, hy, "A", XA, tr(ex.repliesFor == items[sel].id ? K::CommentHideReplies : K::CommentShowReplies));
  else if (!ex.page.error.empty()) hx = hint(g, hx, hy, "A", XA, tr(K::Open));
  float lbw = buttonGlyph(g, hx, hy, "LB", XG); hx = hint(g, hx + lbw + 4, hy, "RB", XG, tr(K::CommentsSort));
  float backW = (ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24) + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::Back));
  if (hx + backW < c.x + c.w - 18) hint(g, hx, hy, "B", XB, tr(K::Back));
}

// ---------------------------------------------------------------- temporizador de apagado animado
// Igual a mockups/temporizador.html: reloj com anel que enche com mola, lua que acende, pastilhas 4×2 com o seletor,
// hora exata do desligamento, contagem regressiva ao vivo, aviso final com círculo vermelho e fade para preto.
struct SleepView {
  float open = 0, warn = 0, fill = 0, fv = 0, acc = 0, ringX = 0, ringY = 0, rvx = 0, rvy = 0, moonOff = 1, moonV = 0;
  bool ringReady = false;
  int lastSel = -1, dir = 0, bumpDir = 0, lastWarnSecond = -1;
  uint64_t changeAt = 0, applyAt = 0, bumpAt = 0, warnBeatAt = 0;
};
// Hora local daqui a `seconds`; vazio quando o relógio do sistema não parece acertado.
static std::string clockIn(double seconds) {
  std::time_t t = std::time(nullptr);
  if (t < 1577836800) return {};
  t += (std::time_t)seconds;
  std::tm* tm = std::localtime(&t);
  if (!tm) return {};
  char b[8]; std::snprintf(b, sizeof b, "%02d:%02d", tm->tm_hour, tm->tm_min);
  return b;
}
static void dotRing(gfx::Gfx& g, float cx, float cy, float r, float from, float span, float w, Color a, Color b) {
  (void)from;  // um só quad com a distância do arco (antes eram ~100 pontos por anel)
  gfx::arc(g, cx, cy, r, w, std::min(span, 1.f), a, b);
}
// ---------- "Tu año en Tube360": telas animadas com as estatísticas do ano (year_stats.hpp) ----------
struct RecapView {
  bool open = false, prompt = false; int year = 0, slide = 0; uint64_t slideAt = 0, openAt = 0;
  yearstats::Year::Summary s; std::vector<int> slides;  // telas que têm dados
  enum { INTRO, WATCHED, CHANNELS, TOPVIDEO, MONTHS, HABITS, OUTRO, EMPTY, MUSIC, PROGRESS };
  struct Prog { bool on = false; int level = 0, rank = 0, best = 0, ach = 0, achAll = 0, items = 0, itemsAll = 0; } pg;  // 8.1.5: tu progreso
  void begin(const yearstats::Year& y, uint64_t now) {
    s = y.summary(); year = y.year; slides.clear();
    if (y.total < 600) { slides = {EMPTY}; if (pg.on) slides.push_back(PROGRESS); }
    else {
      slides = {INTRO, WATCHED};
      if (!s.topChannels.empty()) slides.push_back(CHANNELS);
      if (s.topVideo.plays >= 1 && !s.topVideo.id.empty()) slides.push_back(TOPVIDEO);
      if (y.musicTotal >= 600) slides.push_back(MUSIC);  // 5.7.7: tu música (10 min o más)
      if (s.bestMonth >= 0) slides.push_back(MONTHS);
      slides.push_back(HABITS);
      if (pg.on) slides.push_back(PROGRESS);
      slides.push_back(OUTRO);
    }
    open = true; slide = 0; slideAt = openAt = now;
  }
  static uint64_t duration(int kind) { return kind == INTRO ? 3600 : kind == CHANNELS || kind == MUSIC ? 6000 : kind == OUTRO || kind == EMPTY ? 0 : 5200; }
};
static const char* recapMonth(i18n::Lang l, int m) {
  static const char* const n[4][12] = {
    {"January","February","March","April","May","June","July","August","September","October","November","December"},
    {"Janeiro","Fevereiro","Março","Abril","Maio","Junho","Julho","Agosto","Setembro","Outubro","Novembro","Dezembro"},
    {"Enero","Febrero","Marzo","Abril","Mayo","Junio","Julio","Agosto","Septiembre","Octubre","Noviembre","Diciembre"},
    {"يناير","فبراير","مارس","أبريل","مايو","يونيو","يوليو","أغسطس","سبتمبر","أكتوبر","نوفمبر","ديسمبر"}};
  return n[std::clamp((int)l, 0, 3)][std::clamp(m, 0, 11)];
}
static const char* recapWeekday(i18n::Lang l, int d) {
  static const char* const n[4][7] = {
    {"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday"},
    {"Segunda","Terça","Quarta","Quinta","Sexta","Sábado","Domingo"},
    {"Lunes","Martes","Miércoles","Jueves","Viernes","Sábado","Domingo"},
    {"الاثنين","الثلاثاء","الأربعاء","الخميس","الجمعة","السبت","الأحد"}};
  return n[std::clamp((int)l, 0, 3)][std::clamp(d, 0, 6)];
}
static std::string recapHours(double h) {
  char b[32]; if (h >= 10) std::snprintf(b, sizeof b, "%.0f", h); else std::snprintf(b, sizeof b, "%.1f", h);
  return b;
}
static void drawRecap(gfx::Gfx& g, RecapView& v, const gfx::Tex* thumb, i18n::Lang lang, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  const bool calm = ui::reduced();
  const int kind = v.slides[(size_t)std::clamp(v.slide, 0, (int)v.slides.size() - 1)];
  const float age = (now - v.slideAt) / 1000.f, fade = calm ? 1.f : std::min(1.f, age / .45f), open = std::min(1.f, (now - v.openAt) / 300.f);
  auto pop = [&](float delay) { const float k = calm ? 1.f : std::clamp((age - delay) / .5f, 0.f, 1.f); return k * k * (3 - 2 * k); };
  auto rise = [&](float delay) { return (1 - pop(delay)) * 18; };
  auto ease3 = [&](float delay, float len) { const float k = calm ? 1.f : std::clamp((age - delay) / len, 0.f, 1.f); return 1 - (1 - k) * (1 - k) * (1 - k); };
  // fundo de cada tela
  static const uint32_t bgs[][2] = {{0xd81b60, 0x5b2bd6}, {0x1d3d8f, 0x0b0b0d}, {0x0f5a4a, 0x0b0b0d}, {0x6a1f4f, 0x0b0b0d}, {0x5a4a10, 0x0b0b0d}, {0x22306b, 0x0b0b0d}, {0x5b2bd6, 0xd81b60}, {0x2a2a33, 0x0b0b0d}, {0x7a1fa2, 0x0b0b0d}, {0x8a4a00, 0x0b0b0d}};
  gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x0b0b0d), open), 0);
  gfx::rectGrad(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(bgs[kind][0]), open * fade), ui::alpha(rgb(0x0b0b0d), open * fade), ui::alpha(rgb(bgs[kind][1]), open * fade * .7f), ui::alpha(rgb(0x0b0b0d), open * fade));
  if (!calm) for (int i = 0; i < 18; ++i) {  // pontinhos subindo devagar
    const float px = std::fmod(i * 173.f + 40, (float)ui::W), py = ui::H - std::fmod(age * (14 + i % 5 * 6) + i * 97.f, (float)ui::H + 40);
    gfx::rect(g, px, py, 4 + i % 3 * 2, 4 + i % 3 * 2, ui::alpha(rgb(0xffffff), .06f * open), 4);
  }
  const float X = 120, W = ui::W - 240;
  const Color white = rgb(0xffffff), soft = ui::alpha(rgb(0xffffff), .72f), gold = rgb(0xffd23f), blue = rgb(0xa8c7fa);
  auto eyebrow = [&](K k, float y) { gfx::text(g, ui::F_SMALL, tr(k), X, y + rise(0), ui::alpha(soft, pop(0) * open)); };
  const std::string yearS = std::to_string(v.year);
  switch (kind) {
    case RecapView::INTRO: case RecapView::EMPTY: {
      gfx::text(g, ui::F_SMALL, "REPLAY 360 ULTRA", X, 200 + rise(0), ui::alpha(soft, pop(0) * open));
      gfx::text(g, ui::F_CODE, std::string(tr(K::RecapYour)) + " " + yearS, X, 230 + rise(.2f), ui::alpha(white, pop(.2f) * open));
      if (kind == RecapView::INTRO) gfx::text(g, ui::F_BIG, tr(K::RecapSubtitle), X, 340 + rise(.45f), ui::alpha(white, pop(.45f) * open));
      else {
        float y = 340; for (const auto& l : gfx::wrap(g, ui::F_H2, tr(K::RecapEmpty), W, 3)) { gfx::text(g, ui::F_H2, l, X, y + rise(.45f), ui::alpha(white, pop(.45f) * open)); y += g.fonts[ui::F_H2].lineH + 4; }
      }
      break;
    }
    case RecapView::WATCHED: {
      eyebrow(K::RecapWatched, 190);
      const bool small = v.s.hours < 1;
      const double val = (small ? v.s.hours * 60 : v.s.hours) * ease3(.25f, 1.4f);
      const std::string num = small ? std::to_string((int)std::round(val)) : recapHours(val);
      gfx::text(g, ui::F_CODE, num, X, 226 + rise(.25f), ui::alpha(white, pop(.25f) * open));
      gfx::text(g, ui::F_BIG, tr(small ? K::RecapMinutes : K::RecapHours), X + gfx::textWidth(g, ui::F_CODE, num) + 18,
                226 + g.fonts[ui::F_CODE].size - g.fonts[ui::F_BIG].size - 2 + rise(.25f), ui::alpha(white, pop(.25f) * open));
      const int plays = (int)std::round(v.s.plays * ease3(.6f, 1.2f));
      gfx::text(g, ui::F_BIG, std::string(tr(K::RecapIn)) + " " + std::to_string(plays) + " " + tr(K::RecapVideos), X, 350 + rise(.6f), ui::alpha(white, pop(.6f) * open));
      gfx::text(g, ui::F_H2, std::to_string(v.s.activeDays) + " " + tr(K::RecapActiveDays), X, 420 + rise(1.f), ui::alpha(soft, pop(1.f) * open));
      break;
    }
    case RecapView::CHANNELS: {
      eyebrow(K::RecapChannels, 130);
      static const uint32_t cols[5] = {0xffd23f, 0xa8c7fa, 0x7ee2b8, 0xf6a6ff, 0xffb07a};
      const double top = v.s.topChannels.empty() ? 1 : std::max(1.0, v.s.topChannels[0].second);
      for (size_t i = 0; i < v.s.topChannels.size(); ++i) {
        const float d = .25f + i * .22f, a = pop(d) * open, y = 180 + i * 76 + rise(d);
        gfx::text(g, ui::F_BIG, std::to_string(i + 1), X, y, ui::alpha(soft, a));
        gfx::rect(g, X + 50, y + 2, 44, 44, ui::alpha(rgb(cols[i]), a), 22);
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, v.s.topChannels[i].first, 340), X + 110, y + 8, ui::alpha(white, a));
        const float bx = X + 470, bw = W - 470 - 110, f = float(v.s.topChannels[i].second / top) * ease3(d + .3f, 1.1f);
        gfx::rect(g, bx, y + 18, bw, 12, ui::alpha(white, .12f * a), 6);
        if (f > 0) gfx::rect(g, bx, y + 18, std::max(12.f, bw * f), 12, ui::alpha(rgb(cols[i]), a), 6);
        gfx::text(g, ui::F_SMALL, recapHours(v.s.topChannels[i].second / 3600) + " h", X + W, y + 12, ui::alpha(soft, a), 2);
      }
      break;
    }
    case RecapView::TOPVIDEO: {
      eyebrow(K::RecapTopVideo, 170);
      const float tw = 460, th = 259, tx = X, ty = 220 + rise(.25f), a = pop(.25f) * open;
      gfx::shadow(g, tx, ty + 14, tw, th, 16, 40, .6f * a);
      gfx::rect(g, tx - 4, ty - 4, tw + 8, th + 8, ui::alpha(white, a), 16);
      if (thumb) gfx::imagePart(g, *thumb, tx, ty, tw, th, 0, 0, 1, 1, ui::alpha(white, a));
      else gfx::rectGrad(g, tx, ty, tw, th, ui::alpha(rgb(0xe0567a), a), ui::alpha(rgb(0x5a2a8a), a), ui::alpha(rgb(0x5a2a8a), a), ui::alpha(rgb(0x1b1030), a), 12);
      const float rx = tx + tw + 50, rw = X + W - rx; float y = 240;
      for (const auto& l : gfx::wrap(g, ui::F_BIG, v.s.topVideo.title, rw, 3)) { gfx::text(g, ui::F_BIG, l, rx, y + rise(.5f), ui::alpha(white, pop(.5f) * open)); y += g.fonts[ui::F_BIG].lineH + 2; }
      gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, v.s.topVideo.channel, rw), rx, y + 8 + rise(.7f), ui::alpha(soft, pop(.7f) * open));
      const std::string times = std::to_string(v.s.topVideo.plays) + " " + tr(K::RecapTimes); const float pw = gfx::textWidth(g, ui::F_H2, times) + 62, pa = pop(1.f) * open;
      gfx::rect(g, rx, y + 60 + rise(1.f), pw, 46, ui::alpha(gold, pa), 23);
      gfx::triangle(g, rx + 20, y + 72 + rise(1.f), rx + 20, y + 94 + rise(1.f), rx + 38, y + 83 + rise(1.f), ui::alpha(rgb(0x18181b), pa));
      gfx::text(g, ui::F_H2, times, rx + 46, y + 68 + rise(1.f), ui::alpha(rgb(0x18181b), pa));
      break;
    }
    case RecapView::MUSIC: {
      // tu música: horas escuchadas en la Música, tus 3 artistas y la canción del año, con barras que bailan
      eyebrow(K::RecapMusic, 130);
      const bool small = v.s.musicHours < 1;
      const double val = (small ? v.s.musicHours * 60 : v.s.musicHours) * ease3(.25f, 1.4f);
      const std::string num = small ? std::to_string((int)std::round(val)) : recapHours(val);
      gfx::text(g, ui::F_CODE, num, X, 166 + rise(.25f), ui::alpha(white, pop(.25f) * open));
      gfx::text(g, ui::F_BIG, std::string(tr(small ? K::RecapMinutes : K::RecapHours)) + " " + tr(K::RecapMusicTime), X + gfx::textWidth(g, ui::F_CODE, num) + 18,
                166 + g.fonts[ui::F_CODE].size - g.fonts[ui::F_BIG].size - 2 + rise(.25f), ui::alpha(white, pop(.25f) * open));
      if (!calm) for (int i = 0; i < 28; ++i) {  // ecualizador decorativo a la derecha
        const float h = 20 + 60 * (.5f + .5f * std::sin(age * (3.1f + i * .37f) + i)), bx = X + W - 28 * 13 + i * 13;
        gfx::rect(g, bx, 236 - h, 8, h, ui::alpha(hsv(std::fmod(.8f + i * .012f, 1.f), .6f, 1, .55f), open * pop(.4f)), 4);
      }
      eyebrow(K::RecapTopArtists, 290);
      static const uint32_t cols[3] = {0xffd23f, 0xf6a6ff, 0xa8c7fa};
      for (size_t i = 0; i < v.s.topArtists.size(); ++i) {
        const float d = .45f + i * .2f, a = pop(d) * open, y = 330 + i * 62 + rise(d);
        gfx::rect(g, X, y, 44, 44, ui::alpha(rgb(cols[i]), a), 22);
        gfx::text(g, ui::F_H2, std::to_string(i + 1), X + 22, y + 9, ui::alpha(rgb(0x18181b), a), 1);
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, v.s.topArtists[i].first, 420), X + 62, y + 8, ui::alpha(white, a));
      }
      if (!v.s.topSong.id.empty()) {
        const float rx = X + 560, rw = X + W - rx, a = pop(1.1f) * open, y0 = 300 + rise(1.1f);
        gfx::rect(g, rx, y0, rw, 220, ui::alpha(white, .08f * a), 22);
        gfx::text(g, ui::F_SMALL, tr(K::RecapTopSong), rx + 28, y0 + 24, ui::alpha(soft, a));
        float yy = y0 + 56;
        for (const auto& l : gfx::wrap(g, ui::F_BIG, v.s.topSong.title, rw - 56, 2)) { gfx::text(g, ui::F_BIG, l, rx + 28, yy, ui::alpha(white, a)); yy += g.fonts[ui::F_BIG].lineH; }
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, v.s.topSong.channel, rw - 56), rx + 28, yy + 4, ui::alpha(soft, a));
        const std::string times = std::to_string(v.s.topSong.plays) + " " + tr(K::RecapTimes);
        gfx::rect(g, rx + 28, y0 + 220 - 58, gfx::textWidth(g, ui::F_SMALL, times) + 36, 36, ui::alpha(gold, a), 18);
        gfx::text(g, ui::F_SMALL, times, rx + 46, y0 + 220 - 51, ui::alpha(rgb(0x18181b), a));
      }
      break;
    }
    case RecapView::MONTHS: {
      eyebrow(K::RecapBestMonth, 150);
      gfx::text(g, ui::F_BIG, std::string(recapMonth(lang, v.s.bestMonth)) + " \xC2\xB7 " + recapHours(v.s.monthHours[v.s.bestMonth]) + " h", X, 186 + rise(.2f), ui::alpha(white, pop(.2f) * open));
      double mx = 0.01; for (double h : v.s.monthHours) mx = std::max(mx, h);
      const float base = 590, hh = 300, gap = 14, bw = (W - gap * 11) / 12;
      for (int i = 0; i < 12; ++i) {
        const float d = .5f + i * .06f, f = float(v.s.monthHours[i] / mx) * ease3(d, .9f), h = std::max(4.f, hh * f), x = X + i * (bw + gap);
        gfx::rect(g, x, base - h, bw, h, ui::alpha(i == v.s.bestMonth ? gold : ui::alpha(white, .35f), open * pop(.4f)), 8);
        gfx::text(g, ui::F_TINY, std::string(recapMonth(lang, i)).substr(0, lang == i18n::Lang::AR ? std::string::npos : 3), x + bw / 2, base + 10, ui::alpha(soft, open * pop(.4f)), 1);
      }
      break;
    }
    case RecapView::HABITS: {
      eyebrow(K::RecapHabits, 130);
      char hr[16]; std::snprintf(hr, sizeof hr, "%02d:00", std::max(0, v.s.bestHour));
      const std::string vals[4] = {v.s.bestHour >= 0 ? hr : "-", v.s.bestWeekday >= 0 ? recapWeekday(lang, v.s.bestWeekday) : "-",
                                   std::to_string(v.s.streak) + " " + tr(K::RecapDays), v.s.quality > 0 ? std::to_string(v.s.quality) + "p" : "-"};
      const K labels[4] = {K::RecapFavHour, K::RecapFavDay, K::RecapStreak, K::RecapQuality};
      const float tw = (W - 30) / 2, th = 170;
      for (int i = 0; i < 4; ++i) {
        const float d = .25f + i * .2f, a = pop(d) * open, x = X + (i % 2) * (tw + 30), y = 180 + (i / 2) * (th + 30) + rise(d);
        gfx::rect(g, x, y, tw, th, ui::alpha(white, .08f * a), 20);
        gfx::text(g, ui::F_HERO, vals[i], x + 32, y + 26, ui::alpha(white, a));
        gfx::text(g, ui::F_H2, tr(labels[i]), x + 32, y + th - 50, ui::alpha(soft, a));
      }
      break;
    }
    case RecapView::PROGRESS: {  // 8.1.5: nivel, rango, racha, logros y colección
      eyebrow(K::RecapProgress, 130);
      const auto& rk = prog::rankInfo(v.pg.rank);
      const std::string vals[4] = {std::to_string(v.pg.level), std::to_string(v.pg.best) + " " + tr(K::RecapDays),
                                   std::to_string(v.pg.ach) + " / " + std::to_string(v.pg.achAll), std::to_string(v.pg.items) + " / " + std::to_string(v.pg.itemsAll)};
      const std::string labels[4] = {std::string(tr(K::ProgLevel)) + " \xC2\xB7 " + rk.name.get(lang), tr(K::RecapStreak), tr(K::ProgAchievements), tr(K::ProgTabCollection)};
      const float tw = (W - 30) / 2, th = 170;
      for (int i = 0; i < 4; ++i) {
        const float d = .25f + i * .2f, a = pop(d) * open, x = X + (i % 2) * (tw + 30), y = 180 + (i / 2) * (th + 30) + rise(d);
        gfx::rect(g, x, y, tw, th, ui::alpha(white, .08f * a), 20);
        if (i == 0) gfx::hgrad(g, x, y, tw, 6, ui::alpha(rgb(rk.c1), a), ui::alpha(rgb(rk.c2), a), 3);
        gfx::text(g, ui::F_HERO, vals[i], x + 32, y + 26, ui::alpha(i == 0 ? gold : white, a));
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, labels[i], tw - 64), x + 32, y + th - 50, ui::alpha(soft, a));
      }
      break;
    }
    case RecapView::OUTRO: {
      gfx::text(g, ui::F_SMALL, tr(K::RecapShare), X, 520 + rise(.8f), ui::alpha(soft, pop(.8f) * open));
      gfx::text(g, ui::F_SMALL, tr(K::RecapThanks), X, 220 + rise(0), ui::alpha(soft, pop(0) * open));
      gfx::text(g, ui::F_CODE, std::string(tr(K::RecapSeeYou)) + " " + std::to_string(v.year + 1), X, 252 + rise(.25f), ui::alpha(white, pop(.25f) * open));
      gfx::text(g, ui::F_H2, tr(K::RecapAgain), X, 380 + rise(.55f), ui::alpha(soft, pop(.55f) * open));
      break;
    }
  }
  // barra de progresso das telas, em cima
  const int n = (int)v.slides.size(); const float gx = X, gw = W, seg = (gw - (n - 1) * 8) / n;
  for (int i = 0; i < n; ++i) {
    const uint64_t dur = RecapView::duration(v.slides[(size_t)i]);
    const float f = i < v.slide ? 1.f : i > v.slide ? 0.f : dur ? std::min(1.f, (now - v.slideAt) / float(dur)) : 1.f;
    gfx::rect(g, gx + i * (seg + 8), 60, seg, 4, ui::alpha(white, .25f * open), 2);
    if (f > 0) gfx::rect(g, gx + i * (seg + 8), 60, seg * f, 4, ui::alpha(white, open), 2);
  }
  if (v.slide + 1 < n) { const float hx = hint(g, X + W - 290, ui::H - 70, "A", XA, tr(K::RecapNext)); hint(g, hx, ui::H - 70, "B", XB, tr(K::RecapExit)); }
  else hint(g, X + W - 150, ui::H - 70, "A", XA, tr(K::RecapExit));
}
static void drawRecapPrompt(gfx::Gfx& g, int year, i18n::Lang lang, uint64_t since, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  const float k = std::min(1.f, (now - since) / 280.f), e = 1 - (1 - k) * (1 - k) * (1 - k);
  const float w = 640, h = 250, x = (ui::W - w) / 2, y = (ui::H - h) / 2 + 24 * (1 - e);
  gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .6f * e});
  gfx::shadow(g, x, y + 12, w, h, 26, 40, .6f * e);
  gfx::rectGrad(g, x, y, w, h, ui::alpha(rgb(0xd81b60), e), ui::alpha(rgb(0x5b2bd6), e), ui::alpha(rgb(0x5b2bd6), e), ui::alpha(rgb(0x1c2a7a), e), 26);
  gfx::text(g, ui::F_BIG, std::string(tr(K::RecapYour)) + " " + std::to_string(year) + " " + tr(K::RecapReady), x + 40, y + 40, ui::alpha(rgb(0xffffff), e));
  gfx::textBox(g, ui::F_BODY, tr(K::RecapReadyBody), x + 40, y + 100, w - 80, ui::alpha(rgb(0xffffff), .85f * e));
  float hx = hint(g, x + 40, y + h - 56, "A", XA, tr(K::RecapView));
  hint(g, hx, y + h - 56, "B", XB, tr(K::RecapLater));
}
struct SleepInfo { bool active = false, end = false; double left = 0; int applied = 0; };

static void drawSleep(gfx::Gfx& g, SleepView& v, bool panel, bool warning, uint64_t shutdownAt, int sel, const SleepInfo& s,
                      double warnLeft, i18n::Lang lang, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  static const int minutes[] = {0, 15, 30, 45, 60, 90, 120, -1};
  double t = now / 1000.0;
  v.open += ((panel && !warning && !shutdownAt ? 1.f : 0.f) - v.open) * ui::ease(.2f);
  v.warn += ((warning ? 1.f : 0.f) - v.warn) * ui::ease(.2f);
  if (v.open < 0.01f) { v.open = 0; v.ringReady = false; }
  if (v.warn < 0.01f) v.warn = 0;
  bool counting = s.active && s.applied == sel && sel != 0 && !s.end && s.left >= 0;
  // molas em passos fixos de 60 Hz
  float target = counting ? float(std::clamp(s.left / 60.0 / 120.0, 0.0, 1.0)) : minutes[sel] < 0 ? 1.f : minutes[sel] / 120.f;
  if (v.open <= 0) { v.fill = 0; v.fv = 0; }
  float moonT = sel == 0 ? 1.f : 0.f;

  // ---- painel de escolha
  if (v.open > 0) {
    float a = v.open, w = ui::large ? std::min(ui::W - 60, 900.f) : 760.f, h = ui::large ? 500.f : 470.f;
    float x = (ui::W - w) / 2, y = (ui::H - h) / 2 + 30 * (1 - a);
    float rx = x + 330, rw = w - 330 - 36, gap = 10, cw = (rw - 3 * gap) / 4;
    float ch = std::max(64.f, g.fonts[ui::F_CARD].lineH + g.fonts[ui::F_TINY].lineH + 22);
    float chipTop = y + 128;
    auto chipX = [&](int i) { return rx + (i % 4) * (cw + gap); };
    auto chipY = [&](int i) { return chipTop + (i / 4) * (ch + 18); };
    if (sel != v.lastSel) { if (v.lastSel >= 0) { v.changeAt = now; v.dir = sel > v.lastSel ? 1 : -1; } v.lastSel = sel; }
    if (!v.ringReady) { v.ringX = chipX(sel); v.ringY = chipY(sel); v.rvx = v.rvy = 0; v.ringReady = true; v.fill = target; v.moonOff = moonT; }
    for (v.acc += ui::dt60; v.acc >= 1; v.acc -= 1) {
      v.fv = (v.fv + (target - v.fill) * .14f) * .72f; v.fill += v.fv;
      v.rvx = (v.rvx + (chipX(sel) - v.ringX) * .2f) * .7f; v.ringX += v.rvx;
      v.rvy = (v.rvy + (chipY(sel) - v.ringY) * .2f) * .7f; v.ringY += v.rvy;
      v.moonV = (v.moonV + (moonT - v.moonOff) * .16f) * .7f; v.moonOff += v.moonV;
    }
    if (ui::fxOff()) { v.fill = target; v.ringX = chipX(sel); v.ringY = chipY(sel); v.moonOff = moonT; v.fv = v.rvx = v.rvy = v.moonV = 0; }
    panelBackdrop(g, .6f * a, x, y, w, h, 26, 0, 14, 40, .65f * a, ui::alpha(rgb(0x18171f), a));
    gfx::vgrad(g, x, y, w, h * .6f, ui::alpha(rgb(0x8b5cff), .10f * a), ui::alpha(rgb(0x8b5cff), 0), 26);
    for (int i = 0; i < (ui::reduced() ? 0 : 22); ++i) {  // estrelas piscando
      uint32_t hsh = 2654435761u * uint32_t(i + 7);
      float sx = x + 20 + float(hsh % 1000) / 1000.f * (w - 40), sy = y + 16 + float((hsh >> 10) % 1000) / 1000.f * (h - 32);
      float tw = .5f + .5f * std::sin(float(t) * 2.1f + i * 1.7f);
      gfx::rect(g, sx, sy, 3, 3, ui::alpha(rgb(0xffffff), (.05f + .45f * tw * tw) * a), 1.5f);
    }
    gfx::text(g, ui::F_BIG, tr(K::SleepTimer), x + 36, y + 26, ui::alpha(ui::TEXT, a));
    gfx::text(g, ui::F_SMALL, tr(K::SleepSubtitle), x + 36, y + 30 + g.fonts[ui::F_BIG].lineH, ui::alpha(ui::MUTED, a));

    // reloj
    float cx = x + 44 + 125, cy = y + 120 + 125 + (ui::large ? 14 : 0);
    float glowA = (sel == 0 ? .08f : .30f) * a;
    if (!ui::reduced()) gfx::rect(g, cx - 120, cy - 120, 240, 240, ui::alpha(rgb(0x8b5cff), glowA), 120, 30);
    gfx::rect(g, cx - 112, cy - 112, 224, 224, ui::alpha(rgb(0xffffff), .07f * a), 112);
    gfx::rect(g, cx - 98, cy - 98, 196, 196, ui::alpha(rgb(0x1b1a26), a), 98);
    dotRing(g, cx, cy, 105, 0, std::clamp(v.fill, 0.f, 1.02f), 14, ui::alpha(rgb(0xc4b5fd), a), ui::alpha(rgb(0x8b5cff), a));
    for (int i = 1; i <= 7; ++i) {
      float ang = i / 7.f * 6.2831853f - 1.5707963f;
      bool on = sel > 0 && (minutes[sel] < 0 || i <= sel);
      gfx::strokeSegment(g, cx + std::cos(ang) * 84, cy + std::sin(ang) * 84, cx + std::cos(ang) * 91, cy + std::sin(ang) * 91, 3,
                         ui::alpha(rgb(0xffffff), (on ? .95f : .2f) * a));
    }
    // lua: acende ao escolher um tempo; pula ao aplicar
    float jump = 0; if (v.applyAt && now - v.applyAt < 500) { float k = (now - v.applyAt) / 500.f; jump = std::sin(k * 3.1415926f) * (1 - k); }
    float md = 54 * (1 + .3f * jump), mx = cx, my = cy - 52;
    float off = std::clamp(v.moonOff, 0.f, 1.f);
    Color moon = ui::mix(rgb(0xffd86b), rgb(0x52525b), off);
    if (!ui::reduced()) gfx::rect(g, mx - md / 2 - 10, my - md / 2 - 10, md + 20, md + 20, ui::alpha(rgb(0xffd86b), .35f * (1 - off) * a), md / 2 + 10, 14);
    gfx::rect(g, mx - md / 2, my - md / 2, md, md, ui::alpha(moon, a), md / 2);
    float bd = md * 44 / 54, bx = mx - md / 2 + md * 20 / 54 + off * 30, by = my - md / 2 - md * 6 / 54 - off * 18;
    gfx::rect(g, bx, by, bd, bd, ui::alpha(rgb(0x1b1a26), a * (1 - off)), bd / 2);
    if (s.active && s.applied == sel && sel != 0) for (int i = 0; i < 3; ++i) {  // "z z z"
      float p = float(std::fmod(t / 2.4 + i / 3.0, 1.0)), za = p < .25f ? p / .25f : 1 - (p - .25f) / .75f;
      int f = i == 0 ? ui::F_SMALL : ui::F_TINY;
      gfx::text(g, f, "z", mx + 22 + 22 * p, my - 30 - 34 * p, ui::alpha(rgb(0xc4b5fd), za * a));
    }
    // número que rola ao trocar
    float roll = std::clamp((now - v.changeAt) / 350.f, 0.f, 1.f), re = 1 - (1 - roll) * (1 - roll) * (1 - roll);
    float ny = cy - 8 + (1 - re) * 22 * v.dir, na = a * re;
    std::string big, unit;
    if (counting) {
      int sec = (int)std::ceil(s.left), hh = sec / 3600, mm = sec % 3600 / 60, ss = sec % 60;
      char b[16]; if (hh) std::snprintf(b, sizeof b, "%d:%02d:%02d", hh, mm, ss); else std::snprintf(b, sizeof b, "%d:%02d", mm, ss);
      big = b; unit = tr(K::SleepRemaining); ny = cy - 8; na = a;
    } else if (sel == 0) { unit = tr(K::SleepOff); }
    else if (minutes[sel] < 0) { big = tr(K::SleepEndShort); unit = tr(K::SleepEndShort2); }
    else if (minutes[sel] >= 60) { big = minutes[sel] == 90 ? "1:30" : std::to_string(minutes[sel] / 60); unit = tr(minutes[sel] == 60 ? K::SleepHour : K::SleepHours); }
    else { big = std::to_string(minutes[sel]); unit = tr(K::SleepMinutesUnit); }
    if (sel == 0 && !counting) gfx::rect(g, cx - 18, ny + 18, 36, 5, ui::alpha(ui::MUTED, na), 2.5f);
    else gfx::text(g, ui::F_HERO, big, cx, ny, ui::alpha(ui::TEXT, na), 1);
    gfx::text(g, ui::F_SMALL, unit, cx, cy + 44, ui::alpha(ui::MUTED, a), 1);
    // onda ao aplicar
    if (v.applyAt && now - v.applyAt < 700 && !ui::reduced()) {
      float k = (now - v.applyAt) / 700.f, r = 20 + 330 * (1 - (1 - k) * (1 - k));
      gfx::arc(g, cx, cy, r, 4, 1, ui::alpha(rgb(0xc4b5fd), (1 - k) * a), ui::alpha(rgb(0xc4b5fd), (1 - k) * a));
    }

    // pastilhas
    rgbRing(g, v.ringX, v.ringY, cw, ch, 16, a, ui::H);
    for (int i = 0; i < 8; ++i) {
      float px = chipX(i), py = chipY(i); bool f = i == sel;
      if (f && v.bumpAt && now - v.bumpAt < 250) px += v.bumpDir * 8 * std::sin((now - v.bumpAt) / 250.f * 3.1415926f);
      gfx::rect(g, px, py, cw, ch, f ? ui::alpha(rgb(0xf5f5f7), a) : ui::alpha(rgb(0xffffff), .05f * a), 16);
      std::string top, low;
      if (i == 0) top = tr(K::SleepChipOff);
      else if (minutes[i] < 0) { top = tr(K::SleepEndShort); low = tr(K::SleepEndShort2); }
      else if (minutes[i] >= 60) { top = minutes[i] == 90 ? "1:30" : std::to_string(minutes[i] / 60); low = tr(minutes[i] == 60 ? K::SleepHour : K::SleepHours); }
      else { top = std::to_string(minutes[i]); low = tr(K::SleepMinutesUnit); }
      float th = g.fonts[ui::F_CARD].lineH, lh = low.empty() ? 0 : g.fonts[ui::F_TINY].lineH, ty = py + (ch - th - lh) / 2;
      Color tc = f ? ui::INK : rgb(0xe4e4e7), lc = f ? rgb(0x3f3f46) : ui::MUTED;
      gfx::text(g, ui::F_CARD, gfx::ellipsize(g, ui::F_CARD, top, cw - 8), px + cw / 2, ty, ui::alpha(tc, a), 1);
      if (!low.empty()) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, low, cw - 8), px + cw / 2, ty + th, ui::alpha(lc, a), 1);
      if (i == s.applied && s.applied != 0 && s.active) {
        float pulse = .5f + .5f * std::sin(float(t) * 4);
        gfx::rect(g, px + cw - 15, py + 7, 8, 8, ui::alpha(XA, a), 4);
        gfx::rect(g, px + cw - 19, py + 3, 16, 16, ui::alpha(XA, .25f * pulse * a), 8, 4);
      }
    }
    // linha com a hora exata
    float iy = chipTop + 2 * ch + 18 + 16;
    std::string lead, clock;
    if (counting) { lead = tr(K::SleepActiveAt); clock = clockIn(s.left); }
    else if (s.active && s.applied == sel && minutes[sel] < 0) lead = tr(K::SleepAtEnd);
    else if (sel == 0) lead = tr(s.active ? K::SleepCancelHint : K::SleepStaysOn);
    else if (minutes[sel] < 0) lead = tr(K::SleepAtEnd);
    else { lead = tr(K::SleepAtTime); clock = clockIn(minutes[sel] * 60.0);
           if (clock.empty()) { lead = tr(K::SleepIn); lead += sel < 4 ? std::to_string(minutes[sel]) + " min" : minutes[sel] == 90 ? "1:30 h" : std::to_string(minutes[sel] / 60) + " h"; } }
    if (counting && clock.empty()) lead = tr(K::SleepActive);
    float lw = gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, lead, rw), rx, iy, ui::alpha(counting ? ui::TEXT : rgb(0xd4d4d8), a));
    if (!clock.empty()) {
      float cwid = gfx::textWidth(g, ui::F_CARD, clock) + 20, chh = g.fonts[ui::F_CARD].lineH + 6;
      float pxl = rx + lw + 8, pyl = iy + (g.fonts[ui::F_BODY].lineH - chh) / 2;
      gfx::rect(g, pxl, pyl, cwid, chh, ui::alpha(rgb(0x8b5cff), .22f * a), chh / 2);
      gfx::text(g, ui::F_CARD, clock, pxl + 10, pyl + 3, ui::alpha(rgb(0xc4b5fd), a));
    }
    float ny2 = iy + g.fonts[ui::F_BODY].lineH + 10;
    for (const auto& line : gfx::wrap(g, ui::F_TINY, std::string(tr(K::SleepXbox)) + " · " + tr(K::SleepTVHelp), rw, 2)) {
      gfx::text(g, ui::F_TINY, line, rx, ny2, ui::alpha(ui::FAINT, a)); ny2 += g.fonts[ui::F_TINY].lineH;
    }
    float hy = y + h - 46, hx = x + 36;
    hx = hint(g, hx, hy, tr(K::BtnHorizontal), XG, tr(K::ChangeValue));
    hx = hint(g, hx, hy, "A", XA, tr(s.active && s.applied == sel && sel != 0 ? K::SleepApplied : K::SleepApply));
    hint(g, hx, hy, "B", XB, tr(K::Back));
  }

  // ---- aviso dos últimos 60 s
  if (v.warn > 0) {
    float a = v.warn, w = ui::large ? 600.f : 520.f, h = ui::large ? 380.f : 340.f;
    float x = (ui::W - w) / 2, y = (ui::H - h) / 2 + 30 * (1 - a);
    int second = (int)std::ceil(std::max(0.0, warnLeft));
    if (second != v.lastWarnSecond) { if (second > v.lastWarnSecond || (second > 0 && second <= 5)) haptics::play(haptics::SLEEP); v.lastWarnSecond = second; v.warnBeatAt = now; }
    panelBackdrop(g, .6f * a, x, y, w, h, 26, 0, 14, 40, .65f * a, ui::alpha(rgb(0x1a1216), a));
    gfx::vgrad(g, x, y, w, h * .5f, ui::alpha(rgb(0xff5a52), .10f * a), ui::alpha(rgb(0xff5a52), 0), 26);
    std::string title = tr(K::SleepWarning); while (!title.empty() && title.back() == ' ') title.pop_back();
    gfx::text(g, ui::F_BIG, title, x + w / 2, y + 26, ui::alpha(ui::TEXT, a), 1);
    float cx = x + w / 2, cy = y + 26 + g.fonts[ui::F_BIG].lineH + 22 + 75;
    float pk = float(std::fmod(t, 1.0));  // pulso que se expande a cada segundo
    if (!ui::reduced()) gfx::arc(g, cx, cy, 72 + 20 * pk, 3, 1, ui::alpha(rgb(0xff5a52), .8f * (1 - pk) * a), ui::alpha(rgb(0xff5a52), .8f * (1 - pk) * a));
    gfx::rect(g, cx - 69, cy - 69, 138, 138, ui::alpha(rgb(0xffffff), .07f * a), 69);
    gfx::rect(g, cx - 59, cy - 59, 118, 118, ui::alpha(rgb(0x1a1216), a), 59);
    dotRing(g, cx, cy, 64, 0, float(std::clamp(warnLeft / 60.0, 0.0, 1.0)), 10, ui::alpha(rgb(0xff8a80), a), ui::alpha(rgb(0xff5a52), a));
    float beat = std::clamp((now - v.warnBeatAt) / 500.f, 0.f, 1.f);
    Color nc = ui::mix(rgb(0xff8a80), ui::TEXT, beat);
    float numY = cy - g.fonts[ui::F_CODE].size * .62f - 6 * (1 - beat);
    gfx::text(g, ui::F_CODE, std::to_string(second), cx, numY, ui::alpha(nc, a), 1);
    float hy = y + h - 48;
    float wA = 24 + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::SleepAdd)) + 26, wB = 24 + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::Cancel));
    float hx = cx - (wA + wB) / 2;
    hx = hint(g, hx, hy, "A", XA, tr(K::SleepAdd));
    hint(g, hx, hy, "B", XB, tr(K::Cancel));
  }

  // ---- desligando: fade para preto
  if (shutdownAt) {
    float k = std::clamp(1.f - float(int64_t(shutdownAt) - int64_t(now)) / 2000.f, 0.f, 1.f);
    gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .55f + .45f * k});
    gfx::text(g, ui::F_H2, tr(K::SleepShuttingDown), ui::W / 2, ui::H / 2 - 14, ui::alpha(ui::MUTED, .4f + .6f * (1 - k * .5f)), 1);
  }
}

// ---------------------------------------------------------------- "A continuación" animado
// Igual a mockups/a-continuacion.html: painel que sobe com mola, anel de contagem em volta do ▶, número que pulsa
// nos últimos 3 s, outras sugestões numa fila (escolher pausa a contagem), X repete e a miniatura cresce até a tela cheia.
struct NextView {
  float open = 0, rx = 0, ry = 0, rw = 0, rh = 0, vx = 0, vy = 0, vw = 0, vh = 0, acc = 0;
  int focus = 0, lastNum = -1;
  bool paused = false, ringReady = false;
  uint64_t pauseLeft = 0, idleAt = 0, zoomAt = 0, heroAt = 0, openAt = 0, beatAt = 0;
};
struct NextGeom { float x, y, w, h, hx, hy, hw, hh, mx, my, mw, mh, gap; };
static NextGeom nextGeom(float open, bool row) {
  NextGeom c;
  c.w = std::min(ui::W - 60, 900.f); c.h = row ? 550.f : 380.f;
  c.x = (ui::W - c.w) / 2; c.y = (ui::H - c.h) / 2 + 60 * (1 - open);
  c.hw = std::min(440.f, c.w * .49f); c.hh = c.hw * 9 / 16; c.hx = c.x + 36; c.hy = c.y + 70;
  c.gap = 20; c.mw = (c.w - 72 - 2 * c.gap) / 3; c.mh = 88; c.mx = c.x + 36; c.my = c.y + 378;
  return c;
}
static void drawNext(gfx::Gfx& g, NextView& v, bool visible, const std::vector<Video>& list, double left, double total,
                     const std::function<const gfx::Tex*(const std::string&)>& thumb, i18n::Lang lang, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  if (visible && v.open <= 0) v.openAt = now;
  v.open += ((visible ? 1.f : 0.f) - v.open) * ui::ease(visible ? .16f : .35f);
  if (!visible && v.open < 0.01f) { v.open = 0; v.ringReady = false; return; }
  if (list.empty()) return;
  int n = std::min<int>(4, (int)list.size());
  bool row = n > 1;
  auto c = nextGeom(std::min(1.f, v.open), row);
  float a = std::clamp(v.open, 0.f, 1.f);
  double t = now / 1000.0;
  const Video& hero = list[0];
  // alvo do seletor: destaque ou uma miniatura da fila
  int f = std::clamp(v.focus, 0, n - 1);
  float tx = f == 0 ? c.hx : c.mx + (f - 1) * (c.mw + c.gap), ty = f == 0 ? c.hy : c.my, tw = f == 0 ? c.hw : c.mw, th = f == 0 ? c.hh : c.mh;
  if (!v.ringReady) { v.rx = tx; v.ry = ty; v.rw = tw; v.rh = th; v.vx = v.vy = v.vw = v.vh = 0; v.ringReady = true; }
  for (v.acc += ui::dt60; v.acc >= 1; v.acc -= 1) {
    v.vx = (v.vx + (tx - v.rx) * .2f) * .7f; v.rx += v.vx;
    v.vy = (v.vy + (ty - v.ry) * .2f) * .7f; v.ry += v.vy;
    v.vw = (v.vw + (tw - v.rw) * .2f) * .7f; v.rw += v.vw;
    v.vh = (v.vh + (th - v.rh) * .2f) * .7f; v.rh += v.vh;
  }
  if (ui::fxOff()) { v.rx = tx; v.ry = ty; v.rw = tw; v.rh = th; v.vx = v.vy = v.vw = v.vh = 0; }
  float k = total > 0 ? float(std::clamp(1 - left / total, 0.0, 1.0)) : 1;
  int num = (int)std::ceil(std::max(0.0, left));
  if (num != v.lastNum) { v.lastNum = num; v.beatAt = now; }

  panelBackdrop(g, .55f * a, c.x, c.y, c.w, c.h, 28, 0, 14, 40, .65f * a, ui::alpha(rgb(0x17161d), a));
  gfx::vgrad(g, c.x, c.y, c.w, 160, ui::alpha(ui::A1, .08f * a), ui::alpha(ui::A1, 0), 28);
  gfx::hgrad(g, c.x + 28, c.y + 4, std::max(4.f, (c.w - 56) * k), 4, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 2);
  // cabeçalho: equalizador + "A continuación" + segundos
  for (int i = 0; i < 3; ++i) {
    float hgt = ui::reduced() ? 6.f + 4 * i : 4 + 12 * (.5f + .5f * std::sin(float(t) * 6.3f - i * 1.9f));
    gfx::rect(g, c.x + 36 + i * 7, c.y + 42 - hgt, 4, hgt, ui::alpha(ui::A2, a), 2);
  }
  gfx::text(g, ui::F_SMALL, tr(K::UpNext), c.x + 66, c.y + 28, ui::alpha(ui::A2, a));
  std::string sec = v.paused ? std::string(tr(K::NextPaused)) : std::string(tr(K::NextIn)) + std::to_string(num) + " s";
  gfx::text(g, ui::F_SMALL, sec, c.x + c.w - 36, c.y + 28, ui::alpha(ui::MUTED, a), 2);

  rgbRing(g, v.rx, v.ry, v.rw, v.rh, f == 0 ? 18 : 14, a, ui::H);
  // destaque
  float hk = std::clamp((now - v.heroAt) / 350.f, 0.f, 1.f);
  gfx::rect(g, c.hx, c.hy, c.hw, c.hh, ui::alpha(ui::SURFACE2, a), 18);
  if (const gfx::Tex* tex = thumb(hero.id)) gfx::image(g, *tex, c.hx, c.hy, c.hw, c.hh, 18, {1, 1, 1, a * (.3f + .7f * hk)});
  gfx::rect(g, c.hx, c.hy, c.hw, c.hh, ui::alpha({0, 0, 0, 1}, .22f * a), 18);
  if (hero.dur > 0) {
    std::string d = fmtTime(hero.dur); float dw = gfx::textWidth(g, ui::F_TINY, d) + 14, dh = g.fonts[ui::F_TINY].lineH + 6;
    gfx::rect(g, c.hx + c.hw - dw - 10, c.hy + c.hh - dh - 10, dw, dh, ui::alpha({0, 0, 0, 1}, .8f * a), 6);
    gfx::text(g, ui::F_TINY, d, c.hx + c.hw - dw - 3, c.hy + c.hh - dh - 7, ui::alpha(ui::TEXT, a));
  }
  // anel de contagem em volta do ▶
  float pcx = c.hx + c.hw / 2, pcy = c.hy + c.hh / 2, ps = f == 0 ? 1.06f : .92f;
  gfx::rect(g, pcx - 36 * ps, pcy - 36 * ps, 72 * ps, 72 * ps, ui::alpha({0, 0, 0, 1}, .6f * a), 36 * ps);
  dotRing(g, pcx, pcy, 46 * ps, 0, 1, 6, ui::alpha(rgb(0xffffff), .2f * a), ui::alpha(rgb(0xffffff), .2f * a));
  dotRing(g, pcx, pcy, 46 * ps, 0, k, 6, ui::alpha(rgb(0xffffff), a), ui::alpha(rgb(0xffffff), a));
  gfx::triangle(g, pcx - 9 * ps, pcy - 15 * ps, pcx - 9 * ps, pcy + 15 * ps, pcx + 16 * ps, pcy, ui::alpha(rgb(0xffffff), a));
  float beat = num <= 3 && !v.paused ? std::max(0.f, 1 - (now - v.beatAt) / 450.f) : 0;
  float br = 16 * (1 + .5f * beat), bx = pcx + 40 * ps, by = pcy - 40 * ps;
  if (!ui::reduced()) gfx::rect(g, bx - br - 6, by - br - 6, 2 * br + 12, 2 * br + 12, ui::alpha(ui::A1, .35f * a), br + 6, 10);
  gfx::rect(g, bx - br, by - br, 2 * br, 2 * br, ui::alpha(ui::A1, a), br);
  gfx::text(g, ui::F_CARD, std::to_string(num), bx, by - g.fonts[ui::F_CARD].size * .62f, ui::alpha(rgb(0xffffff), a), 1);

  // título linha a linha, canal com avatar
  float mx = c.hx + c.hw + 28, mw = c.x + c.w - 36 - mx, my = c.hy + 6, lh = g.fonts[ui::F_H2].lineH + 4;
  int li = 0;
  for (const auto& line : gfx::wrap(g, ui::F_H2, hero.title, mw, 3)) {
    float lk = std::clamp((float(now - std::max(v.heroAt, v.openAt)) - li * 90.f) / 300.f, 0.f, 1.f), le = 1 - (1 - lk) * (1 - lk);
    gfx::textBox(g, ui::F_H2, line, mx, my + 12 * (1 - le), mw, ui::alpha(ui::TEXT, a * le));
    my += lh; ++li;
  }
  if (!hero.channel.empty()) {
    my += 10;
    float ad = std::max(30.f, g.fonts[ui::F_CHAN].lineH + 4);
    avatar(g, hero.channel, mx, my, ad, a);
    gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, hero.channel, mw - ad - 10), mx + ad + 10, my + (ad - g.fonts[ui::F_CHAN].lineH) / 2, ui::alpha(ui::MUTED, a));
    my += ad;
  }
  if (v.paused) {
    my += 16;
    std::string p = tr(K::NextPausedHint); float pw = std::min(mw, gfx::textWidth(g, ui::F_SMALL, p) + 46), phh = g.fonts[ui::F_SMALL].lineH + 12;
    gfx::rect(g, mx, my, pw, phh, ui::alpha(rgb(0xffffff), .07f * a), phh / 2);
    gfx::rect(g, mx + 12, my + phh / 2 - 6, 4, 12, ui::alpha(rgb(0xd4d4d8), a), 1);
    gfx::rect(g, mx + 19, my + phh / 2 - 6, 4, 12, ui::alpha(rgb(0xd4d4d8), a), 1);
    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, p, pw - 40), mx + 30, my + 6, ui::alpha(rgb(0xd4d4d8), a));
  }

  // outras sugestões
  if (row) {
    gfx::text(g, ui::F_SMALL, tr(K::NextMore), c.mx, c.my - 28, ui::alpha(ui::MUTED, a));
    for (int i = 1; i < n; ++i) {
      float ik = std::clamp((float(now - v.openAt) - 250 - (i - 1) * 80.f) / 400.f, 0.f, 1.f), ie = 1 - (1 - ik) * (1 - ik) * (1 - ik);
      float px = c.mx + (i - 1) * (c.mw + c.gap), py = c.my + 20 * (1 - ie), ia = a * ie;
      bool fo = i == f;
      gfx::rect(g, px, py, c.mw, c.mh, ui::alpha(fo ? rgb(0x2a2a32) : rgb(0x1e1d24), ia), 14);
      float tw2 = 128, th2 = 72, tx2 = px + 8, ty2 = py + 8;
      gfx::rect(g, tx2, ty2, tw2, th2, ui::alpha(ui::SURFACE2, ia), 10);
      if (const gfx::Tex* tex = thumb(list[i].id)) gfx::image(g, *tex, tx2, ty2, tw2, th2, 10, {1, 1, 1, ia});
      if (list[i].dur > 0) {
        std::string d = fmtTime(list[i].dur); float dw = gfx::textWidth(g, ui::F_BADGE, d) + 10, dh = g.fonts[ui::F_BADGE].lineH + 4;
        gfx::rect(g, tx2 + tw2 - dw - 4, ty2 + th2 - dh - 4, dw, dh, ui::alpha({0, 0, 0, 1}, .8f * ia), 4);
        gfx::text(g, ui::F_BADGE, d, tx2 + tw2 - dw + 1, ty2 + th2 - dh - 2, ui::alpha(ui::TEXT, ia));
      }
      float cx2 = tx2 + tw2 + 10, cw2 = px + c.mw - 8 - cx2, cy2 = py + 8;
      for (const auto& line : gfx::wrap(g, ui::F_CARD, list[i].title, cw2, 2)) {
        gfx::text(g, ui::F_CARD, line, cx2, cy2, ui::alpha(fo ? ui::TEXT : rgb(0xd4d4d8), ia)); cy2 += g.fonts[ui::F_CARD].lineH;
      }
      if (cy2 + g.fonts[ui::F_TINY].lineH <= py + c.mh - 4)
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, list[i].channel, cw2), cx2, cy2 + 2, ui::alpha(ui::MUTED, ia));
    }
  }
  float hy = c.y + c.h - 48, hx = c.x + 36;
  if (row) hx = hint(g, hx, hy, tr(K::BtnHorizontal), XG, tr(K::NextChoose));
  hx = hint(g, hx, hy, "A", XA, tr(K::WatchNow));
  hx = hint(g, hx, hy, "X", XX, tr(K::NextReplay));
  hint(g, hx, hy, "B", XB, tr(K::Cancel));

  // A: a miniatura cresce até a tela cheia
  if (v.zoomAt) {
    float zk = std::clamp((now - v.zoomAt) / 550.f, 0.f, 1.f), ze = zk < .5f ? 4 * zk * zk * zk : 1 - std::pow(-2 * zk + 2, 3.f) / 2;
    float zx = c.hx * (1 - ze), zy = c.hy * (1 - ze), zw = c.hw + (ui::W - c.hw) * ze, zh = c.hh + (ui::H - c.hh) * ze;
    gfx::rect(g, zx, zy, zw, zh, rgb(0x000000), 18 * (1 - ze));
    if (const gfx::Tex* tex = thumb(hero.id)) gfx::image(g, *tex, zx, zy, zw, zh, 18 * (1 - ze));
  }
}

// ---------------------------------------------------------------- Calidad y Velocidad animados
// Igual a mockups/calidad-velocidad.html. Calidad: lista com barras de nitidez, HD, ponto verde na atual, seletor com
// mola, prévia pixelada da miniatura e medidores estimados de carga na Xbox e dados por hora. Velocidade: número que
// rola, barra com as 8 velocidades e botão com mola, e quanto dura este vídeo na velocidade escolhida.
struct QualityView { float open = 0, ry = 0, rv = 0, acc = 0, cpu = 0, data = 0; bool ready = false; int lastSel = -1; };
struct SpeedView { float open = 0, kx = 0, kv = 0, acc = 0; bool ready = false; int lastSel = -1, dir = 0; uint64_t changeAt = 0; };

static int modeHeight(int mode, int live) { return mode == playback::AUTO ? (live > 0 ? live : 1080) : playback::ceiling(mode); }
static void drawQuality(gfx::Gfx& g, QualityView& v, const playback::QualityChoices& q, int sel, int current, const std::string& liveLabel,
                        int liveHeight, const gfx::Tex* thumb, const std::vector<std::string>& help, i18n::Lang lang, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  v.open += (1 - v.open) * ui::ease(.2f);
  float a = std::clamp(v.open, 0.f, 1.f), w = std::min(ui::W - 60, 860.f), h = 500, x = (ui::W - w) / 2, y = (ui::H - h) / 2 + 30 * (1 - a);
  float lw = std::min(470.f, w * .56f), lx = x + 30, rowH = 58, gap = 10, top = y + 96;
  int visible = 5, first = std::clamp(sel - visible + 1, 0, std::max(0, q.count - visible));
  float target = top + (sel - first) * (rowH + gap);
  if (!v.ready) { v.ry = target; v.rv = 0; v.ready = true; }
  for (v.acc += ui::dt60; v.acc >= 1; v.acc -= 1) { v.rv = (v.rv + (target - v.ry) * .2f) * .68f; v.ry += v.rv; }
  if (ui::fxOff()) { v.ry = target; v.rv = 0; }
  int hSel = modeHeight(q.modes[std::clamp(sel, 0, q.count - 1)], liveHeight);
  bool sixty = q.modes[std::clamp(sel, 0, q.count - 1)] == playback::FAST;
  float cpuT = hSel >= 1080 ? .9f : hSel >= 720 ? (sixty ? .85f : .7f) : hSel >= 480 ? .45f : hSel >= 360 ? .3f : hSel >= 240 ? .2f : .12f;
  float dataT = hSel >= 1080 ? 1.f : hSel >= 720 ? .85f : hSel >= 480 ? .37f : hSel >= 360 ? .2f : hSel >= 240 ? .12f : .07f;
  v.cpu += (cpuT - v.cpu) * ui::ease(.15f); v.data += (dataT - v.data) * ui::ease(.15f);

  panelBackdrop(g, .55f * a, x, y, w, h, 26, 0, 12, 36, .6f * a, ui::alpha(rgb(0x18171e), a));
  gfx::text(g, ui::F_BIG, tr(K::PlayerQuality), x + 36, y + 26, ui::alpha(ui::TEXT, a));
  if (!liveLabel.empty()) {  // resolução tocando agora, com pulso "ao vivo"
    float tw = gfx::textWidth(g, ui::F_H2, liveLabel), px = x + w - 36 - tw - 22, py = y + 35 + g.fonts[ui::F_H2].size * .55f;
    float pk = float(std::fmod(now / 1600.0, 1.0));
    if (!ui::reduced()) gfx::rect(g, px - 5 - 10 * pk, py - 5 - 10 * pk, 10 + 20 * pk, 10 + 20 * pk, ui::alpha(ui::A2, .5f * (1 - pk) * a), 5 + 10 * pk);
    gfx::rect(g, px - 5, py - 5, 10, 10, ui::alpha(ui::A2, a), 5);
    gfx::text(g, ui::F_H2, liveLabel, x + w - 36, y + 35, ui::alpha(ui::A2, a), 2);
  }
  rgbRing(g, lx, v.ry, lw, rowH, 12, a, ui::H);
  for (int i = first; i < std::min(q.count, first + visible); ++i) {
    int mode = q.modes[i], hh = modeHeight(mode, liveHeight);
    float ry = top + (i - first) * (rowH + gap); bool f = i == sel;
    float push = f ? 6 : 0;
    gfx::rect(g, lx, ry, lw, rowH, f ? ui::alpha(rgb(0xf5f5f7), a) : ui::alpha(rgb(0x24232b), a), 12);
    Color ink = f ? ui::INK : ui::TEXT;
    float ix = lx + 18 + push, cy = ry + rowH / 2;
    if (mode == playback::AUTO) {  // auto: arco girando
      float breathe = ui::reduced() ? .75f : .45f + .45f * (.5f + .5f * std::sin(float(now) / 260.f));  // arco que respira
      gfx::arc(g, ix + 11, cy, 8, 2.5f, breathe, ui::alpha(ink, a), ui::alpha(ink, a));
    } else {
      int bars = hh >= 1080 ? 4 : hh >= 720 ? 3 : hh >= 480 ? 2 : 1;
      for (int b = 0; b < 4; ++b) {
        float bh = 5 + b * 5;
        gfx::rect(g, ix + b * 7, cy + 10 - bh, 5, bh, b < bars ? (f ? ui::alpha(ui::INK, a) : ui::alpha(ui::A2, a)) : ui::alpha(rgb(0x52525b), a), 2);
      }
    }
    std::string label = tr(videoModeLabel(mode));
    if (mode == playback::AUTO && !liveLabel.empty()) label += "   ·   " + std::string(tr(K::QualityNow)) + liveLabel;
    gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, label, lw - 140), ix + 40, ry + (rowH - g.fonts[ui::F_BODY].size) / 2 - 2, ui::alpha(ink, a));
    const char* tag = mode == playback::AUTO ? "AUTO" : hh >= 720 ? "HD" : nullptr;
    float tx = lx + lw - 18;
    if (mode == current) {  // ponto verde: a que está valendo
      gfx::rect(g, tx - 8, cy - 4, 8, 8, ui::alpha(XA, a), 4);
      if (!ui::reduced()) gfx::rect(g, tx - 12, cy - 8, 16, 16, ui::alpha(XA, .3f * a), 8, 4);
      tx -= 18;
    }
    if (tag) {
      float tw = gfx::textWidth(g, ui::F_BADGE, tag) + 14, th = g.fonts[ui::F_BADGE].lineH + 6;
      Color bg = mode == playback::AUTO ? rgb(0x3f3f46) : rgb(0x4a1420), fg = mode == playback::AUTO ? rgb(0xe4e4e7) : rgb(0xff8a80);
      if (f) { bg = rgb(0xd4d4d8); fg = ui::INK; }
      gfx::rect(g, tx - tw, cy - th / 2, tw, th, ui::alpha(bg, a), 5);
      gfx::text(g, ui::F_BADGE, tag, tx - tw / 2, cy - th / 2 + 3, ui::alpha(fg, a), 1);
    }
  }
  // lado direito: prévia pixelada da miniatura + medidores estimados
  float sx = lx + lw + 30, sw = x + w - 30 - sx, ph = std::min(170.f, sw * 9 / 16), py = top;
  if (sw > 120) {
    gfx::rect(g, sx, py, sw, ph, ui::alpha(rgb(0x000000), a), 14);
    if (thumb) {
      int cols = hSel >= 720 ? 0 : hSel >= 480 ? 48 : hSel >= 360 ? 32 : hSel >= 240 ? 22 : 14;
      if (!cols) gfx::image(g, *thumb, sx, py, sw, ph, 14, {1, 1, 1, a});
      else {
        int rows = std::max(1, cols * 9 / 16); float cw = sw / cols, chh = ph / rows;
        for (int r = 0; r < rows; ++r) for (int c = 0; c < cols; ++c) {
          float u = (c + .5f) / cols, vv = (r + .5f) / rows;
          gfx::imageTexel(g, *thumb, sx + c * cw, py + r * chh, cw + .5f, chh + .5f, u, vv, {1, 1, 1, a});
        }
      }
    }
    std::string res = q.modes[std::clamp(sel, 0, q.count - 1)] == playback::AUTO ? std::string("Auto · ") + std::to_string(hSel) + "p" : std::to_string(hSel) + "p";
    float rw = gfx::textWidth(g, ui::F_CARD, res) + 18, rh = g.fonts[ui::F_CARD].lineH + 6;
    gfx::rect(g, sx + 10, py + 10, rw, rh, ui::alpha({0, 0, 0, 1}, .7f * a), 8);
    gfx::text(g, ui::F_CARD, res, sx + 19, py + 13, ui::alpha(ui::TEXT, a));
    float my = py + ph + 18;
    auto meter = [&](K label, const std::string& value, float k, Color c0, Color c1) {
      gfx::text(g, ui::F_SMALL, tr(label), sx, my, ui::alpha(ui::MUTED, a));
      gfx::text(g, ui::F_SMALL, value, sx + sw, my, ui::alpha(ui::TEXT, a), 2);
      my += g.fonts[ui::F_SMALL].lineH + 6;
      gfx::rect(g, sx, my, sw, 10, ui::alpha(rgb(0xffffff), .07f * a), 5);
      gfx::hgrad(g, sx, my, std::max(10.f, sw * std::clamp(k, 0.f, 1.f)), 10, ui::alpha(c0, a), ui::alpha(c1, a), 5);
      my += 26;
    };
    meter(K::QualityLoad, tr(v.cpu > .7f ? K::LevelHigh : v.cpu > .4f ? K::LevelMedium : K::LevelLow), v.cpu,
          cpuT > .7f ? rgb(0xffb800) : cpuT > .4f ? rgb(0xffcf6b) : rgb(0x7ed957), cpuT > .7f ? rgb(0xff5a52) : cpuT > .4f ? rgb(0xffcf6b) : rgb(0x7ed957));
    const char* data = hSel >= 1080 ? "~ 1,5 GB" : hSel >= 720 ? "~ 1,2 GB" : hSel >= 480 ? "~ 550 MB" : hSel >= 360 ? "~ 300 MB" : hSel >= 240 ? "~ 180 MB" : "~ 100 MB";
    meter(K::QualityData, data, v.data, rgb(0x00c8ff), rgb(0x8b5cff));
    for (const auto& line : help) { gfx::textBox(g, ui::F_TINY, line, sx, my, sw, ui::alpha(ui::FAINT, a)); my += g.fonts[ui::F_TINY].lineH + 2; }
  }
  float hy = y + h - 44, hx = x + 36;
  hx = hint(g, hx, hy, tr(K::BtnVertical), XG, tr(K::ChooseRow));
  hx = hint(g, hx, hy, "A", XA, tr(K::SleepApply));
  hint(g, hx, hy, "B", XB, tr(K::Back));
}

static void drawSpeed(gfx::Gfx& g, SpeedView& v, int sel, int current, double duration, bool live, bool nestNote, i18n::Lang lang, uint64_t now) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  v.open += (1 - v.open) * ui::ease(.2f);
  float a = std::clamp(v.open, 0.f, 1.f), w = ui::large ? std::min(ui::W - 60, 880.f) : std::min(ui::W - 80, 760.f), h = 470;
  float x = (ui::W - w) / 2, y = (ui::H - h) / 2 + 30 * (1 - a);
  float r0 = x + 90, r1 = x + w - 90, railY = y + 262;
  float target = r0 + (r1 - r0) * sel / 7.f;
  if (sel != v.lastSel) { if (v.lastSel >= 0) { v.dir = sel > v.lastSel ? 1 : -1; v.changeAt = now; } v.lastSel = sel; }
  if (!v.ready) { v.kx = target; v.kv = 0; v.ready = true; }
  for (v.acc += ui::dt60; v.acc >= 1; v.acc -= 1) { v.kv = (v.kv + (target - v.kx) * .2f) * .68f; v.kx += v.kv; }
  if (ui::fxOff()) { v.kx = target; v.kv = 0; }
  double speed = audio::speeds[sel];

  panelBackdrop(g, .55f * a, x, y, w, h, 26, 0, 12, 36, .6f * a, ui::alpha(rgb(0x18171e), a));
  gfx::text(g, ui::F_BIG, tr(K::PlaybackSpeed), x + 36, y + 26, ui::alpha(ui::TEXT, a));
  // número grande que rola
  float roll = std::clamp((now - v.changeAt) / 350.f, 0.f, 1.f), re = 1 - (1 - roll) * (1 - roll) * (1 - roll);
  std::string num = audio::speedLabels[sel]; if (!num.empty() && num.back() == 'x') num.pop_back();
  if (lang != i18n::Lang::EN) for (auto& c : num) if (c == '.') c = ',';
  float nw = gfx::textWidth(g, ui::F_CODE, num), xw = gfx::textWidth(g, ui::F_BIG, "x"), nx = x + w / 2 - (nw + xw + 4) / 2, ny = y + 96 + (1 - re) * 24 * v.dir;
  gfx::text(g, ui::F_CODE, num, nx, ny, ui::alpha(ui::TEXT, a * re));
  gfx::text(g, ui::F_BIG, "x", nx + nw + 4, ny + g.fonts[ui::F_CODE].size - g.fonts[ui::F_BIG].size - 2, ui::alpha(ui::MUTED, a * re));
  // etiqueta Normal / Más lento / Más rápido
  K bk = speed == 1 ? K::SpeedNormal : speed < 1 ? K::SpeedSlower : K::SpeedFaster;
  Color bc = speed == 1 ? rgb(0xc4b5fd) : speed < 1 ? rgb(0x7ec8ff) : rgb(0xffb86b);
  float bw = gfx::textWidth(g, ui::F_SMALL, tr(bk)) + 26, bh = g.fonts[ui::F_SMALL].lineH + 8, by = y + 96 + g.fonts[ui::F_CODE].lineH + 6;
  gfx::rect(g, x + w / 2 - bw / 2, by, bw, bh, ui::alpha(bc, .16f * a), bh / 2);
  gfx::text(g, ui::F_SMALL, tr(bk), x + w / 2, by + 4, ui::alpha(bc, a), 1);
  // barra: trilho, preenchimento, marcas, rótulos e botão
  gfx::rect(g, r0, railY - 4, r1 - r0, 8, ui::alpha(rgb(0xffffff), .08f * a), 4);
  gfx::hgrad(g, r0, railY - 4, std::max(8.f, v.kx - r0), 8, ui::alpha(rgb(0x8b5cff), a), ui::alpha(rgb(0xff5a52), a), 4);
  for (int i = 0; i < 8; ++i) {
    float nxp = r0 + (r1 - r0) * i / 7.f, th = i == 3 ? 22.f : 16.f;
    gfx::rect(g, nxp - 2, railY - th / 2, 4, th, ui::alpha(rgb(0xffffff), (i == 3 ? .9f : .2f) * a), 2);
    gfx::text(g, ui::F_TINY, audio::speedLabels[i], nxp, railY + 22, ui::alpha(i == sel ? ui::TEXT : ui::FAINT, a), 1);
    if (i == current) gfx::rect(g, nxp - 3, railY + 22 + g.fonts[ui::F_TINY].lineH + 4, 6, 6, ui::alpha(XA, a), 3);
  }
  // ícones lento (▶) e rápido (▶▶) nas pontas
  Color ic = ui::alpha(ui::MUTED, a);
  gfx::triangle(g, r0 - 50, railY - 9, r0 - 50, railY + 9, r0 - 36, railY, ic);
  gfx::triangle(g, r1 + 30, railY - 9, r1 + 30, railY + 9, r1 + 43, railY, ic);
  gfx::triangle(g, r1 + 43, railY - 9, r1 + 43, railY + 9, r1 + 56, railY, ic);
  if (ui::rgbSelector) {
    float hue = float(std::fmod(now / 1000.0 * .35, 1.0));
    if (!ui::reduced()) gfx::rect(g, v.kx - 30, railY - 30, 60, 60, hsv(hue, .85f, 1, .35f * a), 30, 14);
    gfx::arc(g, v.kx, railY, 21, 5, 1, hsv(hue, .85f, 1, a), hsv(hue + .4f, .85f, 1, a));
  } else gfx::rect(g, v.kx - 24, railY - 24, 48, 48, ui::alpha(rgb(0xffffff), .18f * a), 24);
  gfx::rect(g, v.kx - 18, railY - 18, 36, 36, ui::alpha(rgb(0xffffff), a), 18);
  // quanto dura este vídeo nessa velocidade
  float cy = railY + 70;
  if (!live && duration > 1) {
    double d = duration / speed, diff = duration - d;
    std::string line = std::string(tr(K::SpeedVideoLasts)) + fmtTime(duration) + "   ·   " + num + "x: " + fmtTime(d);
    std::string extra = speed == 1 ? "" : diff > 0 ? "  (" + std::string(tr(K::SpeedSave)) + fmtTime(diff) + ")" : "  (+" + fmtTime(-diff) + ")";
    float lw1 = gfx::textWidth(g, ui::F_BODY, line), lw2 = extra.empty() ? 0 : gfx::textWidth(g, ui::F_BODY, extra);
    float lx = x + w / 2 - (lw1 + lw2) / 2;
    gfx::text(g, ui::F_BODY, line, lx, cy, ui::alpha(rgb(0xd4d4d8), a));
    if (!extra.empty()) gfx::text(g, ui::F_BODY, extra, lx + lw1, cy, ui::alpha(diff > 0 ? XA : rgb(0xffcf6b), a));
    cy += g.fonts[ui::F_BODY].lineH + 6;
  }
  if (nestNote) gfx::text(g, ui::F_SMALL, tr(K::SpeedTV), x + w / 2, cy, ui::alpha(ui::MUTED, a), 1);
  float hy = y + h - 44, hx = x + 36;
  hx = hint(g, hx, hy, tr(K::BtnHorizontal), XG, tr(K::ChooseRow));
  hx = hint(g, hx, hy, "A", XA, tr(K::SleepApply));
  hint(g, hx, hy, "B", XB, tr(K::Back));
}

// ---------------------------------------------------------------- estilos da barra do player
// Configurações → Estilo da barra do player. Mesmo layout (ilhas em y=640..692, ícones em y=666);
// mudam linha do tempo, marcador, ilhas, foco e cores. k escala tudo para a prévia em miniatura.
namespace barstyle {
enum { CLASSIC, ANDROID, GLASS, MINIMAL, X360, NEON, COUNT };
inline const char* name(int s) {
  static const char* const names[COUNT] = {"classic","android","glass","minimal","x360","neon"};
  return s >= 0 && s < COUNT ? names[s] : "classic";
}
// Cores do estilo Android (Configurações → Cor da barra Android): paletas tonais do Material.
enum { PINK, RED, BLUE, PURPLE, RAINBOW, COLOR_COUNT };
struct Palette { Color tone, onTone, island, focus, focusInk, iconBase; };
inline Color dark(unsigned hex, float a = .92f) { return ui::alpha(rgb(hex), a); }
inline Palette android(int c = ui::androidColor) {
  switch (c) {
    case RED:    return {rgb(0xff5449), rgb(0x410002), dark(0x2d1514), rgb(0xffb4a9), rgb(0x410002), rgb(0xffdad5)};
    case BLUE:   return {rgb(0x9ecaff), rgb(0x003258), dark(0x18202b), rgb(0xd1e4ff), rgb(0x001d36), rgb(0xdce3ee)};
    case PURPLE: return {rgb(0xd0bcff), rgb(0x381e72), dark(0x221d2b), rgb(0xeaddff), rgb(0x21005d), rgb(0xe6e0e9)};
    case RAINBOW: {  // RGB: o tom gira devagar pelo arco-íris
      float h = float(std::fmod(ui::cardNow / 1000.0 * 0.12, 1.0));
      return {hsv(h, .45f, 1), hsv(h, .9f, .28f), dark(0x1c1c22), hsv(h, .18f, 1), hsv(h, .9f, .2f), rgb(0xe6e6ea)};
    }
    default:     return {rgb(0xffb4ab), rgb(0x561e19), dark(0x2b1f1e), rgb(0xffdad6), rgb(0x3b0908), rgb(0xf1dedc)};
  }
}
inline float thumbH = 22;  // altura do marcador do Android (22 tocando, 14 em pausa)
struct Theme { Color iconBase, iconInk, clock, badge, badgeInk; };
inline Theme theme(int s) {
  switch (s) {
    case ANDROID: { auto p = android(); return {p.iconBase, p.focusInk, p.iconBase, p.tone, p.onTone}; }
    case GLASS: return {rgb(0xffffff), rgb(0xffffff), ui::TEXT, ui::alpha(rgb(0xffffff), .85f), rgb(0x000000)};
    case MINIMAL: return {ui::alpha(rgb(0xffffff), .63f), rgb(0xffffff), ui::alpha(rgb(0xffffff), .75f), {0,0,0,0}, {0,0,0,0}};
    case X360: return {rgb(0x333333), rgb(0xffffff), rgb(0x333333), rgb(0x7ab800), rgb(0xffffff)};
    case NEON: return {rgb(0xffffff), rgb(0xffffff), ui::TEXT, rgb(0xff0033), rgb(0xffffff)};
    default: return {rgb(0xf4f4f5), ui::INK, ui::TEXT, rgb(0xff0033), rgb(0xffffff)};
  }
}
}
// Objeto "Barra del vídeo" do Progresso: preenche a parte assistida nos estilos Clássico, Vidro e Mínimo (0 = cor do estilo).
static int barSkin = 0;
static void barSkinFill(gfx::Gfx& g, int skin, float x, float y, float w, float h, float r, double t, float a = 1) {
  if (w <= 0) return;
  if (skin == prog::BAR_RAINBOW) {
    const int parts = 12;
    for (int i = 0; i < parts; ++i) {
      float s0 = w * i / parts, s1 = w * (i + 1) / parts;
      gfx::hgrad(g, x + s0, y, s1 - s0 + .5f, h, hsv(float(t * 0.15) + i / 14.f, .8f, 1, a), hsv(float(t * 0.15) + (i + 1) / 14.f, .8f, 1, a), i == 0 || i == parts - 1 ? r : 0);
    }
    return;
  }
  const auto& b = prog::barInfo(skin);
  gfx::hgrad(g, x, y, w, h, ui::alpha(rgb(b.c1), a), ui::alpha(rgb(b.c2), a), r);
  if (w > 2 * r) gfx::hgrad(g, x + w / 2, y, w / 2, h, ui::alpha(rgb(b.c2), a), ui::alpha(rgb(b.c3), a), r);
}
// Linha do tempo (trilho + parte assistida). amp = amplitude da onda do Android (achata em pausa).
static void barTrack(gfx::Gfx& g, int s, float bx, float by, float bw, float frac, float amp, double t, float k = 1) {
  float len = bw * frac, th = 4 * k;
  switch (s) {
    case barstyle::ANDROID: {
      gfx::rect(g, bx, by, bw, th, {1,1,1,.22f}, 2 * k);
      // Onda: segmentos curtos que seguem uma senoide; desliza com o tempo.
      float step = 3 * k;
      for (float x = 0; x < len; x += step) {
        float y = by + 2 * k + std::sin((x / k) / 11 - float(t) * 6) * amp * k;
        Color c = ui::androidColor == barstyle::RAINBOW ? hsv(float(t * 0.12) + x / std::max(1.f, bw) * 0.8f, .55f, 1) : barstyle::android().tone;
        gfx::rect(g, bx + x, y - 2 * k, std::min(step + k, len - x), 4 * k, c, 2 * k);
      }
      break;
    }
    case barstyle::GLASS:
      gfx::rect(g, bx, by, bw, th, {1,1,1,.19f}, 2 * k);
      if (len > 0) { if (barSkin) barSkinFill(g, barSkin, bx, by, len, th, 2 * k, t); else gfx::rect(g, bx, by, len, th, rgb(0xffffff), 2 * k); }
      break;
    case barstyle::MINIMAL:
      gfx::rect(g, bx, by + k, bw, 2 * k, {1,1,1,.25f}, k);
      if (len > 0) { if (barSkin) barSkinFill(g, barSkin, bx, by + k, len, 2 * k, k, t); else gfx::rect(g, bx, by + k, len, 2 * k, rgb(0xffffff), k); }
      break;
    case barstyle::X360:
      gfx::vgrad(g, bx, by - 2 * k, bw, 8 * k, rgb(0x3a3a3a), rgb(0x1c1c1c), 4 * k);
      if (len > 0) {
        gfx::rect(g, bx - 3 * k, by - 5 * k, len + 6 * k, 14 * k, ui::alpha(rgb(0x7ab800), .45f), 7 * k, 8 * k);
        gfx::vgrad(g, bx, by - 2 * k, len, 8 * k, rgb(0xb5e853), rgb(0x5a8c00), 4 * k);
      }
      break;
    case barstyle::NEON: {
      gfx::rect(g, bx, by, bw, th, {1,1,1,.12f}, 2 * k);
      if (len <= 0) break;
      float hue = float(std::fmod(t * 0.3, 1.0));
      gfx::rect(g, bx - 4 * k, by - 5 * k, len + 8 * k, th + 10 * k, hsv(hue, .8f, 1, .4f), 7 * k, 9 * k);
      const int parts = 18;
      for (int i = 0; i < parts; ++i) {  // arco-íris que corre ao longo da barra
        float a = len * i / parts, b = len * (i + 1) / parts;
        gfx::hgrad(g, bx + a, by, b - a + .5f, th, hsv(hue + i / 24.f, .85f, 1), hsv(hue + (i + 1) / 24.f, .85f, 1), i == 0 || i == parts - 1 ? 2 * k : 0);
      }
      break;
    }
    default:
      gfx::rect(g, bx, by, bw, th, {1,1,1,.25f}, 2 * k);
      if (len > 0) { if (barSkin) barSkinFill(g, barSkin, bx, by, len, th, 2 * k, t); else gfx::rect(g, bx, by, len, th, rgb(0xff0033), 2 * k); }
  }
}
static void barThumb(gfx::Gfx& g, int s, float x, float by, double t, float k = 1) {
  switch (s) {
    case barstyle::ANDROID: { float h = barstyle::thumbH * k; gfx::rect(g, x - 3 * k, by + 2 * k - h / 2, 6 * k, h, barstyle::android().tone, 3 * k); break; }
    case barstyle::GLASS:
      gfx::rect(g, x - 12 * k, by - 10 * k, 24 * k, 24 * k, {1,1,1,.35f}, 12 * k, 8 * k);
      gfx::rect(g, x - 7 * k, by - 5 * k, 14 * k, 14 * k, rgb(0xffffff), 7 * k); break;
    case barstyle::MINIMAL: gfx::rect(g, x - 5 * k, by - 3 * k, 10 * k, 10 * k, rgb(0xffffff), 5 * k); break;
    case barstyle::X360:
      gfx::rect(g, x - 10 * k, by - 8 * k, 20 * k, 20 * k, rgb(0x555555), 10 * k);
      gfx::vgrad(g, x - 9 * k, by - 7 * k, 18 * k, 18 * k, rgb(0xf2f2f2), rgb(0x9a9a9a), 9 * k);
      gfx::rect(g, x - 6 * k, by - 5 * k, 6 * k, 5 * k, ui::alpha(rgb(0xffffff), .9f), 3 * k); break;
    case barstyle::NEON:
      gfx::rect(g, x - 13 * k, by - 11 * k, 26 * k, 26 * k, hsv(float(std::fmod(t * 0.3, 1.0)) + .5f, .8f, 1, .55f), 13 * k, 8 * k);
      gfx::rect(g, x - 7 * k, by - 5 * k, 14 * k, 14 * k, rgb(0xffffff), 7 * k); break;
    default: gfx::rect(g, x - 7 * k, by - 5 * k, 14 * k, 14 * k, rgb(0xff0033), 7 * k);
  }
}
// Ilha atrás dos ícones. blur=false na prévia (não há vídeo para desfocar).
static void barIsland(gfx::Gfx& g, int s, float x, float y, float w, float h, bool blur, float k = 1) {
  float r = h / 2;
  switch (s) {
    case barstyle::ANDROID: gfx::rect(g, x, y, w, h, barstyle::android().island, r); break;
    case barstyle::GLASS:   // vidro: desfoque do vídeo + véu branco + borda clara
      gfx::rect(g, x - k, y - k, w + 2 * k, h + 2 * k, {1,1,1,.38f}, r + k);
      if (blur) gfx::playerIsland(g, x, w); else gfx::rect(g, x, y, w, h, {0,0,0,.55f}, r);
      gfx::rect(g, x, y, w, h, {1,1,1,.12f}, r); break;
    case barstyle::MINIMAL: break;
    case barstyle::X360:
      gfx::rect(g, x, y + 3 * k, w, h, {0,0,0,.55f}, 12 * k, 8 * k);
      gfx::vgrad(g, x, y, w, h, rgb(0xf4f4f4), rgb(0xc9c9c9), 12 * k);
      gfx::rect(g, x + 10 * k, y + k, w - 20 * k, k, ui::alpha(rgb(0xffffff), .9f)); break;
    case barstyle::NEON:
      gfx::rect(g, x - k, y - k, w + 2 * k, h + 2 * k, {1,1,1,.1f}, r + k);
      gfx::rect(g, x, y, w, h, {7/255.f, 7/255.f, 12/255.f, .85f}, r); break;
    default: if (blur) gfx::playerIsland(g, x, w); else gfx::rect(g, x, y, w, h, {0,0,0,160.f/255}, r);
  }
}
// Forma de foco centrada em (cx, cy).
static void barFocus(gfx::Gfx& g, int s, float cx, float cy, float w, float h, float k = 1) {
  switch (s) {
    case barstyle::ANDROID: { float aw = w + 8 * k; gfx::rect(g, cx - aw / 2, cy - h / 2, aw, h, barstyle::android().focus, 14 * k); break; }
    case barstyle::GLASS:
      gfx::rect(g, cx - w / 2 - k, cy - h / 2 - k, w + 2 * k, h + 2 * k, {1,1,1,.5f}, 16 * k);
      gfx::rect(g, cx - w / 2, cy - h / 2, w, h, {1,1,1,.25f}, 15 * k); break;
    case barstyle::MINIMAL: gfx::rect(g, cx - 10 * k, cy + 20 * k, 20 * k, 3 * k, rgb(0xffffff), 1.5f * k); break;
    case barstyle::X360:
      gfx::rect(g, cx - w / 2 - 4 * k, cy - h / 2 - 4 * k, w + 8 * k, h + 8 * k, ui::alpha(rgb(0x7ab800), .6f), 12 * k, 8 * k);
      gfx::vgrad(g, cx - w / 2, cy - h / 2, w, h, rgb(0xa6dc3a), rgb(0x6aa300), 10 * k); break;
    case barstyle::NEON: {
      bool keep = ui::rgbSelector; ui::rgbSelector = true;  // neon é sempre arco-íris
      float r = h / 2;
      rgbRing(g, cx - w / 2 + 3 * k, cy - h / 2 + 3 * k, w - 6 * k, h - 6 * k, r - 3 * k, 1, 9999);
      ui::rgbSelector = keep;
      gfx::rect(g, cx - w / 2 + 3 * k, cy - h / 2 + 3 * k, w - 6 * k, h - 6 * k, rgb(0x0b0b0e), r - 3 * k); break;
    }
    default: gfx::rect(g, cx - w / 2, cy - h / 2, w, h, rgb(0xf4f4f5), h / 2);
  }
}
// ---------------------------------------------------------------- ícones da barra Android (iguais à maqueta)
// Desenha o ícone i de aicons::icons (espaço 24x24) centrado em (cx, cy). focused liga as microanimações;
// filled preenche (gostei, não gostei, som no Nest); spin é a volta do Repetir ao apertar (0..1, <0 = sem).
static float keyframes(float p, std::initializer_list<std::pair<float, float>> k) {  // interpolação suave entre quadros-chave
  auto prev = *k.begin();
  for (auto cur : k) {
    if (p <= cur.first) {
      if (cur.first <= prev.first) return cur.second;
      float u = (p - prev.first) / (cur.first - prev.first); u = u * u * (3 - 2 * u);
      return prev.second + (cur.second - prev.second) * u;
    }
    prev = cur;
  }
  return prev.second;
}
static void androidIcon(gfx::Gfx& g, int icon, float cx, float cy, float size, Color color, bool focused, double t, bool filled, float spin) {
  const auto& ic = aicons::icons[icon];
  float k = size / 24, tf = float(t);
  auto phase = [&](float period, float delay) { float p = std::fmod(tf - delay, period) / period; return p < 0 ? p + 1 : p; };
  struct X { float angle = 0, px = 12, py = 12, tx = 0, ty = 0, scale = 1, alpha = 1; bool center = false; };
  auto xform = [&](int group) {
    X x;
    switch (group) {
      case aicons::SPIN: if (focused) x.angle = phase(2.2f, 0) * 6.2831853f; break;                       // engrenagem gira
      case aicons::WAVE1: case aicons::WAVE2:                                                           // ondas do alto-falante
        x.alpha = focused ? keyframes(phase(1, group == aicons::WAVE2 ? .25f : 0), {{0, .15f}, {.4f, 1}, {1, .15f}}) : .25f; break;
      case aicons::STAR1: case aicons::STAR2: case aicons::STAR3: {                                    // estrelas piscam
        if (!focused) { x.alpha = 0; break; }
        float p = phase(1.4f, group == aicons::STAR1 ? 0 : group == aicons::STAR2 ? .5f : .9f);
        x.alpha = keyframes(p, {{0, 0}, {.5f, 1}, {1, 0}}); x.scale = keyframes(p, {{0, .4f}, {.5f, 1}, {1, .4f}}); x.center = true; break;
      }
      case aicons::THUMBUP: case aicons::THUMBDN: {                                                    // gostei pula, não gostei cai
        if (!focused) break;
        float a = keyframes(phase(.9f, 0), {{0, 0}, {.3f, 1}, {1, 0}}), dir = group == aicons::THUMBUP ? -1.f : 1.f;
        x.ty = 3 * a * dir; x.angle = 8 * a * dir * 0.0174533f; x.px = 12; x.py = group == aicons::THUMBUP ? 20 : 4; break;
      }
      case aicons::TDOT1: case aicons::TDOT2: case aicons::TDOT3: {                                    // "digitando..."
        if (!focused) { x.alpha = .2f; break; }
        float p = phase(1.1f, (group - aicons::TDOT1) * .18f);
        x.alpha = keyframes(p, {{0, .2f}, {.4f, 1}, {1, .2f}}); x.ty = keyframes(p, {{0, 0}, {.4f, -1.5f}, {1, 0}}); break;
      }
      case aicons::NEEDLE:                                                                             // ponteiro varre
        if (focused) x.angle = (-5 - 50 * std::cos(phase(1.6f, 0) * 6.2831853f)) * 0.0174533f;
        x.px = 12; x.py = 17; break;
      case aicons::CCBLINK: if (focused && phase(1, 0) >= .5f) x.alpha = .2f; break;                    // legenda pisca
      case aicons::RING: if (focused) x.scale = 1 + .12f * (.5f - .5f * std::cos(phase(1.5f, 0) * 6.2831853f)); break;
      case aicons::REP: if (spin >= 0 && spin < 1) {                                                   // volta ao apertar
        float s = spin - 1; x.angle = (1 + 2.7f * s * s * s + 1.7f * s * s) * 6.2831853f; } break;
    }
    return x;
  };
  auto place = [&](const X& x, float px, float py, float ox, float oy) {
    float lx = px - ox, ly = py - oy, c = std::cos(x.angle), s = std::sin(x.angle);
    float rx = (lx * c - ly * s) * x.scale + ox + x.tx, ry = (lx * s + ly * c) * x.scale + oy + x.ty;
    return std::pair<float, float>{cx + (rx - 12) * k, cy + (ry - 12) * k};
  };
  float w = 2 * k;
  for (int si = 0; si < ic.strokeCount; ++si) {
    const auto& st = ic.strokes[si];
    X x = xform(st.group);
    if (x.alpha <= .01f) continue;
    float ox = x.px, oy = x.py;
    if (x.center) { ox = oy = 0; for (int i = 0; i < st.count; ++i) { ox += st.xy[2 * i]; oy += st.xy[2 * i + 1]; } ox /= st.count; oy /= st.count; }
    Color c = ui::alpha(color, color.a * x.alpha);
    auto pt = [&](int i) { return place(x, st.xy[2 * i], st.xy[2 * i + 1], ox, oy); };
    if (filled && st.fill) {  // preenchimento em leque a partir do centro
      float mx = 0, my = 0; for (int i = 0; i < st.count; ++i) { auto p = pt(i); mx += p.first; my += p.second; } mx /= st.count; my /= st.count;
      for (int i = 0; i < st.count; ++i) { auto a = pt(i), b = pt((i + 1) % st.count); gfx::triangle(g, mx, my, a.first, a.second, b.first, b.second, c); }
    }
    for (int i = 0; i + 1 < st.count; ++i) { auto a = pt(i), b = pt(i + 1); gfx::strokeSegment(g, a.first, a.second, b.first, b.second, w, c); }
    if (st.closed) { auto a = pt(st.count - 1), b = pt(0); gfx::strokeSegment(g, a.first, a.second, b.first, b.second, w, c); }
  }
  for (int di = 0; di < ic.dotCount; ++di) {
    const auto& d = ic.dots[di];
    X x = xform(d.group);
    auto p = place(x, d.x, d.y, x.px, x.py);
    float r = d.r * k * 1.15f;
    gfx::rect(g, p.first - r, p.second - r, 2 * r, 2 * r, ui::alpha(color, color.a * x.alpha), r);
  }
}
// Símbolos das partículas da maqueta: 0 ✦, 1 ♥, 2 •, 3 ♪, 4 ♫ (tamanho da fonte 16 px).
static void androidSymbol(gfx::Gfx& g, int kind, float x, float y, float scale, float rot, Color c) {
  float s = 6 * scale, cr = std::cos(rot), sr = std::sin(rot);
  auto R = [&](float px, float py) { return std::pair<float, float>{x + px * cr - py * sr, y + px * sr + py * cr}; };
  auto tri = [&](float ax, float ay, float bx, float by, float qx, float qy) {
    auto a = R(ax, ay), b = R(bx, by), q = R(qx, qy); gfx::triangle(g, a.first, a.second, b.first, b.second, q.first, q.second, c); };
  switch (kind) {
    case 1: {  // coração
      auto l = R(-s * .5f, -s * .25f), r = R(s * .5f, -s * .25f);
      gfx::rect(g, l.first - s * .55f, l.second - s * .55f, s * 1.1f, s * 1.1f, c, s * .55f);
      gfx::rect(g, r.first - s * .55f, r.second - s * .55f, s * 1.1f, s * 1.1f, c, s * .55f);
      tri(-s * 1.02f, 0, s * 1.02f, 0, 0, s * 1.15f); break;
    }
    case 2: gfx::rect(g, x - s * .4f, y - s * .4f, s * .8f, s * .8f, c, s * .4f); break;  // ponto
    case 3: case 4: {  // nota(s)
      for (int n = 0; n < (kind == 4 ? 2 : 1); ++n) {
        float ox = kind == 4 ? (n ? s * .55f : -s * .55f) : 0;
        auto h = R(ox - s * .2f, s * .55f), top = R(ox + s * .25f, -s * .9f), bot = R(ox + s * .25f, s * .5f);
        gfx::rect(g, h.first - s * .38f, h.second - s * .3f, s * .76f, s * .6f, c, s * .3f);
        gfx::strokeSegment(g, top.first, top.second, bot.first, bot.second, s * .2f, c);
      }
      if (kind == 4) { auto a = R(-s * .3f, -s * .9f), b = R(s * .8f, -s * 1.1f); gfx::strokeSegment(g, a.first, a.second, b.first, b.second, s * .25f, c); }
      break;
    }
    default:  // estrela de quatro pontas
      tri(-s * .22f, 0, s * .22f, 0, 0, -s); tri(-s * .22f, 0, s * .22f, 0, 0, s);
      tri(0, -s * .22f, 0, s * .22f, -s, 0); tri(0, -s * .22f, 0, s * .22f, s, 0);
  }
}
// Prévia do estilo do seletor: fileira de categorias e cartões, com o anel no estilo pedido.
// ---------------------------------------------------------------- vistas previas de Configurações (mockups/config-previas.html)
// Moldura comum: sombra, borda, fundo e o rodapé "Vista previa · valor". Devolve a escala k (1280 → largura da prévia).
static float previewFrame(gfx::Gfx& g, float px, float& py, float pw, float appear, const char* caption, const char* name) {
  float k = pw / 1280, ph = 720 * k;
  py += (1 - appear) * 14;
  gfx::shadow(g, px, py + 10, pw, ph + 38, 18, 26, .7f * appear);
  gfx::rect(g, px - 2, py - 2, pw + 4, ph + 40, ui::alpha(rgb(0xffffff), .14f * appear), 18);
  gfx::vgrad(g, px, py, pw, ph, rgb(0x141419), rgb(0x0b0b0e), 16);
  gfx::rect(g, px, py + ph, pw, 38, ui::alpha(ui::SURFACE, appear), 0);
  gfx::text(g, ui::F_SMALL, caption, px + 16, py + ph + 9, ui::alpha(ui::MUTED, appear));
  gfx::text(g, ui::F_SMALL, name, px + pw - 16, py + ph + 9, ui::alpha(ui::TEXT, appear), 2);
  return k;
}
static float popIn(uint64_t now, uint64_t at, int i) {  // entrada com "salto" (cubic-bezier(.3,1.5,.5,1))
  float u = std::clamp((float(now - at) - i * 35.f) / 400.f, 0.f, 1.f);
  return 1 + 2.2f * std::pow(u - 1, 3.f) + 1.2f * std::pow(u - 1, 2.f);
}
static void previewCards(gfx::Gfx& g, float px, float py, float k, int cols, uint64_t now, uint64_t at) {
  const unsigned colors[][2] = {{0x7c2d12, 0xf97316}, {0x1e3a8a, 0x60a5fa}, {0x14532d, 0x4ade80}, {0x713f12, 0xfacc15},
                                {0x581c87, 0xc084fc}, {0x7f1d1d, 0xf87171}, {0x134e4a, 0x2dd4bf}, {0x831843, 0xf472b6}};
  const char* chips[] = {"Todo", "Música", "Fútbol"};
  float cx = px + 60 * k;
  for (int i = 0; i < 3; ++i) {
    float w = (60 + 18 * (int)std::strlen(chips[i])) * k;
    gfx::rect(g, cx, py + 40 * k, w, 40 * k, i == 0 ? rgb(0xffffff) : ui::alpha(rgb(0xffffff), .09f), 20 * k);
    gfx::text(g, ui::F_BADGE, chips[i], cx + w / 2, py + 40 * k + (40 * k - 11) / 2, i == 0 ? ui::INK : ui::TEXT, 1);
    cx += w + 10 * k;
  }
  float gap = 26 * k, area = 1280 * k - 120 * k, cw = (area - gap * (cols - 1)) / cols, chh = cw * 9 / 16;
  for (int i = 0; i < cols * 2; ++i) {
    float s = std::max(0.f, popIn(now, at, i)), x = px + 60 * k + (i % cols) * (cw + gap), y = py + 120 * k + (i / cols) * (chh + 96 * k);
    float w = cw * s, h = chh * s, ox = x + (cw - w) / 2, oy = y + (chh - h) / 2;
    if (i == 1) rgbRing(g, ox, oy, w, h, 12 * k, std::min(1.f, s), 9999);
    gfx::vgrad(g, ox, oy, w, h, rgb(colors[i % 8][1]), rgb(colors[i % 8][0]), 12 * k);
    gfx::rect(g, x, y + chh + 14 * k, cw * .9f, 12 * k, ui::alpha(rgb(0xffffff), .75f * std::min(1.f, s)), 4 * k);
    gfx::rect(g, x, y + chh + 34 * k, cw * .55f, 10 * k, ui::alpha(rgb(0xffffff), .35f * std::min(1.f, s)), 4 * k);
  }
}
// Videos por fila: a cuadrícula da Home com 3 ou 4 cartões, que entram com salto ao trocar.
static void gridPreview(gfx::Gfx& g, int cols, float px, float py, float pw, float appear, uint64_t now, uint64_t at, const char* caption, const char* name) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  previewCards(g, px, py, k, cols, now, at);
}
// Texto grande: cartão e menu com as fontes reais de agora (a troca recarrega as fontes do app inteiro).
static void textPreview(gfx::Gfx& g, bool large, float px, float py, float pw, float appear, uint64_t now, uint64_t at, const char* caption, const char* name,
                        const char* title, const char* meta, const char* m0, const char* m1, const char* m2) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  float s = std::clamp(popIn(now, at, 0), .6f, 1.2f);
  float tx = px + 40 * k, ty = py + 46 * k, tw = 360 * k * s, th = tw * 9 / 16;
  gfx::vgrad(g, tx, ty, tw, th, rgb(0xb91c3c), rgb(0x2a0a10), 10 * k);
  int tf = large ? ui::F_H2 : ui::F_CARD, mf = large ? ui::F_SMALL : ui::F_TINY;
  float lx = tx + tw + 30 * k, lw = px + pw - 24 - lx;
  float ly = ty;
  for (const auto& line : gfx::wrap(g, tf, title, lw, 3)) { gfx::text(g, tf, line, lx, ly, ui::alpha(ui::TEXT, appear)); ly += g.fonts[tf].lineH; }
  gfx::text(g, mf, meta, lx, ly + 6, ui::alpha(ui::MUTED, appear));
  const char* menu[] = {m0, m1, m2};
  float rh = large ? 112 * k : 80 * k, my = ty + std::max(th, ly - ty + 30) + 30 * k;
  int rf = large ? ui::F_KEY : ui::F_SMALL;
  for (int i = 0; i < 3 && my + rh <= py + 720 * k - 10; ++i) {
    gfx::rect(g, px + 40 * k, my, 1200 * k, rh, i == 2 ? rgb(0x26252c) : rgb(0x1b1a20), 16 * k);
    if (i == 2) gfx::rect(g, px + 40 * k - 2, my - 2, 1200 * k + 4, rh + 4, ui::alpha(ui::A1, .9f * appear), 16 * k + 2);
    if (i == 2) gfx::rect(g, px + 40 * k, my, 1200 * k, rh, rgb(0x26252c), 16 * k);
    gfx::text(g, rf, menu[i], px + 70 * k, my + (rh - g.fonts[rf].size) / 2 - 2, ui::alpha(ui::TEXT, appear));
    my += rh + 16 * k;
  }
}
// Tamaño de imagen: um vídeo 4:3 numa TV 16:9. Ajustar = inteiro com faixas; Llenar = ocupa tudo e corta em cima/embaixo.
static void fitPreview(gfx::Gfx& g, bool fill, float& shown, float px, float py, float pw, float appear, const char* caption, const char* name, const char* cutLabel) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  shown += ((fill ? 1.f : 0.f) - shown) * ui::ease(.18f);
  float bw = 980 * k, bh = bw * 9 / 16, bx = px + (1280 * k - bw) / 2, by = py + (720 * k - bh) / 2 - 8 * k;
  gfx::rect(g, bx - 9 * k, by - 9 * k, bw + 18 * k, bh + 18 * k, rgb(0x2a2a31), 14 * k);
  gfx::rect(g, bx, by, bw, bh, rgb(0x000000), 6 * k);
  float fw = bh * 4 / 3 + (bw - bh * 4 / 3) * shown, fh = fw * 3 / 4;      // tamanho do quadro 4:3
  float fx = bx + (bw - fw) / 2, fy = by + (bh - fh) / 2;
  // recorte manual dentro da TV (sem scissor): céu, chão e sol presos na caixa
  float cy0 = std::max(fy, by), cy1 = std::min(fy + fh, by + bh), horizon = fy + fh * .55f;
  gfx::vgrad(g, fx, cy0, fw, std::max(0.f, std::min(horizon, cy1) - cy0), rgb(0x6aa9e9), rgb(0x9cc8f0));
  if (cy1 > horizon) gfx::vgrad(g, fx, std::max(horizon, cy0), fw, cy1 - std::max(horizon, cy0), rgb(0x3f8a3f), rgb(0x2a6a2a));
  float sr = fh * .12f, sx = fx + fw * .5f, sy = fy + fh * .32f;
  if (sy - sr > cy0) gfx::rect(g, sx - sr, sy - sr, 2 * sr, 2 * sr, rgb(0xffd9a0), sr);
  float bars = (bw - fw) / 2;  // faixas pretas laterais (Ajustar)
  if (bars > 2) for (float x0 : {bx, bx + bw - bars}) gfx::rect(g, x0, by, bars, bh, ui::alpha(rgb(0xffffff), .05f * (1 - shown)));
  float cut = (fh - bh) / 2;  // o que sai da tela (Llenar)
  if (cut > 2) {
    float band = std::min(28 * k + 10, bh * .2f);
    for (int i = 0; i < 2; ++i) {
      float y = i ? by + bh - band : by;
      gfx::rect(g, bx, y, bw, band, ui::alpha(rgb(0xff5a52), .28f * shown), 0);
      gfx::text(g, ui::F_BADGE, cutLabel, bx + bw / 2, y + (band - 11) / 2, ui::alpha(rgb(0xffd0cc), shown), 1);
    }
  }
}
// Animaciones: três cartões e o seletor passando sozinho. Completas: halo, estrelas e faíscas; Reducidas: só a borda;
// Apagadas: salta direto; Automáticas: completas, reduzidas enquanto um vídeo toca.
struct AnimPreview { float x = -1, v = 0, acc = 0; };
static void animPreview(gfx::Gfx& g, AnimPreview& a, int level, float px, float py, float pw, float appear, uint64_t now, const char* caption, const char* name, const char* line) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  bool full = level == 0 || level == 1, off = level == 3;
  double t = now / 1000.0;
  float cw = 300 * k, chh = cw * 9 / 16, gap = 60 * k, x0 = px + (1280 * k - (3 * cw + 2 * gap)) / 2, y0 = py + 150 * k;
  int slot = int(now / 1100) % 3; float target = x0 + slot * (cw + gap);
  if (a.x < 0) a.x = target;
  for (a.acc += ui::dt60; a.acc >= 1; a.acc -= 1) {
    if (off) { a.x = target; a.v = 0; }
    else { a.v = (a.v + (target - a.x) * (full ? .18f : .25f)) * (full ? .72f : .6f); a.x += a.v; }
  }
  gfx::text(g, ui::F_TINY, line, px + 40 * k, py + 40 * k, ui::alpha(ui::MUTED, appear));
  if (full) for (int i = 0; i < 16; ++i) {  // estrelas
    uint32_t h = 2654435761u * uint32_t(i + 3);
    float sx = px + 20 + float(h % 1000) / 1000.f * (pw - 40), sy = py + 20 + float((h >> 10) % 1000) / 1000.f * (720 * k - 40);
    float tw = .5f + .5f * std::sin(float(t) * 2.3f + i);
    gfx::rect(g, sx, sy, 3, 3, ui::alpha(rgb(0xffffff), .5f * tw * appear), 1.5f);
  }
  float hue = float(std::fmod(t * .35, 1.0));
  if (full) gfx::rectGrad(g, a.x - 30, y0 - 30, cw + 60, chh + 60, hsv(hue, .85f, 1, .65f * appear), hsv(hue + .25f, .85f, 1, .65f * appear),
                          hsv(hue + .5f, .85f, 1, .65f * appear), hsv(hue + .75f, .85f, 1, .65f * appear), 34, 22);
  gfx::rectGrad(g, a.x - 5, y0 - 5, cw + 10, chh + 10, hsv(hue, .85f, 1, appear), hsv(hue + .25f, .85f, 1, appear), hsv(hue + .5f, .85f, 1, appear),
                hsv(hue + .75f, .85f, 1, appear), 15);
  const unsigned colors[] = {0x3a6ad9, 0xd96a1a, 0x2e9d5a};
  for (int i = 0; i < 3; ++i) gfx::vgrad(g, x0 + i * (cw + gap), y0, cw, chh, rgb(colors[i]), rgb(0x111111), 10);
  // barra do player com faíscas saindo do play
  float by = py + 720 * k - 130 * k, bh = 90 * k, bx = px + 80 * k, bw = 1120 * k;
  gfx::rect(g, bx, by, bw, bh, rgb(0x1b1a20), bh / 2);
  float pcx = bx + 60 * k, pcy = by + bh / 2;
  gfx::triangle(g, pcx - 10 * k, pcy - 16 * k, pcx - 10 * k, pcy + 16 * k, pcx + 16 * k, pcy, ui::alpha(ui::TEXT, appear));
  gfx::text(g, ui::F_SMALL, "0:42 / 3:33", pcx + 50 * k, pcy - g.fonts[ui::F_SMALL].size * .6f, ui::alpha(rgb(0xd4d4d8), appear));
  if (full) for (int i = 0; i < 3; ++i) {
    float u = float(std::fmod(t / .9 + i / 3.0, 1.0)), dx = (i - 1) * 24 * k;
    gfx::rect(g, pcx + dx * u - 4, pcy - 60 * k * u - 4, 8, 8, ui::alpha(rgb(0xff5a52), (1 - u) * appear), 4);
  }
}

// ---- prévias de utilidade média (Shorts, sons, qualidade, idioma, timer, caché, SponsorBlock)
// Mostrar Shorts: a fila de Shorts verticais encolhe e some ao ocultar; os vídeos normais sobem.
static void shortsPreview(gfx::Gfx& g, bool hide, float& shown, float px, float py, float pw, float appear, const char* caption, const char* name) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  shown += ((hide ? 0.f : 1.f) - shown) * ui::ease(.18f);
  float x0 = px + 60 * k, y = py + 40 * k;
  const unsigned colors[] = {0xf97316, 0x60a5fa, 0x4ade80, 0xfacc15, 0xc084fc, 0xf87171, 0x2dd4bf};
  if (shown > .02f) {
    gfx::text(g, ui::F_BADGE, "Shorts", x0, y, ui::alpha(ui::TEXT, shown * appear));
    float sw = 130 * k, sh = 230 * k * shown;
    for (int i = 0; i < 7; ++i) gfx::vgrad(g, x0 + i * (sw + 22 * k), y + 30 * k, sw, sh, ui::alpha(rgb(colors[i]), shown), ui::alpha(rgb(0x111111), shown), 10 * k);
    y += (30 + 230 + 40) * k * shown;
  }
  float cw = 260 * k, chh = cw * 9 / 16;
  for (int i = 0; i < 4; ++i) {
    gfx::vgrad(g, x0 + i * (cw + 26 * k), y, cw, chh, rgb(colors[(i + 3) % 7]), rgb(0x111111), 10 * k);
    gfx::rect(g, x0 + i * (cw + 26 * k), y + chh + 12 * k, cw * .85f, 10 * k, ui::alpha(rgb(0xffffff), .6f), 4 * k);
  }
}
// Sons de navegação: alto-falante com ondas (Clássico), bolhas subindo (Burbuja) ou cortado (Desactivado).
static void soundPreview(gfx::Gfx& g, int theme, float px, float py, float pw, float appear, uint64_t now, uint64_t at, const char* caption, const char* name) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  double t = now / 1000.0;
  float cx = px + 420 * k, cy = py + 360 * k, s = 90 * k;
  Color ink = ui::alpha(ui::TEXT, appear);
  gfx::rect(g, cx - s * .9f, cy - s * .35f, s * .5f, s * .7f, ink, 4);
  gfx::triangle(g, cx - s * .45f, cy - s * .35f, cx - s * .45f, cy + s * .35f, cx + s * .1f, cy - s * .8f, ink);
  gfx::triangle(g, cx - s * .45f, cy + s * .35f, cx + s * .1f, cy + s * .8f, cx + s * .1f, cy - s * .8f, ink);
  float pulse = std::clamp((now - at) / 600.f, 0.f, 1.f);
  if (theme == 0) {  // desligado: X vermelho
    gfx::strokeSegment(g, cx + s * .5f, cy - s * .4f, cx + s * 1.3f, cy + s * .4f, 6 * k + 2, ui::alpha(ui::A1, appear));
    gfx::strokeSegment(g, cx + s * 1.3f, cy - s * .4f, cx + s * .5f, cy + s * .4f, 6 * k + 2, ui::alpha(ui::A1, appear));
  } else if (theme == 1) {  // clássico: arcos que pulsam
    for (int i = 0; i < 3; ++i) {
      float r = s * (.6f + .45f * i), wave = .5f + .5f * std::sin(float(t) * 5 - i * 1.1f);
      gfx::arc(g, cx + s * .1f, cy, r, 7 * k + 2, .16f, ui::alpha(XX, (.35f + .65f * wave) * appear), ui::alpha(XX, (.35f + .65f * wave) * appear));
    }
    // marcas do som à direita: barras de um "plim"
    for (int i = 0; i < 9; ++i) {
      float h = (20 + 60 * std::abs(std::sin(float(t) * 6 + i * .8f)) * (1 - .6f * pulse)) * k;
      gfx::rect(g, px + 760 * k + i * 44 * k, cy - h / 2, 22 * k, h, ui::alpha(XX, .8f * appear), 11 * k);
    }
  } else {  // burbuja: bolhas que sobem e estouram
    for (int i = 0; i < 9; ++i) {
      float u = float(std::fmod(t * .45 + i * .137, 1.0)), r = (14 + 22 * ((i * 7) % 5) / 4.f) * k * (1 + .4f * u);
      float bx = px + 720 * k + ((i * 53) % 400) * k, by = cy + 220 * k - u * 420 * k;
      gfx::arc(g, bx, by, r, 3 * k + 1, 1, ui::alpha(rgb(0x7ec8ff), (1 - u) * appear), ui::alpha(rgb(0xc4b5fd), (1 - u) * appear));
      gfx::rect(g, bx - r * .45f, by - r * .55f, r * .35f, r * .35f, ui::alpha(rgb(0xffffff), .6f * (1 - u) * appear), r * .2f);
    }
  }
}
// Som envolvente: vista de cima da sala, TV em cima e a cabeça no meio. Cada alto-falante solta ondas na cor do que
// toca: branco frontais, âmbar a voz (centro), verde-água o ambiente (traseiros), vermelho os graves (subwoofer).
// Estéreo: 2 alto-falantes. Amplo: os 2 reais e dois "fantasmas" mais abertos. Fones 3D: fones na cabeça e 5 alto-falantes
// virtuais em volta, acendendo em roda. 5.1: os 6 de verdade.
// focus (6.6, prueba de altavoces): bits dos canais em destaque (1 << ch: 0 FL, 1 FR, 2 C, 3 LFE, 4 BL, 5 BR); os outros ficam apagados.
// depth (6.6): envolvente -1 sem, 0 clássico (desenho de antes), 1 normal (anel de pontos girando devagar em volta da cabeça,
// traseiros com ondas maiores e em ritmos diferentes), 2 intenso (redemoinho rápido de duas voltas, ondas grandes e cometas
// que correm dos frontais aos traseiros). testU: 0..1 do ruído da prueba no alto-falante em foco (-1 sem prueba).
static void surroundPreview(gfx::Gfx& g, int mode, float px, float py, float pw, float appear, uint64_t now, uint64_t at, const char* caption, const char* name, int focus = 0x3F, int depth = -1, float testU = -1) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  const double t = now / 1000.0;
  const float pop = std::clamp(popIn(now, at, 0), .6f, 1.2f);
  auto X = [&](float x) { return px + x * k; };
  auto Y = [&](float y) { return py + y * k; };
  const Color white = rgb(0xf4f4f5), voice = rgb(0xfbbf24), amb = rgb(0x2dd4bf), bass = rgb(0xf43f5e), virt = rgb(0xc084fc);
  auto ripples = [&](float x, float y, Color c, float maxR, float speed, float phase) {
    for (int j = 0; j < 3; ++j) {
      float u = float(std::fmod(t * speed + j / 3.0 + phase, 1.0));
      gfx::arc(g, X(x), Y(y), (26 + u * maxR) * k * pop, 3 * k + 1, 1, ui::alpha(c, .7f * (1 - u) * appear), ui::alpha(c, .7f * (1 - u) * appear));
    }
  };
  auto speaker = [&](float x, float y, float s, Color c, float a) {  // caixa com cone
    gfx::rect(g, X(x - s / 2), Y(y - s * .65f), s * k, s * 1.3f * k, ui::alpha(rgb(0x27272a), a * appear), 8 * k);
    gfx::rect(g, X(x - s / 2), Y(y - s * .65f), s * k, s * 1.3f * k, ui::alpha(c, .25f * a * appear), 8 * k);
    float r = s * .32f;
    gfx::rect(g, X(x - r), Y(y + s * .12f - r), 2 * r * k, 2 * r * k, ui::alpha(c, .9f * a * appear), r * k);
    gfx::rect(g, X(x - r * .4f), Y(y + s * .12f - r * .4f), .8f * r * k, .8f * r * k, ui::alpha(rgb(0x18181b), a * appear), .4f * r * k);
    gfx::rect(g, X(x - s * .12f), Y(y - s * .45f), s * .24f * k, s * .24f * k, ui::alpha(c, .7f * a * appear), s * .12f * k);
  };
  // TV e cabeça
  gfx::rect(g, X(500), Y(34), 280 * k, 22 * k, ui::alpha(rgb(0x3f3f46), appear), 6 * k);
  gfx::rect(g, X(510), Y(38), 260 * k, 14 * k, ui::alpha(rgb(0x60a5fa), .35f * appear), 4 * k);
  const float hx = 640, hy = 400, hr = 46;
  gfx::rect(g, X(hx - hr - 9), Y(hy - 14), 18 * k, 28 * k, ui::alpha(rgb(0xd4d4d8), appear), 8 * k);  // orelhas
  gfx::rect(g, X(hx + hr - 9), Y(hy - 14), 18 * k, 28 * k, ui::alpha(rgb(0xd4d4d8), appear), 8 * k);
  gfx::rect(g, X(hx - hr), Y(hy - hr), 2 * hr * k, 2 * hr * k, ui::alpha(rgb(0xe4e4e7), appear), hr * k);
  gfx::triangle(g, X(hx - 12), Y(hy - hr + 4), X(hx + 12), Y(hy - hr + 4), X(hx), Y(hy - hr - 16), ui::alpha(rgb(0xe4e4e7), appear));  // nariz: olha para a TV

  if (mode == audio::STEREO || mode == audio::WIDE) {
    if (mode == audio::WIDE) {  // fantasmas mais abertos e pontos que saem dos reais até eles
      const float gx[2] = {170, 1110};
      for (int s = 0; s < 2; ++s) {
        ripples(gx[s], 240, amb, 100, .7, s * .5f);
        speaker(gx[s], 240, 70, amb, .45f);
        for (int d = 0; d < 4; ++d) {
          float u = float(std::fmod(t * .8 + d * .25, 1.0)), x0 = s ? 860.f : 420.f, x = x0 + (gx[s] - x0) * u, y = 160 + (240 - 160) * u;
          gfx::rect(g, X(x - 5), Y(y - 5), 10 * k, 10 * k, ui::alpha(amb, (1 - u) * .9f * appear), 5 * k);
        }
      }
    }
    ripples(420, 160, white, 110, .8, 0); ripples(860, 160, white, 110, .8, .5f);
    speaker(420, 160, 76, white, 1); speaker(860, 160, 76, white, 1);
  } else if (mode == audio::HEADPHONES) {
    // anel dos alto-falantes virtuais e cada um acendendo em roda
    gfx::arc(g, X(hx), Y(hy), 240 * k, 2 * k + 1, 1, ui::alpha(virt, .18f * appear), ui::alpha(virt, .18f * appear));
    const float ang[5] = {0, 48, 125, -125, -48};  // abertos além do real (30°/110°) só para caberem no desenho
    const Color col[5] = {voice, white, amb, amb, white};
    for (int i = 0; i < 5; ++i) {
      const float a = ang[i] * 3.14159265f / 180, x = hx + 240 * std::sin(a), y = hy - 240 * std::cos(a);
      const float lit = .5f + .5f * std::sin(float(t) * 3.2f - i * 1.2566f);
      ripples(x, y, col[i], 70, .6, i * .2f);
      speaker(x, y, 58, col[i], .35f + .55f * lit);
    }
    // fones: arco por cima da cabeça e conchas nas orelhas
    for (int s = 0; s < 16; ++s) {
      float a0 = 3.14159265f * (s / 16.f), a1 = 3.14159265f * ((s + 1) / 16.f), r = hr + 16;
      gfx::strokeSegment(g, X(hx - r * std::cos(a0)), Y(hy - r * std::sin(a0)), X(hx - r * std::cos(a1)), Y(hy - r * std::sin(a1)), 9 * k + 1, ui::alpha(virt, appear));
    }
    gfx::rect(g, X(hx - hr - 22), Y(hy - 26), 30 * k, 52 * k, ui::alpha(virt, appear), 12 * k);
    gfx::rect(g, X(hx + hr - 8), Y(hy - 26), 30 * k, 52 * k, ui::alpha(virt, appear), 12 * k);
  } else {  // 5.1 de verdade
    auto on = [&](int ch) { return (focus >> ch & 1) != 0; };
    auto lit = [&](int ch) { return on(ch) ? 1.f : .25f; };
    const bool test = testU >= 0;
    // envolvente: pontos em volta da cabeça (normal: um anel calmo; intenso: duas voltas em sentidos opostos)
    if (depth >= 1 && !test) {
      const float pi2 = 6.2831853f;
      for (int ring = 0; ring < depth; ++ring) {
        const int dots = depth == 2 ? 18 : 14;
        const float R = ring == 0 ? (depth == 2 ? 200.f : 165.f) : 245.f, dir = ring == 0 ? 1.f : -1.f, sp = depth == 2 ? .32f : .12f;
        for (int i = 0; i < dots; ++i) {
          const float a = dir * float(t) * sp * pi2 + i * pi2 / dots;
          const float wob = depth == 2 ? 16 * std::sin(float(t) * 2.6f + i * 1.3f) : 6 * std::sin(float(t) * 1.4f + i);
          const float r = R + wob, x = hx + r * std::sin(a), y = hy - r * std::cos(a) * .82f;
          const float tw = .45f + .55f * (.5f + .5f * std::sin(float(t) * 3.f + i * .9f));
          const float sz = (depth == 2 ? 18.f : 15.f) * (ring ? .8f : 1.f);
          const Color c = (i + ring) % 3 == 0 ? virt : amb;
          gfx::rect(g, X(x - sz / 2), Y(y - sz / 2), sz * k, sz * k, ui::alpha(c, tw * .75f * appear), sz * k / 2);
        }
      }
      if (depth == 2) {  // cometas: dos frontais até os traseiros, pelos lados da sala
        for (int s = 0; s < 2; ++s) for (int d = 0; d < 3; ++d) {
          const float u = float(std::fmod(t * .55 + d / 3.0 + s * .5, 1.0));
          const float x0 = s ? 880.f : 400.f, y0 = 175, x1 = s ? 1020.f : 260.f, y1 = 590, bow = s ? 120.f : -120.f;
          for (int tail = 0; tail < 5; ++tail) {
            const float v = std::max(0.f, u - tail * .025f), x = x0 + (x1 - x0) * v + bow * std::sin(v * 3.14159f), y = y0 + (y1 - y0) * v;
            const float sz = 22.f - tail * 3.5f;
            gfx::rect(g, X(x - sz / 2), Y(y - sz / 2), sz * k, sz * k, ui::alpha(amb, (1 - tail * .18f) * std::sin(u * 3.14159f) * .9f * appear), sz * k / 2);
          }
        }
      }
    }
    // traseiros: clássico como antes; normal maiores e cada um num ritmo; intenso grandes e rápidos
    const float rearR = depth == 2 ? 150.f : depth == 1 ? 110.f : 80.f;
    const double rsL = depth == 2 ? .95 : depth == 1 ? .62 : .55, rsR = depth == 2 ? 1.1 : depth == 1 ? .78 : .55;
    // prueba: o alto-falante que toca pula e solta ondas até a cabeça; um anel em volta mostra o tempo do ruído
    const float bounce = test ? .12f * std::fabs(std::sin(float(t) * 14.f)) * (1 - testU) : 0.f;
    auto size = [&](int ch, float base) { return base * (test && on(ch) ? 1.08f + bounce : 1.f); };
    if (on(2)) ripples(640, 150, voice, 110, .9, 0);   speaker(640, 150, size(2, 74), voice, lit(2));
    if (on(0)) ripples(400, 175, white, 110, .8, .3f); speaker(400, 175, size(0, 70), white, lit(0));
    if (on(1)) ripples(880, 175, white, 110, .8, .6f); speaker(880, 175, size(1, 70), white, lit(1));
    if (on(4)) ripples(260, 590, amb, rearR, rsL, .15f); speaker(260, 590, size(4, 64), amb, lit(4));
    if (on(5)) ripples(1020, 590, amb, rearR, rsR, .65f); speaker(1020, 590, size(5, 64), amb, lit(5));
    const float thump = std::pow(std::max(0.f, float(std::sin(t * 4.2))), 6.f);  // golpe grave
    if (on(3)) ripples(1010, 360, bass, 120, .4, 0);
    speaker(1010, 360, size(3, 92 + 10 * thump * lit(3)), bass, lit(3));
    if (test) {
      static const float sx[6] = {400, 880, 640, 1010, 260, 1020}, sy[6] = {175, 175, 150, 360, 590, 590};
      static const Color sc[6] = {rgb(0xf4f4f5), rgb(0xf4f4f5), rgb(0xfbbf24), rgb(0xf43f5e), rgb(0x2dd4bf), rgb(0x2dd4bf)};
      for (int ch = 0; ch < 6; ++ch) if (on(ch) && focus != 0x3F) {
        const float r = (ch == 3 ? 62.f : 50.f);
        gfx::arc(g, X(sx[ch]), Y(sy[ch]), r * k, 4 * k + 1, std::clamp(testU, 0.f, 1.f), ui::alpha(sc[ch], .95f * appear), ui::alpha(sc[ch], .95f * appear));
        for (int d = 0; d < 6; ++d) {  // ondas que viajam do alto-falante até a cabeça
          const float u = float(std::fmod(t * 1.3 + d / 6.0, 1.0)), x = sx[ch] + (hx - sx[ch]) * u, y = sy[ch] + (hy - sy[ch]) * u;
          const float sz = 20 - 10 * u;
          gfx::rect(g, X(x - sz / 2), Y(y - sz / 2), sz * k, sz * k, ui::alpha(sc[ch], (1 - u) * .9f * appear), sz * k / 2);
        }
        // a cabeça "escuta": brilho na cor do alto-falante
        const float glow = .25f + .25f * std::sin(float(t) * 9.f);
        gfx::arc(g, X(hx), Y(hy), (hr + 14) * k, 6 * k + 1, 1, ui::alpha(sc[ch], glow * appear), ui::alpha(sc[ch], glow * appear));
      }
    }
  }
}
// Calidad predeterminada: cena pixelada na altura escolhida e medidores estimados (como o painel de Calidad).
static void qualityPreview(gfx::Gfx& g, int mode, float px, float py, float pw, float appear, const char* caption, const char* name,
                           const char* loadLabel, const char* loadValue, const char* dataLabel, const char* recommended) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  int h = playback::ceiling(mode);
  float sx = px + 40 * k, sw = 780 * k, sh = sw * 9 / 16, sy = py + (720 * k - sh) / 2;
  int cols = h >= 720 ? 64 : h >= 480 ? 40 : h >= 360 ? 28 : h >= 240 ? 18 : 12, rows = cols * 9 / 16;
  float bw = sw / cols, bh = sh / rows;
  for (int r = 0; r < rows; ++r) for (int c = 0; c < cols; ++c) {  // céu, sol, morros e grama em blocos
    float u = (c + .5f) / cols, v = (r + .5f) / rows;
    float hill = .62f + .08f * std::sin(u * 9.f);
    Color col = v > hill ? ui::mix(rgb(0x4a9a3a), rgb(0x245a20), (v - hill) / (1 - hill)) : ui::mix(rgb(0x5aa0e8), rgb(0xbcdcf6), v / hill);
    float dx = u - .7f, dy = (v - .3f) * 9 / 16; if (dx * dx + dy * dy < .012f) col = rgb(0xffd890);
    if (v > hill - .02f && v < hill + .02f && std::fmod(u * 13, 1.f) < .4f) col = rgb(0x2f6f2a);
    gfx::rect(g, sx + c * bw, sy + r * bh, bw + .6f, bh + .6f, ui::alpha(col, appear));
  }
  std::string res = std::to_string(h) + "p";
  gfx::rect(g, sx + 10, sy + 10, gfx::textWidth(g, ui::F_BADGE, res) + 14, 20, {0, 0, 0, .7f * appear}, 6);
  gfx::text(g, ui::F_BADGE, res, sx + 17, sy + 13, ui::alpha(ui::TEXT, appear));
  float mx = sx + sw + 40 * k, mw = px + pw - 20 - mx, my = sy + 20 * k;
  float cpu = h >= 1080 ? .9f : h >= 720 ? .7f : h >= 480 ? .45f : h >= 360 ? .3f : .15f, data = h >= 1080 ? 1.f : h >= 720 ? .85f : h >= 480 ? .37f : h >= 360 ? .2f : .1f;
  const char* gb = h >= 1080 ? "~1,5 GB/h" : h >= 720 ? "~1,2 GB/h" : h >= 480 ? "~550 MB/h" : h >= 360 ? "~300 MB/h" : "~150 MB/h";
  auto meter = [&](const char* label, const char* value, float v, Color a, Color b) {
    gfx::text(g, ui::F_TINY, label, mx, my, ui::alpha(ui::MUTED, appear)); my += g.fonts[ui::F_TINY].lineH + 2;
    gfx::text(g, ui::F_SMALL, value, mx, my, ui::alpha(ui::TEXT, appear)); my += g.fonts[ui::F_SMALL].lineH + 4;
    gfx::rect(g, mx, my, mw, 8, ui::alpha(rgb(0xffffff), .08f * appear), 4);
    gfx::hgrad(g, mx, my, std::max(8.f, mw * v), 8, ui::alpha(a, appear), ui::alpha(b, appear), 4); my += 26;
  };
  meter(loadLabel, loadValue, cpu, cpu > .7f ? rgb(0xffb800) : rgb(0x7ed957), cpu > .7f ? rgb(0xff5a52) : rgb(0x7ed957));
  meter(dataLabel, gb, data, rgb(0x00c8ff), rgb(0x8b5cff));
  if (mode == playback::AUTO) {  // pílula "Recomendado": o automático escolhe a qualidade pela rede e pelo console
    float rw = gfx::textWidth(g, ui::F_BADGE, recommended) + 20;
    gfx::rect(g, mx, my, rw, 22, ui::alpha(rgb(0x7ed957), .18f * appear), 11);
    gfx::text(g, ui::F_BADGE, recommended, mx + 10, my + 4, ui::alpha(rgb(0x7ed957), appear));
  }
}
// Saída: telas 480/720/1080 em escala com os pixels por quadro e a carga da GPU; em 1080p, aviso de que pesa e
// recomendação de 720p (o Xbox amplia para a TV sem custo).
static void outputPreview(gfx::Gfx& g, int height, float px, float py, float pw, float appear, uint64_t now, uint64_t at,
                          const char* caption, const char* name, const char* pixelsLabel, const char* gpuLabel, const char* recommended,
                          const char* warnTitle, const char* warnLine) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  const int hs[3] = {480, 720, 1080};
  const char* mp[3] = {"0,3 M", "0,9 M", "2,1 M"};
  int sel = height == 480 ? 0 : height == 1080 ? 2 : 1;
  // telas aninhadas, do tamanho relativo de cada resolução (1080 = moldura inteira)
  float bx = px + 40 * k, by = py + 40 * k, bigW = 560 * k, bigH = bigW * 9 / 16;
  for (int i = 2; i >= 0; --i) {
    float s = hs[i] / 1080.f, w = bigW * s, h = bigH * s;
    bool on = i == sel;
    Color c = i == 2 ? rgb(0xff5a52) : i == 1 ? rgb(0x7ed957) : rgb(0x60a5fa);
    gfx::rect(g, bx, by + bigH - h, w, h, ui::alpha(c, (on ? .9f : .35f) * appear), 8 * k);
    gfx::rect(g, bx + 3, by + bigH - h + 3, w - 6, h - 6, ui::alpha(rgb(0x141419), appear), 8 * k - 2);
    std::string lab = std::to_string(hs[i]) + "p";
    gfx::text(g, ui::F_BADGE, lab, bx + w - 10, by + bigH - h + 8, ui::alpha(on ? ui::TEXT : ui::MUTED, appear), 2);
  }
  // barras: pixels por quadro e carga da GPU de cada resolução
  float mx = bx + bigW + 50 * k, mw = px + pw - 20 - mx, my = by;
  float th = g.fonts[ui::F_TINY].lineH;
  gfx::text(g, ui::F_TINY, pixelsLabel, mx, my, ui::alpha(ui::MUTED, appear)); my += th + 4;
  for (int i = 0; i < 3; ++i) {
    bool on = i == sel; float pop = on ? popIn(now, at, 0) : 1;
    float v = hs[i] * hs[i] / (1080.f * 1080.f);
    Color c = i == 2 ? rgb(0xff5a52) : i == 1 ? rgb(0x7ed957) : rgb(0x60a5fa);
    gfx::text(g, ui::F_TINY, (std::to_string(hs[i]) + "p").c_str(), mx, my, ui::alpha(on ? ui::TEXT : ui::MUTED, appear));
    gfx::text(g, ui::F_TINY, mp[i], mx + mw, my, ui::alpha(on ? ui::TEXT : ui::MUTED, appear), 2);
    my += th + 2;
    gfx::rect(g, mx, my, mw, 7, ui::alpha(rgb(0xffffff), .08f * appear), 3.5f);
    gfx::rect(g, mx, my, std::max(7.f, mw * v * pop), 7, ui::alpha(c, (on ? 1.f : .45f) * appear), 3.5f);
    my += 16;
  }
  my += 6;
  gfx::text(g, ui::F_TINY, gpuLabel, mx, my, ui::alpha(ui::MUTED, appear)); my += th + 4;
  float load = sel == 2 ? .95f : sel == 1 ? .45f : .25f;
  gfx::rect(g, mx, my, mw, 9, ui::alpha(rgb(0xffffff), .08f * appear), 4.5f);
  gfx::hgrad(g, mx, my, mw * load, 9, ui::alpha(sel == 2 ? rgb(0xffb800) : rgb(0x7ed957), appear), ui::alpha(sel == 2 ? rgb(0xff5a52) : rgb(0x7ed957), appear), 4.5f);
  my += 22;
  if (sel == 1) {  // pílula "Recomendado"
    float rw = gfx::textWidth(g, ui::F_BADGE, recommended) + 20;
    gfx::rect(g, mx, my, rw, 22, ui::alpha(rgb(0x7ed957), .18f * appear), 11);
    gfx::text(g, ui::F_BADGE, recommended, mx + 10, my + 4, ui::alpha(rgb(0x7ed957), appear));
  }
  // aviso em 1080p: faixa âmbar embaixo da prévia, pulsando de leve
  if (sel == 2) {
    float wx = px + 30 * k, ww = pw - 60 * k, is = 26, ix = wx + 22, tx = ix + is + 14, tw = wx + ww - 16 - tx;
    auto lines = gfx::wrap(g, ui::F_TINY, warnLine, tw, 3);
    float wh = 24 + g.fonts[ui::F_SMALL].lineH + 2 + lines.size() * th;
    float wy = std::max(by + bigH, my) + 14 * k;
    wy = std::min(wy, py + 720 * k - wh - 14 * k);  // cabe dentro da moldura
    float pulse = ui::reduced() ? 0.f : .5f + .5f * std::sin(float(now % 100000) / 1000.f * 3.1415926f);
    gfx::rect(g, wx, wy, ww, wh, ui::alpha(rgb(0xffb800), (.12f + .06f * pulse) * appear), 12);
    gfx::rect(g, wx, wy, 5, wh, ui::alpha(rgb(0xffb800), appear), 2.5f);
    float iy = wy + 14;
    gfx::triangle(g, ix + is / 2, iy, ix + is, iy + is * .9f, ix, iy + is * .9f, ui::alpha(rgb(0xffb800), appear));
    gfx::text(g, ui::F_SMALL, "!", ix + is / 2, iy + 2, ui::alpha(rgb(0x1b1a26), appear), 1);
    float ty = wy + 12;
    gfx::text(g, ui::F_SMALL, warnTitle, tx, ty, ui::alpha(rgb(0xffd27a), appear)); ty += g.fonts[ui::F_SMALL].lineH + 2;
    for (const auto& l : lines) { gfx::text(g, ui::F_TINY, l, tx, ty, ui::alpha(rgb(0xe4e4e7), appear)); ty += th; }
  }
}
// Idioma: um pedaço da interface no idioma escolhido (árabe alinhado à direita).
static void languagePreview(gfx::Gfx& g, i18n::Lang lang, float px, float py, float pw, float appear, uint64_t now, uint64_t at, const char* caption, const char* name) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  bool rtl = lang == i18n::Lang::AR;
  const K items[] = {K::Home, K::Search, K::Library, K::Settings};
  float y = py + 44 * k;
  for (int i = 0; i < 4; ++i) {
    float s = std::max(0.f, popIn(now, at, i));
    float rw = 520 * k, rh = 92 * k, rx = rtl ? px + 1280 * k - 60 * k - rw : px + 60 * k;
    gfx::rect(g, rx, y, rw * s, rh, i == 0 ? rgb(0xf5f5f7) : rgb(0x1b1a20), rh / 2);
    gfx::text(g, ui::F_SMALL, i18n::get(lang, items[i]), rtl ? rx + rw - 30 * k : rx + 30 * k, y + (rh - g.fonts[ui::F_SMALL].size) / 2 - 1,
              ui::alpha(i == 0 ? ui::INK : ui::TEXT, appear * std::min(1.f, s)), rtl ? 2 : 0);
    y += rh + 18 * k;
  }
  float bx = rtl ? px + 60 * k : px + 1280 * k - 60 * k - 520 * k, by = py + 44 * k;
  gfx::vgrad(g, bx, by, 520 * k, 292 * k, rgb(0xb91c3c), rgb(0x2a0a10), 12 * k);
  std::string watch = i18n::get(lang, K::WatchNow);
  float ww = gfx::textWidth(g, ui::F_SMALL, watch) + 30;
  gfx::rect(g, bx + 260 * k - ww / 2, by + 330 * k, ww, 30, ui::alpha(XA, appear), 15);
  gfx::text(g, ui::F_SMALL, watch, bx + 260 * k, by + 330 * k + 5, ui::alpha(ui::INK, appear), 1);
}
// Temporizador: o reloj com a lua em miniatura e a hora do desligamento.
static void timerPreview(gfx::Gfx& g, int minutes, float& fill, float px, float py, float pw, float appear, const char* caption, const char* name, const std::string& line) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  float target = minutes < 0 ? 1.f : minutes / 120.f;
  fill += (target - fill) * ui::ease(.15f);
  float cx = px + 360 * k, cy = py + 360 * k, r = 220 * k;
  gfx::rect(g, cx - r - 14 * k, cy - r - 14 * k, 2 * r + 28 * k, 2 * r + 28 * k, ui::alpha(rgb(0xffffff), .07f * appear), r + 14 * k);
  gfx::rect(g, cx - r + 14 * k, cy - r + 14 * k, 2 * r - 28 * k, 2 * r - 28 * k, ui::alpha(rgb(0x1b1a26), appear), r - 14 * k);
  if (fill > .005f) gfx::arc(g, cx, cy, r, 24 * k, std::min(fill, 1.f), ui::alpha(rgb(0xc4b5fd), appear), ui::alpha(rgb(0x8b5cff), appear));
  float md = 110 * k; bool on = minutes != 0;
  gfx::rect(g, cx - md / 2, cy - md / 2 - 40 * k, md, md, ui::alpha(on ? rgb(0xffd86b) : rgb(0x52525b), appear), md / 2);
  if (on) gfx::rect(g, cx - md / 2 + md * .37f, cy - md / 2 - 40 * k - md * .11f, md * .81f, md * .81f, ui::alpha(rgb(0x1b1a26), appear), md * .4f);
  gfx::text(g, ui::F_SMALL, name, cx, cy + 50 * k, ui::alpha(ui::TEXT, appear), 1);
  float lx = px + 680 * k, lw = px + pw - 20 - lx, ly = py + 260 * k;
  for (const auto& l : gfx::wrap(g, ui::F_SMALL, line, lw, 3)) { gfx::text(g, ui::F_SMALL, l, lx, ly, ui::alpha(rgb(0xc4b5fd), appear)); ly += g.fonts[ui::F_SMALL].lineH; }
}
// Caché: barra empilhada miniaturas + vídeo + livre de 680 MB (200 miniaturas + 480 mídia).
static void cachePreview(gfx::Gfx& g, long long thumbs, long long media, float px, float py, float pw, float appear, const char* caption, const char* name,
                         const char* thumbsLabel, const char* mediaLabel, const char* freeLabel) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  const long long total = 680LL << 20;
  float bx = px + 60 * k, bw = 1160 * k, by = py + 250 * k, bh = 70 * k;
  float tw = bw * float(double(thumbs) / total), mw = bw * float(double(media) / total);
  gfx::rect(g, bx, by, bw, bh, ui::alpha(rgb(0xffffff), .08f * appear), bh / 2);
  if (tw + mw > 1) gfx::rect(g, bx, by, std::max(bh, tw + mw), bh, ui::alpha(rgb(0x8b5cff), appear), bh / 2);
  if (tw > 1) gfx::rect(g, bx, by, std::max(bh, tw), bh, ui::alpha(rgb(0x00c8ff), appear), bh / 2);
  auto mb = [](long long b) { return std::to_string(b >> 20) + " MB"; };
  struct L { const char* l; std::string v; Color c; } legend[] = {{thumbsLabel, mb(thumbs), rgb(0x00c8ff)}, {mediaLabel, mb(media), rgb(0x8b5cff)},
                                                                  {freeLabel, mb(std::max(0LL, total - thumbs - media)), rgb(0x52525b)}};
  float lx = bx, ly = by + bh + 50 * k;
  for (const auto& e : legend) {
    gfx::rect(g, lx, ly + 4, 14, 14, ui::alpha(e.c, appear), 7);
    float w = gfx::text(g, ui::F_SMALL, std::string(e.l) + "  " + e.v, lx + 22, ly, ui::alpha(ui::TEXT, appear));
    lx += w + 60 * k + 22;
  }
}
// SponsorBlock: barra de exemplo com trechos coloridos e o que acontece ao chegar (pular sozinho, botão ou nada).
static void sponsorPreview(gfx::Gfx& g, int mode, float px, float py, float pw, float appear, uint64_t now, const char* caption, const char* name, const char* skip) {
  float k = previewFrame(g, px, py, pw, appear, caption, name);
  gfx::vgrad(g, px + 60 * k, py + 40 * k, 1160 * k, 420 * k, rgb(0x2a3a5a), rgb(0x101018), 12 * k);
  float bx = px + 60 * k, bw = 1160 * k, by = py + 560 * k;
  struct S { float a, b; unsigned c; } segs[] = {{.05f, .12f, 0x00d4ff}, {.38f, .55f, 0x00d400}, {.86f, .95f, 0x0202ed}};
  float cycle = float(std::fmod(now / 6000.0, 1.0)), pos = cycle;
  bool inside = false;
  if (pos > .38f && pos < .55f) {
    if (mode == sponsorblock::AUTO) pos = .55f + (pos - .38f) * .5f;  // pulou sozinho
    else inside = true;
  }
  gfx::rect(g, bx, by, bw, 10, ui::alpha(rgb(0xffffff), .18f * appear), 5);
  gfx::rect(g, bx, by, bw * pos, 10, ui::alpha(ui::A1, appear), 5);
  if (mode != sponsorblock::OFF) for (const auto& s : segs) gfx::rect(g, bx + bw * s.a, by, bw * (s.b - s.a), 10, ui::alpha(rgb(s.c), .9f * appear), 3);
  gfx::rect(g, bx + bw * pos - 9, by - 4, 18, 18, ui::alpha(rgb(0xffffff), appear), 9);
  if (inside && mode == sponsorblock::BUTTON) {
    float sw = gfx::textWidth(g, ui::F_SMALL, skip) + 40;
    gfx::rect(g, bx + bw - sw, by - 80 * k - 30, sw, 34, ui::alpha(rgb(0xf5f5f7), appear), 17);
    gfx::text(g, ui::F_SMALL, skip, bx + bw - sw / 2, by - 80 * k - 24, ui::alpha(ui::INK, appear), 1);
  }
  if (mode == sponsorblock::AUTO && cycle > .38f && cycle < .5f)
    gfx::text(g, ui::F_SMALL, ">>", bx + bw * .55f, by - 40 * k - 20, ui::alpha(rgb(0x00d400), appear), 1);
}

// ---------------------------------------------------------------- monitor de rendimento (mockups/monitor-rendimiento.html)
// Painel no canto, por cima de tudo: FPS, CPU por tarefa (vídeo e interface; o sistema do Xbox não dá o tempo por
// núcleo), GPU exata (marcas de tempo da própria GPU), RAM e dica. Os números mudam 2x por segundo; o desenho é
// barato (algumas linhas de texto e barras).
struct MonitorStats {
  float fps = 0, target = 60, frameMs = 0, gpuPct = -1, gpuMs = 0, cpuVideo = 0, cpuUi = 0;
  long long ramUsed = 0, ramTotal = 0, thumbs = 0, text = 0;
  bool ramApp = false;  // PC: só a memória do próprio app
  int dropped = 0;
  float hist[40] = {}, histUi[40] = {}; int histN = 0;
  K tip = K::None;
};
static Color monitorColor(float pct) { return pct > 85 ? rgb(0xff5a52) : pct > 65 ? rgb(0xffcf3f) : rgb(0x7ed957); }
// Mini (mockups/monitor-mini.html, estilo B): tira fina colada na borda de cima, com uma barrinha por dado. As colunas têm largura
// fixa para não tremer quando o número muda; se não couber (4:3 com texto grande), saem primeiro as barrinhas e depois a RAM.
// Entrada ao escolher um modo (0..1) e barras que deslizam até o valor novo em vez de pular 2x por segundo.
static float monitorReveal(int mode) {
  static int last = 0; static float k = 1;
  if (mode != last) { last = mode; k = 0; }
  k += (1 - k) * ui::ease(.16f); if (k > .995f) k = 1;
  return ui::reduced() ? 1.f : k;
}
static float monitorGlide(int slot, float value) {
  static float shown[4] = {}; float& s = shown[slot];
  s += (value - s) * ui::ease(.12f); if (std::abs(value - s) < .05f) s = value;
  return s;
}
static void drawMonitorMini(gfx::Gfx& g, const MonitorStats& m, float reveal) {
  const auto& f = g.fonts[ui::F_TINY];
  const float h = std::max(18.f, f.size + 5), bw = 44, gap = 14, pad = 12, in = 5;
  const float rest = g.extent.height <= 576 ? 10.f : 0.f, top = rest - (1 - reveal) * (h + rest + 2);  // TV de tubo corta a borda: ali a tira desce e fica arredondada
  const float cpu = std::min(100.f, m.cpuVideo + m.cpuUi), ram = m.ramTotal > 0 ? float(double(m.ramUsed) / m.ramTotal * 100) : 0;
  const bool slow = m.fps < m.target * 0.75f;
  struct Cell { const char* name; char value[24]; const char* widest; float pct; bool neutral; } cells[3] = {
      {"CPU", {}, "100%", cpu, false}, {"GPU", {}, "100%", std::max(0.f, m.gpuPct), m.gpuPct < 0}, {"RAM", {}, "512 MB", std::min(100.f, ram), m.ramApp}};
  std::snprintf(cells[0].value, sizeof cells[0].value, "%.0f%%", cpu);
  if (m.gpuPct >= 0) std::snprintf(cells[1].value, sizeof cells[1].value, "%.0f%%", m.gpuPct); else std::snprintf(cells[1].value, sizeof cells[1].value, "n/d");
  std::snprintf(cells[2].value, sizeof cells[2].value, "%lld MB", m.ramUsed >> 20);
  char fps[24]; std::snprintf(fps, sizeof fps, "%.0f fps", m.fps);
  const float fpsW = std::max(gfx::textWidth(g, ui::F_TINY, "60 fps"), gfx::textWidth(g, ui::F_TINY, fps));
  int shown = 3; bool bars = true; float w = 0;
  auto measure = [&]() {
    w = pad * 2 + 8 + in + fpsW;
    for (int i = 0; i < shown; ++i)
      w += gap + gfx::textWidth(g, ui::F_TINY, cells[i].name) + in + (bars ? bw + in : 0) + std::max(gfx::textWidth(g, ui::F_TINY, cells[i].widest), gfx::textWidth(g, ui::F_TINY, cells[i].value));
  };
  measure();
  if (w > ui::W - 40) { bars = false; measure(); }
  if (w > ui::W - 40) { shown = 2; measure(); }
  float x = (ui::W - w) / 2; const float ty = top + (h - f.lineH) / 2, mid = top + h / 2;
  if (rest > 0) gfx::rect(g, x, top, w, h, {.039f, .039f, .055f, .97f}, 9);
  else gfx::rect(g, x, top - 12, w, h + 12, {.039f, .039f, .055f, .84f}, 9);
  x += pad;
  gfx::rect(g, x, mid - 3.5f, 7, 7, slow ? monitorColor(90) : monitorColor(0), 3.5f); x += 8 + in;
  gfx::text(g, ui::F_TINY, fps, x + fpsW, ty, slow ? monitorColor(90) : ui::TEXT, 2); x += fpsW;
  for (int i = 0; i < shown; ++i) {
    const Cell& c = cells[i]; const Color tint = c.neutral ? monitorColor(0) : monitorColor(c.pct);
    x += gap; gfx::text(g, ui::F_TINY, c.name, x, ty, ui::MUTED); x += gfx::textWidth(g, ui::F_TINY, c.name) + in;
    if (bars) {
      gfx::rect(g, x, mid - 2.5f, bw, 5, ui::alpha(rgb(0xffffff), .18f), 2.5f);
      const float bar = monitorGlide(i, c.pct);
      if (bar > 0) gfx::rect(g, x, mid - 2.5f, std::max(5.f, bw * bar / 100), 5, tint, 2.5f);
      x += bw + in;
    }
    const float vw = std::max(gfx::textWidth(g, ui::F_TINY, c.widest), gfx::textWidth(g, ui::F_TINY, c.value));
    gfx::text(g, ui::F_TINY, c.value, x + vw, ty, !c.neutral && c.pct > 65 ? tint : ui::TEXT, 2); x += vw;
  }
}
static void drawMonitor(gfx::Gfx& g, const MonitorStats& stats, bool full, i18n::Lang lang, float reveal) {
  MonitorStats m = stats;
  auto tr = [&](K k) { return i18n::get(lang, k); };
  const float w = full ? 340.f : 236.f, x = ui::W - 24 - w + (1 - reveal) * (w + 60), y = 24, pad = 14;
  float lh = g.fonts[ui::F_SMALL].lineH, th = g.fonts[ui::F_TINY].lineH;
  int tipLines = full && m.tip != K::None ? (int)gfx::wrap(g, ui::F_TINY, tr(m.tip), w - pad * 2 - 4, 3).size() : 0;
  float h = full ? pad * 2 + lh + 10 + (lh + 14) * 3 + 12 + th * 2 + 44 + 12 + lh + 8 + (tipLines ? tipLines * th + 8 : 0) : pad * 2 + lh + 10 + (lh + 18) * 3 - 8;
  gfx::shadow(g, x, y + 8, w, h, 18, 24, .55f);
  gfx::rect(g, x, y, w, h, {.047f, .047f, .063f, .92f}, 18);
  gfx::rect(g, x, y, w, h, ui::alpha(rgb(0xffffff), .06f), 18);
  gfx::rect(g, x + 1, y + 1, w - 2, h - 2, {.047f, .047f, .063f, .92f}, 17);
  float cy = y + pad;
  float worst = std::max(m.cpuVideo + m.cpuUi, std::max(0.f, m.gpuPct));
  gfx::rect(g, x + pad, cy + lh / 2 - 4, 8, 8, monitorColor(worst), 4);
  gfx::text(g, ui::F_SMALL, tr(K::MonitorTitle), x + pad + 16, cy, ui::TEXT);
  char b[96]; std::snprintf(b, sizeof b, "%.0f fps · %.0f ms", m.fps, m.frameMs);
  gfx::text(g, ui::F_SMALL, b, x + w - pad, cy, m.fps < m.target * 0.75f ? monitorColor(90) : ui::TEXT, 2);
  cy += lh + 10;
  auto rowHead = [&](const char* name, const std::string& value, Color c, const std::string& sub) {
    gfx::text(g, ui::F_SMALL, name, x + pad, cy, ui::TEXT);
    if (full && !sub.empty()) gfx::text(g, ui::F_TINY, sub, x + pad + 50, cy + (lh - th) / 2, ui::FAINT);
    gfx::text(g, ui::F_SMALL, value, x + w - pad, cy, c, 2);
    cy += lh + 4;
  };
  auto track = [&](float a, Color ca, float b2 = 0, Color cb = {}) {
    float tw = w - pad * 2;
    gfx::rect(g, x + pad, cy, tw, 8, ui::alpha(rgb(0xffffff), .08f), 4);
    if (a > 0) gfx::rect(g, x + pad, cy, std::max(8.f, tw * std::min(a, 100.f) / 100), 8, ca, 4);
    if (b2 > 0) gfx::rect(g, x + pad + tw * std::min(a, 100.f) / 100, cy, std::max(4.f, tw * std::min(b2, 100.f - a) / 100), 8, cb, 3);
    cy += 10;
  };
  // CPU
  float cpu = std::min(100.f, m.cpuVideo + m.cpuUi);
  std::snprintf(b, sizeof b, "%.0f%%", cpu);
  rowHead("CPU", b, monitorColor(cpu), tr(K::MonitorByTask));
  track(monitorGlide(0, m.cpuVideo), rgb(0xff5a52), monitorGlide(3, m.cpuUi), rgb(0xffb86b));
  if (full) {
    std::snprintf(b, sizeof b, "%s %.0f%%   %s %.0f%%", tr(K::CacheVideo), m.cpuVideo, tr(K::MonitorUi), m.cpuUi);
    gfx::text(g, ui::F_TINY, b, x + pad, cy, ui::MUTED); cy += th + 4;
    // gráfica dos últimos ~20 s (vídeo e vídeo+interface)
    float gx = x + pad, gw = w - pad * 2, gy = cy, gh = 34;
    gfx::rect(g, gx, gy + gh * .15f, gw, 1, ui::alpha(rgb(0xffffff), .12f));
    for (int line = 0; line < 2; ++line) {
      Color c = line ? rgb(0xffb86b) : rgb(0xff5a52);
      for (int i = 1; i < m.histN; ++i) {
        auto val = [&](int k) { return line ? std::min(100.f, m.hist[k] + m.histUi[k]) : m.hist[k]; };
        float x0 = gx + gw * (i - 1) / 39.f, x1 = gx + gw * i / 39.f;
        gfx::strokeSegment(g, x0, gy + gh - gh * val(i - 1) / 100, x1, gy + gh - gh * val(i) / 100, 2, c);
      }
    }
    cy += gh + 10;
  }
  cy += 4;
  // GPU
  if (m.gpuPct >= 0) { std::snprintf(b, sizeof b, "%.0f%%", m.gpuPct); std::snprintf(b + 40, 40, "%.1f ms", m.gpuMs); }
  else { std::snprintf(b, sizeof b, "n/d"); b[40] = 0; }
  rowHead("GPU", b, m.gpuPct >= 0 ? monitorColor(m.gpuPct) : ui::MUTED, b + 40);
  track(monitorGlide(1, std::max(0.f, m.gpuPct)), monitorColor(m.gpuPct));
  cy += 4;
  // RAM
  float ramPct = m.ramTotal > 0 ? float(double(m.ramUsed) / m.ramTotal * 100) : 0;
  if (m.ramApp) std::snprintf(b, sizeof b, "%lld MB", m.ramUsed >> 20);
  else std::snprintf(b, sizeof b, "%lld / %lld MB", m.ramUsed >> 20, m.ramTotal >> 20);
  rowHead("RAM", b, m.ramApp ? ui::TEXT : monitorColor(ramPct), m.ramApp ? std::string(tr(K::MonitorApp)) : "");
  float tw = m.ramTotal > 0 ? float(double(m.thumbs) / m.ramTotal * 100) : 0, xw = m.ramTotal > 0 ? float(double(m.text) / m.ramTotal * 100) : 0;
  track(m.ramApp ? std::min(100.f, ramPct) : ramPct, rgb(0xc084fc), tw + xw, rgb(0x60a5fa));
  if (!full) return;
  std::snprintf(b, sizeof b, "%s %.1f MB · %s %.1f MB", tr(K::CacheThumbs), m.thumbs / 1048576.0, tr(K::MonitorText), m.text / 1048576.0);
  gfx::text(g, ui::F_TINY, b, x + pad, cy, ui::MUTED); cy += th + 8;
  std::snprintf(b, sizeof b, "%d", m.dropped);
  gfx::text(g, ui::F_SMALL, tr(K::MonitorDropped), x + pad, cy, ui::TEXT);
  gfx::text(g, ui::F_SMALL, b, x + w - pad, cy, m.dropped > 5 ? monitorColor(90) : m.dropped ? monitorColor(70) : monitorColor(0), 2);
  cy += lh + 8;
  if (m.tip != K::None) {
    float tipH = tipLines * th + 8;
    gfx::rect(g, x + pad - 4, cy - 4, w - pad * 2 + 8, tipH, ui::alpha(rgb(0xffffff), .05f), 8);
    float ty = cy;
    for (const auto& line : gfx::wrap(g, ui::F_TINY, tr(m.tip), w - pad * 2 - 4, 3)) { gfx::text(g, ui::F_TINY, line, x + pad, ty, rgb(0xd4d4d8)); ty += th; }
  }
}

static void selectorPreview(gfx::Gfx& g, bool rgbStyle, float px, float py, float pw, float appear, const char* caption, const char* name) {
  float k = pw / 1280, ph = 720 * k;
  py += (1 - appear) * 14;
  gfx::shadow(g, px, py + 10, pw, ph + 38, 18, 26, .7f * appear);
  gfx::rect(g, px - 2, py - 2, pw + 4, ph + 40, ui::alpha(rgb(0xffffff), .14f * appear), 18);
  gfx::vgrad(g, px, py, pw, ph, rgb(0x141419), rgb(0x0b0b0e), 16);
  bool keep = ui::rgbSelector; ui::rgbSelector = rgbStyle;
  const char* chips[] = {"Todo", "Música", "Fútbol", "Noticias"};
  float cx = px + 136 * k;
  for (int i = 0; i < 4; ++i) {  // a primeira categoria está selecionada
    float w = (60 + 18 * (int)std::strlen(chips[i])) * k;
    if (i == 0) rgbRing(g, cx, py + 76 * k, w, 40 * k, 16 * k, 1, 9999);
    gfx::rect(g, cx, py + 76 * k, w, 40 * k, i == 0 ? rgb(0xffffff) : ui::alpha(rgb(0xffffff), .09f), 20 * k);
    gfx::text(g, ui::F_BADGE, chips[i], cx + w / 2, py + 76 * k + (40 * k - 11) / 2, i == 0 ? ui::INK : ui::TEXT, 1);
    cx += w + 10 * k;
  }
  const unsigned colors[][2] = {{0x7c2d12, 0xf97316}, {0x1e3a8a, 0x60a5fa}, {0x14532d, 0x4ade80}, {0x713f12, 0xfacc15},
                                {0x581c87, 0xc084fc}, {0x7f1d1d, 0xf87171}, {0x134e4a, 0x2dd4bf}, {0x831843, 0xf472b6}};
  float cw = 252 * k, chh = 142 * k;
  for (int i = 0; i < 8; ++i) {  // cartões de vídeo (4 por fileira, como a Home); o segundo tem o foco
    float x = px + 136 * k + (i % 4) * (cw + 24 * k), y = py + 160 * k + (i / 4) * (chh + 110 * k);
    if (i == 1) rgbRing(g, x, y, cw, chh, 12 * k, 1, 9999);
    gfx::vgrad(g, x, y, cw, chh, rgb(colors[i][1]), rgb(colors[i][0]), 12 * k);
    gfx::rect(g, x, y + chh + 14 * k, cw * .9f, 12 * k, ui::alpha(rgb(0xffffff), .75f), 4 * k);
    gfx::rect(g, x, y + chh + 34 * k, cw * .55f, 10 * k, ui::alpha(rgb(0xffffff), .35f), 4 * k);
  }
  ui::rgbSelector = keep;
  gfx::rect(g, px, py + ph, pw, 38, ui::alpha(ui::SURFACE, appear), 0);
  gfx::text(g, ui::F_SMALL, caption, px + 16, py + ph + 9, ui::alpha(ui::MUTED, appear));
  gfx::text(g, ui::F_SMALL, name, px + pw - 16, py + ph + 9, ui::alpha(ui::TEXT, appear), 2);
}
// Prévia em miniatura (Configurações): campo de futebol, título e a barra no estilo s.
static void barPreview(gfx::Gfx& g, int s, float px, float py, float pw, double t, float appear, const char* caption, const char* styleName) {
  float k = pw / 1280, ph = 720 * k;
  py += (1 - appear) * 14;
  gfx::shadow(g, px, py + 10, pw, ph + 38, 18, 26, .7f * appear);
  gfx::rect(g, px - 2, py - 2, pw + 4, ph + 40, ui::alpha(rgb(0xffffff), .14f * appear), 18);
  gfx::vgrad(g, px, py, pw, ph, rgb(0x2f6b2a), rgb(0x24561f), 16);
  for (int i = 1; i < 16; i += 2) gfx::rect(g, px + i * 80 * k, py, 80 * k, ph, {0,0,0,.06f});
  gfx::rect(g, px + 646 * k, py, 4 * k, ph, ui::alpha(rgb(0xffffff), .7f));
  gfx::rect(g, px + 575 * k, py + 230 * k, 150 * k, 150 * k, ui::alpha(rgb(0xffffff), .65f), 75 * k);
  gfx::rect(g, px + 579 * k, py + 234 * k, 142 * k, 142 * k, rgb(0x2c6627), 71 * k);
  gfx::rect(g, px + 640 * k, py + 250 * k, 22 * k, 46 * k, rgb(0xe9e9e9), 8 * k);
  gfx::rect(g, px + 760 * k, py + 300 * k, 22 * k, 46 * k, rgb(0xf6c700), 8 * k);
  gfx::vgrad(g, px, py + ph * .55f, pw, ph * .45f, {0,0,0,0}, {0,0,0,.85f});
  gfx::text(g, ui::F_TINY, "Real Madrid 5 - 1 PSV", px + 40 * k, py + 555 * k, ui::TEXT);
  float bx = px + 40 * k, by = py + 624 * k, bw = pw - 80 * k, frac = .35f;
  barTrack(g, s, bx, by, bw, frac, 4, t, k);
  barThumb(g, s, bx + bw * frac, by, t, k);
  auto th = barstyle::theme(s);
  float iy = py + 640 * k, ih = 52 * k, cy = py + 666 * k, icon = 24 * k;
  float rightW = 8 * k + 10 * 48 * k, rightX = px + pw - 32 * k - rightW;
  if (s == barstyle::ANDROID) {
    gfx::rect(g, px + 32 * k, iy, 56 * k, ih, barstyle::android().tone, 16 * k);
    gfx::rect(g, px + 100 * k, iy + 6 * k, 96 * k, 40 * k, barstyle::android().island, 20 * k);
  } else barIsland(g, s, px + 32 * k, iy, 200 * k, ih, false, k);
  barIsland(g, s, rightX, iy, rightW, ih, false, k);
  gfx::text(g, ui::F_BADGE, "0:24 / 4:22", px + (s == barstyle::ANDROID ? 112 : 92) * k, cy - 6, th.clock);
  int focused = 2;
  float fx = rightX + 28 * k + focused * 48 * k;
  barFocus(g, s, fx, cy, 44 * k, 44 * k, k);
  {  // play/pausa como na barra
    Color pc = s == barstyle::ANDROID ? barstyle::android().onTone : th.iconBase; float pcx = px + 60 * k;
    gfx::rect(g, pcx - 6 * k, cy - 8 * k, 4 * k, 16 * k, pc, k); gfx::rect(g, pcx + 2 * k, cy - 8 * k, 4 * k, 16 * k, pc, k);
  }
  for (int i = 0; i < 10; ++i) {
    float cx = rightX + 28 * k + i * 48 * k;
    float size = icon * (s == barstyle::MINIMAL && i == focused ? 1.25f : 1);
    androidIcon(g, i, cx, cy, size, i == focused ? th.iconInk : th.iconBase, i == focused, t, false, -1);  // mesmos ícones da barra
  }
  if (th.badge.a > 0) gfx::rect(g, rightX + 28 * k + 48 * k - 3 * k, py + 648 * k, 29 * k, 11 * k, th.badge, 3 * k);
  // Legenda abaixo da miniatura.
  gfx::rect(g, px, py + ph, pw, 38, ui::alpha(ui::SURFACE, appear), 0);
  gfx::text(g, ui::F_SMALL, caption, px + 16, py + ph + 9, ui::alpha(ui::MUTED, appear));
  gfx::text(g, ui::F_SMALL, styleName, px + pw - 16, py + ph + 9, ui::alpha(ui::TEXT, appear), 2);
}


static void playerTip(gfx::Gfx& g, float cx, const PlayerText& label, const PlayerText& value, bool transport, float appear = 1) {
  float w = std::max(label.width, value.width) + 24, h = transport ? (ui::large ? 38 : 26) : value.text.empty() ? (ui::large ? 44 : 31) : (ui::large ? 76 : 48);
  float x = std::clamp(cx - w / 2, 32.f, ui::W - 32 - w), y = (transport ? 636 : 632) - h + (1 - appear) * 10;
  gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x18181b), 0.94f * appear), 10);
  gfx::text(g, ui::F_CARD, label.text, x + w / 2, y + (transport ? 4 : 7), ui::alpha(ui::TEXT, appear), 1);
  if (!value.text.empty()) gfx::text(g, ui::F_DETAIL, value.text, x + w / 2, y + (ui::large ? 42 : 26), ui::alpha(ui::MUTED, appear), 1);
}

// Ícones desenhados com formas (24 px), centrados em (cx, cy).
// anim (0..1) liga a animação do item selecionado no menu lateral; t em segundos.
static void icon(gfx::Gfx& g, int which, float cx, float cy, Color c, Color bg, float anim = 0, double t = 0) {
  float a = anim, s = float(std::sin(t * 6.0));
  if (which == 0) {  // início: casa que quica
    cy -= std::abs(float(std::sin(t * 5.0))) * 3.5f * a;
    gfx::triangle(g, cx - 12, cy - 1, cx, cy - 12, cx + 12, cy - 1, c);
    gfx::rect(g, cx - 8, cy - 2, 16, 13, c, 2);
    gfx::rect(g, cx - 3, cy + 3, 6, 8, bg, 1);
  } else if (which == 1) {  // buscar: lupa procurando em círculos
    cx += float(std::cos(t * 4.0)) * 2.5f * a; cy += float(std::sin(t * 4.0)) * 2.5f * a;
    gfx::rect(g, cx - 11, cy - 11, 17, 17, c, 8.5f);
    gfx::rect(g, cx - 8, cy - 8, 11, 11, bg, 5.5f);
    gfx::triangle(g, cx + 2, cy + 5, cx + 5, cy + 2, cx + 12, cy + 9, c);
    gfx::triangle(g, cx + 2, cy + 5, cx + 12, cy + 9, cx + 9, cy + 12, c);
  } else if (which == 2) {  // celular: vibra em rajadas curtas
    float burst = std::fmod(float(t), 1.4f) < 0.35f ? 1.f : 0.f;
    cx += float(std::sin(t * 55.0)) * 1.6f * a * burst;
    gfx::rect(g, cx - 8, cy - 12, 16, 24, c, 4);
    gfx::rect(g, cx - 5.5f, cy - 9, 11, 16, bg, 2);
    gfx::rect(g, cx - 2, cy + 8, 4, 2, bg, 1);
  } else if (which == 3) {  // engrenagem: gira
    float spin = float(t * 1.8) * a;
    for (int i = 0; i < 8; i++) {
      float ang = i * 6.2831853f / 8 + spin;
      gfx::rect(g, cx + std::cos(ang) * 10 - 3, cy + std::sin(ang) * 10 - 3, 6, 6, c, 1.5f);
    }
    gfx::rect(g, cx - 10, cy - 10, 20, 20, c, 10);
    gfx::rect(g, cx - 4, cy - 4, 8, 8, bg, 4);
  } else if (which == 5) {  // música: a nota balança
    cx += s * 2.2f * a; cy += float(std::cos(t * 12.0)) * 1.0f * a;
    gfx::rect(g, cx + 4, cy - 12, 3, 20, c, 1); gfx::rect(g, cx - 4, cy - 12, 11, 4, c, 1);
    gfx::rect(g, cx - 8, cy + 2, 14, 9, c, 4.5f);
  } else if (which == 6) {  // biblioteca: barras como equalizador
    for (int i = 0; i < 3; i++) {
      float h = 22 * (1 - a * 0.45f * (0.5f + 0.5f * float(std::sin(t * 7.0 + i * 2.1))));
      gfx::rect(g, cx - 12 + i * 8, cy + 11 - h, 5, h, c, 1);
    }
  } else if (which == 7) {  // inscrições: o play pulsa para a frente
    float push = (0.5f + 0.5f * s) * 2.5f * a;
    gfx::rect(g, cx - 11, cy - 7, 22, 17, c, 3); gfx::rect(g, cx - 7, cy - 12, 14, 2, c, 1);
    gfx::triangle(g, cx - 3 + push, cy - 3, cx - 3 + push, cy + 6, cx + 5 + push, cy + 1.5f, bg);
  } else if (which == 8) {  // progresso: troféu que pula e brilha
    cy -= std::abs(float(std::sin(t * 4.0))) * 3.f * a;
    gfx::rect(g, cx - 13, cy - 8, 7, 7, c, 3.5f); gfx::rect(g, cx - 11, cy - 6, 3, 3, bg, 1.5f);
    gfx::rect(g, cx + 6, cy - 8, 7, 7, c, 3.5f); gfx::rect(g, cx + 8, cy - 6, 3, 3, bg, 1.5f);
    gfx::rect(g, cx - 8, cy - 11, 16, 14, c, 6); gfx::rect(g, cx - 9, cy - 12, 18, 4, c, 1);
    gfx::rect(g, cx - 1.5f, cy + 2, 3, 5, c, 0); gfx::rect(g, cx - 6, cy + 7, 12, 4, c, 1);
    if (a > 0.01f) { float sh = std::fmod(float(t) * 1.2f, 1.6f) - 0.3f; if (sh > 0 && sh < 1) gfx::rect(g, cx - 6 + sh * 10, cy - 9, 2.5f, 10, bg, 1); }
  } else {  // sair: liga/desliga que pulsa
    float r = 11 + (0.5f + 0.5f * float(std::sin(t * 4.0))) * 1.5f * a;
    gfx::rect(g, cx - r, cy - r + 1, 2 * r, 2 * r, c, r);
    gfx::rect(g, cx - r + 3, cy - r + 4, 2 * r - 6, 2 * r - 6, bg, r - 3);
    gfx::rect(g, cx - 4.5f, cy - 13, 9, 9, bg, 0);
    gfx::rect(g, cx - 1.5f, cy - 13, 3, 11, c, 1.5f);
  }
}

// ---------- Ícones do menu lateral por estilo (Configurações → Aparência → Ícones do menu) ----------
// 0 clássico (icon() acima), 1 multimídia, 2 gamer (padrão; em Configurações usa os ajustes do multimídia), 3 mosaicos
// de cor. Traços de 2,6 px com pontas redondas (strokeSegment), tudo no mesmo lote de formas. Cada ícone tem uma
// animação ao receber o foco (kick 0 -> 1 em ~700 ms) e um movimento leve enquanto está focado (hot). Só posições e
// escalas de formas, então custa o mesmo que os ícones de antes no Xenos.
enum { RAIL_ICON_STYLES = 4 };
static const uint32_t railTileColors[9] = {0xe5383b, 0x3a86ff, 0xff006e, 0x8338ec, 0xfb5607, 0x06d6a0, 0xf5b700, 0x5c5c66, 0x3d3d45};
static void railGlyph(gfx::Gfx& g, int id, float cx, float cy, Color c, Color bg, float hot, float kick, double t) {
  const float PI = 3.1415926f, TAU = 6.2831853f;
  const float k = std::clamp(kick, 0.f, 1.f), bump = std::sin(PI * k), osc = std::sin(k * PI * 5) * (1 - k);
  const float tt = float(t), live = ui::reduced() ? 0.f : std::clamp(hot, 0.f, 1.f);
  const float W = 2.6f;
  float rot = 0, sc = 1, ox = 0, oy = 0, px = 0, py = 0;  // transformação do ícone inteiro (pivô px, py)
  auto fade = [](Color col, float m) { col.a *= std::clamp(m, 0.f, 1.f); return col; };
  auto P = [&](float x, float y) {
    const float cs = std::cos(rot), sn = std::sin(rot); x -= px; y -= py;
    return std::pair<float, float>{cx + ox + px + (x * cs - y * sn) * sc, cy + oy + py + (x * sn + y * cs) * sc};
  };
  auto Sw = [&](float x0, float y0, float x1, float y1, float w, Color col) {
    if (col.a <= 0.01f) return;
    auto a = P(x0, y0), b = P(x1, y1); gfx::strokeSegment(g, a.first, a.second, b.first, b.second, w * sc, col);
  };
  auto S = [&](float x0, float y0, float x1, float y1, Color col) { Sw(x0, y0, x1, y1, W, col); };
  auto L = [&](std::initializer_list<float> pts, bool closed, Color col) {
    const float* v = pts.begin(); const size_t n = pts.size() / 2;
    for (size_t i = 0; i + 1 < n; ++i) S(v[2 * i], v[2 * i + 1], v[2 * i + 2], v[2 * i + 3], col);
    if (closed && n > 2) S(v[2 * n - 2], v[2 * n - 1], v[0], v[1], col);
  };
  auto D = [&](float x, float y, float r, Color col) { if (col.a <= 0.01f) return; auto a = P(x, y); const float rr = r * sc; gfx::rect(g, a.first - rr, a.second - rr, 2 * rr, 2 * rr, col, rr); };
  auto A = [&](float x, float y, float r, float a0, float a1, Color col, float w) {
    const int n = std::max(std::abs(a1 - a0) > 6 ? 10 : 3, int(std::abs(a1 - a0) * r / 3.f));
    for (int i = 0; i < n; ++i) {
      const float u0 = a0 + (a1 - a0) * i / n, u1 = a0 + (a1 - a0) * (i + 1) / n;
      Sw(x + std::cos(u0) * r, y + std::sin(u0) * r, x + std::cos(u1) * r, y + std::sin(u1) * r, w, col);
    }
  };
  // Anel como polígono de traços: o modo anel do sombreador (gfx::arc) some nos anéis pequenos no Xbox (vira um ponto).
  auto R = [&](float x, float y, float r, Color col, float w) { if (col.a <= 0.01f) return; A(x, y, r, 0, TAU, col, w); };
  auto T = [&](float x0, float y0, float x1, float y1, float x2, float y2, Color col) {
    auto a = P(x0, y0), b = P(x1, y1), d = P(x2, y2); gfx::triangle(g, a.first, a.second, b.first, b.second, d.first, d.second, col);
  };
  auto note = [&](float x, float y, Color col) { D(x, y, 2.1f, col); Sw(x + 1.7f, y, x + 1.7f, y - 6, 1.5f, col); Sw(x + 1.7f, y - 6, x + 4.5f, y - 4.5f, 1.5f, col); };
  switch (id) {
    case 10: {  // multimídia · início: casa com sinal de casa conectada; pula e o sinal pisca
      oy = -bump * 6; sc = 1 + .08f * bump;
      L({-11, 0, 0, -10, 11, 0}, false, c); L({-8, -2, -8, 10, 8, 10, 8, -2}, false, c);
      D(0, 6.5f, 1.8f, c);
      A(0, 6.5f, 5, PI * 1.22f, PI * 1.78f, fade(c, 1 - live * (.5f - .5f * std::sin(tt * 7))), 2.2f);
      break;
    }
    case 11: {  // multimídia · buscar: lupa com "+" que procura de lado a lado e cresce
      px = -2; py = -2; ox = std::sin(k * TAU) * (1 - k) * 4; rot = -osc * .3f;
      R(-2, -2, 7.5f, c, W); S(3.6f, 3.6f, 10, 10, c);
      const float pl = 3 + 1.2f * bump + live * .6f * std::sin(tt * 5);
      S(-2 - pl, -2, -2 + pl, -2, c); S(-2, -2 - pl, -2, -2 + pl, c);
      break;
    }
    case 12: {  // multimídia · inscrições: sino que toca (balança no topo)
      px = 0; py = -11; rot = osc * .5f + live * std::sin(tt * 7) * .08f;
      A(0, -2, 7, PI, TAU, c, W); S(-7, -2, -8, 6, c); S(7, -2, 8, 6, c); S(-10, 7, 10, 7, c); S(0, -11, 0, -9, c);
      D(std::sin(k * PI * 5) * (1 - k) * 2, 10.5f, 2.2f, c);
      S(-13, -7, -12.5f, -3, fade(c, bump)); S(13, -7, 12.5f, -3, fade(c, bump));
      break;
    }
    case 13: {  // multimídia · biblioteca: camadas que se separam
      const float up = bump * 4 + live * std::sin(tt * 4);
      L({0, -10 - up, 11, -4 - up, 0, 2 - up, -11, -4 - up}, true, c);
      L({-11, 1, 0, 7, 11, 1}, false, c);
      L({-11, 6 + bump * 2, 0, 12 + bump * 2, 11, 6 + bump * 2}, false, c);
      break;
    }
    case 14: {  // multimídia · música: fone que pulsa no ritmo; solta uma nota
      sc = 1 + .15f * bump + live * .05f * std::sin(tt * 9);
      A(0, 2, 10, PI, TAU, c, W); S(-10, 2, -10, 5, c); S(10, 2, 10, 5, c);
      Sw(-9.5f, 5, -9.5f, 10, 6.5f, c); Sw(9.5f, 5, 9.5f, 10, 6.5f, c);
      if (k < 1) note(12 + k * 5, -5 - k * 12, fade(c, 1 - k));
      break;
    }
    case 15: {  // multimídia · celular: tela com ondas de transmissão que saem
      oy = -bump * 3;
      L({-11, -3, -11, -9, 11, -9, 11, 9, 3, 9}, false, c);
      D(-11, 9, 1.9f, c);
      const float w1 = live > 0 ? .55f + .45f * std::sin(tt * 6) : 1.f, w2 = live > 0 ? .55f + .45f * std::sin(tt * 6 - 1.4f) : 1.f;
      A(-11, 9, 6, -PI / 2, 0, fade(c, w1), W); A(-11, 9, 11, -PI / 2, 0, fade(c, w2), W);
      if (k < 1) A(-11, 9, 6 + 12 * k, -PI / 2, 0, fade(c, (1 - k) * .8f), 2);
      break;
    }
    case 16: {  // multimídia · progresso: gráfico cuja linha se desenha de novo
      S(-11, -11, -11, 11, c); S(-11, 11, 11, 11, c);
      const float pts[8] = {-7, 5, -2, -1, 3, 3, 10, -7};
      const float f = k < 1 ? 1 - (1 - k) * (1 - k) * (1 - k) : 1.f, segs = 3 * f;
      float tx = pts[0], ty = pts[1];
      for (int i = 0; i < 3 && segs > i; ++i) {
        const float u = std::min(1.f, segs - i);
        tx = pts[2 * i] + (pts[2 * i + 2] - pts[2 * i]) * u; ty = pts[2 * i + 1] + (pts[2 * i + 3] - pts[2 * i + 1]) * u;
        S(pts[2 * i], pts[2 * i + 1], tx, ty, c);
      }
      D(tx, ty, 2.4f + live * .8f * std::sin(tt * 6), c);
      break;
    }
    case 17: {  // ajustes (multimídia e gamer): três controles deslizantes que se mexem
      static const float base[3] = {-4, 5, -6};
      for (int i = 0; i < 3; ++i) {
        const float x = -7.f + 7.f * i, y = base[i] + std::sin(k * TAU + i * 1.7f) * (1 - k) * 5 + live * std::sin(tt * 3 + i * 2) * 1.5f;
        S(x, -11, x, 11, c);
        D(x, y, 4.6f, bg); R(x, y, 2.9f, c, 2.4f);
      }
      break;
    }
    case 18: {  // multimídia · sair: seta que empurra para fora da porta
      L({3, -7, 3, -11, -10, -11, -10, 11, 3, 11, 3, 7}, false, c);
      const float push = bump * 4 + live * (.5f + .5f * std::sin(tt * 5)) * 2;
      S(-3 + push, 0, 11 + push, 0, c); S(11 + push, 0, 7 + push, -4, c); S(11 + push, 0, 7 + push, 4, c);
      break;
    }
    case 20: {  // gamer · início: TV que pula, antena balança e o play acende
      oy = -bump * 5; sc = 1 + .06f * bump;
      const float aw = osc * 3 + live * std::sin(tt * 6);
      L({-11, -6, 11, -6, 11, 10, -11, 10}, true, c);
      S(-5 + aw, -12, 0, -6, c); S(5 + aw, -12, 0, -6, c);
      const float pt = .55f + .45f * std::max(live, bump);
      T(-3 * pt, 2 - 4 * pt, -3 * pt, 2 + 4 * pt, 4.5f * pt, 2, c);
      break;
    }
    case 21: {  // gamer · buscar: cantos de mira que fecham e lupa que procura
      const float in = bump * 3 + live * (.5f + .5f * std::sin(tt * 4)) * 1.2f, e = 11 - in, m = 4.5f;
      L({-e, -e + m, -e, -e, -e + m, -e}, false, c); L({e - m, -e, e, -e, e, -e + m}, false, c);
      L({-e, e - m, -e, e, -e + m, e}, false, c); L({e - m, e, e, e, e, e - m}, false, c);
      const float mx = std::sin(k * TAU) * (1 - k) * 2.5f + live * std::cos(tt * 3) * 1.2f;
      R(-1 + mx, -1, 4.2f, c, 2.4f); S(2.2f + mx, 2.2f, 5.2f + mx, 5.2f, c);
      break;
    }
    case 22: {  // gamer · inscrições: duas pessoas; a segunda aparece com um pulo
      const float u = -bump * 4 - live * std::abs(std::sin(tt * 3)) * 1.2f;
      R(-4, -5, 4, c, W); A(-4, 11.5f, 7.5f, PI, TAU, c, W);
      R(7.5f, -6 + u, 3.2f, c, 2.4f); A(8.5f, 11 + u, 5.5f, PI * 1.45f, TAU, c, 2.4f);
      break;
    }
    case 23: {  // gamer · biblioteca: dois marcadores; o da frente inclina
      L({-4, -11, 8, -11, 8, 8}, false, c);
      px = -3; py = 11; rot = -.3f * bump + osc * .1f + live * std::sin(tt * 3) * .05f;
      T(-9, -7, 3, -7, 3, 6, bg); T(-9, -7, 3, 6, -9, 6, bg);
      L({-9, -7, 3, -7, 3, 11, -3, 6, -9, 11}, true, c);
      break;
    }
    case 24: {  // gamer · música: vinil que gira (dá uma volta ao receber o foco) e solta notas
      sc = 1 + .06f * bump;
      const float ang = tt * 2.5f * live + (1 - (1 - k) * (1 - k)) * TAU - PI / 2;
      D(0, 0, 11, c);
      R(0, 0, 7.4f, bg, 1.1f);
      A(0, 0, 9.2f, ang, ang + .9f, fade(bg, .9f), 1.6f);
      D(0, 0, 3.7f, bg); D(0, 0, 1.4f, c);
      if (k < 1) {
        note(12 + k * 5, -4 - k * 12, fade(c, 1 - k));
        const float k2 = std::clamp(k * 1.4f - .3f, 0.f, 1.f);
        if (k2 > 0 && k2 < 1) note(7 + k2 * 3, -8 - k2 * 10, fade(c, 1 - k2));
      }
      break;
    }
    case 25: {  // gamer · celular: código QR que vibra e uma linha de leitura que passa
      ox = std::sin(k * PI * 10) * (1 - k) * 2;
      auto finder = [&](float x, float y) { L({x - 4, y - 4, x + 4, y - 4, x + 4, y + 4, x - 4, y + 4}, true, c); D(x, y, 1.6f, c); };
      finder(-6.5f, -6.5f); finder(6.5f, -6.5f); finder(-6.5f, 6.5f);
      D(4, 4, 1.5f, c); D(9, 4, 1.5f, c); D(4, 9, 1.5f, c); D(9, 9, 1.5f, c); D(6.5f, 6.5f, 1.5f, c);
      if (k < 1) Sw(-12, -12 + 24 * k, 12, -12 + 24 * k, 1.6f, fade(ui::A1, (1 - k) * .9f));
      else if (live > 0) { const float y = -12 + 24 * std::fmod(tt * .8f, 1.f); Sw(-12, y, 12, y, 1.4f, fade(ui::A1, .45f * live)); }
      break;
    }
    case 26: {  // gamer · progresso: chama que tremula e cresce
      px = 0; py = 10; sc = 1.15f + .18f * bump;
      const float fl = live * std::sin(tt * 9) * 1.6f + osc * 3;
      D(0, 4, 7.5f, c); T(-7.2f, 3, 7.2f, 3, 1 + fl, -12, c); T(-7, 3, -2, -1, -6 + fl * .5f, -7, c);
      D(0, 6.5f, 3.2f, bg); T(-3, 6, 3, 6, .5f + fl * .5f, -1, bg);
      break;
    }
    case 28: {  // gamer · sair: porta com a seta saindo
      L({2, -4, 2, -11, -10, -11, -10, 11, 2, 11, 2, 4}, false, c);
      D(-6, 1, 1.5f, c);
      const float push = bump * 4 + live * (.5f + .5f * std::sin(tt * 5)) * 2;
      S(-1 + push, 0, 11 + push, 0, c); S(11 + push, 0, 7 + push, -4, c); S(11 + push, 0, 7 + push, 4, c);
      break;
    }
    default: break;
  }
}
// Um item do menu lateral no estilo escolhido. item: 0 Início .. 8 Sair (ordem do menu).
static void railIcon(gfx::Gfx& g, int style, int item, float cx, float cy, Color c, Color bg, float hot, float kick, double t) {
  static const int classic[9] = {0, 1, 7, 6, 5, 2, 8, 3, 4};
  static const int media[9] = {10, 11, 12, 13, 14, 15, 16, 17, 18};
  static const int gamer[9] = {20, 21, 22, 23, 24, 25, 26, 17, 28};  // Configurações: os ajustes do multimídia
  item = std::clamp(item, 0, 8);
  if (ui::fxOff()) kick = 1;
  if (style == 3) {  // mosaico colorido com o ícone clássico em branco; o quadrado dá um pulo ao receber o foco
    const float k = std::clamp(kick, 0.f, 1.f), pop = 1 + .2f * std::sin(3.1415926f * k) * (1 - k * .4f), s = 36 * pop;
    Color tc = rgb(railTileColors[item]); tc.a = c.a;
    gfx::rect(g, cx - s / 2, cy - s / 2, s, s, tc, 11 * pop);
    icon(g, classic[item], cx, cy, Color{1, 1, 1, c.a}, tc, hot, t);
    return;
  }
  if (style <= 0 || style >= RAIL_ICON_STYLES) { icon(g, classic[item], cx, cy, c, bg, hot, t); return; }
  railGlyph(g, (style == 1 ? media : gamer)[item], cx, cy, c, bg, hot, kick, t);
}

static void spinner(gfx::Gfx& g, float cx, float cy, float r, double t) {
  for (int i = 0; i < 12; i++) {
    float a = (float)(i / 12.0 * 6.2831853 + t * 4.5);
    float k = (float)i / 11.f;
    Color c = ui::mix(ui::A1, ui::A2, k); c.a = 0.15f + 0.85f * k;
    gfx::rect(g, cx + std::cos(a) * r - 4, cy + std::sin(a) * r - 4, 8, 8, c, 4);
  }
}

#include "music_fun.hpp"
#include "music_navigation.hpp"
#include "music_ui.hpp"
#include "local_library_ui.hpp"
#include "update/ui.hpp"
#include "update/thanks.hpp"
#include "notices.hpp"
#include "aurora_art.hpp"
#ifdef __XSDK__
extern "C" const unsigned char tube360_aurora_gc[], tube360_aurora_gc_end[], tube360_aurora_bk[], tube360_aurora_bk_end[];
// Carátula e fundo no Aurora (aurora_art.hpp): em segundo plano, depois do arranque; tenta a cada abertura até conseguir, depois uma vez por versão.
static int auroraArtMain(void* data) {
  std::unique_ptr<std::string> dir(static_cast<std::string*>(data));
  SDL_Delay(15000);
  const aurora_art::Art art[] = {
      {"GC58545542.asset", 2, tube360_aurora_gc, size_t(tube360_aurora_gc_end - tube360_aurora_gc)},
      {"BK58545542.asset", 4, tube360_aurora_bk, size_t(tube360_aurora_bk_end - tube360_aurora_bk)}};
  std::remove((*dir + "aurora-art.txt").c_str());  // 5.3.4 marcou pastas sem escrever nada (GC/BK vazios do Aurora)
  bool skipped = false;
  auto r = aurora_art::installOnce(*dir + "aurora-art2.txt", updates::buildId, {"hdd:/", "usb0:/", "usb1:/", "usb2:/"}, art, 2, &skipped);
  if (!skipped) LOG("aurora: %d instalação(ões), %d pasta(s) do título, %d arquivo(s) escrito(s), %d falha(s)", r.roots, r.folders, r.written, r.failed);
  return 0;
}
#endif
#include "progress.hpp"
#include "rank.hpp"
#include "progress_ui.hpp"
#include "music_hub.hpp"
#include "report_ui.hpp"

// Prévia de "Informes de errores": a consola manda um informe limpo para o Tube360 Ultra, que devolve o código T360.
// Prévia de "Vibrar com": cada opção conta o seu momento em cima e o controle responde embaixo, no mesmo instante.
// at = quando a opção foi escolhida (a cena recomeça); strength 0..1 = nível de vibração.
static void vibrationScene(gfx::Gfx& g, int scope, float strength, Color tint, float px, float py, float pw, float ph, uint64_t now, uint64_t at, float appear) {
  const bool still = ui::reduced();
  const float since = now > at ? (now - at) / 1000.f : 0.f, in = still ? 1.f : std::min(1.f, since / .3f), a = appear * in;
  const float loops[] = {3.6f, 3.2f, 4.f, 4.f}, rest[] = {1.9f, .1f, 1.9f, .1f};
  const float q = still ? rest[scope] : std::fmod(since, loops[scope]);
  const float area = ph - 36, sceneH = area * .5f, cx = px + pw / 2, cy = py + 10 + sceneH / 2 + (1 - in) * 10;
  float kick = 0;
  auto pulse = [&](float from, float length, float force) { if (q >= from && q < from + length) kick = std::max(kick, force); };
  auto smooth = [](float v) { v = std::clamp(v, 0.f, 1.f); return v * v * (3 - 2 * v); };
  if (scope == haptics::SPECIAL) {  // dois golpes no cofre, ele abre e as estrelas saltam
    pulse(.4f, .12f, .6f); pulse(.9f, .12f, .8f); pulse(1.4f, .5f, 1);
    const float open = smooth((q - 1.4f) / .25f) * (1 - smooth((q - 3.2f) / .25f)), s = sceneH * .42f;
    const float jolt = std::sin(q * 95) * 4 * (q < 1.4f ? kick : 0);
    if (open > 0) for (int r = 3; r >= 1; --r) gfx::rect(g, cx - s * (.35f + r * .16f), cy - s * (.35f + r * .16f), s * (.7f + r * .32f), s * (.7f + r * .32f), ui::alpha(rgb(0xfbbf24), .07f * open * a), s * (.35f + r * .16f));
    progui::chestIcon(g, cx + jolt, cy + s * .22f, s, rgb(0xb45309), rgb(0xfbbf24), open, a);
    if (q > 1.4f) for (int i = 0; i < 12; ++i) {
      const float life = (q - 1.4f - (i % 3) * .07f) / 1.3f; if (life <= 0 || life >= 1) continue;
      const float ang = -3.05f + i * .265f, far = (1 - (1 - life) * (1 - life)) * pw * .3f, d = 4 + i % 3 * 2;
      const Color c = i % 3 == 0 ? rgb(0xfde68a) : i % 3 == 1 ? tint : rgb(0x60a5fa);
      gfx::rect(g, cx + std::cos(ang) * far - d / 2, cy + std::sin(ang) * far * .42f + life * life * 16 - d / 2, d, d, ui::alpha(c, (1 - life) * a), d / 2);
    }
  } else if (scope == haptics::THUMBS) {  // o seletor passa de um vídeo a outro; cada passo, um toque
    const float gap = 12, w = std::min((pw - 56 - 2 * gap) / 3, (sceneH - 24) * 1.55f), h = w * 9 / 16, x0 = cx - (w * 3 + gap * 2) / 2, y0 = cy - h / 2 - 6;
    const int path[] = {0, 1, 2, 1}; const int step = std::min(3, int(q / .8f)), prev = path[(step + 3) % 4], cur = path[step];
    const float f = smooth((q - step * .8f) / .16f), pos = prev + (cur - prev) * (since < .8f ? 1.f : f);
    if (since >= .8f) pulse(step * .8f, .14f, 1);
    const Color c0[] = {rgb(0x2563eb), rgb(0xdb2777), rgb(0xd97706)}, c1[] = {rgb(0x1e1b4b), rgb(0x4c0519), rgb(0x451a03)};
    for (int i = 0; i < 3; ++i) {
      const float hot = std::max(0.f, 1 - std::fabs(pos - i)), z = hot * 4, x = x0 + i * (w + gap) - z, y = y0 - z * .6f;
      gfx::vgrad(g, x, y, w + 2 * z, h + 1.2f * z, ui::alpha(c0[i], (.45f + .55f * hot) * a), ui::alpha(c1[i], (.45f + .55f * hot) * a), 8);
      const float s = h * .16f, tx = x + w / 2 + z, ty = y + h / 2 + z * .6f;
      gfx::triangle(g, tx - s * .7f, ty - s, tx - s * .7f, ty + s, tx + s, ty, ui::alpha(rgb(0xffffff), (.5f + .5f * hot) * a));
      gfx::rect(g, x0 + i * (w + gap), y0 + h + 10, w * .8f, 5, ui::alpha(ui::mix(rgb(0x3f3f46), ui::TEXT, hot), a), 2.5f);
    }
    const float rx = x0 + pos * (w + gap) - 8, ry = y0 - 6.5f;
    const Color ring = ui::alpha(tint, a);
    gfx::rectHollow(g, rx, ry, w + 16, h + 13, ring, 12, 1, rx + 3, ry + 3, rx + w + 13, ry + h + 10);
  } else if (scope == haptics::MENUS) {  // desce pela lista, aperta, e o vídeo pausa, segue e salta
    const float lw = pw * .36f, vw = std::min(pw * .4f, (sceneH - 8) * 1.6f), vh = vw * .58f, gap = 18, x0 = cx - (lw + gap + vw) / 2;
    const float rh = std::min(22.f, (sceneH - 12) / 4), y0 = cy - (rh * 3 + 12) / 2;
    pulse(.5f, .1f, .5f); pulse(1.f, .1f, .5f); pulse(1.6f, .13f, .9f); pulse(2.4f, .13f, .9f); pulse(3.1f, .08f, .8f); pulse(3.24f, .1f, .9f);
    const float row = q >= 3.8f ? 2 * (1 - smooth((q - 3.8f) / .2f)) : smooth((q - .5f) / .14f) + smooth((q - 1.f) / .14f), press = q >= 1.6f ? std::max(0.f, 1 - (q - 1.6f) / .3f) : 0.f;
    for (int i = 0; i < 3; ++i) {
      const float hot = std::max(0.f, 1 - std::fabs(row - i)), y = y0 + i * (rh + 6);
      gfx::rect(g, x0, y, lw, rh, ui::alpha(ui::mix(rgb(0x27272a), tint, hot * (.5f + .5f * press)), a), 7);
      gfx::rect(g, x0 + 9, y + rh / 2 - 2.5f, lw * (.5f - i * .07f), 5, ui::alpha(ui::mix(rgb(0x71717a), rgb(0xffffff), hot), a), 2.5f);
    }
    const float vx = x0 + lw + gap, vy = cy - vh / 2; const bool paused = q >= 1.6f && q < 2.4f;
    gfx::vgrad(g, vx, vy, vw, vh, ui::alpha(rgb(0x1d4ed8), a), ui::alpha(rgb(0x172554), a), 10);
    const float s = vh * .15f, mx = vx + vw / 2, my = vy + vh * .42f;
    gfx::rect(g, mx - s * 2, my - s * 2, s * 4, s * 4, ui::alpha(rgb(0x000000), .4f * a), s * 2);
    if (paused) { gfx::rect(g, mx - s * .85f, my - s, s * .6f, s * 2, ui::alpha(rgb(0xffffff), a), 1.5f); gfx::rect(g, mx + s * .25f, my - s, s * .6f, s * 2, ui::alpha(rgb(0xffffff), a), 1.5f); }
    else gfx::triangle(g, mx - s * .7f, my - s, mx - s * .7f, my + s, mx + s, my, ui::alpha(rgb(0xffffff), a));
    const float run = std::min(q, 1.6f) * .09f + std::max(0.f, q - 2.4f) * .09f + smooth((q - 3.1f) / .2f) * .35f, bw = vw - 20;
    gfx::rect(g, vx + 10, vy + vh - 13, bw, 4, ui::alpha(rgb(0xffffff), .28f * a), 2);
    gfx::rect(g, vx + 10, vy + vh - 13, std::max(4.f, bw * (.1f + run)), 4, ui::alpha(rgb(0xff3b4e), a), 2);
  } else {  // ritmo: disco, barras e notas no compasso de 120 por minuto
    const float beat = std::fmod(q, .5f), hit = still ? .6f : std::exp(-beat * 7);
    if (!still && beat < .11f) kick = int(q / .5f) % 4 == 0 ? 1.f : .7f;
    const float r = sceneH * .34f * (1 + .07f * hit);
    if (!still) { const float w = beat / .5f, rr = r + w * sceneH * .22f; gfx::arc(g, cx, cy, rr, 2.5f, 1, ui::alpha(tint, .6f * (1 - w) * a), ui::alpha(tint, .6f * (1 - w) * a)); }
    for (int side = -1; side <= 1; side += 2) for (int i = 0; i < 6; ++i) {
      const float v = .22f + .5f * std::fabs(std::sin(q * (3.1f + i * .7f) + i * 1.7f + (side > 0 ? .6f : 0.f))) * (.45f + .55f * hit) + .25f * hit * (1 - i / 6.f);
      const float bh = sceneH * .82f * std::min(1.f, v), bx = cx + side * (sceneH * .6f + i * 13) - 3.5f;
      gfx::vgrad(g, bx, cy - bh / 2, 7, bh, ui::alpha(tint, a), ui::alpha(ui::mix(tint, rgb(0x8b5cf6), .75f), a), 3.5f);
    }
    gfx::rect(g, cx - r, cy - r, r * 2, r * 2, ui::alpha(rgb(0x18181b), a), r);
    for (int k = 1; k <= 2; ++k) { const float rr = r * (1 - k * .2f); gfx::arc(g, cx, cy, rr, 1.2f, 1, ui::alpha(rgb(0x52525b), a), ui::alpha(rgb(0x52525b), a)); }
    const float lr = r * .38f; gfx::rect(g, cx - lr, cy - lr, lr * 2, lr * 2, ui::alpha(rgb(0xff2d55), a), lr);
    const float turn = q * 3.14159f / 2; gfx::rect(g, cx + std::cos(turn) * lr * .62f - 2, cy + std::sin(turn) * lr * .62f - 2, 4, 4, ui::alpha(rgb(0xffffff), a), 2);
    if (!still) for (int i = 0; i < 3; ++i) {  // notas que sobem
      const float life = std::fmod(q / 2.f + i / 3.f, 1.f), nx = cx + (i - 1) * r * 1.05f + std::sin(life * 6 + i) * 5, ny = cy + r * .3f - life * sceneH * .62f, na = std::sin(life * 3.14159f) * .9f * a;
      gfx::rect(g, nx - 4, ny, 8, 6, ui::alpha(rgb(0xffffff), na), 3); gfx::rect(g, nx + 2.5f, ny - 11, 2, 14, ui::alpha(rgb(0xffffff), na), 1); gfx::strokeSegment(g, nx + 3.5f, ny - 10, nx + 8, ny - 6, 2, ui::alpha(rgb(0xffffff), na));
    }
  }
  const float k = still ? 0.f : std::max(haptics::amount, kick * (.35f + .65f * strength));
  const float padH = area * .38f, padW = padH / (padHeight(100) / 100), padY = py + area - padH / 2 + 2;
  for (int side = -1; side <= 1; side += 2) for (int r = 0; r < 3; ++r) {
    const float h = 16 + r * 12, x = cx + side * (padW / 2 + 16 + r * 13);
    gfx::rect(g, x - 2, padY - h / 2, 4, h, ui::alpha(ui::mix(rgb(0x3f3f46), tint, std::clamp(k * 1.6f - r * .25f, 0.f, 1.f)), appear), 2);
  }
  miniPad(g, cx - padW / 2 + std::sin(since * 92) * 4 * k, padY - padH / 2, padW, -1, ui::TEXT, appear, -1);
}

static void reportsPreview(gfx::Gfx& g, bool on, float px, float py, float pw, float appear, uint64_t now, const char* caption, const char* name) {
  const float k = previewFrame(g, px, py, pw, appear, caption, name), a = appear;
  auto X = [&](float v) { return px + v * k; };
  auto Y = [&](float v) { return py + v * k; };
  const bool calm = ui::reduced();
  const float t = calm ? .55f : float(std::fmod(now / 2800.0, 1.0));
  const int lf = gfx::textWidth(g, ui::F_SMALL, "Tube360 Ultra") > 300 * k ? ui::F_TINY : ui::F_SMALL;  // texto grande / 4:3
  // consola
  gfx::rect(g, X(110), Y(250), 250 * k, 150 * k, ui::alpha(rgb(0x26262e), a), 24 * k);
  gfx::rect(g, X(150), Y(312), 170 * k, 12 * k, ui::alpha(rgb(0x107c10), a), 6 * k);
  gfx::rect(g, X(214), Y(350), 42 * k, 42 * k, ui::alpha(rgb(0x3a3a44), a), 21 * k);
  gfx::text(g, lf, "Xbox 360", X(235), Y(430), ui::alpha(ui::MUTED, a), 1);
  // servidor (nuvem)
  const Color cloud = on ? rgb(0x22d3ee) : rgb(0x4a4a55);
  const float arrive = on ? std::clamp((t - .62f) / .3f, 0.f, 1.f) : 0.f;
  if (on && arrive > 0 && arrive < 1) {  // onda ao chegar
    float r = 90 + 120 * arrive;
    gfx::rect(g, X(1030 - r), Y(320 - r), 2 * r * k, 2 * r * k, ui::alpha(cloud, .22f * (1 - arrive) * a), r * k);
  }
  gfx::rect(g, X(905), Y(300), 250 * k, 96 * k, ui::alpha(cloud, .9f * a), 48 * k);
  gfx::rect(g, X(950), Y(240), 116 * k, 116 * k, ui::alpha(cloud, .9f * a), 58 * k);
  gfx::rect(g, X(1035), Y(262), 92 * k, 92 * k, ui::alpha(cloud, .9f * a), 46 * k);
  gfx::text(g, lf, "Replay 360 Ultra", X(1030), Y(430), ui::alpha(ui::MUTED, a), 1);
  // caminho
  for (int i = 0; i < 9; ++i) {
    float lit = on ? std::clamp(1 - std::fabs((380 + i * 60.f) - (240 + 660 * t)) / 120.f, 0.f, 1.f) : 0.f;
    gfx::rect(g, X(390 + i * 58), Y(322), 28 * k, 7 * k, ui::alpha(rgb(0xffffff), (.12f + .4f * lit) * a), 3.5f * k);
  }
  // o informe: folha com linhas; as linhas privadas aparecem já tapadas
  auto sheet = [&](float x, float y, float alpha, float s) {
    const float w = 96 * s, h = 124 * s;
    gfx::shadow(g, X(x), Y(y), w * k, h * k, 10 * k, 16 * k, .5f * alpha);
    gfx::rect(g, X(x), Y(y), w * k, h * k, ui::alpha(rgb(0xf5f5f7), alpha), 10 * k);
    for (int l = 0; l < 5; ++l) {
      bool hidden = l == 1 || l == 3;
      gfx::rect(g, X(x + 14 * s), Y(y + (18 + l * 20) * s), (hidden ? 50 : 68 - l * 5) * s * k, 9 * s * k,
                ui::alpha(hidden ? rgb(0x3b82f6) : rgb(0x9a9aa6), alpha), 4 * k);
    }
    gfx::rect(g, X(x + w - 22 * s), Y(y - 12 * s), 34 * s * k, 34 * s * k, ui::alpha(rgb(0x34c759), alpha), 17 * s * k);  // escudo: limpo
  };
  if (on) {
    float m = std::clamp(t / .62f, 0.f, 1.f); m = m * m * (3 - 2 * m);
    float x = 240 + 660 * m, y = 260 - std::sin(m * 3.14159f) * 130;
    float fade = t < .62f ? 1.f : std::clamp(1 - (t - .62f) / .1f, 0.f, 1.f);
    if (fade > 0) sheet(x - 48, y - 62, fade * a, 1 - .35f * m);
    if (arrive > 0) {
      float p = std::min(1.f, arrive * 2.5f), pop = 1 + .25f * std::sin(p * 3.14159f);
      musichub::check(g, X(1030), Y(305), 46 * k * p * pop, ui::alpha(rgb(0xffffff), a));
      const char* code = "T360-7K2QX9PM";
      float cw = gfx::textWidth(g, lf, code) + 30;
      const float pcx = std::min(X(1030), px + pw - cw / 2 - 10);
      gfx::rect(g, pcx - cw / 2, Y(430) + 30, cw, 34, ui::alpha(rgb(0x34c759), .95f * p * a), 17);
      gfx::text(g, lf, code, pcx, Y(430) + 36, ui::alpha(rgb(0x062b12), p * a), 1);
    }
  } else {
    sheet(187, 230, .45f * a, .8f);
    const float pulse = calm ? 1.f : 1 + .06f * std::sin(now / 260.0f);
    const float r = 46 * pulse;
    gfx::rect(g, X(640 - r), Y(325 - r), 2 * r * k, 2 * r * k, ui::alpha(rgb(0xff3b47), .95f * a), r * k);
    gfx::rect(g, X(640 - r * .62f), Y(325 - 7), 2 * r * .62f * k, 14 * k, ui::alpha(rgb(0xffffff), a), 7 * k);
  }
}
#include <set>
// Plaquinha de contador (menu lateral): vermelha, com borda da cor do fundo; passa de 99 vira "+99".
// Salto da plaquinha: aparece com um pulo ao abrir o app e pula de novo quando o número sobe.
struct BadgePop {
  int n = -1; uint64_t at = 0;
  float scale(int v, uint64_t now) {
    if (n < 0) { n = v; at = now + 1200; }
    else if (v > n) { n = v; at = now; } else n = v;
    if (ui::fxOff()) return 1;
    if (now < at) return 0;
    const float k = float(now - at) / 450.f;
    return k < 1 ? std::min(1.f, k * 3) + 0.4f * std::sin(k * 3.14159f) * (1 - k) : 1;
  }
};
static void countBadge(gfx::Gfx& g, float cx, float cy, int n, Color ring, float pop = 1) {
  if (n <= 0 || pop <= 0.01f) return;
  const std::string s = n > 99 ? "+99" : std::to_string(n);
  const float h = (g.fonts[ui::F_BADGE].lineH + 5) * pop, w = std::max(h, (gfx::textWidth(g, ui::F_BADGE, s) + 10) * pop);
  gfx::rect(g, cx - w / 2 - 2, cy - h / 2 - 2, w + 4, h + 4, ring, h / 2 + 2);
  gfx::rect(g, cx - w / 2, cy - h / 2, w, h, rgb(0xff0f3c), h / 2);
  if (pop > 0.6f) gfx::text(g, ui::F_BADGE, s, cx, cy - g.fonts[ui::F_BADGE].lineH / 2, rgb(0xffffff), 1);
}

// Vídeos novos das inscrições: a cada 20 min pede a página das inscrições em segundo plano e conta os vídeos
// que não estavam lá da última vez que o usuário a abriu (lista guardada em subs-seen.txt).
struct SubsBadge {
  std::string file; std::vector<std::string> order; std::set<std::string> seen; bool loaded = false;
  std::vector<std::string> last; std::set<std::string> lastSet;  // vídeos da última consulta
  int count = 0; uint64_t stamp = 0, nextAt = 20000, serial = 0;
  struct Fresh { std::string id, title, channel, avatar; int dur = 0; };
  std::vector<Fresh> fresh;  // 8.1.6: os vídeos novos desde a última visita (aviso animado ao abrir o app)
  void load(const std::string& path) {
    file = path; loaded = true; order.clear(); seen.clear();
    if (FILE* f = std::fopen(file.c_str(), "rb")) {
      char line[64];
      while (std::fgets(line, sizeof line, f)) { std::string id(line); while (!id.empty() && (id.back() == '\n' || id.back() == '\r')) id.pop_back(); if (!id.empty() && seen.insert(id).second) order.push_back(id); }
      std::fclose(f);
    }
  }
  void save() {
    while (order.size() > 400) { seen.erase(order.front()); order.erase(order.begin()); }
    if (FILE* f = std::fopen(file.c_str(), "wb")) { for (auto& id : order) std::fprintf(f, "%s\n", id.c_str()); std::fclose(f); }
  }
  void add(const std::vector<std::string>& ids) { bool ch = false; for (auto& id : ids) if (seen.insert(id).second) { order.push_back(id); ch = true; } if (ch) save(); }
  static std::vector<std::string> videos(const NavPage& p) { std::vector<std::string> v; for (auto& it : p.items) if (it.type == "video" && !it.id.empty()) v.push_back(it.id); return v; }
  void arrived(const std::string& body) {
    stamp = 0;
    NavPage p; p.kind = "subscriptions";
    if (!Navigation::parse(body, p)) return;
    last = videos(p); lastSet = std::set<std::string>(last.begin(), last.end());
    if (seen.empty()) { add(last); count = 0; return; }  // primeira vez: o que já está lá não é novidade
    count = 0; for (auto& id : last) count += seen.count(id) ? 0 : 1;
    std::map<std::string, std::string> faces;  // canal -> foto (a fileira de canais da página)
    for (auto& it : p.items) if (it.type == "channel" && !it.image.empty()) { if (!it.id.empty()) faces[it.id] = it.image; if (!it.title.empty()) faces[it.title] = it.image; }
    fresh.clear();
    for (auto& it : p.items) if (it.type == "video" && !it.id.empty() && !seen.count(it.id) && fresh.size() < 24) {
      Fresh f; f.id = it.id; f.title = it.title; f.channel = it.channel; f.dur = it.duration;
      auto a = faces.find(it.channelId); if (a == faces.end()) a = faces.find(it.channel); if (a != faces.end()) f.avatar = a->second;
      fresh.push_back(f);
    }
  }
  void opened() { count = 0; add(last); }
  bool isNew(const std::string& id) const { return count > 0 && lastSet.count(id) && !seen.count(id); }  // "NUEVO" nas miniaturas   // abriu as inscrições: tudo o que viu deixa de ser novo
  void reset() { count = 0; last.clear(); stamp = 0; nextAt = SDL_GetTicks() + 20000; loaded = false; }
};
#include "screensaver.hpp"
#include "nest_picker.hpp"
#include "sponsorblock_ui.hpp"
#include "search_ui.hpp"
#ifndef __XSDK__
#include "../../bench/search/frame_probe.hpp"
#endif

// "Reiniciar ahora" no menu de atualização: o laço fecha limpo e main() relança default.xex,
// que troca tube360.next.xex pela versão nova antes de abrir o app.
static bool restartAfterExit = false;

int run(int argc, char** argv) {
  (void)argc; (void)argv;
#ifdef __XSDK__
  boot_event("begin","environment.fault-handler","optional, opt-in only");
  install_player_fault_handler();
  boot_event("end","environment.fault-handler","probe returned");
  SDL_SetHint("SDL_AUDIO_XSDK_HARDWARE_THREAD","1");
  std::string assets = "";
#else
  std::string assets = std::getenv("XT_ASSETS") ? std::getenv("XT_ASSETS") : "assets/";
#endif
  if (!assets.empty() && assets.back() != '/') assets += '/';
  boot_event("begin","settings","reading interface configuration");
  startup::configure(assets);
  boot_event("end","settings","language=%s",i18n::code(startup::language));
  boot_event("begin","sdl.init","gamepad/audio; no Xbox Live requirement");
#ifdef __XSDK__
  bool initialized=SDL_Init(SDL_INIT_GAMEPAD|SDL_INIT_EVENTS|SDL_INIT_AUDIO);
#else
  bool initialized=SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO);
  const char* startupTest=std::getenv("XT_STARTUP_ERROR");
  if(startupTest && !std::strcmp(startupTest,"sdl"))initialized=false;
#endif
  boot_event(initialized?"end":"error","sdl.init","ok=%d error=%s",initialized,initialized?"none":SDL_GetError());
  if(!initialized)return startup::fail(K::StartupSDL,SDL_GetError());
  boot_event("begin","storage.writable","title directory");
  bool canWrite=startup::writable();
  boot_event(canWrite?"end":"error","storage.writable","ok=%d errno=%d",canWrite,canWrite?0:errno);
  if(!canWrite)return startup::fail(K::StartupFolder,assets,K::StartupStorage);
  boot_event("begin","fonts.preflight","four bundled TTF headers");
  auto missingFonts=startup::missingFonts(assets);
  boot_event(missingFonts.empty()?"end":"error","fonts.preflight","missing=%s",missingFonts.empty()?"none":missingFonts.c_str());
  if(!missingFonts.empty())return startup::fail(K::StartupFonts,missingFonts,K::StartupCopy);
  Settings settings; settings.load(assets);
  yt::placeThread("presentation",0,2);
  auto tr = [&](K key) { return i18n::get(settings.lang, key); };
  if (FILE* f = std::fopen((assets + "marca.txt").c_str(), "r")) {
    char line[64] = {0};
    if (std::fgets(line, sizeof(line), f)) { brandName = line; while (!brandName.empty() && (brandName.back() == '\n' || brandName.back() == '\r')) brandName.pop_back(); }
    if (std::fgets(line, sizeof(line), f) && !std::strncmp(line, "retangulo", 9)) brandRect = true;
    if (brandName.empty()) brandName = "Replay 360";
    std::fclose(f);
  }
  LOG("%s iniciando", brandName.c_str());
#if defined(TUBE360_F40_BENCH) || defined(TUBE360_F33_BENCH)
  if (FILE* f = std::fopen((assets + "mudo.txt").c_str(), "r")) { player::benchMute = true; std::fclose(f); LOG("bancada: mudo.txt, volume zero"); }
#endif
  net::Server srv;
  if (FILE* f = std::fopen((assets + "server.txt").c_str(), "r")) {
    char ip[64] = {0}; int port = 0;
    if (std::fscanf(f, "%63s %d", ip, &port) == 2) { srv.ip = ip; srv.port = port; }
    std::fclose(f);
  }
  if (const char* e = std::getenv("XT_SERVER")) { char ip[64] = {0}; int port = 0; if (std::sscanf(e, "%63[^:]:%d", ip, &port) == 2) { srv.ip = ip; srv.port = port; } }
  // Sem server.txt (nem XT_SERVER) o app é só do console: nenhum pedido ao PC, nem para o Nest ou o timer.
  net::serverEnabled = net::effectiveServer(srv,settings.server);
  const std::string serverAddress=srv.ip+":"+std::to_string(srv.port);
  LOG("servidor %s:%d%s", srv.ip.c_str(), srv.port, net::serverEnabled ? "" : " (desligado: só console)");

  static gfx::Gfx g{};
  gfx::emergencyGraphics=&g;startup::releaseGraphics=gfx::closeForEmergency;
  gfx::failureScreen=[](const char* reason){startup::fail(K::StartupVideo,reason);};
  if (FILE* f = std::fopen((assets + "video-metrics.txt").c_str(),"r")) { std::fscanf(f,"%d",&g.videoMetrics); std::fclose(f); }
  const char* shotPath = std::getenv("XT_SHOT");
  g.readback = shotPath != nullptr;
  boot_event("begin","gpu.init","requested_output=%dp",settings.outputHeight);
  if (!gfx::init(g, (settings.outputHeight==480 ? 640 : settings.outputHeight*16/9), settings.outputHeight, "Replay 360 Ultra")) return startup::fail(K::StartupVideo,SDL_GetError());
#ifndef __XSDK__
  if(startupTest && !std::strcmp(startupTest,"video"))return startup::fail(K::StartupVideo,"GPU initialization (fixture)");
#endif
#ifndef __XSDK__
  if(startupTest && !std::strcmp(startupTest,"launch"))return startup::fail(K::StartupLaunch,"tube360.xex",K::StartupCopy);
  if(startupTest && !std::strcmp(startupTest,"timeout"))return startup::fail(K::StartupLaunch,tr(K::StartupTimeout));
#endif
  boot_event("end","gpu.init","swapchain=%ux%u",g.extent.width,g.extent.height);
  const std::vector<gfx::FontSpec> fontSpecs={{"inter-400.ttf", 19}, {"inter-400.ttf", 16}, {"inter-600.ttf", 17}, {"inter-600.ttf", 23},
                                  {"inter-700.ttf", 27}, {"inter-700.ttf", 34}, {"inter-600.ttf", 22}, {"inter-700.ttf", 13},
                                  {"inter-700.ttf", 42}, {"inter-600.ttf", 18}, {"inter-300.ttf", 27}, {"inter-700.ttf", 58},
                                  {"inter-600.ttf", 24.2f}, {"inter-400.ttf", 17}, {"inter-400.ttf", 15.1f},
                                  {"inter-400.ttf", 18.2f}, {"inter-700.ttf", 11}};
  auto loadDisplay = [&]() {
    // Reconfigurar também pode travar: o diagnóstico precisa sobreviver fora do primeiro frame.
    boot_event("begin","display.fonts","extent=%ux%u large_text=%d",g.extent.width,g.extent.height,settings.textSize);
    boot_event("begin","settings.layout","extent=%ux%u large=%d",g.extent.width,g.extent.height,settings.textSize);
    auto layout = display::layout(g.extent.width,g.extent.height,settings.textSize,gfx::outputAspect());
    ui::W = layout.width; ui::large = layout.large; ui::narrow = layout.narrow;
    g.rtlText = i18n::rtl(settings.lang);
    g.scale = layout.scale; g.scaleX = layout.scaleX; g.insetX = layout.insetX; g.insetY = layout.insetY;
    auto specs = fontSpecs;
    if (ui::large) {
      for (size_t i=0;i<specs.size();++i) {
        if (i==ui::F_LOGO || i==ui::F_LOGOL || i==ui::F_CODE || i==ui::F_HERO || i==ui::F_BIG || i==ui::F_BADGE) continue;
        specs[i].px = std::max(layout.sd ? 28.f : 22.f,specs[i].px*layout.fontScale);
      }
    }
    LOG("layout: %.0fx720, %s, texto %s, margem %.0fx%.0f",ui::W,ui::narrow ? "4:3" : "wide",layout.textSize==2 ? "mais grande" : ui::large ? "grande" : "normal",g.insetX,g.insetY);
    bool loaded=gfx::loadFonts(g,assets,specs);
    boot_event(loaded?"end":"error","settings.layout","font atlas loaded=%d",loaded);
    boot_event(loaded?"end":"error","display.fonts","extent=%ux%u large_text=%d loaded=%d",g.extent.width,g.extent.height,settings.textSize,loaded);
    return loaded;
  };
  boot_event("begin","fonts.atlas","load and upload Inter");
  if (!loadDisplay()) return startup::fail(K::StartupFonts,"inter-400.ttf, inter-600.ttf, inter-700.ttf, inter-300.ttf",K::StartupCopy);
  boot_event("end","fonts.atlas","ready");
  boot_event("begin","icons","embedded glyphs");
  loadIcons(g);
  boot_event("end","icons","ready");

  gfx::Video videoTex; g.video = &videoTex;
  boot_event("begin","video.memory","detect mapped R8 capability");
  gfx::DecodePool videoPool(g);
  boot_event("end","video.memory","mapped_capable=%d; allocation failure uses staging",videoPool.enabled);
  boot_event("begin","audio.init","PCM and controller workers");
  Downloads downloads; downloads.dir = assets; downloads.cacheBase = assets + "yt-base"; downloads.load(); downloads.start();
  // Cache em disco (Configurações → Caché): 200 MB de miniaturas decodificadas + 480 MB de pedaços de vídeo/áudio.
  constexpr long long thumbsCacheBytes = 200LL << 20, mediaCacheBytes = 480LL << 20;
  diskcache::thumbs.open(assets, "thumbs", thumbsCacheBytes); diskcache::media.open(assets, "media", mediaCacheBytes);
  LOG("cache: miniaturas %s %lld MB, video %s %lld MB", diskcache::thumbs.ready() ? "ok" : "falhou", diskcache::thumbs.used() >> 20,
      diskcache::media.ready() ? "ok" : "falhou", diskcache::media.used() >> 20);
  Prefetch prefetch; prefetch.cacheBase = assets + "yt-base"; prefetch.start();
  unsigned downloadsSeen = 0;
  music::Player pl; pl.cacheBase = assets + "yt-base"; pl.init(); if(!pl.mu || !pl.cv || !pl.nmu || !pl.audio)return startup::fail(K::StartupSDL,SDL_GetError()); pl.setAudioMode(settings.surround); pl.upmix.tune(settings.surroundLevel, settings.spkCenter, settings.spkRear, settings.spkSub); pl.setVolumePercent(settings.volume); pl.videoMetrics = g.videoMetrics; pl.directSpeaker.init(assets);
  pl.videoBuffers = videoPool.enabled ? &videoPool : nullptr;
  pl.h264FullFilter=settings.h264FullFilter;
  if (FILE* f = std::fopen((assets + "decode-config.txt").c_str(),"r")) {
    int direct = 1, type = 1, threads = 4, loop = -1;
    if (std::fscanf(f,"%d %d %d %d",&direct,&threads,&type,&loop) == 4) {
      if (!direct) pl.videoBuffers = nullptr;
      pl.h264Threads = std::clamp(threads,1,6); pl.h264ThreadType = type == 2 ? FF_THREAD_SLICE : FF_THREAD_FRAME;
      pl.h264LoopFilter = std::clamp(loop,-1,1);
    }
    std::fclose(f);
  }
  boot_event("end","audio.init","ready; mapped_video_selected=%d; decode-config.txt can disable it",pl.videoBuffers!=nullptr);
  boot_network();
  boot_event("begin","network.workers","HTTP/account/update workers");
  updates::Service updater(assets);
  updates::UI updateUI;
  auto accountNet = yt::accountTransport();
  auto consoleAccount = std::make_shared<yt::ConsoleAccount>(*accountNet, assets + "yt-console-account.json");
  consoleAccount->select(!net::serverEnabled); pl.memberAccount = consoleAccount;
  Worker worker; worker.srv = srv; worker.consoleAccount = consoleAccount;
  SDL_Thread* wt = yt::worker(Worker::main, "trabalho", &worker);
  // Conta e pareamento não esperam as buscas do feed.
  Worker control; control.srv = srv; control.consoleAccount = consoleAccount; control.finishJobs = true; control.hw = 5;
  SDL_Thread* ct = yt::worker(Worker::main, "conta", &control);
  Worker navWorker; navWorker.srv = srv; navWorker.consoleAccount = consoleAccount; navWorker.hw = 5;
  SDL_Thread* nt = yt::worker(Worker::main, "navegação", &navWorker);
  MusicNavigation nav;
  LocalLibraryUI localUI(assets); nav.local=&localUI.library;
  yearstats::Recorder yearRec; yearRec.dir = assets;  // tempo visto no ano, para "Tu año en Tube360"
  RecapView recap; uint64_t recapPromptAt = 0;
  auto recapYear = [&]() { const prog::Date d = prog::today(); return d.valid ? (d.m == 1 ? d.y - 1 : d.y) : 0; };
  std::function<void()> recapProg;  // 8.1.5: llena recap.pg con el progreso (se asigna después de crear `progress`)
  auto openRecap = [&](uint64_t at) {
    const int y = recapYear(); if (!y) return;
    yearRec.flush(); yearstats::Year data; data.load(yearRec.path(y), y);
    recap.pg = {}; if (recapProg) recapProg();
    recap.begin(data, at); LOG("tu ano: %d, %.0f s, %d telas", y, data.total, (int)recap.slides.size());
  };
  auto recapSeen = [&](int y) { FILE* f = std::fopen((assets + "year-recap-seen.txt").c_str(), "rb"); int v = 0; if (f) { if (std::fscanf(f, "%d", &v) != 1) v = 0; std::fclose(f); } return v >= y; };
  auto markRecapSeen = [&](int y) { FILE* f = std::fopen((assets + "year-recap-seen.txt").c_str(), "wb"); if (f) { std::fprintf(f, "%d\n", y); std::fclose(f); } };
  Worker sleepWorker; sleepWorker.srv = srv; sleepWorker.hw = 5;
  SDL_Thread* st = yt::worker(Worker::main, "timer", &sleepWorker);
  // miniaturas numa fila própria, com 3 threads: não esperam atrás das buscas das categorias
  Worker thumbsWorker; thumbsWorker.srv = srv; thumbsWorker.consoleAccount = consoleAccount; thumbsWorker.hw = 5;
  SDL_Thread* tw[3];
  for (auto& th : tw) th = yt::worker(Worker::main, "miniaturas", &thumbsWorker);
  if(!wt || !ct || !nt || !st || !tw[0] || !tw[1] || !tw[2])return startup::fail(K::StartupSDL,"worker: "+std::string(SDL_GetError()));
  Remote remote; remote.srv = srv;
  SDL_Thread* rt = SDL_CreateThread(Remote::main, "controle", &remote);
  if(!rt)return startup::fail(K::StartupSDL,"remote worker: "+std::string(SDL_GetError()));
  boot_event("end","network.workers","threads created; failures remain local");
  boot_event("begin","phone.start","optional SSDP/lounge receiver");
  cast::Receiver phone(assets, brandName); phone.enable(true);
  boot_event("end","phone.start","enable returned; discovery failures do not block Home");
  cast::Status phoneStatus; uint64_t phoneStateAt = 0, phonePlaybackSerial = 0, playerPositionRevision = 0;
  float phoneGain = 1;
  bool endTimerPending = false;
  Thumbs thumbs;
  thumbs.configure(g, thumbsWorker, ui::columns(settings.cols));
  std::vector<Shelf> cats;
  Shelf results; bool inResults = false; int cat = 0;
  Account account; bool accountBusy = false, accountKnown = false, accountFailed = false;
  uint64_t accountAt = 0, nestInfoAt = 0, stamp = 0, accountBackend = consoleAccount->revision();
  auto requestFeed = [&](Shelf& shelf, int kind, bool fresh = false, int offset = 0, bool front = false) {
    if (!offset) { shelf.stamp = ++stamp; shelf.feed.loading = true; shelf.feed.loadingMore = false; shelf.feed.error = K::None; }
    if (shelf.kind == "live" && !account.signedIn()) { shelf.stamp = ++stamp; shelf.feed = {}; shelf.feed.more = false; return; }
    if(shelf.kind=="downloads") {
      shelf.stamp=++stamp;shelf.feed={};shelf.feed.direct=true;shelf.feed.more=false;
      for(const auto& e:downloads.snapshot()){
        Video v;v.id=e.id;v.title=e.title.empty()?e.id:e.title;v.channel=e.channel;v.dur=e.duration;
        char mb[32];std::snprintf(mb,sizeof mb,"%.0f MB",e.bytes()/1048576.0);
        if(e.state==DownloadEntry::DONE)v.views=std::string(tr(K::DownloadDone))+" · "+std::to_string(e.height)+"p · "+mb;
        else if(e.state==DownloadEntry::FAILED)v.views=std::string(tr(K::DownloadFailed))+": "+tr(e.error=="disk_full"||e.error=="write"?K::DownloadNoSpace:e.error=="too_large"?K::DownloadTooLarge:e.error=="live"||e.error=="unavailable"?K::DownloadUnavailable:K::DownloadNetwork);
        else if(downloads.hold)v.views=tr(K::DownloadPaused);
        else if(e.state==DownloadEntry::ACTIVE)v.views=std::string(tr(K::DownloadActive))+std::to_string(int(e.progress()*100))+"% · "+mb;
        else v.views=tr(K::DownloadWaiting);
        shelf.feed.items.push_back(v);
      }
      return;
    }
    if(shelf.kind=="local_later" || shelf.kind=="local_history") {
      shelf.stamp=++stamp;shelf.feed={};shelf.feed.direct=true;shelf.feed.more=false;
      for(const auto& e:shelf.kind=="local_later"?localUI.library.later:localUI.library.history){Video v;v.id=e.id;v.title=e.title;v.channel=e.channel;v.dur=e.duration;v.pos=localUI.library.position(e.id);shelf.feed.items.push_back(v);}return;
    }
    Job j{kind, shelf.query, shelf.stamp, fresh, offset}; j.lang = settings.lang; j.feedKind = shelf.kind;
    j.native = !offset && (shelf.kind == "search" || (shelf.kind == "home" && !account.signedIn()));
    worker.add(j, front);
  };
  auto homeCachePath = [&]() { return assets + "cache-home.txt"; };
  auto saveHomeCache = [&](const Feed& feed) {
    std::string tmp = homeCachePath() + ".tmp";
    std::FILE* f = std::fopen(tmp.c_str(), "wb"); if (!f) return;
    auto clean = [](std::string s) { for (auto& c : s) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return s; };
    bool ok = std::fprintf(f, "v1\t%s\t%d\t%lld\n", i18n::code(settings.lang), account.signedIn() ? 1 : 0, (long long)std::time(nullptr)) > 0;
    int n = 0;
    for (const auto& v : feed.items) {
      if (++n > 48) break;
      ok = ok && std::fprintf(f, "%s\t%d\t%d\t%d\t%s\t%s\t%s\n", v.id.c_str(), v.dur, int(v.members), v.shortForm ? 1 : 0,
                              clean(v.channel).c_str(), clean(v.views).c_str(), clean(v.title).c_str()) > 0;
    }
    ok = std::fclose(f) == 0 && ok;
    if (ok) { std::remove(homeCachePath().c_str()); ok = std::rename(tmp.c_str(), homeCachePath().c_str()) == 0; }
    if (!ok) std::remove(tmp.c_str());
  };
  auto loadHomeCache = [&](Feed& feed) {
    std::FILE* f = std::fopen(homeCachePath().c_str(), "rb"); if (!f) return false;
    char line[2048]; bool ok = false;
    if (std::fgets(line, sizeof line, f)) {
      char lang[16] = {}; int signedIn = 0; long long at = 0;
      ok = std::sscanf(line, "v1\t%15[^\t]\t%d\t%lld", lang, &signedIn, &at) == 3 && std::string(lang) == i18n::code(settings.lang) &&
           signedIn == (account.signedIn() ? 1 : 0);
      long long age = (long long)std::time(nullptr) - at;
      if (at > 1577836800 && (age < 0 || age > 12 * 3600)) ok = false;  // relógio acertado: no máximo 12 h
    }
    std::vector<Video> items;
    while (ok && std::fgets(line, sizeof line, f)) {
      std::string s = line; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
      std::vector<std::string> p; size_t at = 0;
      for (int k = 0; k < 7; ++k) { size_t tab = k < 6 ? s.find('\t', at) : std::string::npos; p.push_back(s.substr(at, tab == std::string::npos ? std::string::npos : tab - at)); if (tab == std::string::npos) break; at = tab + 1; }
      if (p.size() != 7 || p[0].size() != 11) continue;
      Video v; v.id = p[0]; v.dur = std::atoi(p[1].c_str()); v.members = yt::Membership(std::clamp(std::atoi(p[2].c_str()), 0, 2));
      v.shortForm = p[3] == "1"; v.channel = p[4]; v.views = p[5]; v.title = p[6]; items.push_back(v);
    }
    std::fclose(f);
    if (!ok || items.empty()) return false;
    feed.items = std::move(items); feed.loading = false; feed.direct = true; feed.more = false;
    return true;
  };
  auto rebuildCats = [&]() {
    SDL_LockMutex(worker.mu); worker.jobs.clear(); SDL_UnlockMutex(worker.mu);
    cats.clear(); cat = 0;
    cats.push_back({tr(account.signedIn() ? K::ForYou : K::All), "", {}, 0, "home"});
    if (account.signedIn()) cats.push_back({tr(K::Subscriptions), "", {}, 0, "subs"});
    cats.push_back({tr(K::ChannelLive), "", {}, 0, "live"});  // en directo de las suscripciones; sin cuenta la pestaña explica cómo verla
    if (account.signedIn()) {
      cats.push_back({tr(K::ContinueWatching), "", {}, 0, "history"});
      cats.push_back({tr(K::WatchLater), "", {}, 0, "later"});
    }
    cats.push_back({tr(account.signedIn()?K::LocalHistory:K::ContinueWatching), "", {}, 0, "local_history"});
    cats.push_back({tr(account.signedIn()?K::LocalLater:K::WatchLater), "", {}, 0, "local_later"});
    cats.push_back({tr(K::Downloads), "", {}, 0, "downloads"});
    nav.signedIn=account.signedIn();nav.localRevision=0;
    const K titles[] = {K::Music, K::Football, K::Games, K::Podcasts, K::News};
    const K queries[] = {K::MusicQuery, K::FootballQuery, K::GamesQuery, K::PodcastsQuery, K::NewsQuery};
    for (int i = 0; i < 5; i++) cats.push_back({tr(titles[i]), tr(queries[i]), {}});
    requestFeed(cats[0], 0);
    if (loadHomeCache(cats[0].feed)) LOG("cache: Home guardada com %zu videos (atualizando)", cats[0].feed.items.size());
    if (inResults) requestFeed(results, 1, false, 0, true);
  };
  rebuildCats();

  enum Screen { HOME, SEARCH, PLAYER, SETTINGS, NAV } screen = HOME;
  Screen navReturn = HOME, searchBack = HOME; bool searchMusic = false, navReturnRail = false;
  int zone = 0;  // 0 grade, 1 categorias, 2 fileira "Para ti hoy"
  int stripSel = 0;
  float scroll = 0; static float selAnim[600] = {}, selVel[600] = {};
  // 6.7: foco "com peso": mola com um pouco de passe (escala do cartão, anel) e tremida ao bater no limite
  float homeRingVel[4] = {}; uint64_t homeBumpAt = 0, springMs = 0; float springDt = 1.f / 60;
  auto spring = [&](float& x, float& v, float target, float k = 260, float d = 17) {
    if (ui::reduced()) { x += (target - x) * ui::ease(.25f); v = 0; return; }
    for (float left = springDt; left > 0; left -= 1.f / 120) { const float h = std::min(left, 1.f / 120); v += (k * (target - x) - d * v) * h; x += v * h; }
  };
  bool railFocus = false; int railSel = 0; float railOpen = 0;
  // Menu lateral animado: cápsula com mola, pulso ao apertar A e destaque por item.
  float railY = -1, railV = 0, railPress = 0, railActY = -1, railHot[9] = {};
  bool railWasFocused = false;
  // Chips de categoria: cápsula com mola (x/largura), rolagem suave da fileira e destaque por chip.
  float chipX = -1, chipW = 0, chipV = 0, chipAcc = 0, chipOff = 0, chipHot[64] = {};
  float homeRing[4] = {-1, 0, 0, 0}, homeRingTarget[4] = {}, homeRingAlpha = 0; bool homeRingShort = false, homeRingSeen = false;
  // Barra do player (maqueta): onda do progresso e rebote nas pontas.
  float barWave = 4; uint64_t barBumpAt = 0;
  // Largura e "lupa" de cada item com mola, raio do botão play do Android, dica que segue o foco.
  struct AMotion { float w = 44, wv = 0, lens = 1, lensv = 0, hot = 0; };
  AMotion aItem[16]; float aPlayR = 18, aPlayRv = 0, aPlayRing = 0, aTipX = -1, aTipV = 0, aSpringAcc = 0;
  struct AParticle { float x, y, dx, dy, rot; uint64_t born; int kind; };
  std::vector<AParticle> aParts; uint64_t aPressSeen = 0, aRepeatAt = 0;
  int barSel = -1;
  uint64_t barSelAt = 0, barPressAt = 0;
  int railLastSel = -1; uint64_t railSelAt = 0;  // onda vermelha ao chegar em um item
  PlayerExtras extras; extras.init();
  sponsorblock::Worker sponsorWorker; sponsorWorker.init();
  uisound::Player uiSound; uiSound.theme = settings.uiSounds; uiSound.init(settings.surround);
  nsound::Player noticeSound; noticeSound.theme = settings.noticeSound; noticeSound.init(settings.surround); updateUI.sound = &uiSound; updateUI.rewardXp = prog::UPDATE_XP;
  ui::fxSetting = settings.animations;
  ui::rgbSelector = settings.rgbSelector; ui::playerBar = settings.playerBar; ui::androidColor = settings.androidColor; ultraStyle = settings.ultraStyle;
  uint64_t playerBarAt = 0;  // pulo da prévia ao trocar de estilo
  // Intro de abertura (intro.hpp): 1 = tocando ao abrir o app, 2 = prévia em Configurações. Testes automáticos
  // (XT_SHOT/XT_KEYS/XT_SCREEN) só a veem com XT_INTRO=n; animações reduzidas ou desligadas pulam a intro.
  intro::Player introPl; gfx::Video introTex; int introMode = 0; uint64_t introFadeAt = 0; bool introRestart = false, introOnScreen = false;
  {
    int want = settings.intro;
    bool automated = shotPath != nullptr;
#ifndef __XSDK__
    automated = automated || std::getenv("XT_KEYS") || std::getenv("XT_SCREEN");
    if (const char* forced = std::getenv("XT_INTRO")) { want = std::clamp(std::atoi(forced), 0, intro::CHOICES - 1); automated = false; }
#endif
    if (want != intro::OFF && !automated && settings.animations < 2) {
      int n = intro::pick(want);
      if (introPl.open(intro::file(assets, n), n, true, false)) { introMode = 1; LOG("intro: abrindo %d", n); }
    }
  }
  PhoneSearch phoneSearch; phoneSearch.lang = int(settings.lang); phoneSearch.start();
  qr::Code phoneQr; std::string phoneQrUrl;  // QR da pantalla Buscar, refeito só quando a URL muda
  sponsorblock::Playback sponsors; sponsorblock::UI sponsorUI;
  CommentsView commentsView;
  bool phonePanel = false; uint64_t phonePanelAt = 0;  // 6.4: entrada animada do painel Teléfono
  int settingsRow = 0; bool loginPanel = false, logoutPanel = false;
  ReportUI reportUI;  // 8.0.3: informe enviado a pedido
  // 7.1: varias cuentas en la consola (la en uso y las guardadas), panel para cambiar, agregar y eliminar
  struct SavedAccount { int slot = 0; std::string name; bool active = false; };
  std::vector<SavedAccount> savedAccounts; bool accountsPanel = false; int accountsSel = 0, accountsAsk = -1; uint64_t accountsOpenAt = 0;
  // animação: resaltado e filas com mola, tremida ao pedir eliminar, troca de conta em tela cheia
  float accFocusY = -1, accFocusV = 0, accRowY[8] = {}, accRowV[8] = {}, accPop[8] = {}, accPopV[8] = {}; uint64_t accAnimMs = 0, accShakeAt = 0, accAskAt = 0, accSwitchAt = 0;
  int accSwitchSlot = -1; std::string accSwitchName; bool accRowsInit = false, accFromAdd = false;
  auto accColor = [](const std::string& nm) {
    static const Color palette[6] = {rgb(0xef4444), rgb(0x3b82f6), rgb(0x22c55e), rgb(0xf59e0b), rgb(0xa855f7), rgb(0x06b6d4)};
    uint32_t h = 2166136261u; for (unsigned char ch : nm) h = (h ^ ch) * 16777619u; return palette[h % 6];
  };
  auto accInitial = [](const std::string& nm) {
    if (nm.empty()) return std::string("?");
    size_t len = (unsigned char)nm[0] < 0x80 ? 1 : (unsigned char)nm[0] < 0xE0 ? 2 : (unsigned char)nm[0] < 0xF0 ? 3 : 4;
    std::string c = nm.substr(0, std::min(len, nm.size())); if (len == 1) c[0] = (char)std::toupper((unsigned char)c[0]); return c;
  };
  float settingsScroll = 0;  // rolagem animada da lista de Configurações
  // Configurações agrupadas (Configurações → Diseño): 7 grupos com os índices das linhas de sempre, então os
  // tratadores e as prévias por settingsRow continuam iguais. A linha "Cor da barra Android" (27) só existe com o
  // estilo Android; 28 é o próprio layout. settingsRow = -1 enquanto se escolhe um grupo (categorias/mosaico).
  enum { SET_GROUPS = 8 };
  auto settingsGroupRows = [&](int gi) {
    static const std::vector<int> base[SET_GROUPS] = {{0,33,5,14,8,57,56},{2,12,10,15,6,34,35,36},{24,49,50,51,52,53,30,18,60,3,13,4},{26,1,7,55,54,11,58,59},{25,20,27,19,47,21,28},{9,29,23,31,32},{22,16,17,37},{40,43,44,45,46,42,48,38,39,41}};
    std::vector<int> rows;
    for (int i : base[std::clamp(gi,0,SET_GROUPS-1)]) {
      if (i == 33 && !settings.progressOn) continue;  // vincular Xbox junta o progresso
      if (i == 59 && !settings.vibration) continue;  // sem vibração não há o que escolher
      if (i == 27 && settings.playerBar != barstyle::ANDROID) continue;
      if (i == 49 && settings.surround != audio::SURROUND51 && settings.surround != audio::HEADPHONES) continue;  // 6.6: envolvente só no 5.1 e nos fones 3D
      if (i >= 50 && i <= 53 && settings.surround != audio::SURROUND51) continue;  // prueba e níveis: só com 6 alto-falantes
      rows.push_back(i);
    }
    return rows;
  };
  int setGroup = 0, setIdx = 0, setDir = 1; bool setInside = false; uint64_t setEnterAt = 0, setPressAt = 0;
  K loginError = K::None;
  Color ambient{0.15f, 0.15f, 0.2f, 1}, ambientWant = ambient;
  std::string query; std::vector<std::string> recent;
  SearchUI searchUI; searchUI.worker.init();
  playback::SeekHold seekHold;
  seekprev::Worker previewWorker; seekprev::State preview;  // 5.7.2: miniatura ao adiantar e "lo más visto"
  // 6.7: vista previa no Início: parado 1,2 s num cartão, ele ganha zoom lento e, se o /player pré-carregado trouxe as
  // folhas de miniaturas, passa cenas do vídeo (uma a cada 0,9 s), com o selo "Vista previa" e uma linha vermelha.
  uint64_t openZoomAt = 0; std::string openZoomId; float openZoomFrom[4] = {}; bool openZoomDirect = false;  // 6.7: abrir com zoom desde o cartão
  Video heroVid; std::string heroPrevId; uint64_t heroSwapAt = 0; float heroAnim = 0; bool heroDirect = false;  // 6.7: portada del Inicio
  seekprev::Worker homePrevWorker; seekprev::State homePrev;
  // 6.7: escenas nítidas da portada: os três quadros reais que o YouTube guarda de cada vídeo (hq1..hq3, 480x360 com faixas pretas)
  seekprev::Worker heroShotWorker; struct HeroShots { std::string id; uint64_t ticket = 0; gfx::Tex tex[3]; bool made[3] = {}, ok[3] = {}; } heroShots; std::string homeFocusId; uint64_t homeFocusAt = 0, homePrevTry = 0; bool homePreviewOn = false;
  double jumpShowTo = 0, jumpShowFrom = 0; uint64_t jumpShowUntil = 0;
  int chapterToast = -1; uint64_t chapterToastAt = 0, chapterMoveAt = 0, chapterOpenAt = 0;  // capítulos: aviso do salto e lista  // miniatura por 1,5 s depois de ←/→/LB/RB
  PlayerUI playerUI; uint64_t& overlayUntil = playerUI.until;
  playback::QualityChoices offeredQualities(1),defaultQualities;
  bool qualityKnown=false;
  std::vector<std::string> qualityHelpLines,manualNoticeLines;
  uint64_t manualNoticeUntil=0,manualNoticeFont=0;
  i18n::Lang manualNoticeLang=settings.lang;
  float manualNoticeWidth=0;
  Screen backTo = HOME; std::string toast; uint64_t toastUntil = 0;
  Video playing; bool playerFromRemote = false, localRecording=false;
  cc::Loader captionLoader; cc::Data captions;
  int captionIndex = -1; std::vector<std::string> captionLines; float captionWidth = 0;
  float captionLineWidths[2]{};
  int lastQuality = -1, lastSourceFps = -1, lastTargetFps=-1, lastOutput=-1; const char* lastMode = nullptr;
  std::string qualityLabel, resolutionLabel, seekLabel;
  int seekSecond=-1;
  std::vector<yt::AudioTrack> audioTracks;
  std::vector<std::string> trackLabels;
  std::string selectedAudio, selectedTrackLabel;
  i18n::Lang trackLang=settings.lang;
  PlayerText overlayTitle, overlayMeta, overlayChapter, tipLabel, tipValue;
  std::string metaChannel, metaDate, clockLabel;
  i18n::Lang metaLang = settings.lang;
  int clockSecond = -1, clockDuration = -1;
  float clockWidth = 0;
  std::string captionVideo, captionInterface;
  // like da conta e o "a seguir" do vídeo aberto (/api/video/<id>/next); nextAt: contagem do próximo automático
  NextView nextView; std::vector<Video> upNextList;
  // Estantería del reproductor: relacionados completos y vídeos del canal (pedidos al abrirla).
  std::vector<Video> relatedList, channelList; uint64_t channelStamp = 0; bool channelLoading = false; std::string channelFor;
  SubsBadge subsBadge;  // contador de vídeos novos das inscrições no menu lateral
  BadgePop subsPop, trophyPop;
  // 8.1.6: aviso animado "N vídeos novos das suas inscrições", uma vez por sessão, na Home livre.
  struct { bool open = false, closing = false, go = false, done = false; uint64_t at = 0, closeAt = 0; float fromX = 0, fromY = 0; } subsNote;
  float subsRailX = 70, subsRailY = 300;
#ifndef __XSDK__
  if (const char* e = std::getenv("XT_SUBS_COUNT")) { subsBadge.count = std::atoi(e); subsBadge.nextAt = ~0ull; }  // testes: contador fixo
  if (std::getenv("XT_SUBS_NOTICE")) {  // testes: vídeos novos inventados com miniaturas do cache da Home
    const char* chans[] = {"Canal Nova", "Mundo Pixel", "La Cocinita", "GolTotal", "Dato Rapido"}; int k = 0;
    if (FILE* f = std::fopen((assets + "cache-home.txt").c_str(), "rb")) {
      char line[2048]; std::fgets(line, sizeof line, f);
      while (k < 7 && std::fgets(line, sizeof line, f)) {
        std::vector<std::string> c; std::string cur; for (char* q = line; *q && *q != '\n'; ++q) { if (*q == '\t') { c.push_back(cur); cur.clear(); } else cur += *q; } c.push_back(cur);
        if (c.size() < 7 || c[3] == "1") continue;
        SubsBadge::Fresh fr; fr.id = c[0]; fr.dur = std::atoi(c[1].c_str()); fr.title = c[6]; fr.channel = chans[k * 3 % 7 % 5]; subsBadge.fresh.push_back(fr); ++k;
      }
      std::fclose(f);
    }
    subsBadge.count = (int)subsBadge.fresh.size(); subsBadge.nextAt = ~0ull;
  }
#endif
  // Shorts: fila do ↑ ↓ (os Shorts da lista de onde o Short foi aberto, depois os relacionados), foco 0 = vídeo, 1..4 = ações.
  std::vector<Video> shortsQueue; int shortsFocus = 0; uint64_t shortOpenedAt = 0;
  // 8.1.5: Shorts sin fin. La cola sabe de qué fila salió (Inicio o búsqueda) y, cuando faltan 3, pide la página siguiente
  // de esa fila; si dos páginas seguidas no traen Shorts nuevos, busca Shorts parecidos (shortsMore, una búsqueda oculta).
  uint64_t shortsSrcStamp = 0; size_t shortsSeenSrc = 0, shortsSeenMore = 0; int shortsSrcDry = 0, shortsMoreStep = 0; bool shortsSrcAsked = false;
  uint64_t shortsAskAt = 0; Shelf shortsMore;
  std::string shortTitle; i18n::Lang shortLang = i18n::Lang::EN; std::vector<std::string> shortLines;
  auto shelfList = [&](int tab) -> std::vector<Video>& { return tab == 0 ? upNextList : tab == 1 ? channelList : relatedList; };
  auto keepRelated = [&](const std::vector<Video>& all) {
    relatedList.clear();
    for (const auto& v : all) {
      bool dup = v.id == playing.id;
      for (const auto& u : upNextList) dup = dup || u.id == v.id;
      if (!dup && !v.id.empty() && relatedList.size() < 40) relatedList.push_back(v);
    }
  };
  uint64_t commentsPrefetchAt = 0, commentsMoreAt = 0; int commentsStage = 0;  // 8.1.3: 0 nada, 1 pedida, 2 segunda tanda en espera, 3 hecho
  QualityView qualityView; SpeedView speedView;  // painéis Calidad e Velocidad animados  // destaque + outras sugestões do "a seguir"
  std::string likeState; Video upNext; bool ratePanel = false; int rateSel = 0; uint64_t nextAt = 0; bool endedSent = false; uint64_t nextDeadline = 0; bool nextPending = false;
  uint64_t musicFailAt = 0; int musicFailStreak = 0;
  bool livePaused = false;
  // Miniatura (segundo plano): o vídeo continua num quadro pequeno enquanto se navega. R3 no player liga; o analógico
  // direito move; R3 amplia de volta; L3 fecha. Na miniatura o vídeo toca em 480p (ou 360p); sem essas alturas não liga.
  struct Pip { bool on = false; int mode = 0; float x = -1, y = -1; uint64_t at = 0; } pip;
  // 6.5: mini reproductor de música en segundo plano. advance: el próximo startVideo es la cola avanzando y sigue en el mini.
  struct SpeakerTest { bool on = false; int step = 0, mask = 0x3F; uint64_t next = 0, litAt = 0; } spkTest;  // 6.6: prueba de altavoces
  musichub::Stats musicStats; musichub::Game mg; musichub::Hub hub;  // 7.1: centro de la Música
  struct MusicMini { bool on = false, advance = false; int style = 0; float x = -1, y = -1; uint64_t at = 0, songAt = 0; std::string songId; } mmini;
  // altura da tarjeta e da isla conforme a fonte (texto grande e TV SD têm letras maiores)
  auto miniCardH = [&]() { return std::max(128.f, 16 + g.fonts[ui::F_KEY].lineH + g.fonts[ui::F_SMALL].lineH + 14 + 4 + 8 + g.fonts[ui::F_TINY].lineH + 14); };
  auto miniHintH = [&]() { return ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24.f; };
  float stickX = 0, stickY = 0;  // analógico direito (-1..1, já com zona morta)
  int& quality = settings.quality;
  quality=720;
  bool& nestOut = settings.nest; int& nestOffsetMs = settings.syncMs;
  // Progreso: EXP, racha, rangos, objetos e ranking compartilhado (progress.hpp, progress_ui.hpp, rank.hpp).
  // Só com sessão iniciada: cada conta tem o seu arquivo (progress-<hash>.txt) e aparece no ranking com o nome da conta.
  prog::Progress progress; progress.dir = assets;
  recapProg = [&] {
    if (!progress.active || !progress.welcomed) return;
    recap.pg.on = true; recap.pg.level = progress.level(); recap.pg.rank = progress.rank(); recap.pg.best = std::max(progress.best, progress.streak);
    recap.pg.ach = progress.achCount(); recap.pg.achAll = prog::ACH_COUNT; recap.pg.items = progress.itemsUnlocked();
    for (int c = 0; c < prog::CAT_COUNT; ++c) recap.pg.itemsAll += prog::catCount(c);
  };
  auto musicDay = [&]() { return progress.date.valid ? progress.date.day : int(std::time(nullptr) / 86400); };
  // ---- Música 5.7.7: visualizador, karaoke, fiesta, reto del día y artistas
  musicfun::Visual musicVis;
  musicfun::LyricsWorker syncLyrics; syncLyrics.start();
  musicfun::Artists musicArtists;
  struct Karaoke { bool open = false, searching = false, counted = false; uint64_t openAt = 0; std::string id, plainSig;
                   std::vector<musicfun::LyricLine> synced; std::vector<std::string> plain; double sung = 0; } kara;
  struct Party { bool panel = false; uint64_t panelAt = 0, stateAt = 0, searchStamp = 0, searchAt = 0, serial = 0; size_t insertAt = 0; int total = 0;
                 std::string who, query; std::deque<std::pair<std::string, std::string>> pending; std::map<std::string, std::string> by;
                 std::vector<musicfun::PartyEntry> log; } party;
  qr::Code partyQr; std::string partyQrUrl;
  std::string songId; double songSec = 0; bool songCounted = false; uint64_t musicTick = 0;
  prog::pauseFrom = settings.pauseFrom; prog::pauseTo = settings.pauseTo;
  prog::Guest guest; guest.load(assets);  // EXP de quem ainda não entrou
  auto dayWide = [&](const Feed& f) {
    if (inResults || cat != 0 || !progress.active || !progress.welcomed) return -1;
    for (int i = 0; i < (int)f.items.size(); ++i) if (progress.isDayVideo(f.items[(size_t)i].id)) return i;
    return -1;
  };
  auto homeStripOn = [&]() { return !inResults && settings.progressOn && ((progress.active && progress.welcomed) || (!progress.active && !account.signedIn() && accountKnown)); };
  rank::Client rankNet; rankNet.start(assets, "");
  progui::ProgressUI progressUI; progressUI.p = &progress; progressUI.net = &rankNet; progressUI.sound = &uiSound; progressUI.notes = &noticeSound; progressUI.version = updates::appVersion; progressUI.guest = &guest; progressUI.off = !settings.progressOn;
#ifndef __XSDK__
  if (const char* gt = std::getenv("XT_GUEST_TOAST")) progressUI.guestGain(std::atoi(gt));  // testes no PC: aviso de EXP sem salvar
#endif
  auto applyAccent = [&]() { const auto& ac = prog::accentInfo(progress.accent); ui::A1 = rgb(ac.c1); ui::A2 = rgb(ac.c2); };
  std::string progressOwner; bool progressInit = false, progressMode = true;
  // Abriu uma versão mais nova que a última vista: cada conta ganha +100 EXP uma vez por versão (progress.updated).
  const bool justUpdated = (settings.existed && settings.seenBuild < unsigned(updates::buildId)) || std::getenv("XT_THANKS");
  auto switchProgress = [&](const std::string& acct) {
    if (settings.progressOn) progress.open(assets, acct, settings.lang, SDL_GetPerformanceCounter());
    else progress.openOff(assets, acct);  // 8.0.1: desligado nas Configurações
    progress.updated(int(updates::buildId), justUpdated);
    if (progress.active) { const int gx = guest.claim(); if (gx > 0) { progress.addGuest(gx); progressUI.welcomeGuest = gx; LOG("progresso: %d EXP de convidado para a conta", gx); } }
    rankNet.setUid(progress.uid);
    progressUI.reset();
    progressUI.welcomePending = progress.active && !progress.welcomed;  // novos e quem atualizou: boas-vindas e guia
    if (progress.active && progress.season && progress.seasonal) progressUI.greetSeason = progress.season;
    applyAccent();
    LOG("progresso: %s, nivel %d, %d EXP, racha %d, temporada %s", progress.active ? progress.file.c_str() : "sem sessao", progress.level(), progress.xp, progress.streak,
        prog::seasonInfo(progress.season).key);
  };
  uint64_t watchTick = 0;
  // Salvapantallas (screensaver.hpp): liga depois de settings.saver minutos sem tocar no controle e sem vídeo/música
  // tocando. O primeiro botão só acorda (não chega à tela de baixo); com vídeo em pausa, A acorda e continua o vídeo.
  // XT_SAVER=0..7 (estilo) ou p (vídeo em pausa) liga já nos testes; XT_SAVER_T soma segundos à animação; XT_SAVER_MS troca a espera.
  uint64_t saverIdleAt = 0, saverAt = 0; bool saverOn = false, saverSwallow = false; float saverFade = 0;
  static const char* saverForced = std::getenv("XT_SAVER");
  auto saverStyle = [&]() {
    if (saverForced && *saverForced >= '0' && *saverForced <= '9') return std::clamp(std::atoi(saverForced), 0, prog::SAVER_COUNT - 1);
    return progress.looks || (progress.active && progress.unlocked(prog::CAT_SAVER, progress.saver)) ? progress.saver : 0;
  };
  auto saveSettings = [&]() {
    if (!settings.save(assets)) { toast = tr(K::SaveFailed); toastUntil = SDL_GetTicks() + 4000; }
    if (screen == SETTINGS && settingsRow != 54) { progress.step(prog::STEP_CHANGE_SETTING); progress.settingChanged(settingsRow); }
  };
  // "¡Gracias por actualizar!": uma vez, na primeira abertura de uma versão mais nova que a última vista.
  // Instalação nova (sem settings.txt) só registra a versão. XT_THANKS=1 força a janela para teste.
  updates::Thanks thanksUI; thanksUI.sound = &uiSound;
#ifdef __XSDK__
  if (SDL_Thread* t = SDL_CreateThread(auroraArtMain, "aurora-art", new std::string(assets))) SDL_DetachThread(t);
#endif
  notices::UsbNotice usbNotice; usbNotice.sound = &uiSound; usbNotice.begin();  // aberto de um pendrive: pedir para copiar ao HD
  notices::CacheNotice cacheNotice; cacheNotice.sound = &uiSound;              // cache acima de 90%: oferecer esvaziar
  bool thanksNotesSaved = false;
  if ((settings.existed && settings.seenBuild < unsigned(updates::buildId)) || std::getenv("XT_THANKS")) {
    thanksUI.begin(assets, updates::appVersion);
    LOG("update: versao nova aberta (vista %u, atual %u)", settings.seenBuild, unsigned(updates::buildId));
  }
  // 4.5.3: SponsorBlock passa a pular sozinho por padrão. Quem vem de antes ainda tem "button" gravado só porque
  // era o padrão (o arquivo grava todos os valores); a troca acontece uma vez, depois vale o que a pessoa escolher.
  if (settings.existed && updates::buildId >= 50503 && settings.seenBuild < 50503u && settings.sponsorBlock == sponsorblock::BUTTON) {
    settings.sponsorBlock = sponsorblock::AUTO; LOG("sponsorblock: novo padrao pular sozinho");
  }
  if (settings.seenBuild != unsigned(updates::buildId)) { settings.seenBuild = unsigned(updates::buildId); saveSettings(); }
  std::string nestName = pl.directSpeaker.configured() ? pl.directSpeaker.settings().name : tr(K::Nest);
  bool nestAvailable = pl.directSpeaker.configured(), nestChecked = nestAvailable;
  SpeakerPicker speakerPicker;
  nest::Config speakerChoice = pl.directSpeaker.settings();
  bool nestSkip = false;  // o Nest falhou neste vídeo: segue com o som da TV até trocar de vídeo ou apertar X
  uint64_t phoneLinkAt = 0; std::string phoneSeen;  // 7.1.6: animación de "teléfono conectado"
  std::string castCode, castWho;  // castWho: quem está conectado pelo Transmitir  // código de "Assistir na TV" do receptor (cast/receptor.mjs)
  if (nestOut && !pl.directSpeaker.configured()) control.add({5, "/api/nest/prepare", 0});
  auto requestAccount = [&](const char* path) {
    Job j{5, path, 0}; j.lang = settings.lang;
    control.add(j); accountBusy = true;
  };
  auto beginLogin = [&]() {
    loginPanel = true; loginError = K::None;
    if (account.state != Account::PENDING && !accountBusy) requestAccount("/api/account/login");
    else if (account.state == Account::PENDING) accountAt = 0;
  };

  SleepState sleep;
  uint64_t sleepAt = 0, shutdownAt = 0; int sleepPending = 0, sleepChoice = 0; uint64_t sleepRevision = 0;
  bool sleepPanel = false;
  SleepView sleepView; int sleepApplied = 0;  // opção ativa (ponto verde e contagem no reloj)
  const int sleepMinutes[] = {0, 15, 30, 45, 60, 90, 120};
  auto sleepLabel = [&](int choice) -> std::string {
    return choice == 0 ? tr(K::SleepOff) : choice == 7 ? tr(K::SleepEnd) : std::to_string(sleepMinutes[choice]) + " min";
  };
  // Sem PC o timer é do próprio console: mesmo formato da resposta do servidor, prazo contado aqui.
  auto localSleep = [&](const std::string& path) {
    uint64_t at = SDL_GetTicks();
    if (path.find("target_only=1") != std::string::npos || path == "/api/sleep") return;
    bool active = sleep.active, end = sleep.end; double seconds = sleep.remaining(at);
    if (path.rfind("/api/sleep/cancel", 0) == 0) { active = false; end = false; seconds = 0; }
    else if (path.rfind("/api/sleep/add", 0) == 0) {
      size_t m = path.find("min="); double add = m == std::string::npos ? 15 : std::atof(path.c_str() + m + 4);
      active = true; end = false; seconds = std::max(0.0, seconds) + add * 60;
    } else if (path.rfind("/api/sleep/set", 0) == 0) {
      active = true; end = path.find("end=1") != std::string::npos;
      size_t m = path.find("min="); seconds = end ? -1 : (m == std::string::npos ? 0 : std::atof(path.c_str() + m + 4) * 60);
    }
    char text[96];
    std::snprintf(text, sizeof(text), "ok\t%s\t%.0f\txbox\t%s", active ? "on" : "off", seconds, end ? "fim_do_video" : "minutos");
    sleep.parse(text, at);
    LOG("timer: %s %.0f s %s (console)", sleep.active ? "on" : "off", sleep.seconds, sleep.end ? "fim_do_video" : "minutos");
  };
  auto requestSleep = [&](const std::string& path) {
    if (!net::serverEnabled) { localSleep(path); return; }
    sleepWorker.add({5, path, ++sleepRevision}); sleepPending++;
  };
#ifndef __XSDK__
  if (const char* t = std::getenv("XT_SLEEP_PATH")) requestSleep(t);  // teste: ex. /api/sleep/set?what=xbox&min=0.05
#endif
  auto applySleep = [&]() {
    requestSleep(sleepChoice == 0 ? "/api/sleep/cancel" : std::string("/api/sleep/set?what=xbox") +
        (sleepChoice == 7 ? "&end=1" : "&min=" + std::to_string(sleepMinutes[sleepChoice])));
  };

  bool latinKeyboard=false;
  Input in; SDL_Gamepad* pad = nullptr;
  bool quit = false, quitPanel = false; uint64_t frame = 0, runStart = SDL_GetTicks(); int shotFrame = std::getenv("XT_SHOT_FRAME") ? std::atoi(std::getenv("XT_SHOT_FRAME")) : 90;
  int hubZone = -1; uint64_t hubStamp = 0;
  bool musicGuest = false;  // 7.1: franja del Inicio de la Música (regalo sin sesión / centro de la Música)
  auto hubCover = [&](gfx::Gfx& gg) {
    return musichub::Cover([&](const std::string& id, float x, float y, float w, float h, bool round) { Navigation::artwork(gg, thumbs, thumbsWorker, id, frame, x, y, w, h, true, round); });
  };
  auto drawMusicHub = [&](gfx::Gfx& gg, float x, float y, float w, bool f) {
    const uint64_t tn = SDL_GetTicks(); const int day = musicDay();
    musicStats.roll(day);
    musichub::HubInfo hi; hi.lang = settings.lang; hi.now = tn; hi.t = tn / 1000.0;
    hi.streak = musicStats.liveStreak(day); hi.combo = musicStats.liveCombo(tn); hi.comboSongs = musicStats.liveComboSongs(tn);
    hi.chal = progress.active && progress.welcomed;
    if (hi.chal) { const int kind = progress.musicChalKind(); hi.chalTarget = prog::Progress::musicChalTarget(kind); hi.chalVal = std::min(progress.musicChalValue(), hi.chalTarget); hi.chalDone = progress.mDayDone; }
    hi.chalKind = hi.chal ? progress.musicChalKind() : 0;
    hi.mixIndex = (day + hub.mixShift) % 6;
    { const std::time_t tt = std::time(nullptr); const std::tm* lt = std::localtime(&tt); hi.mixHours = lt ? 24 - lt->tm_hour : 24; }
    const auto top = musicStats.top(5);
    if (!top.empty()) { const auto& sd = top[(size_t)(day + hub.mixShift) % top.size()]; hi.mixCover = sd.image.empty() ? sd.id : sd.image; }
    else if (!musicStats.liked.empty()) hi.mixCover = musicStats.liked.front().image;
    hi.weekLeft = musichub::weekDaysLeft(day);
    // el centro se esconde (con un fundido) mientras se recorren los estantes de abajo
    gfx::Shift fadeHub(gg, 0, -(1 - hub.open) * 30, hub.open * hub.open);
    if (hub.open > .02f) musichub::drawHub(gg, hub, hi, musicStats, x, y, w, f, hubCover(gg));
  };
#ifndef __XSDK__
  if (const char* s = std::getenv("XT_SCREEN")) {
    if (!std::strcmp(s, "search")) { screen = SEARCH; query = "flamengo 0x3 palmeiras"; recent = {"palmeiras 4x1 corinthians", "reações dos corintianos", "flamengo 0x3 palmeiras"}; }
    if (!std::strcmp(s, "rail")) { railFocus = true; }
    if (!std::strcmp(s, "chips")) { zone = 1; }
    if (!std::strcmp(s, "settings")) { screen = SETTINGS; }
    if (!std::strcmp(s, "login")) { screen = SETTINGS; loginPanel = true; }  // painel de login (sem pedir código)
    if (!std::strcmp(s, "progress")) { progressUI.show(); if (const char* tb = std::getenv("XT_PROG_TAB")) progressUI.setFlat(std::atoi(tb)); }  // XT_PROG_TAB: 0 Hoje, 1 Meu caminho, 2 Liga, 3 Global, 4 Top de amigos, 5-10 categorias, 11 Avatares, 12 Conquistas, 13 Meus amigos, 14 Convidar, 15 Outra Xbox
  }
  if (const char* text=std::getenv("XT_SEARCH_TEXT")) query=text;
  if (g.win) SDL_StartTextInput(g.win);
#endif
  uint64_t historyAt = 0; std::string historyVideo; bool historyStarted = false;
  auto recordLocal = [&]() {
    if(localRecording && !playing.id.empty() && !pl.live && !pl.playingAudio && pl.shownFrames>0 && pl.duration>0) {
      Video v=playing;if(v.title.empty())v.title=pl.title;if(v.channel.empty())v.channel=pl.media.channel;
      localUI.record(v,pl.position(),pl.duration,pl.state==player::ENDED);
    }
  };
  auto recordHistory = [&]() {
    recordLocal();
    if (!account.signedIn() || !consoleAccount->active() || historyVideo.empty() || !historyStarted) return;
    Job j{7, "/api/account/watched?id=" + historyVideo + "&pos=" + std::to_string(pl.position()) + "&progress=1", 0};
    control.add(j);
  };
  auto startVideo = [&](const Video& v, double t, bool fromRemote, std::string track = {}) {
    const bool pipStay = pip.on && v.id == playing.id;
    const bool miniStay = mmini.on && mmini.advance; mmini.advance = false;
    if (mmini.on && !miniStay) {
      // con el mini puesto la persona abrió otra cosa: si no es de la cola de música, la música se para
      mmini.on = false; LOG("musica mini: se abre %s", v.id.c_str());
      if (std::none_of(nav.queue.begin(), nav.queue.end(), [&](const NavItem& q) { return q.id == v.id; })) {
        nav.continuing = false; nav.radioFor.clear(); nav.resetNow(); nav.clearLocalQueue(); nav.musicSession = nav.musicNow = false;
      }
    }
    if (pip.on && !pipStay) { pip.on = false; LOG("miniatura: outro video, volta a tela cheia"); }
    const int playMode = pipStay ? pip.mode : settings.videoMode;
    bool localOpening=v.id!=playing.id || screen!=PLAYER;
    if(localOpening){recordLocal();localUI.checkpoint=SDL_GetTicks()+30000;}
    ++playerPositionRevision;
    offeredQualities.assign(1);
    qualityKnown=false;
    manualNoticeUntil=0;
    LOG("player: pedido %s inicio=%.3f anterior=%.3f modo=%d remoto=%d",v.id.c_str(),t,pl.position(),settings.videoMode,fromRemote);
    if (v.id != playing.id || screen != PLAYER) {
      sponsors.reset(); sponsorWorker.select(settings.sponsorBlock==sponsorblock::OFF ? "" : v.id,settings.sponsorCategories);
    }
    if (track.empty()) track=v.id==playing.id ? pl.audioSelection : settings.originalAudio ? "original" : std::string("lang:")+i18n::code(settings.lang);
    if (!fromRemote) phonePlaybackSerial = 0;
    if (historyVideo != v.id) { recordHistory(); historyVideo = v.id; historyStarted = false; historyAt = 0; }
    if (!fromRemote && nav.ownsQueue && !nav.localQueue) {
      nav.ownsQueue = nav.musicSession = nav.musicNow = false;
      navWorker.add({6, "/api/nav/transport?action=clear", ++nav.serial}, true);
    }
    if (v.id != playing.id || screen != PLAYER) {
      extras.select(v.id,i18n::code(settings.lang));
      commentsPrefetchAt = SDL_GetTicks() + 8000; commentsStage = 0;  // comentários pré-carregados depois que o vídeo assentar
    }
    if (v.id != playing.id) {
      nestSkip = false; likeState.clear(); upNext = Video{}; upNextList.clear(); nextView = NextView{};
      relatedList.clear(); channelList.clear(); channelFor.clear(); channelStamp = 0; channelLoading = false; playerUI.shelf = false;
      shortsFocus = 0;
      if (!nav.localQueue) {
        Job next{5, "/api/video/" + v.id + "/next", 0}; next.lang=settings.lang;
        next.native = !fromRemote && !account.signedIn(); control.add(next, true); nextPending = true;
      } else {
        nextPending = false;
        if (account.signedIn()) {  // cola local: sólo el estado del pulgar (la respuesta actualiza `likeState`)
          Job rating{5, "/api/video/" + v.id + "/next", 0}; rating.lang=settings.lang; control.add(rating, true);
        }
      }
    }
    if (v.id != playing.id) { captions = {}; captionIndex = -1; captionLines.clear(); captionVideo.clear(); captionLoader.cancel(); }
    if (v.id != playing.id) { audioTracks.clear(); trackLabels.clear(); selectedTrackLabel.clear(); playerUI.tracks=false; }
    if (v.shortForm && std::none_of(shortsQueue.begin(), shortsQueue.end(), [&](const Video& s) { return s.id == v.id; })) {
      // Fila do ↑ ↓ dos Shorts: os Shorts da lista de onde o Short foi aberto, na ordem dela.
      shortsQueue.clear();
      const Shelf* source = nullptr;
      if (screen == HOME || screen == SEARCH)
        for (const Shelf* s : {inResults ? &results : (const Shelf*)nullptr, cat >= 0 && cat < (int)cats.size() ? &cats[(size_t)cat] : (const Shelf*)nullptr})
          if (s && !source && std::any_of(s->feed.items.begin(), s->feed.items.end(), [&](const Video& i) { return i.id == v.id; })) source = s;
      if (source) { for (const auto& i : source->feed.items) if (i.shortForm) shortsQueue.push_back(i); }
      else if (screen == NAV && !nav.pages.empty() && std::any_of(nav.page().items.begin(), nav.page().items.end(), [&](const NavItem& i) { return i.id == v.id; }))
        for (const auto& i : nav.page().items) if (i.shortForm && i.type == "video") shortsQueue.push_back(i.video());
      if (shortsQueue.empty()) shortsQueue.push_back(v);
      shortsSrcStamp = source ? source->stamp : 0; shortsSeenSrc = source ? source->feed.items.size() : 0;
      shortsSrcDry = 0; shortsSrcAsked = false; shortsMoreStep = 0; shortsAskAt = 0; shortsMore = Shelf{}; shortsSeenMore = 0;
      LOG("shorts: fila %zu (%s)", shortsQueue.size(), source ? "inicio/busca" : shortsQueue.size() > 1 ? "pagina" : "so este");
    }
    nextAt = nextDeadline = 0; endedSent = false; ratePanel = sleepPanel = false; livePaused = false;
    playing = v; playerFromRemote = fromRemote;
    if(localOpening)localRecording=!account.signedIn();
    videoTex.ready = false;
    if (!miniStay) reportUI.open = phonePanel = loginPanel = logoutPanel = accountsPanel = false;
    pl.nestOffset = nestOffsetMs / 1000.0;
    if (screen != PLAYER) nav.musicNow = nav.musicSession;
    pl.audioOnly = nav.musicSession && nav.musicNow && !nav.videoMode;
    if (pl.audioOnly) { pl.speed=1; pl.loop=false; }
    if (pl.requestLanguage != i18n::code(settings.lang)) { pl.halt(); pl.requestLanguage=i18n::code(settings.lang); }
    DownloadEntry offline; bool fromDisk = downloads.complete(v.id, offline);
    pl.localVideo = fromDisk ? downloads.videoPath(v.id) : ""; pl.localAudio = fromDisk && !offline.muxed ? downloads.audioPath(v.id) : "";
    pl.localHeight = offline.height; pl.localFps = offline.fps; pl.localItag = offline.itag; pl.localDuration = offline.duration;
    pl.outputHeight = (int)g.extent.height;  // saída SD: o Automático para em 480p (player_h264.hpp)
    pl.start(srv, v.id, t, v.title, v.dur > 0 ? v.dur : fromDisk ? offline.duration : v.dur, quality, !fromDisk && nestOut && nestAvailable && !nestSkip,
             fromDisk || !fromRemote || !net::serverEnabled || phonePlaybackSerial != 0,false,playMode,track,v.members != yt::Membership::None);
    seekHold.cancel();
    if (pipStay) return;  // continua na miniatura, na tela onde a pessoa está
    if (miniStay) return;  // 6.5: la siguiente canción suena en el mini, en la pantalla donde está la persona
    if (mg.audio && screen != PLAYER) return;  // 7.1: vista previa de Descubrir / Adivina: suena sin salir del juego
    if (screen != PLAYER) { backTo = screen; nav.musicNow = nav.musicSession; }
    screen = PLAYER; playerUI.reset(SDL_GetTicks());
  };
  auto requestVideo = [&](const Video& v,double t=0) {
    bool localPage=(screen==NAV && !nav.pages.empty() && (nav.page().kind=="local_later" || nav.page().kind=="local_history")) ||
        (screen==HOME && !inResults && (cats[cat].kind=="local_later" || cats[cat].kind=="local_history"));
    double pos=(!account.signedIn() || localPage)?localUI.library.position(v.id):0;
    if(pos>0){localUI.pending=v;if(localUI.pending.title.empty())if(const auto* e=local::Library::find(localUI.library.history,v.id))localUI.pending.title=e->title;localUI.resumeAt=pos;localUI.selected=0;localUI.resume=true;}
    else startVideo(v,t,false);
  };
  if(localUI.corrupt){toast=tr(K::LocalCorrupt);toastUntil=SDL_GetTicks()+7000;LOG("local: unreadable file; original retained until explicit change");}
  auto openQuality = [&]() {
    playerUI.panel=PlayerUI::QUALITY;playerUI.panelSel=offeredQualities.index(settings.videoMode);playerUI.touch(SDL_GetTicks());
    qualityHelpLines=gfx::wrap(g,ui::F_SMALL,tr(K::ManualQualityHelp),648,2);
  };
  auto sponsorSeek = [&](sponsorblock::Action action) {
    bool paused=pl.paused;
    LOG("SponsorBlock: %s %.3f -> %.3f",action.kind==sponsorblock::Action::UNDO ? "undo" : "skip",pl.position(),action.target);
    startVideo(playing,action.target,playerFromRemote); pl.setPaused(paused);
  };
  auto stopVideo = [&]() {
    seekHold.cancel();
    recordHistory(); localRecording=false; historyVideo.clear(); historyStarted = false;
    extras.select("",i18n::code(settings.lang));
    sponsors.reset(); sponsorWorker.select("");
    if (nav.localQueue) { nav.clearLocalQueue(); nav.musicSession = nav.musicNow = false; }
    if (nav.ownsQueue && pl.state != player::ENDED) {
      nav.ownsQueue = nav.musicSession = nav.musicNow = false; nav.busy = false; nav.cancelQueue = true;
      nav.action(navWorker, "/api/nav/transport?action=stop");
    }
    pl.halt();
    if (videoTex.set) { gfx::videoDestroy(g, videoTex); videoTex = {}; }
    ratePanel = sleepPanel = false; playerUI.panel = PlayerUI::NONE; playerUI.options = false; nextAt = 0;
    screen = backTo == PLAYER ? HOME : backTo; };
  // Live pausada não continua de onde parou: o ffmpeg do servidor para junto, e a janela de algumas lives no YouTube
  // tem só 30 s. Continuar abre de novo perto do ao vivo.
  // Con un vídeo a la vista (completo o en ventana) el teléfono entra y sale sin avisos, sonido ni vibración.
  auto viewing = [&]() { return screen == PLAYER || pip.on || mmini.on; };
  auto resumeLive = [&]() { livePaused = false; startVideo(playing, 0, playerFromRemote); };
  auto shortsIndex = [&]() { for (size_t i = 0; i < shortsQueue.size(); ++i) if (shortsQueue[i].id == playing.id) return (int)i; return -1; };
  // Fim da fila: entram os Shorts relacionados ao que está tocando (o ↓ não para no último da lista de origem).
  auto shortsExtend = [&]() {
    size_t before = shortsQueue.size();
    for (const auto* list : {&upNextList, &relatedList}) for (const auto& r : *list)
      if (r.shortForm && std::none_of(shortsQueue.begin(), shortsQueue.end(), [&](const Video& s) { return s.id == r.id; })) shortsQueue.push_back(r);
    if (shortsQueue.size() != before) LOG("shorts: fila %zu (+%zu relacionados)", shortsQueue.size(), shortsQueue.size() - before);
  };
  auto shortsHas = [&](const std::string& id) { return std::any_of(shortsQueue.begin(), shortsQueue.end(), [&](const Video& s) { return s.id == id; }); };
  auto shortsAbsorb = [&](const Feed& f, size_t& seen) {
    size_t added = 0; if (seen > f.items.size()) seen = 0;
    for (size_t i = seen; i < f.items.size(); ++i) if (f.items[i].shortForm && !f.items[i].id.empty() && !shortsHas(f.items[i].id)) { shortsQueue.push_back(f.items[i]); ++added; }
    seen = f.items.size(); return added;
  };
  auto shortsSource = [&]() -> Shelf* {
    if (!shortsSrcStamp) return nullptr;
    if (results.stamp == shortsSrcStamp) return inResults ? &results : nullptr;  // fuera de la búsqueda sus páginas ya no llegan
    for (auto& c : cats) if (c.stamp == shortsSrcStamp) return &c;
    return nullptr;
  };
  // Mantiene al menos 3 Shorts por delante del que suena (llamado cada cuadro con un Short en pantalla).
  auto shortsTopUp = [&](uint64_t now) {
    const int at = shortsIndex(); if (at < 0) return;
    Shelf* src = shortsSource();
    if (src && !src->feed.loadingMore && !src->feed.loading) {
      const size_t got = shortsAbsorb(src->feed, shortsSeenSrc);
      if (shortsSrcAsked) { shortsSrcAsked = false; shortsSrcDry = got ? 0 : shortsSrcDry + 1; if (got) LOG("shorts: +%zu de la fila de origen (%zu)", got, shortsQueue.size()); }
    }
    if (shortsMore.stamp && !shortsMore.feed.loading && !shortsMore.feed.loadingMore) {
      if (const size_t got = shortsAbsorb(shortsMore.feed, shortsSeenMore)) LOG("shorts: +%zu parecidos (%zu)", got, shortsQueue.size());
    }
    if ((int)shortsQueue.size() - 1 - at >= 3 || now - shortsAskAt < 2500) return;
    if (src && (src->feed.loading || src->feed.loadingMore)) return;
    if (shortsMore.feed.loading || shortsMore.feed.loadingMore) return;
    shortsAskAt = now;
    if (src && src->feed.more && shortsSrcDry < 2) {  // 1) la página siguiente de la fila de origen (la fila del Inicio también crece)
      src->feed.loadingMore = true; shortsSrcAsked = true;
      requestFeed(*src, src == &results ? 1 : !cats.empty() && src == &cats[0] ? 0 : 3, false, (int)src->feed.items.size(), true);
      LOG("shorts: pidiendo pagina %zu de la fila de origen", src->feed.items.size() / 24 + 1);
      return;
    }
    // 2) Shorts parecidos: primero por el título del que suena, después "#shorts" en general; con página siguiente mientras haya
    if (shortsMore.stamp && shortsMore.feed.more && shortsMore.feed.items.size() < 240) {
      shortsMore.feed.loadingMore = true; requestFeed(shortsMore, 1, false, (int)shortsMore.feed.items.size(), true); return;
    }
    if (shortsMoreStep >= 20) return;
    std::string q;
    if (shortsMoreStep % 2 == 0 && !playing.title.empty()) {  // alterna: tema del Short que suena / "#shorts"
      int words = 0; std::string w;
      for (size_t i = 0; i <= playing.title.size() && words < 3; ++i) {
        const char c = i < playing.title.size() ? playing.title[i] : ' ';
        if (c == ' ' || c == '#' || c == '|' || c == '-' || c == ',' || c == '.' || c == '!' || c == '?') { if (w.size() > 2) { q += (q.empty() ? "" : " ") + w; ++words; } w.clear(); }
        else w += c;
      }
    }
    if (q.empty() && !playing.channel.empty() && shortsMoreStep % 2 == 0) q = playing.channel;
    q = q.empty() ? std::string("#shorts") : q + " #shorts";
    ++shortsMoreStep;
    shortsMore.kind = "search"; shortsMore.query = q; shortsSeenMore = 0;
    requestFeed(shortsMore, 1, false, 0, true);
    LOG("shorts: buscando parecidos \"%s\"", q.c_str());
  };
  auto shortsStep = [&](int direction) {
    int at = shortsIndex(), to = at + direction;
    if (at >= 0 && to >= (int)shortsQueue.size()) shortsExtend();
    if (at >= 0 && to >= (int)shortsQueue.size()) {  // todavía cargando: aviso corto en vez de repetir
      shortsTopUp(SDL_GetTicks() + 10000); toast = tr(K::ShortsLoading); toastUntil = SDL_GetTicks() + 2000; uiSound.play(uisound::BUMP); return;
    }
    if (at >= 0 && to >= 0 && to < (int)shortsQueue.size()) {
      Video v = shortsQueue[(size_t)to]; shortsFocus = 0; shortOpenedAt = SDL_GetTicks();
      LOG("shorts: %s %d/%zu", direction > 0 ? "seguinte" : "anterior", to + 1, shortsQueue.size());
      uiSound.play(uisound::MOVE); startVideo(v, 0, false);
    } else uiSound.play(uisound::BUMP);
  };
  // O Short acabou: vai para o seguinte da fila; no último, repete (como o Short no celular).
  auto shortsEnded = [&]() {
    uint64_t now = SDL_GetTicks();
    if (shortOpenedAt && now - shortOpenedAt < 1000) return;  // Short curtíssimo: espera 1 s para não virar laço de pedidos
    shortOpenedAt = now;
    int at = shortsIndex();
    if (at >= 0 && at + 1 >= (int)shortsQueue.size()) shortsExtend();
    if (at >= 0 && at + 1 < (int)shortsQueue.size()) { Video v = shortsQueue[(size_t)at + 1]; shortsFocus = 0; startVideo(v, 0, false); }
    else { LOG("shorts: fim da fila, repetindo %s", playing.id.c_str()); startVideo(playing, 0, false); }
  };

  auto railPage = [&]() {
    if (progressUI.open && screen == HOME) return 6;
    if (screen == NAV && !nav.pages.empty()) {
      const auto& root = nav.pages.front();
      return root.music ? 4 : root.kind == "subscriptions" ? 2 : root.kind == "library" ? 3 : root.kind == "search" ? 1 : 0;
    }
    if (screen == PLAYER && nav.musicNow) return 4;  // el riel aparece en Reproduciendo ahora, con Música marcada
    return screen == SETTINGS ? 7 : screen == SEARCH || inResults ? 1 : 0;
  };
  // Salir de la Música: para la cola y cierra Reproduciendo ahora (B, o A en un ítem del riel)
  auto leaveMusic = [&]() {
    const bool pendingRadio = nav.continuing;  // también cancela la radio de continuación que aún no llegó
    nav.continuing = false; nav.radioFor.clear(); nav.resetNow();
    if (nav.localQueue) { if (pendingRadio) nav.cancelQueue = true; stopVideo(); }
    else {
      nav.ownsQueue = nav.musicSession = nav.musicNow = false; nav.busy = false; nav.cancelQueue = true;
      nav.action(navWorker, "/api/nav/transport?action=stop"); stopVideo();
    }
  };
  // 6.5: sair da música deixando-a tocar no mini reproductor (só a cola local, em modo Canción e tocando)
  auto musicMiniCan = [&]() {
    return settings.musicMini > 0 && nav.localQueue && nav.musicSession && !nav.videoMode && !playing.id.empty() && !shutdownAt &&
           pl.state != player::IDLE && pl.state != player::ENDED && pl.state != player::FAILED;
  };
  auto musicMiniEnter = [&]() {
    mmini.on = true; mmini.at = SDL_GetTicks(); kara.open = false; party.panel = false; nav.moving = false;
    screen = backTo == PLAYER ? HOME : backTo;
    LOG("musica mini: %s en segundo plano (estilo %d)", playing.id.c_str(), settings.musicMini);
  };
  // ---- 7.1: centro de la Música (juegos con vista previa, mezcla del día, Radio sin fin) ----
  auto gameStop = [&]() {
    if (!mg.audio) return;
    mg.audio = false;
    const Screen keep = screen; const bool rf = railFocus; stopVideo(); screen = keep; railFocus = rf;
    nav.musicSession = nav.musicNow = false;
  };
  auto gamePlay = [&](const musichub::Song& s) {
    if (mmini.on) { const Screen keep = screen; const bool rf = railFocus; mmini.on = false; leaveMusic(); screen = keep; railFocus = rf; }
    nav.musicSession = nav.musicNow = true; nav.videoMode = false; mg.audio = true; mg.played = 0;
    Video v; v.id = s.id; v.title = s.title; v.channel = s.artist;
    LOG("musica juego: vista previa %s", s.id.c_str());
    startVideo(v, 40, false);  // el estribillo suele estar más adelante que el comienzo
  };
  auto startRadio = [&](const std::string& id, const std::string& title) {
    gameStop(); mg.mode = musichub::NONE;
    if (mmini.on) { const Screen keep = screen; const bool rf = railFocus; mmini.on = false; leaveMusic(); screen = keep; railFocus = rf; }
    phonePlaybackSerial = 0; nav.queueStart = id; nav.cancelQueue = false; nav.musicSession = true; nav.musicNow = false; nav.queueTitle = title;
    nav.action(navWorker, "/api/nav/play?kind=radio&id=" + net::urlEncode(id) + "&lang=" + i18n::code(settings.lang));
    LOG("musica hub: radio de %s (%s)", id.c_str(), title.c_str());
  };
  auto playList = [&](const std::vector<musichub::Song>& list, const std::string& title) {
    gameStop(); mg.mode = musichub::NONE;
    if (list.empty()) return;
    if (mmini.on) { const Screen keep = screen; const bool rf = railFocus; mmini.on = false; leaveMusic(); screen = keep; railFocus = rf; }
    nav.resetNow(); nav.videoMode = false; nav.queue.clear();
    for (const auto& s : list) { NavItem it; it.type = "video"; it.id = s.id; it.title = s.title; it.channel = s.artist; it.image = s.image; nav.queue.push_back(it); }
    nav.nowId.clear(); nav.ownsQueue = true; nav.localQueue = true; nav.queueIndex = 0; nav.queueSel = 0; nav.continuing = false; nav.cancelQueue = false;
    nav.musicSession = true; nav.musicNow = false; nav.queueTitle = title; phonePlaybackSerial = 0;
    startVideo(nav.queue[0].video(), 0, false);
  };
  // Canciones para los juegos: las del Inicio de la Música abierto, más (si se pide) las escuchadas y las favoritas.
  auto hubPool = [&](bool heard, bool unheard) {
    std::vector<musichub::Song> pool; std::set<std::string> seen, skip;
    if (!unheard) for (const auto& s : musicStats.songs) skip.insert(s.id);
    if (!unheard) for (const auto& s : musicStats.liked) skip.insert(s.id);
    auto add = [&](const musichub::Song& s) { if (s.id.size() == 11 && !s.title.empty() && !skip.count(s.id) && seen.insert(s.id).second) pool.push_back(s); };
    for (const auto& pg : nav.pages)
      if (pg.music) for (const auto& it : pg.items)
        if (it.type == "video" && !it.shortForm) add({it.id, it.title, musicfun::cleanArtist(it.channel.empty() ? it.byline : it.channel), it.image, 0});
    if (heard) { for (const auto& s : musicStats.songs) add(s); for (const auto& s : musicStats.liked) add(s); }
    std::mt19937 rng((unsigned)SDL_GetTicks()); std::shuffle(pool.begin(), pool.end(), rng);
    return pool;
  };
  auto mixSeed = [&]() -> musichub::Song {
    const auto top = musicStats.top(3);
    if (!top.empty()) return top[(size_t)musicDay() % top.size()];
    if (!musicStats.liked.empty()) return musicStats.liked.front();
    auto pool = hubPool(true, true); return pool.empty() ? musichub::Song{} : pool.front();
  };
  auto quizRound = [&]() {
    mg.answerAt = 0; mg.picked4 = -1; mg.gained = 0; mg.timeUp = false; mg.sel = 0; mg.played = 0;
    if (mg.pool.size() < 4) { gameStop(); return; }
    std::mt19937 rng((unsigned)SDL_GetTicks() * 2654435761u);
    const musichub::Song right = mg.pool[mg.idx++ % mg.pool.size()];
    std::vector<musichub::Song> opts{right};
    for (int tries = 0; opts.size() < 4 && tries < 400; ++tries) {
      const auto& c = mg.pool[rng() % mg.pool.size()];
      if (std::none_of(opts.begin(), opts.end(), [&](const musichub::Song& o) { return o.id == c.id || o.title == c.title; })) opts.push_back(c);
    }
    std::shuffle(opts.begin(), opts.end(), rng);
    mg.opts = opts; mg.right = 0;
    for (size_t i = 0; i < opts.size(); ++i) if (opts[i].id == right.id) mg.right = (int)i;
    gamePlay(right);
  };
  auto musicXp = [&](int want, int day) { return settings.progressOn ? musicStats.grant(want, day) : 0; };
  // 7.1.5: retos de la semana: da la EXP de cada reto completo y abre el cofre (pegatina dorada) al completar los 4
  auto weeklyCheck = [&]() {
    if (!settings.progressOn) return;  // los retos esperan a que el progreso vuelva
    const int got = musicStats.claim();
    if (!got) return;
    static const K names[4] = {K::MusicW0, K::MusicW1, K::MusicW2, K::MusicW3};
    for (int i = 0; i < 4; ++i) if ((got >> i) & 1) {
      progress.add(musichub::Stats::WEEK_XP[i], prog::R_MUSIC, 15);
      char b[160]; std::snprintf(b, sizeof b, tr(names[i]), musichub::Stats::WEEK_GOAL[i]);
      toast = std::string(tr(K::MusicWeeklyDone)) + b; toastUntil = SDL_GetTicks() + 4000;
    }
    if (got & 16) { progress.add(musichub::Stats::CHEST_XP, prog::R_MUSIC, 16); toast = tr(K::MusicWeeklyOpen); toastUntil = SDL_GetTicks() + 5000; }
    uiSound.play(uisound::UPD_READY); musicStats.save();
    LOG("musica retos: premio %d (%d de 4)", got, musicStats.weekDone());
  };
  auto quizAnswer = [&](int pick) {
    if (mg.answerAt) return;
    mg.answerAt = SDL_GetTicks(); mg.picked4 = pick; mg.timeUp = pick < 0;
    if (pick == mg.right) {
      ++mg.streak; musicStats.best = std::max(musicStats.best, mg.streak); musicStats.dirty = true;
      musicStats.roll(musicDay()); ++musicStats.wQuiz; weeklyCheck();
      mg.gained = musicXp(std::min(5 * mg.streak, 25), musicDay()); progress.add(mg.gained, prog::R_MUSIC, 12);
      uiSound.play(uisound::UPD_READY, 1 + .05f * std::min(mg.streak, 6));
    } else { mg.streak = 0; mg.shakeAt = mg.answerAt; uiSound.play(uisound::BUMP); }
    LOG("musica adivina: %s (racha %d)", pick == mg.right ? "acierto" : "fallo", mg.streak);
  };
  auto discoverNext = [&](bool like) {
    if (mg.done || mg.idx >= mg.pool.size()) return;
    const uint64_t t = SDL_GetTicks();
    const auto s = mg.pool[mg.idx];
    mg.fly = s; mg.flyDir = like ? 1 : -1; mg.flyAt = t;
    if (like) { ++mg.likes; mg.picked.push_back(s); mg.likeAt = t; musicStats.like(s); uiSound.play(uisound::SELECT, 1 + .08f * mg.likes); }
    else uiSound.play(uisound::MOVE);
    ++mg.idx;
    if (mg.likes >= musichub::LIKES_GOAL || mg.idx >= mg.pool.size()) {
      gameStop();
      if (!mg.picked.empty()) {
        mg.done = true; mg.flyAt = t;
        const int day = musicDay();
        if (mg.likes >= musichub::LIKES_GOAL && musicStats.discoverDay != day) { musicStats.discoverDay = day; mg.doneXp = musicXp(30, day); progress.add(mg.doneXp, prog::R_MUSIC, 11); }
        uiSound.play(uisound::UPD_READY);
      }
      musicStats.save();
      return;
    }
    mg.cardAt = t; gamePlay(mg.pool[mg.idx]);
  };
  auto hubAction = [&](int what, int arg) {  // what: 0 mezcla, 1 Descubrir, 2 Adivina, 3 Radio sin fin, 4 canción del Top 5, 5 artista del Álbum, 6 panel Top 5 y Álbum
    static const K mixes[6] = {K::MusicMix0, K::MusicMix1, K::MusicMix2, K::MusicMix3, K::MusicMix4, K::MusicMix5};
    const uint64_t t = SDL_GetTicks(); const int day = musicDay();
    const bool keepEndless = mg.endless; const int keepMs = mg.endlessMs;
    auto fresh = [&](int mode) { gameStop(); mg = musichub::Game{}; mg.endless = keepEndless; mg.endlessMs = keepMs; mg.mode = mode; mg.at = mg.cardAt = t; };
    auto noSongs = [&]() { toast = tr(K::MusicNoSongs); toastUntil = t + 3500; uiSound.play(uisound::BUMP); };
    musicStats.roll(day);
    if (what == 0) {
      const auto top = musicStats.top(5);
      musichub::Song seed = !top.empty() ? top[(size_t)(day + hub.mixShift) % top.size()] : mixSeed();
      if (seed.id.empty()) return noSongs();
      startRadio(seed.id, std::string(tr(K::MusicMixToday)) + ": " + tr(mixes[(day + hub.mixShift) % 6]));
    } else if (what == 1) {
      fresh(musichub::DISCOVER); mg.pool = hubPool(false, false);
      if (mg.pool.size() < 3) mg.pool = hubPool(true, true);  // ya escuchó todo lo de la portada: repite con lo suyo
      if (mg.pool.size() > 30) mg.pool.resize(30);
      if (!mg.pool.empty()) gamePlay(mg.pool[0]);
    } else if (what == 2) {
      auto pool = hubPool(true, true);
      if (pool.size() < 4) return noSongs();
      fresh(musichub::QUIZ); mg.pool = std::move(pool); quizRound();
    } else if (what == 3 || what == 5) {
      const auto al = musicStats.album();
      const size_t k = what == 5 ? (size_t)arg : 0;
      const auto seed = k < al.size() && !al[k].second.songId.empty() ? musichub::Song{al[k].second.songId, "", al[k].second.name, "", 0} : mixSeed();
      if (seed.id.empty() || (what == 5 && k >= al.size())) return noSongs();
      startRadio(seed.id, std::string(tr(K::MusicRadio)) + (seed.artist.empty() ? "" : ": " + seed.artist));
      mg.endless = true; mg.endlessMs = 0;
    } else if (what == 6) {  // panel Top 5 y Álbum
      fresh(musichub::BOARD); hub.col = 0; hub.topSel = 0; hub.albumSel = 0; hub.boardRing.x = -1;
    } else if (what == 7) {  // 7.1.5: retos de la semana
      fresh(musichub::WEEKLY); hub.col = 0; hub.boardRing.x = -1;
    } else if (what == 4) {
      const auto top = musicStats.top(5);
      if ((size_t)arg >= top.size()) return noSongs();
      startRadio(top[(size_t)arg].id, std::string(tr(K::MusicMixOf)) + " " + top[(size_t)arg].title);
    }
    uiSound.play(uisound::SELECT);
    LOG("musica hub: accion %d (%d)", what, arg);
  };
  // Mando dentro del centro de la Música. Devuelve -1/1 cuando el foco sale por arriba/abajo.
  // 16:9: la mezcla y los cuatro accesos van en una fila (izquierda/derecha); 4:3 o texto grande: los accesos van debajo.
  auto hubInput = [&](bool l, bool r, bool u, bool d, bool a, bool x) -> int {
    const uint64_t t = SDL_GetTicks();
    auto move = [&](int& v, int nv, int n) { if (nv >= 0 && nv < n) { v = nv; uiSound.play(uisound::MOVE, 1 + v * .04f); return true; } return false; };
    auto bump = [&]() { hub.bumpAt = t; uiSound.play(uisound::BUMP); };
    const bool stacked = musichub::bandLayout(g).stacked;
    if (musichub::simple && hub.row == 2) hub.row = stacked ? 1 : 0;
    if (musichub::simple && d && (hub.row == 1 || !stacked)) return 1;  // 8.0.1: sin franja de retos se sale directo
    if (hub.row == 2) {  // 7.1.5: franja de retos de la semana, debajo de todo el centro
      if (u) { hub.row = stacked ? 1 : 0; uiSound.play(uisound::MOVE); }
      if (d) return 1;
      if (l || r) bump();
      if (a) hubAction(7, 0);
    } else if (hub.row == 0) {
      if (u) return -1;
      if (d) { hub.row = stacked ? 1 : 2; uiSound.play(uisound::MOVE); }
      if (r) { if (stacked) bump(); else { hub.row = 1; hub.game = 0; uiSound.play(uisound::MOVE); } }
      if (l) bump();
      if (a) hubAction(0, 0);
      if (x) { ++hub.mixShift; uiSound.play(uisound::SELECT); }
    } else {
      if (u) { if (stacked) { hub.row = 0; uiSound.play(uisound::MOVE); } else return -1; }
      if (d) { hub.row = 2; uiSound.play(uisound::MOVE); }
      if (l && !move(hub.game, hub.game - 1, 4)) { if (stacked) bump(); else { hub.row = 0; uiSound.play(uisound::MOVE); } }
      if (r && !move(hub.game, hub.game + 1, 4)) bump();
      if (a) hubAction(hub.game == 3 ? 6 : 1 + hub.game, 0);
    }
    return 0;
  };
  // Panel Top 5 y Álbum
  auto boardInput = [&](bool l, bool r, bool u, bool d, bool a) {
    const uint64_t t = SDL_GetTicks();
    auto move = [&](int& v, int nv, int n) { if (nv >= 0 && nv < n) { v = nv; uiSound.play(uisound::MOVE, 1 + v * .04f); return true; } return false; };
    auto bump = [&]() { hub.bumpAt = t; uiSound.play(uisound::BUMP); };
    const int topN = (int)musicStats.top(5).size(), albN = musichub::ALBUM_SLOTS;
    if (hub.col == 0) {
      if (u && !move(hub.topSel, hub.topSel - 1, topN)) bump();
      if (d && !move(hub.topSel, hub.topSel + 1, topN)) bump();
      if (r) { hub.col = 1; hub.albumSel = 0; uiSound.play(uisound::MOVE); }
      if (l) bump();
      if (a) { if (topN) hubAction(4, hub.topSel); else bump(); }
    } else {
      if (u && !move(hub.albumSel, hub.albumSel - 4, albN)) bump();
      if (d && !move(hub.albumSel, hub.albumSel + 4, albN)) bump();
      if (l) { if (hub.albumSel % 4 == 0) { hub.col = 0; uiSound.play(uisound::MOVE); } else move(hub.albumSel, hub.albumSel - 1, albN); }
      if (r && (hub.albumSel % 4 == 3 || !move(hub.albumSel, hub.albumSel + 1, albN))) bump();
      if (a) { if (hub.albumSel < (int)musicStats.album().size()) hubAction(5, hub.albumSel); else bump(); }
    }
    hub.topSel = std::clamp(hub.topSel, 0, std::max(0, topN - 1));
  };
  // Retos de la semana: arriba/abajo eligen el reto, A lleva a hacerlo.
  auto weeklyInput = [&](bool u, bool d, bool a) {
    const uint64_t t = SDL_GetTicks();
    if ((u && hub.col == 0) || (d && hub.col == 3)) { hub.bumpAt = t; uiSound.play(uisound::BUMP); }
    else if (u || d) { hub.col += d ? 1 : -1; uiSound.play(uisound::MOVE, 1 + hub.col * .04f); }
    if (!a) return;
    if (hub.col == 2) { hubAction(2, 0); return; }  // Adivina la canción
    mg.mode = musichub::NONE;
    if (hub.col == 1) { nav.open(navWorker, settings.lang, "chip", std::string("FEmusic_moods_and_genres||") + tr(K::MusicMoodsGenres), "", true); nav.refreshLocal(g, settings.lang); uiSound.play(uisound::SELECT); }
    else hubAction(0, 0);  // canciones y días: tu mezcla de hoy
  };
  auto openNav = [&](const std::string& kind, const std::string& id = "", const std::string& q = "", bool music = false, yt::search::Filters filters = {}) {
    if (screen != NAV) { navReturn = screen == SEARCH ? searchBack : screen; navReturnRail = railFocus; nav.pages.clear(); }
    nav.signedIn=account.signedIn();
    nav.open(navWorker, settings.lang, kind, id, q, music, filters);
    nav.refreshLocal(g,settings.lang); screen = NAV; railFocus = false;
    if (kind == "chip") {  // 7.1.5: reto "abre ánimos o géneros": cuenta cada ánimo/género distinto (por su nombre)
      const bool mood = id.rfind("FEmusic_moods_and_genres_category|", 0) == 0 || id.rfind("FEmusic_home|", 0) == 0;
      const auto bar = id.rfind('|');
      LOG("musica retos: chip %.40s (%s)", id.c_str(), mood ? "animo" : "otro");
      if (mood && bar != std::string::npos) {
        std::string key = id.substr(bar + 1); for (auto& c : key) c = (char)std::tolower((unsigned char)c);
        musicStats.explore(key, musicDay()); weeklyCheck(); musicStats.save();
      }
    }
  };
  auto openChannelForVideo = [&](const std::string& id) {
    if (screen != NAV) { navReturn = screen; navReturnRail = railFocus; nav.pages.clear(); }
    nav.channelFromVideo(navWorker, settings.lang, id); screen = NAV; railFocus = false;
  };
  // "Ir para o canal" do player: fecha o vídeo e abre o canal; sem o UC... do canal, descobre pelo vídeo
  auto openPlayerChannel = [&](const std::string& channelId, const std::string& videoId) {
    stopVideo();
    if (!channelId.empty()) openNav("channel", channelId); else openChannelForVideo(videoId);
  };
  auto navBack = [&]() {
    if (!nav.pages.empty()) nav.pages.pop_back();
    if (nav.pages.empty()) { screen = navReturn; if (screen == SEARCH || screen == PLAYER) screen = HOME; railFocus = screen == HOME && navReturnRail; }
    else {screen = NAV;nav.localRevision=0;nav.refreshLocal(g,settings.lang);}
  };
  auto openSearch = [&]() {
    if (screen==NAV && nav.page().kind=="search") searchUI.filters=nav.page().filters;
    searchBack = screen; searchMusic = screen == NAV && nav.page().music;
    screen = SEARCH; searchUI.resetFocus(); railFocus = false;
  };
  auto doSearch = [&](std::string q) {
    if (q.empty()) return;
    progress.step(prog::STEP_SEARCH);
    query = q; recent.erase(std::remove(recent.begin(), recent.end(), q), recent.end()); recent.insert(recent.begin(), q);
    if (recent.size() > 6) recent.pop_back();
    if (screen == SEARCH) screen = searchBack;
    openNav(searchMusic ? "music_search" : "search", "", q, searchMusic, searchMusic ? yt::search::Filters{} : searchUI.filters);
  };
  // 6.5.2: com o mini de música tocando, a sessão continua (senão Início/Suscripciones/Biblioteca/Música o fechavam)
  auto goHome = [&]() { nav.pages.clear(); if (!mmini.on) nav.musicSession = false; inResults = false; zone = 0; scroll = 0; railFocus = false; screen = HOME; };
  uint64_t musicTokenRevision = ~uint64_t(0);
  bool musicAccountActive = false;
  std::string musicAccess;
  auto syncMusicToken = [&]() {
    auto revision = consoleAccount->tokenRevision(); bool active = consoleAccount->active();
    if (revision == musicTokenRevision && active == musicAccountActive) return;
    musicTokenRevision = revision; musicAccountActive = active;
    auto access = active ? consoleAccount->accessToken() : std::string{};
    if (access == musicAccess) return;
    musicAccess = std::move(access); navWorker.setMusicToken(musicAccess);
    nav.busy = false; nav.actionStamp = ++nav.serial; nav.cancelQueue = false;
    if (!nav.pages.empty()) {
      auto page = nav.page(); nav.pages.clear();
      nav.open(navWorker, settings.lang, page.kind, page.id, page.query, page.music, page.filters);
    }
  };
  // Foto da conta do YouTube: no canto da Home e, com o marco animado do nível, nas telas do Progresso.
  progressUI.hasPhoto = [&]() { return account.signedIn() && !account.avatar.empty() && thumbs.get(thumbsWorker, account.avatar, frame) != nullptr; };
  progressUI.drawPhoto = [&](gfx::Gfx& gg, float cx, float cy, float r, float a) {
    if (const auto* slot = thumbs.get(thumbsWorker, account.avatar, frame))
      gfx::image(gg, slot->tex, cx - r, cy - r, 2 * r, 2 * r, r, {1, 1, 1, a}, (float)thumbs.height / thumbs.width);
  };
  progressUI.drawThumb = [&](gfx::Gfx& gg, const std::string& id, float x, float y, float w, float h, float a) {
    const auto* slot = thumbs.get(thumbsWorker, id, frame); if (!slot) return false;
    gfx::image(gg, slot->tex, x, y, w, h, 10, {1, 1, 1, a}); return true;
  };
  auto accountPhoto = [&]() {
    if (!account.signedIn() || account.avatar.empty() || !progressUI.hasPhoto()) return;
    const int lv = progress.active ? progress.level() : 1;
    progressUI.avatar(g, ui::W - 52, 46, 19, lv, progress.active || progress.looks ? progress.frame : 0, true, SDL_GetTicks() / 1000.0, 1, [] {});
  };
  if (const char* pv = std::getenv("XT_PLAY")) { Video v; v.id = pv; v.shortForm = std::getenv("XT_PLAY_SHORT") != nullptr; requestVideo(v); }
#ifndef __XSDK__
  if (const char* q = std::getenv("XT_QUERY")) doSearch(q);
#endif
#ifndef __XSDK__
  if (const char* kind = std::getenv("XT_NAV")) {
    const char* id = std::getenv("XT_NAV_ID"), *q = std::getenv("XT_NAV_QUERY");
    openNav(kind, id ? id : "", q ? q : "", std::getenv("XT_MUSIC") != nullptr);
  }
#endif
  // autoplay.txt ao lado do .xex ("<id> [segundos]"): abre direto no player, para testar no console sem controle
  if (FILE* f = std::fopen((assets + "autoplay.txt").c_str(), "r")) {
    char id[32] = {0}; double t0 = 0;
    if (std::fscanf(f, "%31s %lf", id, &t0) >= 1) { Video v; v.id = id; LOG("autoplay %s em %.0f s", id, t0); startVideo(v, t0, false); }
    std::fclose(f);
  }

  Screen loggedScreen = HOME;
#ifdef TUBE360_F33_BENCH
  f33::PlaybackProbe f33Playback(assets,SDL_GetTicks());
#endif
#ifdef TUBE360_F40_BENCH
  f40::PlaybackProbe f40Playback(assets,SDL_GetTicks());
#endif
  const char* screenNames[] = {"Home", "Busca", "Player", "Ajustes", "Navegacao"};
#ifndef __XSDK__
  searchbench::Frames searchFrames;
#endif
  boot_event("begin","app.first-frame","enter render loop; no disk logging each frame after ready");
#ifdef __XSDK__
  uint64_t guideOpenAt=0,guideBeat=0;
  GuideWatch guideWatch;  // do Tube360 0.4.1 (Pedro Henrique Quadro)
  // No display do kernel (SD/entrelaçado) o Guide abre sem aparecer; ninguém conferiu no console se o aviso chega nesse modo.
  if (tube360_display_kernel) boot_event("info","guide.unknown","kernel display: the Guide is not visible in this mode");
#endif
  while (!quit) {
#ifndef __XSDK__
    searchFrames.tick(screen==SEARCH);
#endif
    // Configurações → Fotogramas por segundo: espera até o prazo do próximo quadro (30 = um a cada dois retraços
    // de 60 Hz; 45 alterna um e dois). Prazo fixo, não "dormir o que sobrou": o ritmo não deriva. Atrasou mais de
    // um quadro (carga, vídeo)? Recomeça do agora, sem tentar recuperar com quadros seguidos.
    if (settings.fps < 60) {
      static uint64_t nextFrameNs = 0;
      const uint64_t interval = 1000000000ULL / uint64_t(std::clamp(settings.fps, 30, 60)), at = SDL_GetTicksNS();
      if (nextFrameNs > at && nextFrameNs - at <= interval) SDL_Delay(uint32_t((nextFrameNs - at + 500000) / 1000000));
      const uint64_t after = SDL_GetTicksNS();
      nextFrameNs = nextFrameNs + interval > after && nextFrameNs + interval - after <= interval ? nextFrameNs + interval : after + interval;
    }
    uint64_t now = SDL_GetTicks();
    {
      static uint64_t lastFrameNs = SDL_GetTicksNS();
      uint64_t frameNs = SDL_GetTicksNS(); ui::frameStartNs = frameNs;
      ui::dt60 = std::clamp(float(frameNs - lastFrameNs) / 16666667.f, 0.f, 4.f);
      // Desempenho: média móvel do quadro; acima de 22 ms por 2 s liga o modo reduzido, abaixo de 15 ms por 5 s desliga.
      // Com vídeo tocando o modo reduzido fica sempre ligado (o decodificador H.264 precisa da CPU).
      static float frameAvg = 16.7f, frameMax = 0; static double frameSum = 0; static int frameCount = 0;
      static uint64_t slowSince = 0, fastSince = 0, statAt = now + 10000; static bool slowFrames = false;
      float frameMs = float(frameNs - lastFrameNs) / 1e6f;
      if (frameMs < 1000) {
        frameAvg += (std::min(frameMs, 100.f) - frameAvg) * .05f; frameMax = std::max(frameMax, frameMs); frameSum += frameMs; ++frameCount;
      }
      // Tela a 60 Hz já dá 16,7 ms por quadro: lento = abaixo de ~40 fps por 2 s; volta acima de ~50 fps por 3 s.
      // Os primeiros 8 s (fontes, primeira Home) não contam.
      if (now - runStart < 8000) { slowSince = fastSince = 0; }
      else if (frameAvg > 25 * 60.f / float(std::clamp(settings.fps, 30, 60))) { fastSince = 0; if (!slowSince) slowSince = now; if (now - slowSince > 2000) slowFrames = true; }
      else if (frameAvg < 20 * 60.f / float(std::clamp(settings.fps, 30, 60))) { slowSince = 0; if (!fastSince) fastSince = now; if (now - fastSince > 3000) slowFrames = false; }
      bool videoRunning = screen == PLAYER && pl.state == player::PLAYING && !pl.paused;
      ui::fxAuto = slowFrames || videoRunning;
      if (now >= statAt) {
        LOG("desempenho: quadro med %.1f ms max %.1f ms, desenhos %u, vertices %u, descartados %u, animacoes %s%s",
            frameCount ? frameSum / frameCount : 0.0, frameMax, g.frameCmds, g.frameVerts, g.droppedVerts,
            ui::fxSetting == 3 ? "desligadas" : ui::fxSetting == 2 ? "reduzidas" : ui::fxSetting == 1 ? "automaticas" : "completas",
            ui::fxSetting == 1 && ui::fxAuto ? " (reduzido agora)" : "");
        frameSum = 0; frameCount = 0; frameMax = 0; g.droppedVerts = 0; statAt = now + 10000;
      }
      lastFrameNs = frameNs;
    }
#ifndef __XSDK__
    const Feed* capturedFeed=nullptr;
    K capturedFeedTitle=K::None,capturedFeedHelp=K::None;
    bool capturedServerError=false;
#endif
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_QUIT) quit = true;
      if (e.type == SDL_EVENT_GAMEPAD_ADDED && !pad) { pad = SDL_OpenGamepad(e.gdevice.which); if (pad) LOG("controle: %s", SDL_GetGamepadName(pad)); haptics::pad = pad; }
      if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && e.gdevice.which == SDL_GetGamepadID(pad)) { haptics::pad = nullptr; haptics::stop(); SDL_CloseGamepad(pad); pad = nullptr; }
#ifndef __XSDK__
      if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
        bool d = e.type == SDL_EVENT_KEY_DOWN; SDL_Keycode k = e.key.key;
        int b = k == SDLK_UP ? Input::UP : k == SDLK_DOWN ? Input::DOWN : k == SDLK_LEFT ? Input::LEFT : k == SDLK_RIGHT ? Input::RIGHT
              : k == SDLK_RETURN ? Input::A : k == SDLK_ESCAPE ? Input::B : k == SDLK_BACKSPACE ? Input::X : k == SDLK_TAB ? Input::Y
              : k == SDLK_Q ? Input::LT : k == SDLK_E ? Input::RT : k == SDLK_PAGEUP ? Input::LB : k == SDLK_PAGEDOWN ? Input::RB : k == SDLK_F10 ? Input::BACK : k == SDLK_F2 ? Input::START
              : k == SDLK_P ? Input::RS : k == SDLK_O ? Input::LS
              : screen != SEARCH && k == SDLK_Z ? Input::LB : screen != SEARCH && k == SDLK_C ? Input::RB : -1;  // portáteis sem Re Pág/Av Pág
        if (b >= 0) in.set(b, d, now);
      }
      if (e.type == SDL_EVENT_TEXT_INPUT && screen == SEARCH && !searchUI.filterOpen && query.size()+std::strlen(e.text.text)<=256) { query += e.text.text; searchUI.typed = e.text.text; }
#endif
    }
    noticeSound.theme = settings.noticeSound; noticeSound.layout = std::clamp(settings.surround, 0, 3);
    { auto db = [](int v) { return std::pow(10.f, v / 20.f); }; noticeSound.levels = {db(settings.spkCenter), db(settings.spkRear), db(settings.spkSub)}; }
    haptics::level = settings.vibration; haptics::scope = settings.vibrationScope; haptics::pump(now);
    stickX = stickY = 0;
#ifndef __XSDK__
    if (const bool* ks = SDL_GetKeyboardState(nullptr)) {
      stickX = (ks[SDL_SCANCODE_L] ? 1.f : 0.f) - (ks[SDL_SCANCODE_J] ? 1.f : 0.f);
      stickY = (ks[SDL_SCANCODE_K] ? 1.f : 0.f) - (ks[SDL_SCANCODE_I] ? 1.f : 0.f);
    }
#endif
    if (pad) {
      auto bt = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(pad, b); };
      float rx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX) / 32767.f, ry = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY) / 32767.f;
      auto dead = [](float v) { return std::fabs(v) < 0.25f ? 0.f : (v - std::copysign(0.25f, v)) / 0.75f; };
      if (dead(rx) != 0 || dead(ry) != 0) { stickX = dead(rx); stickY = dead(ry); }
      in.set(Input::LS, bt(SDL_GAMEPAD_BUTTON_LEFT_STICK), now); in.set(Input::RS, bt(SDL_GAMEPAD_BUTTON_RIGHT_STICK), now);
      float lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.f, ly = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.f;
      in.set(Input::UP, bt(SDL_GAMEPAD_BUTTON_DPAD_UP) || ly < -0.6f, now); in.set(Input::DOWN, bt(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || ly > 0.6f, now);
      in.set(Input::LEFT, bt(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || lx < -0.6f, now); in.set(Input::RIGHT, bt(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || lx > 0.6f, now);
      in.set(Input::A, bt(SDL_GAMEPAD_BUTTON_SOUTH), now); in.set(Input::B, bt(SDL_GAMEPAD_BUTTON_EAST), now);
      in.set(Input::X, bt(SDL_GAMEPAD_BUTTON_WEST), now); in.set(Input::Y, bt(SDL_GAMEPAD_BUTTON_NORTH), now);
      in.set(Input::START, bt(SDL_GAMEPAD_BUTTON_START), now); in.set(Input::BACK, bt(SDL_GAMEPAD_BUTTON_BACK), now);
      in.set(Input::LB, bt(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), now); in.set(Input::RB, bt(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), now);
      in.set(Input::LT, SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 12000, now); in.set(Input::RT, SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 12000, now);
    }
    in.tick(now);
    if (settings.detailedReports) {  // 8.0.3, só com a opção ligada; nunca na busca nem no login (as teclas diriam o texto)
      static const char* const names[Input::N] = {"up","down","left","right","A","B","X","Y","start","view","LB","RB","LT","RT","LS","RS"};
      if (screen != SEARCH && !loginPanel && !phonePanel) for (int b = 0; b < Input::N; ++b) if (in.fired[b]) LOG("detalle: button=%s screen=%d", names[b], int(screen));
      static uint64_t stateAt = 0; static unsigned frames = 0; ++frames;
      if (now - stateAt >= 10000) {
        long long used = 0, total = 0; bool own = false; video::memoryUse(used, total, own);
        boot_event("info", "state", "screen=%d video=%d frames=%u ms=%llu used_kb=%lld total_kb=%lld", int(screen), int(pl.state), frames, (unsigned long long)(now - stateAt), used / 1024, total / 1024);
        stateAt = now; frames = 0;
      }
    }
#ifdef __XSDK__
    {   // 8.0.4: tela, cabo e disco a cada 10 s no tube360.log, o único que um default.xex antigo envia depois de uma queda.
      static std::string facts; static uint64_t factsAt = now + 3000; static bool factsRead = false;
      if (now >= factsAt) {
        if (!factsRead) { factsRead = true; facts = updates::reports::compactFacts(updates::reports::sessionFacts(updates::reports::tail(boot_log_path(), 64 * 1024, 400)).text); }
        LOG("session: %s screen=%s", facts.c_str(), screen == PLAYER ? "player" : screen == HOME ? "home" : screen == SETTINGS ? "settings" : "other");
        factsAt = now + 10000;
      }
    }
    // Vai ao boot-app.log, gravado na hora: sobrevive se o usuário precisar desligar o console.
    guideWatch.sample(now,[]{return xsdk_system_ui_open();},[&](bool on){
      boot_event("info",on?"guide.open":"guide.closed","system UI; kernel_display=%d screen=%d free_kb=%u run_ms=%llu video=%d",tube360_display_kernel,int(screen),
                 unsigned(video::titleFreeBytes()/1024),(unsigned long long)(now-runStart),int(pl.state));
      LOG("guide: %s screen=%d video=%d kernel_display=%d output=%ux%u free_kb=%u run_ms=%llu",on?"open":"closed",int(screen),int(pl.state),tube360_display_kernel,
          g.extent.width,g.extent.height,unsigned(video::titleFreeBytes()/1024),(unsigned long long)(now-runStart));
      if(on)gfx::systemTrace=settings.detailedReports?40:8;
      guideOpenAt=on?now:0;guideBeat=0;
    });
    // Depois dos 8 quadros detalhados, um pulso por segundo durante 10 s: diz se a app ainda andava com o Guide aberto.
    if(guideOpenAt && guideBeat<10 && now-guideOpenAt>=(guideBeat+1)*1000){boot_event("info","trace.guide","alive s=%u",unsigned(++guideBeat));LOG("guide: alive s=%u",unsigned(guideBeat));}
#endif
    boot_session_heartbeat();
    if (shotPath) {
      in.clear();
      static const char* script = std::getenv("XT_KEYS");
      static int holdKey = -1;
      int step = (int)frame - 40;
#ifndef __XSDK__
      static int interval = std::getenv("XT_KEYS_MS") ? std::atoi(std::getenv("XT_KEYS_MS")) : 0;
      static int keyIndex = 0; static uint64_t keyAt = runStart + (uint64_t)std::max(0, interval);
      if (interval > 0) { step = -1; if (now >= keyAt) { step = keyIndex++ * 24; keyAt = now + interval; } }
#endif
      if (script && step >= 0 && step % 24 == 0 && step / 24 <= (int)std::strlen(script)) {
        char k = script[step / 24];
        int b = k == 'U' ? Input::UP : k == 'D' ? Input::DOWN : k == 'L' ? Input::LEFT : k == 'R' ? Input::RIGHT : k == 'A' ? Input::A
              : k == 'B' ? Input::B : k == 'X' ? Input::X : k == 'Y' ? Input::Y : k == 'S' ? Input::START : k == '[' ? Input::LB : k == ']' ? Input::RB : k == 'p' ? Input::RS : k == 'o' ? Input::LS : k == 'l' ? Input::LT : k == 'r' ? Input::RT : k == 'v' ? Input::BACK : -1;
        in.set(Input::LT,k=='l',now);in.set(Input::RT,k=='r',now);
        if (b >= 0) in.fired[b] = true;
        holdKey = k == 'T' ? Input::RT : -1;  // 'T': RT segurado até a próxima tecla (testes da busca)
      }
      if (holdKey >= 0) in.set(holdKey, true, now);
    }

    {
      // Salvapantallas: qualquer botão, gatilho ou alavanca conta como atividade.
      bool activity = stickX != 0 || stickY != 0;
      for (int b = 0; b < Input::N; ++b) activity = activity || in.held[b] || in.fired[b];
      const bool playingNow = pl.state != player::IDLE && pl.state != player::ENDED && pl.state != player::FAILED && !pl.paused;
      const bool pausedVideo = screen == PLAYER && pl.paused && pl.state != player::IDLE && pl.state != player::ENDED && pl.state != player::FAILED;
      if (!saverIdleAt) saverIdleAt = now;
      if (saverForced && !shotPath) saverForced = nullptr;
      // Estilo interativo (Cosmos Ultra): alavanca, direcional e LT/RT brincam com a cena; só os outros botões acordam.
      if (saverOn && !pausedVideo && saver::interactive(saverStyle())) {
        activity = false;
        for (int b : {Input::A, Input::B, Input::X, Input::Y, Input::START, Input::BACK, Input::LB, Input::RB, Input::LS, Input::RS}) activity = activity || in.fired[b];
        auto axis = [](float v) { return std::clamp(v, -1.f, 1.f); };
        saver::play.inX = axis(stickX + (in.held[Input::RIGHT] ? 1.f : 0.f) - (in.held[Input::LEFT] ? 1.f : 0.f));
        saver::play.inY = axis(stickY + (in.held[Input::DOWN] ? 1.f : 0.f) - (in.held[Input::UP] ? 1.f : 0.f));
        if (in.fired[Input::LT]) ++saver::play.bursts;
        if (in.fired[Input::RT]) ++saver::play.bursts;
      } else { saver::play.inX = saver::play.inY = 0; }
      if (saverOn && !saverForced && (activity || playingNow)) {
        const bool resume = pausedVideo && in.fired[Input::A];
        saverOn = false; saverSwallow = true; saverIdleAt = now; in.clear();
        if (resume) { if (pl.live) resumeLive(); else pl.setPaused(false); }
        LOG("salvapantallas: desligado%s", resume ? " (continua o video)" : "");
      } else if (!saverOn) {
        if (activity || playingNow || introMode == 1) saverIdleAt = now;
        static const int saverTestMs = std::getenv("XT_SAVER_MS") ? std::atoi(std::getenv("XT_SAVER_MS")) : 0;  // testes: espera em ms
        const bool due = saverTestMs > 0 ? now - saverIdleAt >= uint64_t(saverTestMs) : settings.saver > 0 && now - saverIdleAt >= uint64_t(settings.saver) * 60000;
        if ((due || (saverForced && now - runStart > 1500)) && !playingNow && introMode != 1) {
          saverOn = true; saverAt = now;
          LOG("salvapantallas: ligado (estilo %d%s)", progress.saver, pausedVideo ? ", video em pausa" : "");
        }
      }
      if (saverSwallow) { bool held = false; for (int b = 0; b < Input::N; ++b) held = held || in.held[b]; if (!held) saverSwallow = false; in.clear(); }
      if (saverOn) in.clear();
      saverFade += ((saverOn ? 1.f : 0.f) - saverFade) * ui::ease(saverOn ? 0.03f : 0.25f);
      if (!saverOn && saverFade < 0.01f) saverFade = 0;
      if (saverForced) saverFade = 1;
    }

    if (introMode == 1) {  // A, B ou Start pulam; nada chega à Home por baixo
      if (!introFadeAt && (in.hit(Input::A) || in.hit(Input::B) || in.hit(Input::START))) { introFadeAt = now; LOG("intro: pulada"); }
      in.clear();
    }

    updateUI.poll(updater,g,settings.lang);
    if (!thanksNotesSaved && updateUI.status.state == updates::State::READY && updateUI.status.app.build) {
      updates::Thanks::save(assets, updateUI.status.app); thanksNotesSaved = true;  // a janela de "obrigado" mostra depois do reinício
    }
    {
      // Ordem na Home livre: aviso do USB, depois o "obrigado" da atualização, depois o do cache cheio.
      const bool homeFree = introMode != 1 && screen == HOME && !updateUI.open && !loginPanel && !logoutPanel && !accountsPanel;
      if (usbNotice.pending && homeFree) usbNotice.show();
      if (homeFree && !recap.open && !recap.prompt && !recapPromptAt && !usbNotice.pending && !usbNotice.open && !thanksUI.pending && !thanksUI.open && !progressUI.welcomePending && !progressUI.welcomeOpen && !progressUI.open) {
        recapPromptAt = 1;  // uma vez por sessão: do 1 de dezembro ao 15 de janeiro, se houver dados e ainda não viu
        const prog::Date d = prog::today(); const int y = recapYear();
        if (y && (d.m == 12 || (d.m == 1 && d.d <= 15)) && !recapSeen(y)) {
          yearRec.flush(); yearstats::Year data; data.load(yearRec.path(y), y);
          if (data.total >= 600 || std::getenv("XT_RECAP")) { recap.prompt = true; recapPromptAt = now; }
        }
      }
      if (thanksUI.pending && introMode != 1 && screen == HOME && !updateUI.open && !usbNotice.pending && !usbNotice.open) thanksUI.show();
      if (progressUI.welcomePending && homeFree && !recap.prompt && !recap.open && !usbNotice.pending && !usbNotice.open && !thanksUI.pending && !thanksUI.open) progressUI.showWelcome();
      if (homeFree && !saverOn && !subsNote.done && subsBadge.count > 0 && !subsBadge.fresh.empty() && now > 3000 && !recap.prompt && !recap.open && !usbNotice.pending && !usbNotice.open &&
          !thanksUI.pending && !thanksUI.open && !cacheNotice.open && !progressUI.welcomePending && !progressUI.welcomeOpen && !progressUI.chestOpen && !progressUI.spinOpen && !progressUI.open) {
        subsNote.open = true; subsNote.done = true; subsNote.closing = false; subsNote.go = false; subsNote.at = now;
        uiSound.play(uisound::UPD_FOUND); LOG("inscricoes: aviso de %d videos novos", subsBadge.count);
      }
      if (subsNote.open && subsNote.closing && now >= subsNote.closeAt + 650) {
        subsNote.open = false;
        if (subsNote.go) { subsBadge.opened(); openNav("subscriptions"); }
      }
      if (subsNote.open && !subsNote.closing && now >= subsNote.at + 12000) { subsNote.closing = true; subsNote.closeAt = now; subsPop.at = now + 650; }
      if (homeFree && !saverOn && !subsNote.open && !recap.prompt && !recap.open && !usbNotice.pending && !usbNotice.open && !thanksUI.pending && !thanksUI.open && !cacheNotice.open && progressUI.chestDue()) progressUI.showChest();
      if (homeFree && !usbNotice.pending && !usbNotice.open && !thanksUI.pending && !thanksUI.open && !progressUI.welcomePending && !progressUI.welcomeOpen && cacheNotice.due(now))
        cacheNotice.check(diskcache::thumbs.used() + diskcache::media.used(), thumbsCacheBytes + mediaCacheBytes);
      if (cacheNotice.clearRequested) {
        cacheNotice.clearRequested = false;
        diskcache::thumbs.clear(); diskcache::media.clear(); std::remove(homeCachePath().c_str());
        toast = tr(K::CacheCleared); toastUntil = now + 3000; LOG("cache: esvaziado pelo aviso de cache cheio");
      }
    }
    updater.tick(screen==HOME || screen==SETTINGS,frame>60 && now-runStart>=3000);
    {
      // Progreso: minutos de vídeo, guia, avisos de EXP, cor escolhida e envio ao ranking.
      const bool watching = (screen == PLAYER || pip.on || mmini.on) && pl.state == player::PLAYING && !pl.paused && !playing.id.empty();  // 5.7.7: la miniatura también suma
      {  // 7.2.0: conteo anónimo de consolas, 20 s depois de abrir, se "Informes y conteo de uso" estiver ligado
        static bool counted = false;
        if (!counted && now - runStart > 20000) {
          counted = true;
          if (settings.errorReports && !std::getenv("XT_RANK_BOARD")) {
            std::string inst;
            if (FILE* f = std::fopen((assets + "stats-id.txt").c_str(), "r")) { char b[64] = {}; if (std::fgets(b, sizeof b, f)) inst = b; std::fclose(f); }
            while (!inst.empty() && (inst.back() == '\n' || inst.back() == '\r')) inst.pop_back();
            bool ok = inst.size() == 32; for (char c : inst) ok = ok && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
            if (!ok) {  // número ao acaso desta instalação, sem ligação com a conta
              prog::Rng r(uint64_t(SDL_GetPerformanceCounter()) ^ (uint64_t(std::time(nullptr)) * 0x9e3779b97f4a7c15ull) ^ uint64_t(uintptr_t(&inst)));
              inst = r.hex(32);
              if (FILE* f = std::fopen((assets + "stats-id.txt").c_str(), "w")) { std::fprintf(f, "%s\n", inst.c_str()); std::fclose(f); }
            }
            rankNet.ping(inst, updates::appVersion, progress.active);
          }
        }
      }
      if (screen == PLAYER && playing.shortForm && !shortsQueue.empty()) shortsTopUp(now);
      if (watching && watchTick) progress.watch(int(now - watchTick), playing.id, !pl.live && pl.duration > 0 && pl.duration < 86400 ? int(pl.duration * 1000) : 0);
      if (settings.progressOn && watching && watchTick && !progress.active && !account.signedIn()) progressUI.guestGain(guest.watch(int(now - watchTick), playing.id));
      watchTick = watching ? now : 0;
      {  // a conta manda: entrou, saiu ou trocou -> abre o progresso dela
        bool known = accountKnown; std::string want = account.signedIn() ? (account.name.empty() ? std::string("account") : account.name) : std::string();
#ifndef __XSDK__
        if (const char* fake = std::getenv("XT_ACCOUNT")) { known = true; want = fake; }  // testes no PC
        static const char* gain = std::getenv("XT_GAIN");  // testes no PC: "ms:exp" ganha EXP com o chip à vista
        if (gain) { int at = 0, amt = 0; if (std::sscanf(gain, "%d:%d", &at, &amt) == 2 && now - runStart >= uint64_t(at)) { progress.add(amt, prog::R_VIDEO); gain = nullptr; } }
#endif
        if (known && (!progressInit || want != progressOwner || progressMode != settings.progressOn)) { progressInit = true; progressMode = settings.progressOn; progressOwner = want; switchProgress(want); }
      }
      if (screen == SETTINGS) { progress.step(prog::STEP_OPEN_SETTINGS); progress.settingsVisit(); }
      if (progressUI.accentDirty) { progressUI.accentDirty = false; applyAccent(); progress.tick(now, true); }
      if ((progress.active || progress.looks) && progress.accent == prog::ACCENT_RAINBOW && !ui::fxOff()) { const float h = float(std::fmod(now / 1000.0 * 0.04, 1.0)); ui::A1 = hsv(h, .85f, 1); ui::A2 = hsv(h + .12f, .7f, 1); }
      barSkin = progress.active || progress.looks ? progress.bar : 0;
      if (progressUI.recapRequested) { progressUI.recapRequested = false; openRecap(now); }
      if (progressUI.loginRequested) { progressUI.loginRequested = false; progressUI.open = false; screen = SETTINGS; beginLogin(); }
      if (!progressUI.playVideo.empty()) {  // vídeo recomendado por um amigo
        Video v; v.id = progressUI.playVideo; v.title = progressUI.playTitle; progressUI.playVideo.clear(); progressUI.open = false;
        LOG("recomendado: abrindo %s", v.id.c_str()); requestVideo(v);
      }
#ifndef __XSDK__
      { static const char* show = std::getenv("XT_NOTICE"); static const uint64_t every = std::getenv("XT_NOTICE_MS") ? std::strtoull(std::getenv("XT_NOTICE_MS"), nullptr, 10) : 4800; static uint64_t at = 0;  // pruebas en la PC: "3,7,21"
        if (static const char* tt = std::getenv("XT_TOAST"); tt && now > 6000) { toast = *tt == '!' ? i18n::get(settings.lang, i18n::Key::SaveFailed) : tt; toastUntil = now + 2600; tt = nullptr; }
        if (show && *show && now > 6000 && (!at || now - at > every)) { at = now; progressUI.demo(std::atoi(show)); while (*show && *show != ',') ++show; if (*show) ++show; } }
#endif
      progressUI.noticeLift = screen == SETTINGS && display::layout(g.extent.width, g.extent.height, settings.textSize, gfx::outputAspect()).fontScale > 1.05f ? 80.f : 0.f;  // con texto grande la ayuda ocupa todo el ancho
      progressUI.pump(screen != PLAYER && introMode != 1 && !subsNote.open && !usbNotice.open && !thanksUI.open && !progressUI.welcomeOpen && !progressUI.chestOpen && !progressUI.spinOpen, progressUI.chipVisible());
      progressUI.sync();
      progress.tick(now);
    }

    // ---------------------------------------------------------------- resultados do trabalho em segundo plano
    if (accountBackend != consoleAccount->revision()) {
      accountBackend = consoleAccount->revision();
      accountBusy = false; accountKnown = false; accountAt = 0; account = {}; rebuildCats();
      nav.pages.clear(); nav.queue.clear(); nav.busy = false;
      if (screen == NAV) screen = HOME;
    }
    if (speakerPicker.poll(pl.directSpeaker.finder())) {
      auto choice = pl.directSpeaker.settings();
      speakerChoice = choice;
      if (!choice.host.empty() || !net::serverEnabled) {
        nestAvailable = !choice.host.empty(); nestChecked = true;
        nestName = nestAvailable ? choice.name : tr(K::Nest);
      }
      if (speakerPicker.result.state == nest::SearchState::SaveError) { toast=tr(K::SaveFailed); toastUntil=now+4000; }
    }
    syncMusicToken();
    Result r;
    while (thumbsWorker.pop(r)) if (r.kind == 2) thumbs.arrived(std::move(r));
    while (sleepWorker.pop(r)) {
      sleepPending--;
      if (r.feed.error == K::None && sleep.parse(r.feed.title, now)) {
        if (!sleepPanel && r.stamp == sleepRevision) {
          sleepChoice = 0;
          if (sleep.active) {
            sleepChoice = 7;
            if (!sleep.end) {
              sleepChoice = 6;
              for (int i = 1; i <= 6; i++) if (sleep.seconds <= sleepMinutes[i] * 60) { sleepChoice = i; break; }
            }
          }
          sleepApplied = sleepChoice;
        }
        if (!sleep.active) sleepApplied = 0;
        LOG("timer: %s %.0f s %s", sleep.active ? "on" : "off", sleep.seconds, sleep.end ? "fim_do_video" : "minutos");
      } else if (r.key != "/api/sleep") { toast = tr(K::SleepError); toastUntil = now + 4000; }
      sleepAt = now + 5000;
    }
    if (net::serverEnabled && !sleepPending && now >= sleepAt && !shutdownAt) requestSleep("/api/sleep");
    double sleepLeft = sleep.remaining(now, sleep.end && pl.paused);
    bool sleepWarning = sleep.active && sleepLeft >= 0 && sleepLeft <= 60 && !shutdownAt;
    double gain = sleepWarning ? std::clamp(sleepLeft / 60, 0.0, 1.0) : 1.0;
    if (nav.musicNow && pl.audioOnly && settings.musicFade > 0 && pl.duration > 20 && !pl.live && pl.state == player::PLAYING) {
      // Transición entre canciones: la canción baja en los últimos segundos y la siguiente entra suave.
      const double F = settings.musicFade, pos = pl.position(), rest = pl.duration - pos;
      double k = std::min(rest < F ? std::clamp(rest / F, 0.0, 1.0) : 1.0, std::clamp(pos / (F * .6), 0.0, 1.0));
      gain *= k * k * (3 - 2 * k);
    }
    pl.sleepGain((float)gain * phoneGain);
    pl.directSpeaker.fade(gain);
    if (!sleep.active || !sleep.end) endTimerPending = false;
    if (!net::serverEnabled && sleep.active && !shutdownAt &&
        ((!sleep.end && sleepLeft <= 0) || (sleep.end && endTimerPending))) {
      LOG("timer: prazo do console venceu, desligando");
      if (screen == PLAYER) stopVideo();
      sleep = {}; shutdownAt = now + 2000; sleepPanel = false;
    }
    while (control.pop(r)) {
      if (r.accountRoute && r.backend != consoleAccount->revision()) continue;
      if (r.key == "/api/nest/info") {
        if (pl.directSpeaker.configured()) continue;
        auto f = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
        nestChecked = true; nestAvailable = f.size() > 1 && f[0] == "ok" && !f[1].empty();
        if (nestAvailable) nestName = f[1];
      } else if (r.key.rfind("/api/video/", 0) == 0) {
        auto f = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
        bool ok = r.feed.error == K::None && !f.empty() && f[0] == "ok";
        std::string id = r.key.substr(11, 11);
        if (id == playing.id && r.key.ends_with("/next")) nextPending = false;
        if (r.key.find("/rate?") != std::string::npos) {
          if (ok && f.size() > 1 && id == playing.id) likeState = f[1];
          toast = tr(!ok ? K::RateFailed : likeState == "LIKE" ? K::Liked : likeState == "DISLIKE" ? K::Disliked : K::RatingRemoved);
          toastUntil = now + 3000;
        } else if (!nav.localQueue && r.feed.direct && id == playing.id && !r.feed.items.empty()) {
          upNext = r.feed.items.front();
          upNextList.assign(r.feed.items.begin(), r.feed.items.begin() + std::min<size_t>(4, r.feed.items.size()));
          keepRelated(r.feed.items);
          LOG("a seguir (direto): %zu itens", r.feed.items.size());
        } else if (ok && id == playing.id && f.size() >= 5) {
          if (nav.localQueue) { likeState = f[1]; continue; }
          likeState = f[1];
          upNext = Video{};
          if (f[2].size() == 11) { upNext.id = f[2]; upNext.channel = f[3]; upNext.title = f[4]; }
          upNextList.clear(); if (!upNext.id.empty()) upNextList.push_back(upNext);
          // linhas seguintes: outras sugestões da tela final (v, id, segundos, canal, título)
          for (size_t at = r.feed.title.find('\n'); at != std::string::npos && !upNextList.empty() && upNextList.size() < 4; ) {
            size_t end = r.feed.title.find('\n', at + 1);
            auto e = net::split(r.feed.title.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1), '\t');
            if (e.size() >= 5 && e[0] == "v" && e[1].size() == 11) {
              Video x; x.id = e[1]; x.dur = std::atoi(e[2].c_str()); x.channel = e[3]; x.title = e[4]; x.shortForm = e.size() > 5 && e[5] == "short"; upNextList.push_back(x);
            }
            at = end;
          }
          {
            std::vector<Video> all;
            for (size_t at = r.feed.title.find('\n'); at != std::string::npos; ) {
              size_t end = r.feed.title.find('\n', at + 1);
              auto e = net::split(r.feed.title.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1), '\t');
              if (e.size() >= 5 && e[0] == "v" && e[1].size() == 11) { Video x; x.id = e[1]; x.dur = std::atoi(e[2].c_str()); x.channel = e[3]; x.title = e[4]; x.shortForm = e.size() > 5 && e[5] == "short"; all.push_back(x); }
              at = end;
            }
            // Sin reproducción automática de YouTube, la pestaña A continuación usa las primeras sugerencias.
            for (const auto& x : all) {
              if (upNextList.size() >= 4) break;
              bool dup = x.id == playing.id;
              for (const auto& u : upNextList) dup = dup || u.id == x.id;
              if (!dup) upNextList.push_back(x);
            }
            keepRelated(all);
          }
          LOG("a seguir: %zu sugestoes, %zu relacionados (%zu bytes)", upNextList.size(), relatedList.size(), r.feed.title.size());
        }
      } else if (r.key.rfind("/api/account", 0) == 0) {
        accountBusy = false;
        Account next; bool ok = r.feed.error == K::None && next.parse(r.feed.title);
        if (ok) {
          const bool swapped = account.signedIn() && next.signedIn() && !account.name.empty() && !next.name.empty() && account.name != next.name;
          bool changed = account.signedIn() != next.signedIn() || swapped;
          account = next; accountKnown = true; accountFailed = false;
          {  // lista de cuentas (líneas "a\tvaga\tnome\tativa" después del estado)
            std::vector<SavedAccount> list;
            for (const auto& line : net::split(r.feed.title, '\n')) {
              auto f = net::split(line, '\t');
              if (f.size() >= 4 && f[0] == "a") { SavedAccount a; a.slot = std::atoi(f[1].c_str()); a.name = f[2]; a.active = f[3] == "1"; list.push_back(a); }
            }
            savedAccounts = std::move(list);
            accountsSel = std::clamp(accountsSel, 0, (int)savedAccounts.size());
          }
          if (changed) {
            rebuildCats(); scroll = 0;
            if (accountKnown && (!account.signedIn() || swapped)) { nav.pages.clear(); nav.queue.clear(); if (screen == NAV) screen = HOME; }
            if (swapped) { if (ui::fxOff()) { toast = tr(K::AccountsNow) + account.name; toastUntil = now + 4000; } else { accSwitchAt = now; accSwitchName = account.name; uiSound.play(uisound::UPD_READY); } }
          }
          if (r.key.rfind("/api/account/switch", 0) == 0) accountsPanel = false;
          if (r.key.rfind("/api/account/remove", 0) == 0) { accountsAsk = -1; if (!swapped) { toast = tr(K::AccountsRemoved); toastUntil = now + 3000; } if (savedAccounts.empty()) accountsPanel = false; }
          if (account.signedIn()) {
            if (changed && loginPanel) { toast = tr(K::SignedInAs) + account.name; toastUntil = now + 4000; }
            loginPanel = false; loginError = K::None; accFromAdd = false;
          } else if (loginPanel && account.state == Account::SIGNED_OUT) loginError = r.key == "/api/account/login" ? K::AccountError : K::LoginExpired;
          if (r.key == "/api/account/logout") { logoutPanel = false; toast = tr(K::SignedOutToast); toastUntil = now + 3000; }
          accountAt = now + (loginPanel && account.state == Account::PENDING ? 3000 : 60000);
          if (loginPanel && r.key == "/api/account/login" && account.state == Account::PENDING) accountAt = now;
        } else {
          accountFailed = true;
          if (loginPanel) loginError = K::AccountError;
          if (logoutPanel || accountsPanel) { toast = tr(r.key.rfind("/api/account/add", 0) == 0 && savedAccounts.size() >= 6 ? K::AccountsFull : K::AccountError); toastUntil = now + 4000; accountsAsk = -1; }
          accountAt = now + (loginPanel && account.state == Account::PENDING ? 3000 : 60000);
        }
      }
    }
    syncMusicToken();
    // Inscrições: pede a página em segundo plano a cada 20 min (com sessão) para o contador do menu lateral.
    if (!subsBadge.loaded) subsBadge.load(assets + "subs-seen.txt");
    if (account.signedIn() && !subsBadge.stamp && now >= subsBadge.nextAt) {
      NavPage sp; sp.kind = "subscriptions";
      Job job{6, sp.path() + "&lang=" + i18n::code(settings.lang) + "&offset=0&fresh=1", (1ull << 40) + ++subsBadge.serial};
      job.lang = settings.lang; navWorker.add(job);
      subsBadge.stamp = job.stamp; subsBadge.nextAt = now + 20 * 60 * 1000;
    }
    while (navWorker.pop(r)) {
      if (party.searchStamp && r.stamp == party.searchStamp) {
        party.searchStamp = 0;
        NavPage page; const bool ok = r.feed.error == K::None && (r.feed.direct || Navigation::parse(r.feed.title, page));
        if (r.feed.direct) for (const auto& v : r.feed.items) { NavItem it{"video",v.id,v.title,v.channel,v.id,"","",v.dur,v.members}; page.items.push_back(it); }
        const NavItem* hit = nullptr;
        if (ok) for (const auto& it : page.items) if (it.type == "video" && !it.shortForm && it.id.size() == 11) { hit = &it; break; }
        if (!hit) { toast = tr(K::PartyNotFound) + party.query; toastUntil = now + 4000; LOG("fiesta: sin resultado"); continue; }
        NavItem item = *hit; const std::string who = party.who;
        party.by[item.id] = who; ++party.total; progress.musicParty();
        party.log.push_back({who, item.title, item.id, now}); if (party.log.size() > 20) party.log.erase(party.log.begin());
        toast = who + tr(K::PartyAsked) + item.title; toastUntil = now + 4500; uiSound.play(uisound::SUBMIT);
        if (nav.musicSession && nav.localQueue && !nav.queue.empty()) {
          size_t at = party.insertAt > nav.queueIndex ? party.insertAt : nav.queueIndex + 1;
          at = std::min(at, nav.queue.size());
          nav.queue.insert(nav.queue.begin() + (long)at, item); if (nav.shuffled) nav.queueSaved.push_back(item);
          party.insertAt = at + 1; nav.queueChanged();
          LOG("fiesta: pedido en la cola (posicion %zu)", at);
        } else if (!nav.busy) {
          nav.queueStart = item.id; nav.cancelQueue = false; nav.musicSession = true; party.insertAt = 0;
          nav.queueTitle = std::string(tr(K::PartyMode)) + " \xC2\xB7 " + item.title;
          nav.action(navWorker, "/api/nav/play?kind=radio&id=" + net::urlEncode(item.id) + "&lang=" + i18n::code(settings.lang));
          LOG("fiesta: empieza con el pedido");
        } else party.pending.push_front({who, party.query});
        continue;
      }
      if (subsBadge.stamp && r.stamp == subsBadge.stamp) { if (r.feed.error == K::None) subsBadge.arrived(r.feed.title); else subsBadge.stamp = 0; continue; }
      if (channelStamp && r.stamp == channelStamp) {
        channelLoading = false; channelStamp = 0; channelList.clear();
        NavPage page; page.kind = "channel";
        if (r.feed.error == K::None && (r.feed.direct || Navigation::parse(r.feed.title, page))) {
          if (r.feed.direct) for (const auto& v : r.feed.items) { NavItem it{"video",v.id,v.title,v.channel,v.id,"","",v.dur,v.members}; page.items.push_back(it); }
          for (const auto& it : page.items) if (it.type == "video" && it.id != playing.id && !it.shortForm && channelList.size() < 40) channelList.push_back(it.video());
        }
        LOG("estante: %zu videos do canal", channelList.size());
        continue;
      }
      if (r.accountRoute && r.backend != consoleAccount->revision()) continue;
      if (r.catalogRoute && (r.catalogBackend != navWorker.musicRevision.load() || r.backend != consoleAccount->revision())) continue;
      if (r.stamp == nav.actionStamp && nav.busy) {
        nav.busy = false;
        bool ok = r.feed.error == K::None && r.feed.title.rfind("ok", 0) == 0;
        if (r.key.rfind("/api/nav/play?", 0) == 0 && ok) {
          NavPage queue; Navigation::parse(r.feed.title, queue);
          if (nav.cancelQueue) {
            nav.musicSession = nav.musicNow = false;
            if (r.catalog) { nav.clearLocalQueue(); nav.cancelQueue = false; }
            else nav.action(navWorker, "/api/nav/transport?action=stop");
          }
          else {
            // Cola nueva: reinicia la pantalla ANTES de abrir la pista (si no, el modo Vídeo viejo decodificaría vídeo en la
            // pantalla Música); la continuación de la reproducción automática sigue en el modo en que estaba.
            const bool continued = nav.continuing, keepVideo = continued && nav.videoMode;
            nav.continuing = false; nav.resetNow(); nav.videoMode = keepVideo;
            nav.queue = std::move(queue.items); nav.nowId.clear(); nav.ownsQueue = true;
            nav.localQueue = r.catalog || r.localAccount; nav.queueIndex = 0;
            if (nav.localQueue && !nav.queue.empty()) {
              for (size_t i = 0; i < nav.queue.size(); ++i) if (nav.queue[i].id == nav.queueStart) nav.queueIndex = i;
              if (continued && nav.queue.size() > 1 && nav.queue[0].id == playing.id) nav.queueIndex = 1;  // la radio empieza tras la pista que acabó
              nav.queueSel = (int)nav.queueIndex;
              mmini.advance = mmini.on && continued;
              startVideo(nav.queue[nav.queueIndex].video(),0,false);
            }
          }
          nav.lyrics.clear(); nav.lyricsId.clear(); nav.lyricLines.clear(); nav.lyricScroll = 0;
        } else if (r.key.rfind("/api/nav/related?", 0) == 0) {
          NavPage page; Navigation::parse(r.feed.title, page);
          if (r.key == "/api/nav/related?id=" + playing.id + "&lang=" + i18n::code(settings.lang)) { nav.related = std::move(page.items); nav.relatedLoaded = true; nav.relatedSel = nav.relatedTop = 0; nav.queueChanged(); }
        } else if (r.key.rfind("/api/nav/lyrics?", 0) == 0) {
          if (screen == PLAYER && r.key == "/api/nav/lyrics?id=" + playing.id) {
            auto fields = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
            nav.lyrics = fields.size() > 1 ? fields[1] : "";
            nav.lyricLines = nav.lyrics.empty() ? std::vector<std::string>{} : gfx::wrap(g, ui::F_KEY, nav.lyrics, 714, 200); nav.lyricScroll = 0;
          }
        } else if (r.key.find("action=subscribe") != std::string::npos && ok && !nav.pages.empty()) {
          for (auto& p : nav.pages) if (r.key.find("id=" + p.channelId + "&") != std::string::npos && !p.channelId.empty()) p.subscribed = r.key.find("value=1") != std::string::npos;
        } else if (r.key.find("action=later") != std::string::npos && ok) { toast = tr(K::AddedLater); toastUntil = now + 3500; nav.menu = false; }
        if (r.key == "/api/nav/transport?action=stop") { nav.cancelQueue = false; nav.ownsQueue = false; }
        if (!ok) {
          if (r.key.rfind("/api/nav/related?", 0) == 0) { nav.relatedLoaded = true; continue; }
          if (nav.continuing && r.key.rfind("/api/nav/play?", 0) == 0) { nav.continuing = false; nav.musicSession = nav.musicNow = false; { const Screen keep = screen; const bool mini = mmini.on; mmini.on = false; stopVideo(); if (mini) screen = keep; } continue; }  // la radio no llegó: termina como sin reproducción automática
          if (r.key.rfind("/api/nav/play?", 0) == 0) nav.musicSession = nav.musicNow = false;
          if (r.key.rfind("/api/nav/lyrics?", 0) == 0) { nav.lyricsFailed = true; continue; }  // la pestaña dice que falló, sin aviso encima
          auto fields = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
          toast = fields.size() > 1 ? fields[1] : tr(K::ActionFailed); toastUntil = now + 4500;
        }
      } else {
        nav.arrived(r, g, settings.lang);
        if (!nav.pages.empty() && nav.page().stamp == r.stamp && nav.page().kind == "subscriptions") subsBadge.add(SubsBadge::videos(nav.page()));
        if (screen == NAV && !nav.pages.empty() && nav.page().stamp == r.stamp && !nav.page().items.empty() && !nav.page().error.empty()) {
          toast = nav.page().error; toastUntil = now + 4500;
        }
      }
    }
    while (worker.pop(r)) {
      if (r.accountRoute && r.backend != consoleAccount->revision()) continue;
      Shelf* target = inResults && r.stamp == results.stamp ? &results : nullptr;
      for (auto& c : cats) if (r.stamp == c.stamp) target = &c;
      if (!target && shortsMore.stamp && r.stamp == shortsMore.stamp) target = &shortsMore;  // 8.1.5: Shorts parecidos
      if (!target) continue;  // idioma, conta ou busca já mudou
      if (r.offset > 0) {
        target->feed.loadingMore = false;
        if (r.offset == (int)target->feed.items.size()) {
          if (r.feed.error == K::None) {
            target->feed.items.insert(target->feed.items.end(), r.feed.items.begin(), r.feed.items.end());
            target->feed.more = r.localAccount ? r.feed.more : r.feed.items.size() >= 24;
          } else {
            target->feed.more = false; toast = tr(K::PageError); toastUntil = now + 4000;
          }
        }
      } else {
        if (!r.localAccount) r.feed.more = !r.feed.direct && r.feed.items.size() >= 24;
        if (target->kind == "home" && target == &cats[0] && r.feed.error == K::None && !r.feed.items.empty()) saveHomeCache(r.feed);
        else if (target->kind == "home" && target == &cats[0] && r.feed.error != K::None && !target->feed.items.empty()) {
          target->feed.loading = false; continue;  // sem rede: fica a Home guardada
        }
        target->feed = std::move(r.feed);
      }
    }
    thumbs.upload(g, frame, 2);
    preview.poll(g, previewWorker, SDL_GetTicks());
    homePrev.poll(g, homePrevWorker, SDL_GetTicks());
    for (seekprev::Worker::Result r; heroShotWorker.pop(r);) {
      if (r.ticket != heroShots.ticket || !r.ok || r.w != 480 || r.h != 360 || r.sheet < 0 || r.sheet > 2 || r.rgba.size() != size_t(480) * 360 * 4) continue;
      auto& tx = heroShots.tex[r.sheet];
      if (!heroShots.made[r.sheet]) { tx = gfx::makeImage(g, 480, 360, VK_FORMAT_R8G8B8A8_UNORM, true); heroShots.made[r.sheet] = true; }
      gfx::upload(g, tx, r.rgba.data(), r.rgba.size()); heroShots.ok[r.sheet] = true;
    }
    {
      const bool watching = pl.state == player::PLAYING && !pl.paused && (screen == PLAYER || pip.on || mmini.on);
      if (pl.state == player::ENDED) yearRec.restart();
      const bool musicRec = nav.musicNow;
      const std::string recChannel = playing.channel.empty() ? captions.channel : playing.channel;
      yearRec.tick(SDL_GetTicks(), watching, playing.id, playing.title.empty() ? pl.title : playing.title, musicRec ? musicfun::cleanArtist(recChannel) : recChannel,
                   pl.actualHeight > 0 ? playback::labelHeight(videoTex.w, pl.actualHeight.load()) : 0, musicRec);
    }
    {  // ---- Música 5.7.7 ----
      const bool inMusic = nav.musicNow && (screen == PLAYER || pip.on || mmini.on);
      const bool listening = inMusic && pl.state == player::PLAYING && !pl.paused && !playing.id.empty();
      const int dms = musicTick ? int(std::min<uint64_t>(now - musicTick, 1000)) : 0; musicTick = now;
      pl.leveler.on = settings.musicLevel;
      // Franja del Inicio de la Música: sin sesión, el regalo de bienvenida; con sesión, el centro de la Música (7.1)
      musichub::simple = !settings.progressOn; updateUI.rewardXp = settings.progressOn ? prog::UPDATE_XP : 0;
      musicGuest = settings.progressOn && !progress.active && !account.signedIn() && !std::getenv("XT_MUSIC_HUB");  // XT_MUSIC_HUB: pruebas sin cuenta
      // 7.1.3: el centro de la Música sale igual con y sin sesión; sin sesión lleva una línea "Inicia sesión para guardar tu EXP" (Y)
      musichub::guestMode = musicGuest; nav.bandGuest = musicGuest;
      if (!nav.guestBand) nav.guestBand = [&](gfx::Gfx& gg, float x, float y, float w, bool f) { drawMusicHub(gg, x, y, w, f); };
      if (screen == NAV && !nav.pages.empty() && nav.page().kind == "music" && nav.page().query.empty()) {
        auto& hp = nav.page();
        const int base = musicTopChips(hp) ? 1 : 0;
        if (hp.stamp != hubStamp && !hp.shelves.empty()) {  // página nueva: sin chips de ánimo arriba, el foco empieza en el centro
          hubStamp = hp.stamp; hub.row = 0; hub.ring.x = -1;
          { std::string ls; for (const auto& sh : hp.shelves) { if (!ls.empty()) ls += " | "; ls += sh.title + "(" + std::to_string(int(musicShelfStyle(hp, int(&sh - hp.shelves.data())))) + ")"; } LOG("musica inicio: estantes %s", ls.c_str()); }
          if (hp.zone == 3 && hp.shelf == base) { hp.zone = 4; hubZone = 4; hub.open = 1; }  // el foco empieza en el centro
        }
        if (hp.zone == 4 && hubZone != 4) { hub.row = hubZone != 3 || hp.shelf < base ? 0 : !musichub::simple ? 2 : musichub::bandLayout(g).stacked ? 1 : 0; hub.ring.x = -1; }  // desde los estantes: a la franja de retos
        hubZone = hp.zone;
        const float want = hp.zone == 3 && hp.shelf >= base ? 0.f : 1.f;
        hub.open += (want - hub.open) * ui::ease(.25f);
        if (std::fabs(want - hub.open) < .01f) hub.open = want;
      }
      nav.guestBandH = !accountKnown ? 0 : std::max(1.f, musichub::hubHeight(g) * hub.open);
      const bool showVis = screen == PLAYER && nav.musicNow;
      musicdsp::analyzer().enabled = showVis;
      if (showVis) {
        const uint64_t w = musicdsp::analyzer().written.load(), lag = uint64_t(std::max(0.0, pl.audioQueuedSec()) * 44100);
        musicVis.update(w > lag ? w - lag : 0, listening, now, ui::dt60);
        if (musicVis.lastBeat == now) haptics::beat(.55f + musicVis.bass * .6f);
        nav.vis = settings.musicVisual ? &musicVis : nullptr; nav.visBars = settings.visBars; nav.visAura = settings.visAura; nav.visPulse = settings.visPulse; nav.visEq = settings.visEq; nav.requested = &party.by; nav.ctrlStyle = settings.musicButtons;
      } else nav.vis = nullptr;
      nav.clock = now / 1000.0;
      if (progress.active) { musicArtists.open(assets + "music-" + progress.file); progress.musicRoll(); }
      musicStats.open(assets + "musichub-" + (!progress.account.empty() && !progress.file.empty() ? progress.file : std::string("local")));
      if (mg.endless) {  // 7.1: Radio sin fin: +20 EXP por cada hora escuchando
        if (!nav.musicSession) { mg.endless = false; mg.endlessMs = 0; }
        else if (listening && (mg.endlessMs += dms) >= 3600000) { mg.endlessMs -= 3600000; progress.add(musicXp(20, musicDay()), prog::R_MUSIC, 13); }
      }
      if (listening) {
        progress.musicListen(dms);
        if (songId != playing.id) { songId = playing.id; songSec = 0; songCounted = false; }
        songSec += dms / 1000.0;
        if (!songCounted && songSec >= 30) {
          songCounted = true; progress.musicSong();
          if (!playing.channel.empty() && progress.date.valid) {
            auto fresh = musicArtists.heard(playing.channel, progress.date.day);
            progress.musicArtist(fresh.first, fresh.second); musicArtists.save();
          }
          LOG("musica: cancion contada (%d hoy)", progress.mDaySongs);
          {  // 7.1: Top 5 de la semana, álbum de artistas, racha de días y combo de escucha
            const NavItem* qi = nav.queueIndex < nav.queue.size() && nav.queue[nav.queueIndex].id == playing.id ? &nav.queue[nav.queueIndex] : nullptr;
            const std::string img = qi && !qi->image.empty() ? qi->image : nav.nowImage;
            const int day = musicDay();
            const auto h = musicStats.heard(playing.id, playing.title.empty() ? pl.title : playing.title, musicfun::cleanArtist(playing.channel), img,
                                            musicfun::Artists::key(playing.channel), day, now);
            if (h.sticker && settings.progressOn) { toast = std::string(tr(K::MusicStickerGot)) + h.artist; toastUntil = now + 4000; uiSound.play(uisound::UPD_READY); progress.add(musicXp(15, day), prog::R_MUSIC, 14); }
            if (h.comboUp && settings.progressOn) {
              if (!h.sticker) { char b[96]; std::snprintf(b, sizeof b, tr(K::MusicComboUp), h.comboUp); toast = b; toastUntil = now + 3000; }
              progress.add(musicXp(h.comboUp == 2 ? 5 : 10, day), prog::R_MUSIC, 10);
            }
            weeklyCheck(); musicStats.save();
            LOG("musica hub: %s (semana %d, combo x%d, racha %d)", playing.id.c_str(), musicStats.week, musicStats.combo, musicStats.streak);
          }
        }
      }
      if (pl.state == player::ENDED) songId.clear();
      // karaoke: letra sincronizada (LRCLIB) y, mientras tanto, la normal del YouTube Music
      if (kara.open && !(screen == PLAYER && nav.musicNow)) kara.open = false;
      if (kara.open && !playing.id.empty()) {
        if (kara.id != playing.id) {
          kara.id = playing.id; kara.synced.clear(); kara.plain.clear(); kara.plainSig.clear(); kara.searching = settings.musicSync; kara.sung = 0; kara.counted = false;
          if (settings.musicSync) syncLyrics.add({playing.id, playing.title, playing.channel, pl.duration});
        }
        if (nav.lyricsId != playing.id && !nav.busy) {
          nav.lyricsId = playing.id; nav.lyricsFailed = false; nav.lyrics.clear(); nav.lyricLines.clear(); nav.lyricWrapSig.clear(); nav.lyricScroll = 0;
          nav.action(navWorker, "/api/nav/lyrics?id=" + playing.id);
        }
        const std::string sig = nav.lyricsId + "/" + std::to_string(nav.lyrics.size());
        if (kara.plainSig != sig && nav.lyricsId == playing.id) {
          kara.plainSig = sig; kara.plain.clear();
          if (!nav.lyrics.empty()) for (const auto& l : gfx::wrap(g, ui::F_BIG, nav.lyrics, 690, 400)) if (!l.empty()) kara.plain.push_back(l);
        }
        if (listening && (!kara.synced.empty() || !kara.plain.empty())) {
          kara.sung += dms / 1000.0;
          if (!kara.counted && kara.sung >= 45) { kara.counted = true; progress.musicKaraoke(); LOG("karaoke: cancion cantada (%d)", progress.mKar); }
        }
      }
      for (musicfun::LyricsResult lr; syncLyrics.pop(lr);)
        if (lr.id == kara.id) { kara.searching = false; if (lr.ok) kara.synced = std::move(lr.lines); else kara.synced.clear(); }
      // fiesta: pedidos del móvil → búsqueda de canciones → entran en la cola después de la que suena
      { std::string who, q; while (phoneSearch.takeParty(who, q)) if (party.pending.size() < 16) party.pending.push_back({who, q}); }
      if (party.searchStamp && now - party.searchAt > 20000) party.searchStamp = 0;
      if (!party.searchStamp && !party.pending.empty()) {
        party.who = party.pending.front().first; party.query = party.pending.front().second; party.pending.pop_front();
        NavPage sp; sp.kind = "music_search"; sp.query = party.query; sp.tabSel = 1;
        Job job{6, sp.path() + "&lang=" + i18n::code(settings.lang) + "&offset=0", (1ull << 41) + ++party.serial};
        job.lang = settings.lang; navWorker.add(job);
        party.searchStamp = job.stamp; party.searchAt = now;
        LOG("fiesta: buscando pedido (%u bytes)", unsigned(party.query.size()));
      }
      if (now >= party.stateAt) {
        party.stateAt = now + 2000;
        std::string js = "{";
        if (nav.musicSession && !playing.id.empty()) {
          js += "\"now\":\"" + musicfun::jsonEsc(playing.title + (playing.channel.empty() ? std::string() : " \xE2\x80\x94 " + playing.channel)) + "\"";
          auto b = party.by.find(playing.id); if (b != party.by.end()) js += ",\"nowBy\":\"" + musicfun::jsonEsc(b->second) + "\"";
          js += ",";
        }
        js += "\"next\":[";
        if (nav.musicSession && nav.localQueue)
          for (size_t i = nav.queueIndex + 1, n = 0; i < nav.queue.size() && n < 6; ++i, ++n) {
            if (n) js += ",";
            js += "{\"t\":\"" + musicfun::jsonEsc(nav.queue[i].title) + "\"";
            auto b = party.by.find(nav.queue[i].id); if (b != party.by.end()) js += ",\"by\":\"" + musicfun::jsonEsc(b->second) + "\"";
            js += "}";
          }
        js += "]}";
        phoneSearch.setPartyState(js);
      }
      if (party.panel) { const std::string u = phoneSearch.partyUrl(); if (u != partyQrUrl) { partyQrUrl = u; partyQr = u.empty() ? qr::Code{} : qr::encode(u); } }
      if (party.panel && !(screen == PLAYER && nav.musicNow)) party.panel = false;
    }
    if (captions.chapters.empty() && !preview.chapters.empty() && preview.id == playing.id)  // capítulos do /next quando as legendas não trazem
      for (const auto& c : preview.chapters) captions.chapters.push_back({c.first, c.second});
    loadPadTex(g);

    // ---------------------------------------------------------------- comandos do celular
    SDL_LockMutex(remote.mu);
    std::deque<std::vector<std::string>> cmds; cmds.swap(remote.cmds);
    bool remoteOnline = remote.online;
    SDL_UnlockMutex(remote.mu);
    {
      phone.drain(cmds, phoneStatus);
      remoteOnline = remoteOnline || phoneStatus.online;
      castCode = phoneStatus.code; castWho = phoneStatus.who;
      if (castWho.empty()) castWho = phoneSearch.linked();  // celular con la página del QR abierta
      static std::string statusWho;  // aviso al desconectar (al conectar hay animación)
      if (statusWho != castWho) { if (castWho.empty()) { if (!viewing()) { toast = tr(K::PhoneDisconnected); toastUntil = now + 5000; } LOG("telefono: desconectado%s", viewing() ? " (sin aviso: video)" : ""); } statusWho = castWho; }
      static const char* fakePhone = std::getenv("XT_PHONE_WHO");  // pruebas en PC: "nombre:ms" simula un teléfono que se conecta
      if (fakePhone) { const std::string fp = fakePhone; const auto c = fp.rfind(':'); if (c != std::string::npos && now - runStart >= (uint64_t)std::atoi(fp.c_str() + c + 1)) castWho = fp.substr(0, c); }
    }
    bool shutdownCommand = std::any_of(cmds.begin(),cmds.end(),[](const auto& c) { return !c.empty() && c[0] == "desligar"; });
    bool phonePlay = std::any_of(cmds.begin(),cmds.end(),[](const auto& c) { return c.size() >= 2 && c[0] == "play" && !(c.size() > 4 && c[4] == "navigation"); });
    if (shutdownCommand && !shutdownAt) {
      LOG("timer: desligar recebido"); stopVideo();
      shutdownAt = SDL_GetTicks()+2000; sleepPanel = false;
    }
    for (auto& c : cmds) {
      if (c.empty()) continue;
      if (c[0] == "desligar" && !shutdownAt) {
        LOG("timer: desligar recebido"); stopVideo();
        shutdownAt = SDL_GetTicks() + 2000; sleepPanel = false;
      }
      if (shutdownAt) continue;
      if (c[0] == "aviso" && c.size() >= 2) {
        const std::string pre = i18n::get(i18n::Lang::PT, K::PhoneConnected), en = i18n::get(i18n::Lang::EN, K::PhoneConnected);
        if (c[1].rfind(pre, 0) == 0 || c[1].rfind(en, 0) == 0) {
          castWho = c[1].substr(c[1].rfind(pre, 0) == 0 ? pre.size() : en.size());
        } else if (c[1].find("desconectou") != std::string::npos || c[1].find("disconnected") != std::string::npos) {
          castWho.clear(); if (!viewing()) { toast = tr(K::PhoneDisconnected); toastUntil = now + 5000; }
        } else if (!viewing()) { toast = tr(K::PhoneUpdated); toastUntil = now + 5000; }
        continue;
      }
      if (c[0] == "volume" && c.size() >= 3) {
        double level = std::atof(c[1].c_str())/100;
        if (!std::isfinite(level)) continue;
        level = std::clamp(level,0.0,1.0);
        bool muted = c[2] == "1";
        phoneGain = muted ? 0 : level;
        pl.sleepGain((float)gain * phoneGain);
        pl.directSpeaker.volume(level,muted);
        if (nestOut && net::serverEnabled && !pl.directSpeaker.configured())
          control.add({5,"/api/nest/volume?v="+std::to_string(muted ? 0 : level*100),0});
        LOG("cast: volume %.0f, mudo %s", std::atof(c[1].c_str()), c[2].c_str());
        continue;
      }
      bool queueStart = c[0] == "play" && c.size() > 4 && c[4] == "navigation";
      if (queueStart && (nav.cancelQueue || phonePlay || phonePlaybackSerial)) continue;
      if (c[0] == "play" && c.size() >= 2) {
        if (endTimerPending) continue;
        Video v; v.id = c[1]; double t = c.size() > 2 ? std::atof(c[2].c_str()) : 0; v.title = c.size() > 3 ? c[3] : "";
        for (auto& c : cats) for (auto& it : c.feed.items) if (it.id == v.id) v = it;
        for (auto& it : results.feed.items) if (it.id == v.id) v = it;
        if (!queueStart) {
          bool serverQueue = (nav.ownsQueue && !nav.localQueue) || (nav.busy && nav.actionPath.rfind("/api/nav/play?",0) == 0);
          nav.clearLocalQueue(); nav.musicSession = nav.musicNow = false; nav.cancelQueue = true;
          nav.busy = false; nav.actionStamp = ++nav.serial;
          if (serverQueue) navWorker.add({6,"/api/nav/transport?action=clear",++nav.serial},true);
        }
        phonePlaybackSerial = c.size() > 5 && c[4] == "cast" ? std::strtoull(c[5].c_str(), nullptr, 10) : 0;
        startVideo(v, t, true);
        LOG("cast: play %s em %.2f, servidor %s", v.id.c_str(), t, net::serverEnabled ? "auto" : "off");
        if (!queueStart) { toast = tr(K::PhoneRequest); toastUntil = now + 2500; }
      } else if (screen == PLAYER) {
        if (c[0] == "pause") pl.setPaused(true);
        else if (c[0] == "resume") { if (pl.live && pl.paused) resumeLive(); else pl.setPaused(false); }
        else if (c[0] == "stop") stopVideo();
        else if (c[0] == "seek" && c.size() >= 2 && !pl.live && pl.state != player::CONNECTING) startVideo(playing, std::max(0.0, pl.position() + std::atof(c[1].c_str())), playerFromRemote);
        overlayUntil = now + 4000;
      }
    }

    if (screen == PLAYER && nav.musicSession) {
      nav.prepareNow(g, playing, settings.lang);
    }
    searchUI.update(g,query,recent,settings.lang,screen==SEARCH && !searchMusic && !searchUI.filterOpen);
    if (screen==NAV && !nav.pages.empty() && nav.page().kind=="search") {
      auto& p=nav.page();
      if (p.filterLabel.empty()) {
        p.filterLabel=SearchUI::summary(p.filters,settings.lang);
        p.filterLines=gfx::wrap(g,ui::F_CHAN,p.filterLabel,ui::W-440,2);
      }
    }
    if(screen==PLAYER && now>=localUI.checkpoint){recordLocal();localUI.checkpoint=now+30000;}
    // Descargas: param enquanto um vídeo toca; a fila da Home acompanha o progresso (no máximo 2x por segundo).
    downloads.mode = settings.videoMode;
    // 8.1.3: comentarios por adelantado, solo con la caja de imágenes a la mitad o más (la CPU descansa).
    //  - a los 8 s, la primera página (~20); 10 s después de llegar, la segunda (~40 en total);
    //  - con el panel cerrado, 2 textos por imagen ya cortados en líneas: al abrirlo no hay que prepararlos de golpe.
    const bool commentsCalm = screen==PLAYER && pl.state==player::PLAYING && !pl.live && !pl.audioOnly && pl.queueCalm();
    const bool commentsClosed = playerUI.panel != PlayerUI::COMMENTS_PANEL;
    if (commentsPrefetchAt && now >= commentsPrefetchAt && commentsCalm) {
      commentsPrefetchAt = 0;
      if (!extras.loaded && !extras.loading) { extras.request(); commentsStage = 1; LOG("comentarios: pre-carregando %s", playing.id.c_str()); }
    }
    if (commentsStage == 1 && extras.loaded && !extras.loading) { commentsStage = 2; commentsMoreAt = now + 10000; }
    if (commentsStage == 2 && now >= commentsMoreAt && commentsCalm && commentsClosed) {
      commentsStage = 3;
      if (extras.page.error.empty() && !extras.page.continuation.empty() && extras.page.items.size() < 40) {
        extras.request(true); LOG("comentarios: segunda pagina por adelantado (%u)", unsigned(extras.page.items.size()));
      }
    }
    if (commentsCalm && commentsClosed && extras.loaded && !extras.page.items.empty() && commentsView.open < 0.01f) {
      const auto cg = commentsGeom(g, 0);
      const size_t before = commentsView.baseH.size();
      commentsLayout(g, commentsView, extras, cg, 2);
      if (commentsView.longFor != 0 || commentsView.longW != cg.textW) commentsLong(g, commentsView, extras, cg, 0);
      if (commentsView.baseH.size() == extras.page.items.size() && before != commentsView.baseH.size())
        LOG("comentarios: %u textos preparados", unsigned(commentsView.baseH.size()));
    }
    if (screen != PLAYER) pl.uiBusy = false;
    prefetch.hold = screen==PLAYER && (pl.state==player::PLAYING || pl.state==player::BUFFERING || pl.state==player::CONNECTING) && !pl.paused;
    playerUI.downloadSlot = screen==PLAYER && !pl.live && !playing.id.empty() && !pl.audioOnly;
    if (!playerUI.downloadSlot) playerUI.download = false;
    playerUI.share = screen==PLAYER && progress.active && playing.id.size()==11 && !pl.audioOnly;  // "Recomendar a um amigo"
    if (playerUI.hidden(playerUI.selected)) playerUI.selected = PlayerUI::CHANNEL;
    if (screen != PLAYER) progressUI.shareOpen = false;
    downloads.hold = screen==PLAYER && (pl.state==player::PLAYING || pl.state==player::BUFFERING || pl.state==player::CONNECTING) && !pl.paused;
    { static uint64_t downloadsAt=0; static bool holdSeen=false;
      if((downloads.revision!=downloadsSeen || downloads.hold!=holdSeen) && now>=downloadsAt){
        downloadsSeen=downloads.revision; holdSeen=downloads.hold; downloadsAt=now+500;
        for(auto& shelf:cats)if(shelf.kind=="downloads"){int keep=shelf.sel;requestFeed(shelf,3);shelf.sel=shelf.feed.items.empty()?0:std::clamp(keep,0,int(shelf.feed.items.size())-1);}
      } }
    auto localRevision=localUI.submitted;
    localUI.tick(toast,toastUntil,now,settings.lang);
    if(localRevision!=localUI.submitted) for(auto& shelf:cats)if(shelf.kind=="local_later" || shelf.kind=="local_history"){requestFeed(shelf,3);if(!shelf.feed.items.empty())shelf.sel=std::clamp(shelf.sel,0,int(shelf.feed.items.size())-1);else shelf.sel=0;}
    nav.refreshLocal(g,settings.lang);
    // Mini controle do celular: entra antes de tudo para valer como o controle (sons, pulso, navegação).
    {
      std::string remoteKey;
      if (phoneSearch.takeKey(remoteKey) && (remoteKey == "playpause" || remoteKey == "volup" || remoteKey == "voldown")) {
        // Pausa y volumen del móvil: actúan sobre lo que suena, en cualquier pantalla.
        if (remoteKey == "playpause") {
          if (pl.state != player::IDLE && pl.state != player::ENDED && pl.state != player::FAILED && (!pl.waiting() || pl.paused)) {
            if (pl.live && pl.paused) resumeLive(); else pl.setPaused(!pl.paused);
            if (screen == PLAYER) playerUI.touch(now);
            LOG("remoto-celular: %s", pl.paused ? "pausa" : "reanuda");
          }
        } else {
          settings.volume = pl.setVolumePercent(settings.volume + (remoteKey == "voldown" ? -5 : 5)); saveSettings();
          toast = std::string(tr(K::SettingVolume)) + ": " + std::to_string(settings.volume) + "%"; toastUntil = now + 1500;
          LOG("remoto-celular: volume %d", settings.volume);
        }
      } else if (!remoteKey.empty()) {
        int b = remoteKey == "up" ? Input::UP : remoteKey == "down" ? Input::DOWN : remoteKey == "left" ? Input::LEFT :
                remoteKey == "right" ? Input::RIGHT : remoteKey == "ok" ? Input::A : Input::B;
        in.fired[b] = true;
        if (screen == PLAYER) playerUI.touch(now);  // mostra a barra como faria o controle
      }
    }
    ui::cardNow = now;
    if (in.fired[Input::A] && !railFocus && ((screen == HOME && zone == 0) || screen == NAV)) ui::cardPressAt = now;
    if ((in.fired[Input::A] || in.fired[Input::DOWN]) && !railFocus && screen == HOME && zone == 1 && !inResults) ui::cardPressAt = now;
    // ---------------------------------------------------------------- busca enviada pelo celular
    phoneSearch.lang = int(settings.lang);
    if (progressUI.open && (progressUI.tab == progui::ProgressUI::TAB_INVITE || progressUI.tab == progui::ProgressUI::TAB_LINK)) progressUI.phoneUrl = phoneSearch.url();
    if (progressUI.wantsCode()) {  // Convidar esperando um código: o texto do celular vira o código
      std::string phoneCode;
      if (phoneSearch.take(phoneCode)) { LOG("convite: codigo pelo celular (%u bytes)", unsigned(phoneCode.size())); progressUI.typeCode(phoneCode); }
    } else if (screen != PLAYER && !searchUI.filterOpen) {
      std::string phoneQuery;
      if (phoneSearch.take(phoneQuery)) {
        LOG("busca-celular: abrindo busca (%u bytes)", unsigned(phoneQuery.size()));
        if (screen != SEARCH) searchMusic = false;
        doSearch(phoneQuery);
        uiSound.play(uisound::SUBMIT);
        toast = tr(K::PhoneSearchReceived) + phoneQuery; toastUntil = now + 3000;
      }
    }
    // ---------------------------------------------------------------- lógica por tela
    // Sons de navegação: compara o foco antes e depois das teclas deste quadro.
    auto focusSignature = [&]() {
      uint64_t h = 1469598103934665603ull;
      auto mixIn = [&](long v) { h = (h ^ uint64_t(v)) * 1099511628211ull; };
      const Shelf& shelf = inResults ? results : cats[(size_t)cat];
      mixIn(screen); mixIn(railFocus); mixIn(railSel); mixIn(settingsRow); mixIn(sponsorUI.open); mixIn(sponsorUI.row);
      mixIn(zone); mixIn(cat); mixIn(inResults); mixIn(shelf.sel); mixIn(phonePanel); mixIn(speakerPicker.selected);
      mixIn(searchUI.shift); mixIn(searchUI.keyRow); mixIn(searchUI.keyCol); mixIn(searchUI.listFocus); mixIn(searchUI.selected);
      mixIn(searchUI.filterOpen); mixIn(searchUI.filterRow); mixIn(localUI.selected); mixIn(nav.menu); mixIn(nav.menuSel);
      if (!nav.pages.empty()) { const auto& p = nav.page(); mixIn(p.sel); mixIn(p.zone); mixIn(p.tabSel); mixIn(p.channelSel); mixIn(p.shelf); }
      // Valores de Configuração: mudar um valor com esquerda/direita conta como movimento, não como borda.
      mixIn(settings.cols); mixIn(settings.videoMode); mixIn(int(settings.lang)); mixIn(settings.hideShorts); mixIn(settings.errorReports); mixIn(settings.detailedReports);
      mixIn(settings.outputHeight); mixIn(settings.originalAudio); mixIn(settings.textSize); mixIn(settings.videoFill);
      mixIn(settings.uiSounds); mixIn(settings.animations); mixIn(settings.rgbSelector); mixIn(settings.playerBar); mixIn(settings.androidColor); mixIn(settings.sponsorBlock); mixIn(long(settings.sponsorCategories)); mixIn(nestOut); mixIn(nestOffsetMs); mixIn(sleepChoice);
      return h;
    };
    bool soundScreen = screen != PLAYER;
    for (int b = 0; b < Input::N; ++b) if (in.fired[b]) haptics::touched(now);
    auto cardFocus = [&]() -> int {  // miniatura com o foco (0 = o foco não está numa miniatura)
      if (railFocus) return 0;
      if (screen == HOME && zone == 0) return 1 + (inResults ? results : cats[(size_t)cat]).sel;
      if (screen == NAV && !nav.menu && !nav.pages.empty() && nav.page().zone == 3) return 1 + nav.page().sel;
      return 0;
    };
    const int cardBefore = cardFocus();
    const bool tapPaused = pl.paused, tapSeek = seekHold.active; const uint64_t tapJump = jumpShowUntil;
    const bool tapA = in.fired[Input::A] || in.fired[Input::X] || in.fired[Input::Y] || in.fired[Input::START] || in.fired[Input::BACK];
    const bool tapMove = in.fired[Input::LB] || in.fired[Input::RB];
    bool soundDir = in.fired[Input::UP] || in.fired[Input::DOWN] || in.fired[Input::LEFT] || in.fired[Input::RIGHT];
    bool soundA = in.fired[Input::A], soundB = in.fired[Input::B];
    uint64_t soundBefore = soundScreen ? focusSignature() : 0;
    int soundRail = railSel; bool soundRailFocus = railFocus;
    unsigned soundCategories = settings.sponsorCategories; bool soundSponsorGrid = sponsorUI.open && sponsorUI.row > 0;
    // código de pareamento e quem está conectado pelo Transmitir (o código troca a cada 5 min)
    if (net::serverEnabled && !pl.directSpeaker.configured() && now >= nestInfoAt) { control.add({5, "/api/nest/info", 0}); nestInfoAt = now + 60000; }
    if (!accountBusy && now >= accountAt) requestAccount("/api/account");
    bool alternateKeyboard=settings.lang==i18n::Lang::AR && latinKeyboard;
    auto keyboardText=[&](K k) { return i18n::get(alternateKeyboard ? i18n::Lang::EN : settings.lang,k); };
    const char* abcKeys[] = {keyboardText(K::Keyboard1), keyboardText(K::Keyboard2), keyboardText(K::Keyboard3), keyboardText(K::Keyboard4)};
    searchUI.setPc(settings.pcKeyboard);
    const char* const* keys = settings.pcKeyboard ? SearchUI::pcRows(alternateKeyboard ? i18n::Lang::EN : settings.lang) : abcKeys;
    if (screen == SEARCH) keys = searchUI.cased(keys);
    bool behindLive = screen == PLAYER && pl.live && (pl.paused || (pl.shownFrames &&
        (pl.liveDebt >= 1.0 || (pl.lastFrameMs && now > pl.lastFrameMs + 1000))));
    extras.poll();
    if (sponsorWorker.poll(sponsors,screen==PLAYER && pl.state==player::PLAYING && !pl.live && !nav.musicNow,now))
      LOG("SponsorBlock: %u trechos pos=%.3f estado=%d %s",(unsigned)sponsors.segments.size(),pl.position(),(int)pl.state,sponsorWorker.diagnostic.line().c_str());
    if (screen==PLAYER && !pl.live && !nav.musicNow && !shutdownAt) {
      auto action=sponsors.update(pl.position(),pl.duration,now,settings.sponsorBlock,pl.state==player::PLAYING && !pl.paused);
      if (action) sponsorSeek(action);
    }
    if (spkTest.on) {  // 6.6: ruído em cada alto-falante, em roda: FL, C, FR, BR, BL, subwoofer
      if (screen != SETTINGS || settingsRow != 50 || settings.surround != audio::SURROUND51) spkTest.on = false;
      else if (now >= spkTest.next) {
        static const int order[6] = {0, 2, 1, 5, 4, 3};
        const int ch = order[spkTest.step++ % 6];
        const int db = ch == 2 ? settings.spkCenter : ch == 4 || ch == 5 ? settings.spkRear : ch == 3 ? settings.spkSub : 0;
        uiSound.testTone(1 << ch, std::pow(10.f, db / 20.f)); spkTest.mask = 1 << ch; spkTest.litAt = now; spkTest.next = now + 1500;
      }
    }
    // 7.1: juegos de la Música: avanzan con el tiempo que la vista previa sonó de verdad
    if (mg.mode && screen != NAV) mg.mode = musichub::NONE;
    if (mg.audio && !mg.mode) gameStop();
    if (mg.audio) {
      if (pl.state == player::PLAYING && !pl.paused && !pl.waiting()) mg.played += ui::dt60 * 16.667f;
      const bool over = pl.state == player::ENDED || pl.state == player::FAILED;
      if (mg.mode == musichub::DISCOVER && !mg.done && (mg.played >= musichub::PREVIEW_MS || over)) discoverNext(false);
      else if (mg.mode == musichub::QUIZ && !mg.answerAt) { if (over && mg.played < 1000) quizRound(); else if (mg.played >= musichub::QUIZ_MS || over) quizAnswer(-1); }
    }
    if (mg.mode == musichub::QUIZ && mg.answerAt && now - mg.answerAt > 1800) quizRound();
    if (mmini.on && (screen == PLAYER || settings.musicMini == 0 || !nav.musicSession)) {
      mmini.on = false;  // abrió la canción, apagó la opción o la música terminó por otro camino
      LOG("musica mini: se apaga (pantalla %d, opcion %d, sesion %d, cola local %d, estado %d)", int(screen), settings.musicMini, int(nav.musicSession), int(nav.localQueue), int(pl.state));
      if (screen != PLAYER && nav.musicSession && nav.localQueue) { const Screen keep = screen; const bool rf = railFocus; leaveMusic(); screen = keep; railFocus = rf; }
    }
    if (mmini.on) {
      // 6.5: mini reproductor de música: R3 vuelve a la canción, L3 la para; tarjeta y disco se mueven con el stick derecho
      const int st = std::clamp(settings.musicMini, 1, 3);
      const float mw = st == 1 ? std::min(384.f + (ui::large ? 40.f : 0.f), ui::W - 48) : 132, mh = st == 1 ? miniCardH() + 10 + miniHintH() : 132;
      const float bottomBar = 64 + (ui::large ? 12 : 0);  // as dicas da tela ficam embaixo: o mini não as cobre
      if (st != 3 && (stickX != 0 || stickY != 0)) { mmini.x += stickX * 16 * ui::dt60; mmini.y += stickY * 16 * ui::dt60; }
      if (mmini.x < 0 || mmini.style != st) { mmini.style = st; mmini.x = ui::W - mw - 32; mmini.y = ui::H - mh - bottomBar; }
      mmini.x = std::clamp(mmini.x, 24.f, std::max(24.f, ui::W - mw - 24)); mmini.y = std::clamp(mmini.y, 24.f, std::max(24.f, ui::H - mh - bottomBar));
      if (in.hit(Input::RS)) {
        mmini.on = false; uiSound.play(uisound::SELECT); LOG("musica mini: abrir la cancion");
        backTo = screen; screen = PLAYER; nav.musicNow = true; railFocus = false; playerUI.reset(SDL_GetTicks());
      } else if (in.hit(Input::LS)) {
        LOG("musica mini: cerrar"); uiSound.play(uisound::BACK);
        const Screen keep = screen; const bool rf = railFocus; mmini.on = false; leaveMusic(); screen = keep; railFocus = rf;
      }
    }
    if (pip.on && screen == PLAYER) pip.on = false;
    if (pip.on) {
      // Analógico direito move a miniatura (mais rápido quanto mais inclinado); fica dentro da tela.
      const float pw = 384, ph = 216;
      if (stickX != 0 || stickY != 0) { pip.x += stickX * 16 * ui::dt60; pip.y += stickY * 16 * ui::dt60; }
      pip.x = std::clamp(pip.x, 24.f, ui::W - pw - 24); pip.y = std::clamp(pip.y, 24.f, ui::H - ph - 64);
      const bool ended = pl.state == player::ENDED || pl.state == player::FAILED;
      if (in.hit(Input::RS) && !ended) {  // ampliar: volta à tela cheia na qualidade de sempre, do mesmo ponto
        pip.on = false; double pos = pl.live ? 0 : pl.position(); bool paused = pl.paused;
        LOG("miniatura: ampliar em %.3f", pos); uiSound.play(uisound::SELECT);
        startVideo(playing, pos, playerFromRemote); pl.setPaused(paused);
      } else if (in.hit(Input::LS) || ended) {  // fechar (ou o vídeo acabou): para e fica onde está
        LOG("miniatura: fechar (%s)", ended ? "fim" : "L3"); uiSound.play(uisound::BACK);
        const Screen keep = screen; pip.on = false; stopVideo(); screen = keep;
      }
    }
    int optionCount = behindLive ? PlayerUI::COUNT : PlayerUI::EDGE;
    if (playerUI.selected >= optionCount) playerUI.selected = PlayerUI::CHANNEL;
    if (shutdownAt) {
      if (now >= shutdownAt) {
        if (powerDownXbox()) quit = true;
        else { shutdownAt = 0; toast = tr(K::SleepError); toastUntil = now + 6000; }
      }
    } else if (recap.open) {
      const int n = (int)recap.slides.size();
      if (in.hit(Input::B) || in.hit(Input::BACK)) { recap.open = false; uiSound.play(uisound::BACK); }
      else if (in.hit(Input::A) || in.hit(Input::RIGHT) || in.hit(Input::RB)) {
        if (recap.slide + 1 < n) { ++recap.slide; recap.slideAt = now; uiSound.play(uisound::MOVE); } else { recap.open = false; uiSound.play(uisound::BACK); }
      } else if ((in.hit(Input::LEFT) || in.hit(Input::LB)) && recap.slide > 0) { --recap.slide; recap.slideAt = now; uiSound.play(uisound::MOVE); }
      for (int b = 0; b < Input::N; ++b) in.fired[b] = false;
    } else if (recap.prompt) {
      if (in.hit(Input::A)) { recap.prompt = false; markRecapSeen(recapYear()); openRecap(now); uiSound.play(uisound::SELECT); }
      else if (in.hit(Input::B) || in.hit(Input::BACK)) { recap.prompt = false; markRecapSeen(recapYear()); uiSound.play(uisound::BACK); }
      for (int b = 0; b < Input::N; ++b) in.fired[b] = false;
    } else if (subsNote.open) {  // aviso das inscrições: A/Y abre, B depois; enquanto a bolinha voa, nada passa
      if (!subsNote.closing) {
        const bool go = in.hit(Input::A) || in.hit(Input::Y), later = in.hit(Input::B) || in.hit(Input::BACK);
        if (go || later) { subsNote.closing = true; subsNote.go = go; subsNote.closeAt = now; subsPop.at = now + 650; uiSound.play(go ? uisound::SELECT : uisound::BACK); }
      }
      for (int b = 0; b < Input::N; ++b) in.fired[b] = false;
    } else if (usbNotice.input(in)) {
    } else if (progressUI.welcomeInput(in)) {
    } else if (progressUI.chestInput(in)) {
    } else if (progressUI.spinInput(in)) {
    } else if (cacheNotice.input(in)) {
    } else if (thanksUI.input(in)) {
    } else if (progressUI.shareInput(in)) { playerUI.touch(now);
    } else if (updateUI.input(updater,in,screen==HOME && !phonePanel && !loginPanel && !logoutPanel && !accountsPanel && !nav.menu && !localUI.resume && localUI.clear<0 && !sleepPanel && !sleepWarning && !shutdownAt,screen==SETTINGS && !localUI.resume && localUI.clear<0 && !speakerPicker.open && !loginPanel && !logoutPanel && !accountsPanel && !reportUI.open)) {
    } else if (sleepWarning) {
      if (in.hit(Input::A) && !sleepPending) { requestSleep("/api/sleep/add?min=15"); sleepApplied = sleepChoice = 1; uiSound.play(uisound::ON); }
      if (in.hit(Input::B) && !sleepPending) { requestSleep("/api/sleep/cancel"); sleepApplied = sleepChoice = 0; uiSound.play(uisound::OFF); }
    } else if (sleepPanel) {
      // Pastilhas 4×2: ←→ andam, ↑↓ trocam de fila; nas bordas a pastilha balança.
      bool l = in.hit(Input::LEFT), r = in.hit(Input::RIGHT), u = in.hit(Input::UP), d = in.hit(Input::DOWN);
      int before = sleepChoice;
      if (l && sleepChoice % 4 > 0) --sleepChoice;
      if (r && sleepChoice % 4 < 3) ++sleepChoice;
      if (u && sleepChoice >= 4) sleepChoice -= 4;
      if (d && sleepChoice < 4) sleepChoice += 4;
      if (l || r || u || d) {
        if (sleepChoice != before) uiSound.play(uisound::MOVE);
        else { sleepView.bumpAt = now; sleepView.bumpDir = l ? -1 : r ? 1 : 0; uiSound.play(uisound::BUMP); }
      }
      if (in.hit(Input::A) && !sleepPending) {
        applySleep(); sleepApplied = sleepChoice; sleepView.applyAt = now; ui::cardPressAt = now;
        uiSound.play(sleepChoice ? uisound::ON : uisound::OFF);
        if (!sleepChoice) toast = tr(K::SleepCancelled);
        else if (sleepChoice == 7) toast = tr(K::SleepAtEnd);
        else { std::string at = clockIn(sleepMinutes[sleepChoice] * 60.0);
               toast = at.empty() ? std::string(tr(K::SleepIn)) + std::to_string(sleepMinutes[sleepChoice]) + " min" : std::string(tr(K::SleepAtTime)) + at; }
        toastUntil = now + 2500;
      }
      if (in.hit(Input::B)) { sleepPanel = false; uiSound.play(uisound::BACK); }
      playerUI.touch(now);
    } else if (ratePanel && (screen != PLAYER || pl.state == player::FAILED)) {
      ratePanel = false;  // o vídeo parou ou falhou com o painel aberto: o A não pode avaliar por trás da grade
    } else if (ratePanel) {
      if (in.hit(Input::LEFT) || in.hit(Input::RIGHT)) rateSel = 1 - rateSel;
      if (in.hit(Input::A)) {
        // apertar de novo o que já está marcado desfaz, como no app do YouTube
        bool same = likeState == (rateSel == 0 ? "LIKE" : "DISLIKE");
        control.add({5, "/api/video/" + playing.id + "/rate?r=" + (same ? "none" : rateSel == 0 ? "like" : "dislike"), 0});
        ratePanel = false;
      }
      if (in.hit(Input::B) || in.hit(Input::DOWN)) ratePanel = false;
      overlayUntil = now + 4000;
    } else if (screen == PLAYER && playerUI.panel != PlayerUI::NONE) {
      if (in.hit(Input::B)) { if (playerUI.panel == PlayerUI::COMMENTS_PANEL) uiSound.play(uisound::BACK); playerUI.panel = PlayerUI::NONE; }
      else if (playerUI.panel == PlayerUI::COMMENTS_PANEL) {
        // Lista animada: ↑↓ move (rolando por dentro de comentários longos), A abre/fecha respostas,
        // LB/RB troca a ordem; a próxima página carrega sozinha perto do fim.
        int count=(int)extras.page.items.size(), last=count-(extras.page.error.empty() || !count ? 1 : 0), before=extras.selected;
        float innerBefore=commentsView.inner;
        bool down=in.hit(Input::DOWN), up=in.hit(Input::UP), lb=in.hit(Input::LB), rb=in.hit(Input::RB), a=in.hit(Input::A);
        if (down) {
          if (commentsView.overflow>0 && commentsView.inner<commentsView.overflow-1) commentsView.inner=std::min(commentsView.overflow,commentsView.inner+commentsView.step);
          else if (extras.selected<last) ++extras.selected;
        }
        if (up) {
          if (commentsView.inner>0) commentsView.inner=std::max(0.f,commentsView.inner-commentsView.step);
          else if (extras.selected>0) --extras.selected;
        }
        if (up || down) uiSound.play(extras.selected!=before || commentsView.inner!=innerBefore ? uisound::MOVE : uisound::BUMP);
        if (lb || rb) {
          if (rb!=extras.newest && !(lb && rb)) { extras.sort(rb); commentsView.selAt=now; uiSound.play(uisound::ON); }
          else uiSound.play(uisound::BUMP);
        }
        if (a) {
          ui::cardPressAt=now;
          if (extras.selected<count) {
            const auto& cm=extras.page.items[extras.selected];
            if (cm.replyToken.empty()) uiSound.play(uisound::BUMP);
            else if (extras.repliesFor==cm.id) { extras.repliesFor.clear(); extras.replies={}; extras.repliesLoading=false; uiSound.play(uisound::OFF); }
            else { extras.requestReplies(cm); uiSound.play(uisound::SELECT); }
          } else if (!extras.loading) { extras.request(count>0 && !extras.page.continuation.empty()); uiSound.play(uisound::SELECT); }
        }
      } else if (playerUI.panel == PlayerUI::CHAPTERS_PANEL) {
        // Lista de capítulos: ↑↓ escolhem, A salta para o início do capítulo escolhido.
        const int n = (int)captions.chapters.size();
        int mv = in.hit(Input::DOWN) ? 1 : in.hit(Input::UP) ? -1 : 0;
        if (in.hit(Input::RB)) mv = 4; else if (in.hit(Input::LB)) mv = -4;
        in.hit(Input::LEFT); in.hit(Input::RIGHT);
        if (mv && n) {
          const int to = std::clamp(playerUI.panelSel + mv, 0, n - 1);
          uiSound.play(to != playerUI.panelSel ? uisound::MOVE : uisound::BUMP); playerUI.panelSel = to; chapterMoveAt = now;
        }
        if (in.hit(Input::A) && n && pl.state != player::CONNECTING && pl.state != player::FAILED && !pl.live) {
          const int c = std::clamp(playerUI.panelSel, 0, n - 1); const double to = captions.chapters[(size_t)c].start; const bool paused = pl.paused;
          LOG("capitulos: lista, salto para %d (%.1f)", c + 1, to); uiSound.play(uisound::SELECT);
          startVideo(playing, to, playerFromRemote); pl.setPaused(paused);
          chapterToast = c; chapterToastAt = now; playerUI.panel = PlayerUI::NONE; playerUI.touch(now);
        }
      } else if (playerUI.panel == PlayerUI::SPEED_PANEL) {
        bool back=in.hit(Input::UP) | in.hit(Input::LEFT), fwd=in.hit(Input::DOWN) | in.hit(Input::RIGHT);
        if (back || fwd) {
          int to=std::clamp(playerUI.panelSel+(fwd ? 1 : -1),0,7);
          uiSound.play(to!=playerUI.panelSel ? uisound::MOVE : uisound::BUMP); playerUI.panelSel=to;
        }
        if (in.hit(Input::A) && !pl.live && !pl.waiting()) {
          uiSound.play(uisound::SELECT);
          { std::string label=audio::speedLabels[playerUI.panelSel]; toast=std::string(tr(K::PlaybackSpeed))+": "+label; toastUntil=now+2000; }
          double speed=audio::speeds[playerUI.panelSel], pos=pl.position(); bool paused=pl.paused;
          bool changed=pl.speed!=speed;
          if (changed) {
            pl.halt(); pl.speed=speed;
            startVideo(playing,pos,playerFromRemote); pl.setPaused(paused);
            LOG("velocidade: %.2fx em %.3f, som TV=%d",speed,pos,speed!=1);
            if (nestOut && speed!=1) { toast=tr(K::SpeedTV); toastUntil=now+5000; }
          }
          playerUI.panel=PlayerUI::NONE; playerUI.options=true;
        }
      } else if (playerUI.panel == PlayerUI::CAPTIONS) {
        if (in.hit(Input::UP)) playerUI.panelSel = 0;
        if (in.hit(Input::DOWN)) playerUI.panelSel = 1;
        int direction = in.hit(Input::LEFT) ? -1 : in.hit(Input::RIGHT) ? 1 : 0;
        if (captions.failed && in.hit(Input::A) && !captionLoader.loading)
          captionLoader.request(srv, playing.id, i18n::code(settings.lang), settings.captionLang, nullptr, pl.direct);
        else if (!playerUI.panelSel && !captions.cues.empty() && (direction || in.hit(Input::A))) {
          settings.captions = !settings.captions; saveSettings();
        } else if (playerUI.panelSel && !captions.tracks.empty() && !captionLoader.loading && (direction || in.hit(Input::A))) {
          int index = 0;
          for (size_t i = 0; i < captions.tracks.size(); i++) if (captions.tracks[i].code == captions.selected) index = (int)i;
          index = (index + (direction ? direction : 1) + (int)captions.tracks.size()) % (int)captions.tracks.size();
          settings.captionLang = captions.tracks[(size_t)index].code; settings.captions = true; saveSettings();
          captionLoader.request(srv, playing.id, i18n::code(settings.lang), settings.captionLang, nullptr, pl.direct);
          captions.cues.clear(); captionIndex = -1; captionLines.clear();
        }
      } else {
        int count = playerUI.panel == PlayerUI::QUALITY ? offeredQualities.count : playerUI.panel==PlayerUI::TRACKS ? (int)audioTracks.size() : 2;
        if (playerUI.panel == PlayerUI::QUALITY) {  // lista animada: para nas pontas com "batida"
          bool up=in.hit(Input::UP) | in.hit(Input::LEFT), down=in.hit(Input::DOWN) | in.hit(Input::RIGHT);
          if (up || down) {
            int to=std::clamp(playerUI.panelSel+(down ? 1 : -1),0,count-1);
            uiSound.play(to!=playerUI.panelSel ? uisound::MOVE : uisound::BUMP); playerUI.panelSel=to;
          }
        }
        if (in.hit(Input::UP) || in.hit(Input::LEFT)) playerUI.panelSel = (playerUI.panelSel + count - 1) % count;
        if (in.hit(Input::DOWN) || in.hit(Input::RIGHT)) playerUI.panelSel = (playerUI.panelSel + 1) % count;
        if (in.hit(Input::A)) {
          bool change = false;
          if (playerUI.panel == PlayerUI::QUALITY) {
            int mode=offeredQualities.modes[playerUI.panelSel];
            change = mode != settings.videoMode; settings.videoMode=mode;
            uiSound.play(uisound::SELECT);
            toast=std::string(tr(K::QualityChanging))+tr(videoModeLabel(mode))+"…"; toastUntil=now+2200;
          } else if (playerUI.panel==PlayerUI::TRACKS && playerUI.panelSel < (int)audioTracks.size()) {
            bool wasPaused=pl.paused;
            std::string track=audioTracks[playerUI.panelSel].code;
            double position=pl.position();
            startVideo(playing,pl.live ? 0 : position,playerFromRemote,track);
            if (wasPaused) pl.setPaused(true);
            LOG("audio: faixa %s em %.3f s",track.c_str(),position);
          } else if (playerUI.panelSel && pl.speed!=1) { toast=tr(K::SpeedNest); toastUntil=now+3500;
          } else if (!playerUI.panelSel || nestAvailable) {
            bool speaker = playerUI.panelSel == 1;
            change = speaker != pl.nest; nestOut = speaker; nestSkip = false;
          } else { toast = tr(K::NoSpeaker); toastUntil = now + 3000; }
          if (change) { bool paused=pl.paused;startVideo(playing, pl.live ? 0 : pl.position(), playerFromRemote);pl.setPaused(paused);saveSettings(); }
          playerUI.options = true; playerUI.panel = PlayerUI::NONE;
        }
      }
      playerUI.touch(now);
    } else if (screen == PLAYER && nextAt) {
      // ←→ escolhem entre o destaque e as outras sugestões (pausa a contagem), A assiste, X repete, B cancela.
      int n = std::max(1, std::min<int>(4, (int)upNextList.size()));
      bool l = in.hit(Input::LEFT) | in.hit(Input::UP), r = in.hit(Input::RIGHT) | in.hit(Input::DOWN);
      bool a = in.hit(Input::A) | in.hit(Input::START), x = in.hit(Input::X), b = in.hit(Input::B) | in.hit(Input::BACK);
      if (nextView.zoomAt) {}
      else if (a) {
        if (nextView.focus > 0 && nextView.focus < (int)upNextList.size()) {
          std::swap(upNextList[0], upNextList[(size_t)nextView.focus]); upNext = upNextList[0];
          nextView.focus = 0; nextView.heroAt = now; nextView.paused = true; nextView.pauseLeft = 8000; nextView.idleAt = now;
        } else { nextView.zoomAt = now; nextView.paused = false; }
        ui::cardPressAt = now; uiSound.play(uisound::SELECT);
      } else if (x) { nextAt = 0; uiSound.play(uisound::SELECT); Video v = playing; startVideo(v, 0, false); }
      else if (b) { nextAt = 0; uiSound.play(uisound::BACK); stopVideo(); }
      else if (l || r) {
        int nf = std::clamp(nextView.focus + (r ? 1 : -1), 0, n - 1);
        if (nf != nextView.focus) {
          nextView.focus = nf;
          if (!nextView.paused) { nextView.paused = true; nextView.pauseLeft = nextAt > now ? nextAt - now : 0; }
          nextView.idleAt = now; haptics::ui(haptics::CARD); uiSound.play(uisound::MOVE);
        } else uiSound.play(uisound::BUMP);
      }
    } else if (mg.mode && screen == NAV) {  // 7.1: juegos y listas de la Música
      const bool a = in.hit(Input::A), b = in.hit(Input::B), x = in.hit(Input::X);
      const bool l = in.hit(Input::LEFT), r = in.hit(Input::RIGHT), u = in.hit(Input::UP), d = in.hit(Input::DOWN);
      if (b) { gameStop(); mg.mode = musichub::NONE; musicStats.save(); uiSound.play(uisound::BACK); }
      else if (mg.mode == musichub::DISCOVER) {
        if (mg.done) { if (a) { playList(mg.picked, tr(K::MusicDiscovered)); uiSound.play(uisound::SELECT); } }
        else if (a || r) discoverNext(true);
        else if (x || l) discoverNext(false);
      } else if (mg.mode == musichub::BOARD) boardInput(l, r, u, d, a);
      else if (mg.mode == musichub::WEEKLY) weeklyInput(u, d, a);
      else if (mg.mode == musichub::QUIZ) {
        if (!mg.answerAt) {
          const int before = mg.sel;
          if (r && mg.sel % 2 == 0 && mg.sel + 1 < (int)mg.opts.size()) ++mg.sel;
          if (l && mg.sel % 2 == 1) --mg.sel;
          if (d && mg.sel + 2 < (int)mg.opts.size()) mg.sel += 2;
          if (u && mg.sel >= 2) mg.sel -= 2;
          if (mg.sel != before) uiSound.play(uisound::MOVE); else if (l || r || u || d) uiSound.play(uisound::BUMP);
          if (a) quizAnswer(mg.sel);
        } else if (a && now - mg.answerAt > 300) quizRound();
      }
    } else if (loginPanel) {
      if (in.hit(Input::B)) {
        loginPanel = false; accountAt = now + 60000;
        if (accFromAdd) { accFromAdd = false; accountAt = now; accountsPanel = true; accountsAsk = -1; accountsSel = 0; accountsOpenAt = now; accRowsInit = false; accFocusY = -1; }  // 7.1: cancelou "Agregar cuenta": volta às contas
      }
      if (in.hit(Input::A) && !accountBusy && loginError != K::None) {
        loginError = K::None;
        requestAccount(account.state == Account::PENDING ? "/api/account" : "/api/account/login");
      }
    } else if (accountsPanel) {  // 7.1: Cuentas
      const int rows = (int)savedAccounts.size() + (savedAccounts.size() < 6 ? 1 : 0);
      accountsSel = std::clamp(accountsSel, 0, std::max(0, rows - 1));
      if (accountsAsk >= 0) {
        if (in.hit(Input::B) && !accountBusy) { accountsAsk = -1; uiSound.play(uisound::BACK); }
        if (in.hit(Input::A) && !accountBusy && accountsAsk < (int)savedAccounts.size()) {
          const std::string path = "/api/account/remove?slot=" + std::to_string(savedAccounts[(size_t)accountsAsk].slot);
          requestAccount(path.c_str());
        }
      } else if (!accountBusy) {
        if (in.hit(Input::B)) accountsPanel = false;
        if (in.hit(Input::UP)) { if (accountsSel > 0) { --accountsSel; uiSound.play(uisound::MOVE, 1 + accountsSel * .05f); } else { uiSound.play(uisound::BUMP); accShakeAt = now; } }
        if (in.hit(Input::DOWN)) { if (accountsSel < rows - 1) { ++accountsSel; uiSound.play(uisound::MOVE, 1 + accountsSel * .05f); } else { uiSound.play(uisound::BUMP); accShakeAt = now; } }
        const bool onAdd = accountsSel >= (int)savedAccounts.size();
        if (in.hit(Input::A)) {
          if (onAdd) { accountsPanel = false; loginPanel = true; loginError = K::None; accFromAdd = true; requestAccount("/api/account/add"); }
          else if (savedAccounts[(size_t)accountsSel].active) accountsPanel = false;
          else { const std::string path = "/api/account/switch?slot=" + std::to_string(savedAccounts[(size_t)accountsSel].slot); requestAccount(path.c_str()); accSwitchSlot = savedAccounts[(size_t)accountsSel].slot; }
          uiSound.play(uisound::SELECT); accPopV[accountsSel & 7] += 9;
        }
        if (in.hit(Input::X) && !onAdd) { accountsAsk = accountsSel; accShakeAt = now; accAskAt = now; uiSound.play(uisound::BUMP); }
      }
    } else if (reportUI.open) {
      if (const int s = reportUI.input(in)) uiSound.play(s == 1 ? uisound::MOVE : s == 2 ? uisound::SELECT : uisound::BACK);
    } else if (logoutPanel) {
      if (in.hit(Input::B) && !accountBusy) logoutPanel = false;
      if (in.hit(Input::A) && !accountBusy) requestAccount("/api/account/logout");
    } else if (quitPanel) {
      if (in.hit(Input::B)) quitPanel = false;
      else if (in.hit(Input::A)) { quitPanel = false; quit = true; LOG("sair: confirmado"); }
    } else if (phonePanel) {
      if (in.hit(Input::A) || in.hit(Input::B)) phonePanel = false;
    } else if (searchUI.filterOpen) {
      if (searchUI.filterInput(in) && screen==NAV && !nav.pages.empty() && nav.page().kind=="search") {
        auto& p=nav.page();
        if (p.filters!=searchUI.filters) { p.filters=searchUI.filters; p.filterLabel.clear(); p.sel=0; p.scroll=0; nav.load(navWorker,settings.lang); }
      }
    } else if (localUI.resume || localUI.clear>=0) {
      if(in.hit(Input::UP))localUI.selected=0;
      if(in.hit(Input::DOWN))localUI.selected=1;
      if(in.hit(Input::B)){localUI.resume=false;localUI.clear=-1;}
      else if(in.hit(Input::A)){
        if(localUI.resume){auto v=localUI.pending;double pos=localUI.selected?0:localUI.resumeAt;localUI.resume=false;startVideo(v,pos,false);}
        else {if(localUI.selected){localUI.library.clear(localUI.clear==0);localUI.ask();toast=tr(K::LocalSaving);toastUntil=now+2500;}localUI.clear=-1;}
      }
    } else if (nav.menu) {
      if (in.hit(Input::UP) && nav.menuSel > 0) nav.menuSel--;
      if (in.hit(Input::DOWN) && nav.menuSel < (account.signedIn()?4:3)) nav.menuSel++;
      if (in.hit(Input::B)) nav.menu = false;
      if (in.hit(Input::A) && !nav.busy) {
        const auto item = nav.menuItem;
        if (nav.menuSel == (account.signedIn()?4:3)) {
          // Descargar / Cancelar / Borrar / Reintentar
          DownloadEntry e; bool has = downloads.find(item.id, e);
          nav.menu = false;
          if (!has || e.state == DownloadEntry::FAILED) {
            bool added = downloads.add(item.id, item.title, item.channel, item.duration);
            toast = tr(added ? K::DownloadQueued : K::DownloadFull);
          } else { downloads.remove(item.id); toast = tr(K::DownloadRemoved); }
          toastUntil = now + 3000;
        } else if (nav.menuSel == 0) {
          nav.menu = false;
          if (!item.channelId.empty()) openNav("channel", item.channelId);
          else openChannelForVideo(item.id);
        } else if (nav.menuSel == 3 || (nav.menuSel==1 && !account.signedIn())) {
          localUI.library.toggle(LocalLibraryUI::entry(item.video()));localUI.ask();nav.menu=false;toast=tr(K::LocalSaving);toastUntil=now+2500;
        } else if (nav.menuSel == 1) {
          nav.action(navWorker, "/api/nav/action?action=later&id=" + item.id + "&lang=" + i18n::code(settings.lang));
        } else { nav.menu = false; openNav("radio", item.id, "", true); }
      }
    } else if (nav.unsubscribe) {
      if (in.hit(Input::B)) nav.unsubscribe = false;
      if (in.hit(Input::A) && !nav.busy) {
        nav.unsubscribe = false;
        nav.action(navWorker, "/api/nav/action?action=subscribe&id=" + nav.page().channelId + "&value=0&lang=" + i18n::code(settings.lang));
      }
    } else if (screen == NAV && !railFocus && !nav.pages.empty()) {
      auto& p = nav.page(); uint64_t currentPage = p.stamp;
      bool channel = p.kind == "channel";
      bool playlist = p.kind == "playlist" || p.kind == "music_playlist" || p.kind == "music_recent" || p.kind == "album" || p.kind == "radio" || p.kind == "later";
      bool tabs = channel || p.kind == "music" || p.kind == "music_search";
      if (p.kind=="search" && in.hit(Input::LB)) searchUI.beginFilters(p.filters);
      // Música: LB/RB cambian de pestaña (Inicio, Explorar, Biblioteca, Buscar; en la búsqueda los 6 filtros)
      if ((p.kind == "music" || p.kind == "music_search") && !p.loading) {
        int step = in.hit(Input::RB) ? 1 : in.hit(Input::LB) ? -1 : 0, maxTab = p.kind == "music" ? 3 : 5, to = std::clamp(p.tabSel + step, 0, maxTab);
        if (step && to != p.tabSel) {
          if (p.kind == "music" && to == 3) openSearch();
          else { p.tabSel = to; p.tab = p.tabSel == 1 ? "live" : p.tabSel == 2 ? "playlists" : "videos"; if (p.kind == "music") p.query = p.tabSel == 1 ? "explore" : p.tabSel == 2 ? "library" : ""; p.sel = 0; p.scroll = 0; nav.load(navWorker, settings.lang); }
        }
      }

      // Canal: LB/RB cambian el orden (Más recientes, Populares, Más antiguos) en Vídeos y En directo.
      if (channel && p.sortable && (p.tab == "videos" || p.tab == "live") && !p.loading && !nav.busy) {
        int step = in.hit(Input::RB) ? 1 : in.hit(Input::LB) ? 2 : 0;
        if (step) { p.sort = (p.sort + step) % 3; p.sel = 0; p.scroll = 0; uiSound.play(uisound::MOVE); LOG("canal: ordem %d", p.sort); nav.load(navWorker, settings.lang); }
      }
      int count = (int)p.items.size();
      if (p.musicHome()) { if (count) p.sel = std::clamp(p.sel, 0, count - 1); }
      else p.grid(ui::columns(4),settings.hideShorts);
      bool hasItems = p.musicHome() ? count != 0 : !p.rows.empty();
      bool left = in.hit(Input::LEFT), right = in.hit(Input::RIGHT), up = in.hit(Input::UP), down = in.hit(Input::DOWN), a = in.hit(Input::A);
      bool firstColumn = p.musicHome() && !p.shelves.empty() ? p.sel == p.shelves[p.shelf].first : p.gridPosition() == 0;
      if (left && (p.zone == 0 || (p.zone == 1 && p.tabSel == 0) || (p.zone == 2 && p.channelSel == 0) || (p.zone == 4 && (hub.row == 0 || (musichub::bandLayout(g).stacked && hub.game == 0))) || (p.zone == 3 && firstColumn))) {  // 7.1.3: en la banda, sólo desde el borde izquierdo
        railFocus = true; railSel = railPage();
      } else if (p.zone == 0) {
        if (down) p.zone = tabs ? 1 : !p.channels.empty() ? 2 : 3;
        if (a && !p.loading && !nav.busy) {
          if (channel) {
            if (!account.signedIn()) { toast = tr(K::AccountRequired); toastUntil = now + 4000; }
            else if (p.subscribed) nav.unsubscribe = true;
            else nav.action(navWorker, "/api/nav/action?action=subscribe&id=" + p.channelId + "&value=1&lang=" + i18n::code(settings.lang));
          } else if (playlist) {
            phonePlaybackSerial = 0;
            nav.queueStart.clear();
            nav.cancelQueue = false; nav.musicSession = p.music; nav.musicNow = false; nav.queueTitle = p.displayTitle.empty() ? p.title : p.displayTitle;
            nav.action(navWorker, "/api/nav/play?kind=" + p.kind + "&id=" + net::urlEncode(p.id) + "&lang=" + i18n::code(settings.lang));
          }
        }
      } else if (p.zone == 1) {
        int maxTab = channel ? 3 : p.kind == "music_search" ? 5 : p.kind == "music" ? 3 : 2, before = p.tabSel;
        if (left && p.tabSel > 0) p.tabSel--;
        if (right && p.tabSel < maxTab) p.tabSel++;
        if (up && (channel || playlist)) p.zone = 0;
        if (down || a) p.zone = down && nav.bandHere(p) && !musicTopChips(p) ? 4 : 3;
        if (p.tabSel != before) {
          p.tab = channel ? (p.tabSel==1 ? "shorts" : p.tabSel==2 ? "live" : p.tabSel==3 ? "playlists" : "videos") : p.tabSel == 1 ? "live" : p.tabSel == 2 ? "playlists" : "videos";
          if (p.kind == "music" && p.tabSel == 3) { p.tabSel = before; openSearch(); }  // Buscar abre la búsqueda de la Música
          else {
            if (p.kind == "music") p.query = p.tabSel == 1 ? "explore" : p.tabSel == 2 ? "library" : "";
            p.sort = 0; p.sel = 0; p.scroll = 0; nav.load(navWorker, settings.lang);
          }
        }
      } else if (p.zone == 2) {
        if (left && p.channelSel > 0) p.channelSel--;
        if (right && p.channelSel + 1 < (int)p.channels.size()) p.channelSel++;
        if (down) p.zone = 3;
        if (a && !p.channels.empty()) { const auto id = p.channels[(size_t)p.channelSel].id; openNav("channel", id); }
      } else if (p.zone == 4) {  // franja del regalo de bienvenida (sin sesión): A abre el inicio de sesión
        if (!nav.bandHere(p)) p.zone = 3;
        else {
          const bool chipsTop = musicTopChips(p);
          // 7.1: el centro de la Música se recorre por dentro; sólo sale por arriba de la mezcla o por abajo del Top 5 / Álbum
          const int leave = hubInput(left, right, up, down, a, in.hit(Input::X));
          if (leave < 0) { if (chipsTop) { p.zone = 3; p.shelf = 0; p.sel = p.shelves[0].selected; } else p.zone = 1; }
          else if (leave > 0) { p.zone = 3; p.shelf = std::min(chipsTop ? 1 : 0, (int)p.shelves.size() - 1); p.sel = p.shelves[(size_t)p.shelf].selected; }
          if (musicGuest && in.hit(Input::Y)) { progressUI.stripAction(0); uiSound.play(uisound::SELECT); }  // Y: iniciar sesión
        }
      } else {
        if (p.musicHome() && !p.shelves.empty()) {
          const int s0 = p.shelf; const bool chipsTop = musicTopChips(p);
          musicHomeMove(p, left, right, up, down);
          if (nav.bandHere(p)) {  // la franja queda entre las categorías y los estantes
            if (chipsTop && s0 == 0 && down) { p.zone = 4; p.shelf = 0; p.sel = p.shelves[0].selected; }
            else if (up && s0 == (chipsTop ? 1 : 0) && (chipsTop ? p.shelf == 0 : p.zone == 1)) { p.zone = 4; p.shelf = s0; p.sel = p.shelves[(size_t)s0].selected; }
          }
        } else {
          p.moveGrid(right ? 1 : left ? -1 : 0,0);
          if (up && !p.moveGrid(0,-1)) p.zone = !p.channels.empty() ? 2 : tabs ? 1 : channel || playlist ? 0 : 3;
          if (down) p.moveGrid(0,1);
        }
        if (a && hasItems && !p.loading) {
          const auto item = p.items[(size_t)p.sel];
          if (item.type == "video") {
            if (playlist && nav.nativePage()) {
              phonePlaybackSerial = 0;
              nav.queueStart = item.id; nav.cancelQueue = false; nav.musicSession = p.music; nav.musicNow = false; nav.queueTitle = p.displayTitle.empty() ? p.title : p.displayTitle;
              nav.action(navWorker,"/api/nav/play?kind="+p.kind+"&id="+net::urlEncode(p.id)+"&lang="+i18n::code(settings.lang));
            } else if (p.music) {  // canción suelta: suena ya y arma su cola de radio (como en YouTube Music), sin la página "Radio"
              phonePlaybackSerial = 0;
              nav.queueStart = item.id; nav.cancelQueue = false; nav.musicSession = true; nav.musicNow = false; nav.queueTitle = std::string(tr(K::MusicMixOf)) + " " + item.title;
              nav.action(navWorker,"/api/nav/play?kind=radio&id="+net::urlEncode(item.id)+"&lang="+i18n::code(settings.lang));
            }
            else requestVideo(item.video());
          } else if (item.type == "mixes") openNav("music", "", "mixes", true);
          else if (item.type == "history" || item.type == "later" || item.type == "uploads") openNav(item.type, "", "", p.music);
          else openNav(item.type == "playlist" && p.music ? "music_playlist" : item.type, item.id, "", p.music);
        }
        if (screen == NAV && nav.page().stamp == currentPage && in.hit(Input::START) && hasItems && p.items[(size_t)p.sel].type == "video") { nav.menuItem = p.items[(size_t)p.sel]; nav.menuSel = 0; nav.menu = true; }
      }
      if (screen == NAV && nav.page().stamp == currentPage && p.more && !p.loading) {
        bool needPage = p.sel >= count - 8 || (p.zone == 2 && p.channelSel >= (int)p.channels.size() - 4);
        if (p.musicHome()) needPage |= p.shelf + 3 >= (int)p.shelves.size();
        else if (p.rows.empty()) needPage = true;
        else if (p.gridRow()+2 >= (int)p.rows.size()) {
          const auto& row = p.rows[p.gridRow()];
          needPage |= !row.shorts || p.gridPosition()+8 >= (int)row.items.size();
        }
        if (needPage) nav.load(navWorker, settings.lang, false, true);
      }
      if (screen == NAV && nav.page().stamp == currentPage && in.hit(Input::X)) { nav.page().sel = 0; nav.page().scroll = 0; nav.load(navWorker, settings.lang, true); }
      if (in.hit(Input::Y)) openSearch();
      if (in.hit(Input::B)) {
        if (nav.busy && nav.actionPath.rfind("/api/nav/play?", 0) == 0) nav.cancelQueue = true;
        navBack();
      }
    } else if (screen == SETTINGS && sponsorUI.open) {
      unsigned categoriesBefore=settings.sponsorCategories;
      if (sponsorUI.input(in,settings.sponsorBlock,settings.sponsorCategories)) {
        saveSettings();
        if (settings.sponsorCategories!=categoriesBefore && sponsorWorker.recategorize(settings.sponsorCategories)) sponsors.reset();
      }
    } else if (screen == SETTINGS && speakerPicker.open) {
      if (in.hit(Input::UP)) speakerPicker.selected = std::max(0,speakerPicker.selected-1);
      if (in.hit(Input::DOWN)) speakerPicker.selected = std::min((int)speakerPicker.result.devices.size(),speakerPicker.selected+1);
      if (in.hit(Input::X)) speakerPicker.begin(pl.directSpeaker.finder());
      if (in.hit(Input::B)) { pl.directSpeaker.finder().cancel(); speakerPicker.open=false; }
      else if (in.hit(Input::A)) {
        auto choice = speakerPicker.choice();
        if (pl.directSpeaker.finder().choose(choice)) {
          speakerChoice=choice; nestAvailable=!choice.host.empty(); nestChecked=true;
          nestName=nestAvailable ? choice.name : tr(K::Nest); nestOut=nestAvailable;
          nestSkip=false; saveSettings(); speakerPicker.open=false;
        } else { toast=tr(K::SaveFailed); toastUntil=now+4000; }
      }
    } else if (screen == SETTINGS) {
      const int layout = std::clamp(settings.settingsLayout, 0, 2);
      const bool listActive = layout == 0 || setInside;
      int direction = 0;
      if (!listActive) {
        // Escolhendo o grupo: categorias numa coluna, mosaico numa grade 4 + 4.
        int before = setGroup;
        if (layout == 1) {
          if (in.hit(Input::UP) && setGroup > 0) setGroup--;
          if (in.hit(Input::DOWN) && setGroup < SET_GROUPS - 1) setGroup++;
        } else {
          if (in.hit(Input::RIGHT) && setGroup < SET_GROUPS - 1) setGroup++;
          if (in.hit(Input::LEFT) && setGroup > 0) setGroup--;
          if (in.hit(Input::DOWN) && setGroup < 4) setGroup += 4;
          if (in.hit(Input::UP) && setGroup >= 4) setGroup -= 4;
        }
        if (setGroup != before) setDir = setGroup > before ? 1 : -1;
        if (in.hit(Input::A) || (layout == 1 && in.hit(Input::RIGHT))) { setInside = true; setIdx = 0; setEnterAt = setPressAt = now; }
        settingsRow = -1;
      } else {
        const bool lbHit = in.hit(Input::LB), rbHit = in.hit(Input::RB);  // lidos uma vez: hit() consome o toque
        if (lbHit || rbHit) {  // LB/RB troca de grupo em qualquer layout
          setDir = rbHit ? 1 : -1;
          setGroup = (setGroup + setDir + SET_GROUPS) % SET_GROUPS; setIdx = 0; setEnterAt = now;
        }
        auto rows = settingsGroupRows(setGroup);
        if (in.hit(Input::UP) && setIdx > 0) setIdx--;
        if (in.hit(Input::DOWN) && setIdx < (int)rows.size() - 1) setIdx++;
        setIdx = std::clamp(setIdx, 0, (int)rows.size() - 1);  // a linha de cor some ao sair do Android
        settingsRow = rows[setIdx];
        if (in.hit(Input::LEFT)) direction = -1;
        if (in.hit(Input::RIGHT)) direction = 1;
        if (direction || in.fired[Input::A]) setPressAt = now;  // só observa o A: as linhas abaixo o consomem; pulso da linha ao mudar o valor
      }
      if (settingsRow==28 && (direction || in.hit(Input::A))) {  // layout das Configurações: abas, categorias, mosaico
        settings.settingsLayout=(settings.settingsLayout+(direction<0 ? 2 : 1))%3; setEnterAt=now; playerBarAt=now; saveSettings();
      }
      if (settingsRow == 0 && !accountBusy && in.hit(Input::A)) {
        if (account.signedIn() || !savedAccounts.empty()) { accountsPanel = true; accountsAsk = -1; accountsSel = 0; accountsOpenAt = now; accRowsInit = false; accFocusY = -1; uiSound.play(uisound::ON); }
        else beginLogin();
      }
      if (settingsRow == 33 && in.hit(Input::A)) {  // Vincular otra Xbox: abre Progreso > Amigos > Otra Xbox
        if (progress.active) { goHome(); progressUI.show(); progressUI.setView(3, 2, false); }
        else beginLogin();
      }
      if (settingsRow == 13 && in.hit(Input::A)) speakerPicker.begin(pl.directSpeaker.finder());
      if (settingsRow == 14 && in.hit(Input::A)) updateUI.show(updater);
      if (settingsRow == 56 && in.hit(Input::A)) { reportUI.show(assets, now); uiSound.play(uisound::SELECT); }
      if (settingsRow == 15 && in.hit(Input::A)) sponsorUI.show();
      if (settingsRow>=16 && settingsRow<=17 && in.hit(Input::A)){localUI.clear=settingsRow-16;localUI.selected=0;}
      if (settingsRow==21 && (direction || in.hit(Input::A))) {
        // Completas -> Reduzidas -> Desligadas
        settings.animations=(settings.animations+(direction<0 ? 3 : 1))%4; ui::fxSetting=settings.animations; playerBarAt=now; saveSettings();
      }
      if (settingsRow==22 && in.hit(Input::A)) {
        diskcache::thumbs.clear(); diskcache::media.clear(); std::remove(homeCachePath().c_str());
        toast = tr(K::CacheCleared); toastUntil = now + 3000; LOG("cache: esvaziado pelo usuario");
      }
      if (settingsRow==30 && direction) {  // volume: passos de 5, sem dar a volta
        settings.volume = pl.setVolumePercent(settings.volume + (direction < 0 ? -5 : 5)); saveSettings(); LOG("volume: %d", settings.volume);
      }
      if (settingsRow==29 && (direction || in.hit(Input::A))) {  // fotogramas por segundo: 30, 45, 60 e, no PC, 75 (beta)
        const int N = FPS_RATE_COUNT;
        int at = settings.fps == 30 ? 0 : settings.fps == 45 ? 1 : settings.fps == 75 && N > 3 ? 3 : 2;
        settings.fps = FPS_RATES[(at + (direction < 0 ? N - 1 : 1)) % N]; playerBarAt = now; saveSettings(); LOG("fps: %d", settings.fps);
        if (settings.fps == 75) { toast = tr(K::Fps75Toast); toastUntil = now + 5000; uiSound.play(uisound::UPD_ERROR); }
      }
      if (settingsRow==34 && (direction || in.hit(Input::A))) { settings.seekPreview=!settings.seekPreview; preview.clear(previewWorker); playerBarAt=now; saveSettings(); }
      if (settingsRow==37 && in.hit(Input::A)) { openRecap(now); uiSound.play(uisound::SELECT); }
      if (settingsRow>=43 && settingsRow<=46 && (direction || in.hit(Input::A))) {
        bool& f = settingsRow==43 ? settings.visBars : settingsRow==44 ? settings.visAura : settingsRow==45 ? settings.visPulse : settings.visEq;
        if (!settings.musicVisual) { settings.musicVisual = true; f = true; } else f = !f;  // con el visualizador apagado, encender una lo enciende
        playerBarAt=now; saveSettings();
      }
      if (settingsRow==48 && (direction || in.hit(Input::A))) { settings.musicMini=(settings.musicMini+(direction<0?3:1))%4; playerBarAt=now; saveSettings(); }
      if (settingsRow==47 && (direction || in.hit(Input::A))) { settings.menuIcons=(settings.menuIcons+(direction<0?RAIL_ICON_STYLES-1:1))%RAIL_ICON_STYLES; playerBarAt=now; saveSettings(); }
      if (settingsRow==42 && (direction || in.hit(Input::A))) { settings.musicButtons=(settings.musicButtons+(direction<0?2:1))%3; playerBarAt=now; saveSettings(); }
      if (settingsRow==40 && (direction || in.hit(Input::A))) { settings.musicVisual=!settings.musicVisual; playerBarAt=now; saveSettings(); }
      if (settingsRow==41 && (direction || in.hit(Input::A))) { settings.musicSync=!settings.musicSync; playerBarAt=now; saveSettings(); }
      if (settingsRow==38 && (direction || in.hit(Input::A))) { settings.musicLevel=!settings.musicLevel; playerBarAt=now; saveSettings(); }
      if (settingsRow==39 && (direction || in.hit(Input::A))) {
        static const int fades[4] = {0, 3, 6, 10}; int i = 0; for (int k = 0; k < 4; ++k) if (fades[k] == settings.musicFade) i = k;
        settings.musicFade = fades[(i + (direction < 0 ? 3 : 1)) % 4]; playerBarAt=now; saveSettings();
      }
      if (settingsRow==36 && (direction || in.hit(Input::A))) { settings.hintStyle=(settings.hintStyle+(direction<0 ? HINTS_STYLES-1 : 1))%HINTS_STYLES; saveSettings(); LOG("pistas do controle: %d", settings.hintStyle); }
      if (settingsRow==55 && (direction || in.hit(Input::A))) { settings.pcKeyboard=!settings.pcKeyboard; playerBarAt=now; saveSettings(); LOG("teclado: %s", settings.pcKeyboard ? "pc" : "abc"); }
      if (settingsRow==54 && (direction || in.hit(Input::A))) {  // 8.0.1: EXP, rachas, cofre, ranking e avisos; o progresso fica guardado
        settings.progressOn=!settings.progressOn;
        const prog::Date today = prog::today(); const int day = today.valid ? today.day : 0;
        if (!settings.progressOn) { settings.pauseFrom=day; settings.pauseTo=0; } else settings.pauseTo=settings.pauseFrom ? day : 0;
        prog::pauseFrom=settings.pauseFrom; prog::pauseTo=settings.pauseTo; progressUI.off=!settings.progressOn;
        playerBarAt=now; saveSettings(); toast=tr(settings.progressOn ? K::ProgressOnToast : K::ProgressOffToast); toastUntil=now+5000;
        LOG("progresso: %s (pausa %d-%d)", settings.progressOn ? "ligado" : "desligado", settings.pauseFrom, settings.pauseTo);
      }
      if (settingsRow==35 && (direction || in.hit(Input::A))) { settings.mostWatched=!settings.mostWatched; preview.clear(previewWorker); playerBarAt=now; saveSettings(); }
      if (settingsRow==32 && (direction || in.hit(Input::A))) {  // formato da hora: 24 h / 12 h
        settings.clock12 = !settings.clock12; saveSettings(); LOG("relogio: %s", settings.clock12 ? "12h" : "24h");
      }
      if (settingsRow==31 && (direction || in.hit(Input::A))) {  // salvapantallas: desligado, 2, 5, 10, 15 min
        int at = 0; for (int k = 0; k < saver::DELAY_COUNT; ++k) if (saver::DELAYS[k] == settings.saver) at = k;
        settings.saver = saver::DELAYS[(at + (direction < 0 ? saver::DELAY_COUNT - 1 : 1)) % saver::DELAY_COUNT]; saveSettings(); LOG("salvapantallas: %d min", settings.saver);
      }
      if (settingsRow==23 && (direction || in.hit(Input::A))) {
        static const int next[4]={3,2,0,1},prev[4]={2,3,1,0}; settings.monitor=(direction<0 ? prev : next)[settings.monitor&3]; saveSettings(); LOG("monitor: %d",settings.monitor);
      }
      if (settingsRow==49 && (direction || in.hit(Input::A))) {  // 6.6: envolvente clássico / normal / intenso, na hora
        settings.surroundLevel=(settings.surroundLevel+(direction<0?2:1))%3; playerBarAt=now; saveSettings();
        pl.upmix.tune(settings.surroundLevel, settings.spkCenter, settings.spkRear, settings.spkSub); LOG("audio: envolvente %d", settings.surroundLevel);
      }
      if (settingsRow==50 && in.hit(Input::A)) {  // 6.6: prueba de altavoces: um de cada vez, em roda
        spkTest.on=!spkTest.on; spkTest.step=0; spkTest.next=now; spkTest.mask=0x3F; LOG("audio: prueba de altavoces %d", int(spkTest.on));
      }
      if (settingsRow>=51 && settingsRow<=53 && (direction || in.hit(Input::A))) {  // 6.6: nível do centro, traseiros, subwoofer (±6 dB)
        int& db = settingsRow==51 ? settings.spkCenter : settingsRow==52 ? settings.spkRear : settings.spkSub;
        if (direction) db = std::clamp(db + (direction<0 ? -1 : 1), -6, 6);
        pl.upmix.tune(settings.surroundLevel, settings.spkCenter, settings.spkRear, settings.spkSub); saveSettings();
        const int mask = settingsRow==51 ? 1<<2 : settingsRow==52 ? (1<<4)|(1<<5) : 1<<3;
        uiSound.testTone(mask, std::pow(10.f, db / 20.f)); spkTest.on=false; spkTest.mask=mask; spkTest.litAt=now;
      }
      if (settingsRow==24 && (direction || in.hit(Input::A))) {  // som: estéreo, amplo, fones 3D, 5.1; aplicado na hora
        settings.surround=(settings.surround+(direction<0 ? audio::MODE_COUNT-1 : 1))%audio::MODE_COUNT;
        pl.setAudioMode(settings.surround); uiSound.setMode(settings.surround); saveSettings();
        playerBarAt=now;  // a prévia "pula" a cada troca
        if (settings.surround==audio::SURROUND51) { toast=tr(K::SurroundOnToast); toastUntil=now+6000; }
        if (settings.surround==audio::HEADPHONES) { toast=tr(K::Surround3DToast); toastUntil=now+6000; }
        noticeSound.layout=std::clamp(settings.surround,0,3); noticeSound.play(nsound::ACHIEVE, 0, .12f);  // da la vuelta por los altavoces del modo elegido
        LOG("audio: modo %d",settings.surround);
      }
      if (settingsRow==25 && (direction || in.hit(Input::A))) {  // estilo do selo ULTRA; a entrada repete na hora
        settings.ultraStyle=(settings.ultraStyle+(direction<0 ? ULTRA_COUNT-1 : 1))%ULTRA_COUNT;
        ultraStyle=settings.ultraStyle; ultraAt=0; playerBarAt=now; saveSettings();
      }
      if (settingsRow==26 && (direction || in.hit(Input::A))) {  // intro de abertura: a prévia toca o vídeo escolhido com som
        settings.intro=(settings.intro+(direction<0 ? intro::CHOICES-1 : 1))%intro::CHOICES;
        playerBarAt=now; introRestart=true; saveSettings(); LOG("intro: %s",intro::names[settings.intro]);
      }
      if (settingsRow==27 && settings.playerBar==barstyle::ANDROID && (direction || in.hit(Input::A))) {
        settings.androidColor=(settings.androidColor+(direction<0 ? barstyle::COLOR_COUNT-1 : 1))%barstyle::COLOR_COUNT;
        ui::androidColor=settings.androidColor; playerBarAt=now; saveSettings();
      }
      if (settingsRow==20 && (direction || in.hit(Input::A))) {
        settings.playerBar=(settings.playerBar+(direction<0 ? barstyle::COUNT-1 : 1))%barstyle::COUNT;
        ui::playerBar=settings.playerBar; playerBarAt=now; saveSettings();
      }
      if (settingsRow==19 && (direction || in.hit(Input::A))) { settings.rgbSelector=!settings.rgbSelector; ui::rgbSelector=settings.rgbSelector; playerBarAt=now; saveSettings(); }
      if (settingsRow==18 && (direction || in.hit(Input::A))) {
        // Desativado -> Clássico -> Bolha; o novo tema toca na hora como prévia.
        settings.uiSounds=(settings.uiSounds+(direction<0 ? 2 : 1))%3; uiSound.theme=settings.uiSounds; playerBarAt=now; saveSettings();
      }
      if (settingsRow==60 && (direction || in.hit(Input::A))) {  // cada estilo suena al elegirlo, en el modo envolvente de ahora
        settings.noticeSound=(settings.noticeSound+(direction<0 ? nsound::THEMES-1 : 1))%nsound::THEMES; noticeSound.theme=settings.noticeSound;
        noticeSound.play(nsound::ACHIEVE, 0, .01f); if (settings.noticeSound) haptics::play(haptics::N_ACHIEVE);
        playerBarAt=now; saveSettings(); LOG("avisos: sonido %s",nsound::themeName(settings.noticeSound));
      }
      if (settingsRow==58 && (direction || in.hit(Input::A))) {  // ao trocar, o controle mostra como se sente
        settings.vibration=(settings.vibration+(direction<0 ? haptics::LEVELS-1 : 1))%haptics::LEVELS; haptics::level=settings.vibration;
        if (settings.vibration) haptics::play(haptics::CHEST); else haptics::stop();
        playerBarAt=now; saveSettings(); LOG("vibracion: %s",haptics::levelName(settings.vibration));
      }
      if (settingsRow==59 && (direction || in.hit(Input::A))) {
        settings.vibrationScope=(settings.vibrationScope+(direction<0 ? haptics::SCOPES-1 : 1))%haptics::SCOPES; haptics::scope=settings.vibrationScope;
        { const haptics::Kind sample[]={haptics::CHEST,haptics::HIT,haptics::LINK,haptics::MISSION}; haptics::play(sample[settings.vibrationScope]); }
        playerBarAt=now; saveSettings(); LOG("vibracion: %s",haptics::scopeName(settings.vibrationScope));
      }
      if (settingsRow==57 && (direction || in.hit(Input::A))) { settings.detailedReports=!settings.detailedReports; playerBarAt=now; saveSettings(); }
      if (direction && settingsRow > 0 && settingsRow < 13) {
        bool changed = true;
        playerBarAt = now;  // as prévias "pulam" a cada troca
        if (settingsRow == 1) {
          settings.cols = settings.cols == 4 ? 3 : 4;
          thumbs.configure(g, thumbsWorker, ui::columns(settings.cols)); scroll = 0;
        } else if (settingsRow == 2) {
          bool videoActive=pl.state!=player::IDLE && !pl.playingAudio;
          if(videoActive && !qualityKnown)changed=false;
          else {
            const auto& choices=videoActive?offeredQualities:defaultQualities;
            settings.videoMode=choices.cycle(settings.videoMode,direction);
            if(videoActive && !playing.id.empty()) {
              bool paused=pl.paused;startVideo(playing,pl.live?0:pl.position(),playerFromRemote);pl.setPaused(paused);screen=SETTINGS;
            }
          }
        } else if (settingsRow == 3) {
          if (nestAvailable) { nestOut = !nestOut; if (nestOut && !pl.directSpeaker.configured()) control.add({5, "/api/nest/prepare", 0}); }
          else changed = false;
        } else if (settingsRow == 4) nestOffsetMs = std::clamp(nestOffsetMs + direction * 40, -2000, 2000);
        else if (settingsRow == 5) {
          settings.lang = i18n::cycle(settings.lang,direction);
          boot_event("info","settings.language","lang=%s; bundled Latin atlas unchanged",i18n::code(settings.lang));
          g.rtlText = i18n::rtl(settings.lang);
          rebuildCats(); scroll = 0; toast.clear();
        } else if (settingsRow == 6) { sleepChoice = (sleepChoice + direction + 8) % 8; applySleep(); changed = false; }
        else if (settingsRow == 7) settings.hideShorts = !settings.hideShorts;
        else if (settingsRow == 8) { settings.errorReports = !settings.errorReports; toast=tr(settings.errorReports ? K::ErrorReportsOnHint : K::ErrorReportsOffHint); toastUntil=now+6000; }
        else if (settingsRow == 9) {
          const int heights[]={480,720,1080};
          int index=settings.outputHeight==480 ? 0 : settings.outputHeight==1080 ? 2 : 1;
          settings.outputHeight=heights[(index+direction+3)%3];
          if(!gfx::fixedOutput())pl.resetQualityMeasurements();
          bool changed=gfx::output(g,settings.outputHeight);
          if(!changed && (!gfx::fixedOutput() || g.outputRejected))return startup::fail(K::StartupVideo,"board-sim: output rejected before GPU teardown");
          if(changed && !loadDisplay())return startup::fail(K::StartupFonts,"font atlas",K::StartupCopy);
          if(!gfx::fixedOutput())pl.resetQualityMeasurements();
          scroll=0; nav.nowId.clear();
          overlayTitle = {}; overlayMeta = {}; overlayChapter = {}; tipLabel = {}; tipValue = {};
          metaChannel.clear(); clockSecond = -1;
          if ((int)g.extent.height != settings.outputHeight) { toast=tr(gfx::fixedOutput()?K::SafeOutputHelp:K::Display1080Help); toastUntil=now+6000; }
          else if (settings.outputHeight==1080) { toast=tr(K::Output1080Toast); toastUntil=now+6000; }
        }
        else if (settingsRow == 10) settings.originalAudio=!settings.originalAudio;
        else if (settingsRow == 11) {
          {  // Normal -> Grande -> Mais grande; na TV SD só Grande e Mais grande
            const bool sdOut = g.extent.height <= 576; int lo = sdOut ? 1 : 0, cur = std::max(settings.textSize, lo);
            settings.textSize = lo + ((cur - lo) + (direction < 0 ? 2 - lo : 1)) % (3 - lo);
            LOG("texto: tamanho %d", settings.textSize);
          }
          pl.resetQualityMeasurements();
          if (!loadDisplay()) return startup::fail(K::StartupFonts,"font atlas",K::StartupCopy);
          pl.resetQualityMeasurements();
          overlayTitle={}; overlayMeta={}; overlayChapter={}; tipLabel={}; tipValue={};
          metaChannel.clear(); clockSecond=-1; scroll=0; nav.nowId.clear();
        }
        else if (settingsRow == 12) {settings.videoFill=!settings.videoFill;boot_event("info","settings.fit","fill=%d; geometry/UV only, no display or atlas recreation",settings.videoFill);}
        if (changed) saveSettings();
      }
      if (in.hit(Input::B)) {
        if (listActive && layout != 0) { setInside = false; setEnterAt = now; settingsRow = -1; }  // volta aos grupos
        else { screen = HOME; railFocus = true; railSel = 7; }
      }
    } else if ((screen == HOME || screen == NAV || screen == SEARCH || (screen == PLAYER && nav.musicNow)) && railFocus) {
      if (screen == PLAYER) {  // Reproduciendo ahora: Start sigue pausando; A en un ítem sale de la Música y abre la página (Celular abre el panel encima)
        if (in.hit(Input::START) && (!pl.waiting() || pl.paused)) pl.setPaused(!pl.paused);
        if (in.fired[Input::A] && railSel == 5) { in.hit(Input::A); phonePanel = true; phonePanelAt = now; }
        else if (in.fired[Input::A]) { if (musicMiniCan()) musicMiniEnter(); else leaveMusic(); }
      }
      // Volta ao outro extremo: de Início para Sair e vice-versa.
      const int railBack = in.hit(Input::UP) ? 8 : 0, railFwd = in.hit(Input::DOWN) ? 1 : 0;
      for (int d : {railBack, railFwd}) if (d) { railSel = (railSel + d) % 9; if (railSel == 6 && !settings.progressOn) railSel = (railSel + d) % 9; }  // sem Progreso quando está desligado
      if (in.hit(Input::RIGHT) || in.hit(Input::B)) railFocus = false;
      if (in.fired[Input::A]) railPress = 1;
      if (in.hit(Input::A)) {
        if (progressUI.open && railSel != 6) progressUI.open = false;
        if (screen != HOME && railSel >= 2 && railSel <= 4) { goHome(); railFocus = true; }
        if (railSel == 0) goHome();
        else if (railSel == 1) { if (screen == SEARCH) railFocus = false; else openSearch(); }
        else if (railSel == 2) { subsBadge.opened(); openNav("subscriptions"); }
        else if (railSel == 3) openNav("library");
        else if (railSel == 4) openNav("music", "", "", true);
        else if (railSel == 5) { phonePanel = true; phonePanelAt = now; }
        else if (railSel == 6) { if (screen != HOME) goHome(); railFocus = false; progressUI.show(); }
        else if (railSel == 7) { screen = SETTINGS; railFocus = false; nestInfoAt = 0; accountAt = 0; }
        else quitPanel = true;  // sair pede confirmação
      }
    } else if (screen == HOME && progressUI.open) {
      if (progressUI.input(in, settings.lang) == 2) { railFocus = true; railSel = 6; }
    } else if (screen == HOME) {
      Shelf& cur = inResults ? results : cats[(size_t)cat];
      auto& grid=cur.feed.layout;
      grid.wideItem=dayWide(cur.feed);
      grid.build(cur.feed.items,cur.sel,ui::columns(settings.cols),settings.hideShorts);
      int n = (int)cur.feed.items.size(), previousSel = cur.sel;
      bool hasItems=!grid.rows.empty();
      const bool strip = homeStripOn();
      if (zone == 2 && !strip) zone = 1;
      if (zone == 1 && !inResults) {
        if (in.hit(Input::LEFT)) { if (cat > 0) { cat--; scroll = 0; } else { railFocus = true; railSel = 0; } }
        if (in.hit(Input::RIGHT) && cat + 1 < (int)cats.size()) { cat++; scroll = 0; }
        if (!cats[cat].stamp) requestFeed(cats[cat], cat == 0 ? 0 : 3);
        if (cur.kind == "subs" && (in.hit(Input::DOWN) || in.hit(Input::A))) { subsBadge.opened(); openNav("subscriptions"); }
        else if (strip && in.hit(Input::DOWN)) zone = 2;
        else if ((in.hit(Input::DOWN) || in.hit(Input::A)) && hasItems) zone = 0;
      } else if (zone == 2) {  // fileira "Para ti hoy"
        if (in.hit(Input::LEFT)) { if (stripSel > 0) stripSel--; else { railFocus = true; railSel = 0; } }
        if (in.hit(Input::RIGHT) && stripSel + 1 < progressUI.stripCount()) stripSel++;
        stripSel = std::min(stripSel, progressUI.stripCount() - 1);
        if (in.hit(Input::UP)) zone = 1;
        if (in.hit(Input::DOWN) && hasItems) zone = 0;
        if (in.hit(Input::A)) progressUI.stripAction(stripSel);
      } else {
        if (in.hit(Input::LEFT)) { if (grid.gridPosition(cur.sel)>0) grid.moveGrid(cur.sel,-1,0); else { railFocus = true; railSel = inResults ? 1 : 0; } }
        if (in.hit(Input::RIGHT)) grid.moveGrid(cur.sel,1,0);
        if (in.hit(Input::DOWN)) grid.moveGrid(cur.sel,0,1);
        // rolagem sem fim: perto do fim da grade, pede a próxima página
        bool nearEnd=!hasItems || cur.sel>=n-8;
        if (hasItems && grid.gridRow(cur.sel)+2 >= (int)grid.rows.size()) {
          const auto& row=grid.rows[grid.gridRow(cur.sel)];
          nearEnd |= !row.shorts || grid.gridPosition(cur.sel)+8 >= (int)row.items.size();
        }
        if (nearEnd && cur.feed.more && !cur.feed.loadingMore && !cur.feed.loading) {
          cur.feed.loadingMore = true;
          requestFeed(cur, inResults ? 1 : cat == 0 ? 0 : 3, false, n, true);
        }
        if (in.hit(Input::UP) && !grid.moveGrid(cur.sel,0,-1) && !inResults) zone = strip ? 2 : 1;
        if (in.hit(Input::A) && hasItems) {
          const Video& v = cur.feed.items[(size_t)cur.sel];
          // Um item já concluído recomeça; pedir o fim exato devolve HTTP 416.
          requestVideo(v, v.dur > 0 && v.pos >= v.dur ? 0 : v.pos);
        }
      }
      if (cur.sel != previousSel) LOG("home: categoria %d, foco %d/%d", cat, cur.sel + 1, n);
      if (in.hit(Input::START) && hasItems && zone == 0) { const auto& v = cur.feed.items[(size_t)cur.sel]; nav.menuItem = {"video",v.id,v.title,v.channel,v.id,"","",v.dur}; nav.menuSel = 0; nav.menu = true; }
      if (in.hit(Input::Y)) openSearch();
      if (in.hit(Input::X)) {
        cur.feed = Feed{}; requestFeed(cur, inResults ? 1 : cat == 0 ? 0 : 3, true, 0, true);
        cur.sel = 0; scroll = 0; zone = 0; toast = tr(K::Refreshing); toastUntil = now + 2500;
      }
      if (in.hit(Input::B)) { if (inResults) goHome(); else if (zone != 1) zone = 1; }
      if (in.hit(Input::BACK)) quitPanel = true;
    } else if (screen == SEARCH) {
      if (settings.lang==i18n::Lang::AR && in.hit(Input::RB)) latinKeyboard=!latinKeyboard;
      if (!searchMusic && in.hit(Input::LB)) searchUI.beginFilters(searchUI.filters);
      if (!searchUI.listFocus && searchUI.atLeft() && in.fired[Input::LEFT]) { in.hit(Input::LEFT); railFocus=true; railSel=1; }
      auto chosen=searchUI.keyboardInput(in,query,keys);
      if (!searchUI.erasedRecent.empty()) {  // X numa busca recente
        recent.erase(std::remove(recent.begin(),recent.end(),searchUI.erasedRecent),recent.end());
        searchUI.erasedRecent.clear(); searchUI.dirty=true;
      }
      if (!chosen.empty()) doSearch(chosen);
      if (in.hit(Input::B)) screen=searchBack;
    } else if (screen == PLAYER && nav.musicNow && (kara.open || party.panel)) {
      // Karaoke (Y) y panel de la fiesta (X): LB/RB canción, Start pausa, B cierra
      size_t to = 0;
      if (in.hit(Input::LB) && nav.skipPrevious(pl.position(), to)) {
        if (to == nav.queueIndex) startVideo(playing, 0, false); else { nav.queueIndex = to; nav.queueSel = (int)to; startVideo(nav.queue[to].video(), 0, false); }
      }
      if (in.hit(Input::RB) && nav.skipNext(to)) { nav.queueIndex = to; nav.queueSel = (int)to; startVideo(nav.queue[to].video(), 0, false); }
      if (in.hit(Input::START) || (kara.open && !party.panel && in.hit(Input::A))) { if (!pl.waiting() || pl.paused) pl.setPaused(!pl.paused); }
      if (in.hit(Input::X)) { party.panel = !party.panel; party.panelAt = now; uiSound.play(party.panel ? uisound::SELECT : uisound::BACK); if (party.panel) progress.firstTry(1); }
      else if (in.hit(Input::Y)) { party.panel = false; kara.open = !kara.open; kara.openAt = now; uiSound.play(kara.open ? uisound::SELECT : uisound::BACK); if (kara.open) progress.firstTry(0); }
      else if (in.hit(Input::B) || in.hit(Input::BACK)) { if (party.panel) party.panel = false; else kara.open = false; uiSound.play(uisound::BACK); }
    } else if (screen == PLAYER && nav.musicNow) {
      if (pl.state == player::FAILED && pl.nestFailed && !nestSkip) {
        nestSkip = true; toast = tr(K::MusicSpeakerFallback); toastUntil = now + 5000;
        startVideo(playing, pl.position(), playerFromRemote);
      }
      using Zone = MusicNavigation;
      const bool rtl = g.rtlText;
      const NowLayout L = nowLayout(rtl);
      auto enterRail = [&]() { railFocus = true; railSel = 4; };
      auto say = [&](K k) { toast = tr(k); toastUntil = now + 2500; };
      auto restart = [&](double to) { bool paused = pl.paused; startVideo(playing, std::max(0.0, to), playerFromRemote); pl.setPaused(paused); };
      auto playQueueAt = [&](size_t i) { nav.queueIndex = i; nav.queueSel = (int)i; startVideo(nav.queue[i].video(), 0, false); };
      auto seekBy = [&](double delta) {
        if (pl.live) return;
        double base = nav.seekPending ? nav.seekTarget : pl.position();
        nav.seekTarget = std::clamp(base + delta, 0.0, pl.duration > 0 ? std::max(0.0, pl.duration - 2) : 1e9);
        nav.seekPending = true; nav.seekAt = now + 650;
      };
      auto togglePlay = [&]() { if (!pl.waiting() || pl.paused) pl.setPaused(!pl.paused); };
      auto continueWithRadio = [&]() {  // fin de la cola con reproducción automática: sigue con la radio de la pista actual
        if (nav.continuing) return;
        nav.continuing = true; nav.cancelQueue = false; nav.queueStart.clear(); nav.radioFor = playing.id;
        nav.queueTitle = std::string(tr(K::MusicMixOf)) + " " + playing.title;
      };
      auto next = [&]() {
        size_t to = 0;
        if (nav.localQueue) { if (nav.skipNext(to)) playQueueAt(to); else if (nav.autoplay) continueWithRadio(); else stopVideo(); }
        else if (!nav.busy) nav.action(navWorker, "/api/nav/transport?action=next");
      };
      auto previous = [&]() {
        size_t to = 0;
        if (nav.localQueue && nav.skipPrevious(pl.position(), to)) { if (to == nav.queueIndex) restart(0); else playQueueAt(to); }
        else restart(0);
      };
      auto toggleVideo = [&]() {
        double pos = pl.position(); bool paused = pl.paused;
        nav.videoMode = !nav.videoMode; nav.seekPending = false;
        startVideo(playing, pos, playerFromRemote); pl.setPaused(paused);
      };
      auto rate = [&](bool like) {
        if (!account.signedIn()) { say(K::RateSignIn); return; }
        const char* want = like ? "LIKE" : "DISLIKE";
        control.add({5, "/api/video/" + playing.id + "/rate?r=" + (likeState == want ? "none" : like ? "like" : "dislike"), 0});
      };
      auto toggleSound = [&]() {  // mismo cambio TV/altavoz que la X del reproductor
        if (!nestAvailable) { say(K::NoSpeaker); return; }
        if (nestOut && (nestSkip || (pl.speakerRequested && !pl.nest))) nestSkip = false;
        else nestOut = !nestOut;
        restart(pl.position());
        toast = tr(K::SoundPrefix) + (nestOut ? nestName : std::string(tr(K::TV))); toastUntil = now + 3000;
        saveSettings();
      };
      if (nav.seekPending && now >= nav.seekAt) { nav.seekPending = false; restart(nav.seekTarget); }
      if (nav.tab == 1 && nav.lyricsId != playing.id && !nav.busy) {
        nav.lyricsId = playing.id; nav.lyricsFailed = false; nav.lyrics.clear(); nav.lyricLines.clear(); nav.lyricWrapSig.clear(); nav.lyricScroll = 0;
        nav.action(navWorker, "/api/nav/lyrics?id=" + playing.id);
      }
      if (nav.tab == 2 && nav.relatedId != playing.id && !nav.busy) {
        nav.relatedId = playing.id; nav.related.clear(); nav.relatedLoaded = false; nav.relatedSel = nav.relatedTop = 0; nav.queueChanged();
        nav.action(navWorker, "/api/nav/related?id=" + playing.id + "&lang=" + i18n::code(settings.lang));
      }
      // Pistas, pestañas y modo valen en cualquier zona: LB/RB pista anterior/siguiente, LT/RT pestañas, Start pausa y
      // View Canción/Vídeo (en la cola local "A continuación" View mueve la pista).
      const bool moveZone = nav.nowZone == Zone::ZoneQueue && nav.tab == 0 && nav.localQueue;
      if (in.hit(Input::LB)) previous();
      if (in.hit(Input::RB)) next();
      bool view = in.hit(Input::BACK);
      if (!moveZone && view) toggleVideo();
      if (in.hit(Input::LT) && nav.tab > 0) { nav.tab--; nav.autoFocus = false; }
      if (in.hit(Input::RT) && nav.tab < 2) { nav.tab++; nav.autoFocus = false; }
      if (in.hit(Input::START)) togglePlay();
      if (in.hit(Input::Y)) { kara.open = true; kara.openAt = now; uiSound.play(uisound::SELECT); progress.firstTry(0); LOG("karaoke: abierto"); }
      bool up = in.hit(Input::UP), down = in.hit(Input::DOWN), left = in.hit(Input::LEFT), right = in.hit(Input::RIGHT), a = in.hit(Input::A), x = in.hit(Input::X);
      bool menu = moveZone && view;
      std::vector<NavItem>& list = nav.tab == 2 ? nav.related : nav.queue;
      int& sel = nav.tab == 2 ? nav.relatedSel : nav.queueSel;
      const int count = (int)list.size();
      const int prevSel = nav.nowSel;
      const bool fromQueue = rtl ? right : left, tabNext = rtl ? left : right, tabPrev = rtl ? right : left;
      switch (nav.nowZone) {
        case Zone::ZoneButtons:
          if (BtnSpot sp[Zone::BtnCount]; nowSpots(L, nav.ctrlStyle, rtl, sp)) {
            // Disposiciones A y B: el mando va al botón más cercano en esa dirección.
            if (!sp[nav.nowSel].on) nav.nowSel = Zone::BtnPlay;
            auto pick = [&](float dx, float dy) {
              int best = -1; float bestScore = 1e9f; const BtnSpot& c = sp[nav.nowSel];
              for (int i = 0; i < Zone::BtnCount; ++i) {
                if (!sp[i].on || i == nav.nowSel) continue;
                const float vx = sp[i].x - c.x, vy = sp[i].y - c.y, along = dx ? vx * dx : vy * dy, perp = dx ? std::abs(vy) : std::abs(vx);
                if (along <= 4 || (dx && perp > 30)) continue;  // a los lados solo dentro de la misma fila
                const float sc = along + perp * 2.5f;
                if (sc < bestScore) { bestScore = sc; best = i; }
              }
              return best;
            };
            const bool topRow = sp[nav.nowSel].y < L.barY;  // A: los pulgares junto al título, encima de la barra
            if (left) { int t = pick(-1, 0); if (t >= 0) nav.nowSel = t; else if (!rtl) enterRail(); else if (count || nav.tab == 1) nav.nowZone = Zone::ZoneQueue; }
            if (right) { int t = pick(1, 0); if (t >= 0) nav.nowSel = t; else if (!rtl && (count || nav.tab == 1)) nav.nowZone = Zone::ZoneQueue; }
            if (up) {
              if (topRow) nav.nowZone = Zone::ZoneMode;
              else { int t = pick(0, -1); if (t >= 0 && sp[t].y > L.barY) nav.nowSel = t; else nav.nowZone = Zone::ZoneSeek; }
            }
            if (down) {
              if (topRow) nav.nowZone = Zone::ZoneSeek;
              else { int t = pick(0, 1); if (t >= 0) nav.nowSel = t; }
            }
          } else {
          if (left && nav.nowSel > 0) nav.nowSel--;
          else if (left && !rtl) enterRail();
          if (right && nav.nowSel + 1 < Zone::BtnCount) nav.nowSel++;
          if (L.stacked && down && nav.nowSel >= Zone::BtnBack10 && nav.nowSel < Zone::BtnLike) nav.nowSel = std::min(nav.nowSel + 4, (int)Zone::BtnCount - 1);
          else if (L.stacked && up && nav.nowSel >= Zone::BtnLike) nav.nowSel = std::max(nav.nowSel - 4, 0);
          else if (up) nav.nowZone = Zone::ZoneSeek;
          }
          if (a) switch (nav.nowSel) {
            case Zone::BtnPrev: previous(); break;
            case Zone::BtnBack10: seekBy(-10); break;
            case Zone::BtnPlay: togglePlay(); break;
            case Zone::BtnForward30: seekBy(30); break;
            case Zone::BtnNext: next(); break;
            case Zone::BtnLike: rate(true); break;
            case Zone::BtnDislike: rate(false); break;
            case Zone::BtnRepeat:
              if (!nav.localQueue) { say(K::MusicQueueServer); break; }
              nav.repeat = (nav.repeat + 1) % 3;
              say(nav.repeat == musicqueue::OFF ? K::MusicRepeatOff : nav.repeat == musicqueue::ALL ? K::MusicRepeatAll : K::MusicRepeatOne);
              break;
            case Zone::BtnSound: toggleSound(); break;
            case Zone::BtnShuffle:
              if (!nav.localQueue) { say(K::MusicQueueServer); break; }
              nav.toggleShuffle((uint32_t)(SDL_GetTicks() * 2654435761u));
              say(nav.shuffled ? K::MusicShuffleOn : K::MusicShuffleOff);
              break;
          }
          break;
        case Zone::ZoneSeek:
          if (left) seekBy(-10);
          if (right) seekBy(10);
          if (down) { nav.nowZone = Zone::ZoneButtons; if (BtnSpot sp[Zone::BtnCount]; nowSpots(L, nav.ctrlStyle, rtl, sp) && sp[nav.nowSel].y < L.barY) nav.nowSel = Zone::BtnPlay; }
          if (up) { if (BtnSpot sp[Zone::BtnCount]; nowSpots(L, nav.ctrlStyle, rtl, sp) && sp[Zone::BtnLike].y < L.barY) { nav.nowZone = Zone::ZoneButtons; nav.nowSel = Zone::BtnLike; } else nav.nowZone = Zone::ZoneMode; }
          if (a) togglePlay();
          break;
        case Zone::ZoneMode:
          if (a) toggleVideo();
          if (left) { if (nav.videoMode) toggleVideo(); else if (rtl) { nav.nowZone = Zone::ZoneTabs; nav.autoFocus = false; } else enterRail(); }
          if (right) { if (!nav.videoMode) toggleVideo(); else if (!rtl) { nav.nowZone = Zone::ZoneTabs; nav.autoFocus = false; } }
          if (down) { if (BtnSpot sp[Zone::BtnCount]; nowSpots(L, nav.ctrlStyle, rtl, sp) && sp[Zone::BtnLike].y < L.barY) { nav.nowZone = Zone::ZoneButtons; nav.nowSel = Zone::BtnLike; } else nav.nowZone = Zone::ZoneSeek; }
          break;
        case Zone::ZoneTabs:
          if (tabPrev) { if (nav.autoFocus) nav.autoFocus = false; else if (nav.tab > 0) nav.tab--; else nav.nowZone = Zone::ZoneMode; }
          if (tabNext) { if (!nav.autoFocus && nav.tab < 2) nav.tab++; else if (nav.autoFocus && rtl) enterRail(); else nav.autoFocus = true; }
          if (a && nav.autoFocus && !nav.localQueue) say(K::MusicQueueServer);
          else if (a && nav.autoFocus) { nav.autoplay = !nav.autoplay; say(nav.autoplay ? K::MusicAutoplayOn : K::MusicAutoplayOff); }
          if (down) { nav.nowZone = Zone::ZoneQueue; nav.autoFocus = false; }
          break;
        case Zone::ZoneQueue:
          if (nav.tab == 1) {
            int visible = std::max(3, (int)((L.hintY - 12 - (L.listY + 4)) / (ui::large ? 40 : 33)));
            int total = (int)nav.lyricWrap.size();
            if (up && nav.lyricScroll > 0) nav.lyricScroll--; else if (up) nav.nowZone = Zone::ZoneTabs;
            if (down && nav.lyricScroll + visible < total) nav.lyricScroll++;
            if (fromQueue) nav.nowZone = Zone::ZoneButtons;
            else if (rtl && left) enterRail();
            break;
          }
          if (nav.moving && nav.tab == 0) {
            if (up || down) {
              size_t to = musicqueue::move(nav.queue, nav.queueIndex, (size_t)nav.queueSel, up ? -1 : 1);
              if ((int)to != nav.queueSel) { nav.queueSel = (int)to; nav.queueChanged(); nav.saveOrderBroken(); }
            }
            if (a || menu) nav.moving = false;
            break;
          }
          if (up) { if (sel > 0) sel--; else nav.nowZone = Zone::ZoneTabs; }
          if (down && sel + 1 < count) sel++;
          if (fromQueue) nav.nowZone = Zone::ZoneButtons;
          else if (rtl && left) enterRail();
          if (a && count) {
            if (nav.tab == 2) {  // relacionada: suena su radio y cambia la cola
              nav.queueStart = list[(size_t)sel].id; nav.cancelQueue = false; nav.musicSession = true; nav.queueTitle = std::string(tr(K::MusicMixOf)) + " " + list[(size_t)sel].title;
              nav.action(navWorker, "/api/nav/play?kind=radio&id=" + net::urlEncode(nav.queueStart) + "&lang=" + i18n::code(settings.lang));
            } else if (nav.localQueue) playQueueAt((size_t)sel); else say(K::MusicQueueServer);
          }
          if (nav.tab == 2 && count && x && nav.localQueue) {  // X: la relacionada entra al final de la cola (y en el orden original del aleatorio)
            nav.queue.push_back(list[(size_t)sel]);
            if (nav.shuffled) nav.queueSaved.push_back(list[(size_t)sel]);
            nav.queueChanged(); say(K::MusicAddedQueue);
          }
          if (menu && count) nav.moving = true;
          break;
      }
      // Al final de los botones, → lleva a la lista (← en el diseño espejado)
      if (nav.nowZone == Zone::ZoneButtons) {
        if (BtnSpot sp[Zone::BtnCount]; nowSpots(L, nav.ctrlStyle, rtl, sp)) {}  // A y B ya lo resolvieron arriba
        else if (!rtl && right && nav.nowSel + 1 == Zone::BtnCount && prevSel == Zone::BtnCount - 1 && (count || nav.tab == 1)) nav.nowZone = Zone::ZoneQueue;
        else
        if (rtl && left && nav.nowSel == 0 && prevSel == 0 && (count || nav.tab == 1)) nav.nowZone = Zone::ZoneQueue;
      }
      if (nav.queueSel >= (int)nav.queue.size()) nav.queueSel = std::max(0, (int)nav.queue.size() - 1);
      if (nav.relatedSel >= (int)nav.related.size()) nav.relatedSel = std::max(0, (int)nav.related.size() - 1);
      if (x && !(nav.nowZone == Zone::ZoneQueue && nav.tab == 2 && nav.localQueue && count)) { party.panel = true; party.panelAt = now; uiSound.play(uisound::SELECT); progress.firstTry(1); LOG("fiesta: panel"); }
      if (in.hit(Input::B)) { if (nav.moving) nav.moving = false; else if (musicMiniCan()) musicMiniEnter(); else leaveMusic(); }
    } else if (screen == PLAYER && playing.shortForm && !nav.musicNow && !nextAt) {
      // Shorts: ↑ ↓ (e LB RB) trocam de Short; → leva às ações ao lado (gostei, não gostei, comentários, canal), ← volta ao vídeo.
      playerUI.touch(now);
      int vertical = in.hit(Input::DOWN) ? 1 : in.hit(Input::UP) ? -1 : 0;
      int horizontal = in.hit(Input::LEFT) ? -1 : in.hit(Input::RIGHT) ? 1 : 0;
      if (g.rtlText) horizontal = -horizontal;  // árabe: as ações ficam à esquerda do vídeo
      const int focusBefore = shortsFocus;
      if (horizontal > 0 && !shortsFocus) shortsFocus = 1;
      else if (horizontal < 0 && shortsFocus) shortsFocus = 0;
      else if (horizontal) uiSound.play(uisound::BUMP);
      if (vertical) {
        if (shortsFocus) { shortsFocus = std::clamp(shortsFocus + vertical, 1, 4); if (shortsFocus == focusBefore) uiSound.play(uisound::BUMP); }
        else shortsStep(vertical);
      }
      if (in.hit(Input::RB)) shortsStep(1);
      if (in.hit(Input::LB)) shortsStep(-1);
      if (shortsFocus != focusBefore) uiSound.play(uisound::MOVE);
      bool pressA = in.hit(Input::A);
      if ((in.hit(Input::START) || (pressA && !shortsFocus)) && (!pl.waiting() || pl.paused)) {
        pl.setPaused(!pl.paused); LOG("shorts: pause=%d", pl.paused ? 1 : 0);
      } else if (pressA && shortsFocus) {
        if (shortsFocus <= 2) {
          if (account.signedIn()) {
            const char* want = shortsFocus == 1 ? "LIKE" : "DISLIKE";
            control.add({5, "/api/video/" + playing.id + "/rate?r=" + (likeState == want ? "none" : shortsFocus == 1 ? "like" : "dislike"), 0});
          } else { toast = tr(K::RateSignIn); toastUntil = now + 3500; }
        } else if (shortsFocus == 3) { playerUI.panel = PlayerUI::COMMENTS_PANEL; if (!extras.loaded) extras.request(); }
        else openPlayerChannel(captions.channelId, playing.id);
      }
      int vol = in.hit(Input::LT) ? -5 : in.hit(Input::RT) ? 5 : 0;
      if (vol) {
        settings.volume = pl.setVolumePercent(settings.volume + vol); saveSettings();
        toast = std::string(tr(K::SettingVolume)) + ": " + std::to_string(settings.volume) + "%"; toastUntil = now + 1500;
      }
      in.hit(Input::X); in.hit(Input::Y);
      if (in.hit(Input::BACK)) stopVideo();
      else if (in.hit(Input::B)) { if (shortsFocus) { shortsFocus = 0; uiSound.play(uisound::BACK); } else stopVideo(); }
      if (pl.state == player::FAILED && pl.nestFailed && !nestSkip) {
        nestSkip = true; toast = tr(K::SpeakerFallback); toastUntil = now + 5000;
        startVideo(playing, pl.position(), playerFromRemote);
      }
    } else if (screen == PLAYER && playerUI.shelf && !nav.musicNow && !nextAt) {
      // Estantería: LB/RB cambian de pestaña, izquierda/derecha eligen, A reproduce, arriba o B vuelven a los iconos.
      playerUI.touch(now);
      if (channelFor != playing.id && !playing.id.empty()) {
        channelFor = playing.id; channelLoading = true; channelStamp = ++nav.serial;
        navWorker.add({6, "/api/nav/channel?id=" + playing.id + "&lang=" + i18n::code(settings.lang), channelStamp}, true);
      }
      int tabBefore = playerUI.shelfTab, selBefore = playerUI.shelfSel;
      if (in.hit(Input::LB)) { playerUI.shelfTab = (playerUI.shelfTab + 2) % 3; playerUI.shelfSel = 0; }
      if (in.hit(Input::RB)) { playerUI.shelfTab = (playerUI.shelfTab + 1) % 3; playerUI.shelfSel = 0; }
      int count = (int)shelfList(playerUI.shelfTab).size();
      bool l = in.hit(Input::LEFT), r = in.hit(Input::RIGHT);
      if (l || r) {
        playerUI.shelfSel = std::clamp(playerUI.shelfSel + (r ? 1 : -1), 0, std::max(0, count - 1));
        if (playerUI.shelfSel == selBefore) uiSound.play(uisound::BUMP);
      }
      if (playerUI.shelfTab != tabBefore || playerUI.shelfSel != selBefore) { haptics::ui(haptics::CARD); uiSound.play(uisound::MOVE); playerUI.shelfAt = playerUI.shelfTab != tabBefore ? now : playerUI.shelfAt; }
      if (in.hit(Input::UP) || in.hit(Input::B)) { playerUI.shelf = false; uiSound.play(uisound::BACK); }
      else if (in.hit(Input::A) && count) {
        Video v = shelfList(playerUI.shelfTab)[(size_t)std::clamp(playerUI.shelfSel, 0, count - 1)];
        LOG("estante: aba %d, abrindo %s", playerUI.shelfTab, v.id.c_str());
        ui::cardPressAt = now; playerUI.reset(now); startVideo(v, 0, false);
      }
      in.hit(Input::DOWN);
      if (in.hit(Input::START) && (!pl.waiting() || pl.paused)) { if (pl.live && pl.paused) resumeLive(); else pl.setPaused(!pl.paused); }
    } else if (screen == PLAYER) {
      const bool heatReady = settings.mostWatched && !pl.live && preview.id == playing.id && preview.hasHeat();
      if (seekHold.active && heatReady && in.fired[Input::Y]) {  // segurando LT/RT: Y leva o destino ao pico
        in.hit(Input::Y); seekHold.target = preview.peak(); seekSecond = -1; uiSound.play(uisound::SELECT);
      }
      if (!seekHold.active && heatReady && in.fired[Input::LS] && pl.state != player::CONNECTING && pl.state != player::FAILED) {
        in.hit(Input::LS); const double to = preview.peak(); const bool paused = pl.paused;
        LOG("lo mas visto: salto para %.1f", to);
        startVideo(playing, to, playerFromRemote); pl.setPaused(paused); uiSound.play(uisound::SELECT);
        toast = std::string(tr(K::MostWatchedJump)) + " \xC2\xB7 " + fmtTime(to); toastUntil = now + 2500; playerUI.touch(now);
      }
      if(seekHold.active)for(int b=0;b<Input::N;++b)if(b!=Input::B && b!=Input::BACK)in.fired[b]=false;
      bool any = false;
      int horizontal = in.hit(Input::LEFT) ? -1 : in.hit(Input::RIGHT) ? 1 : 0;
      // Na opção 1 aprovada os ícones ficam ABAIXO da barra: ↓ leva aos ícones, ↑ volta para a trilha.
      int vertical = in.hit(Input::DOWN) ? 1 : in.hit(Input::UP) ? -1 : 0;
      double jump = 0;
      const bool hasChapters = !pl.live && captions.chapters.size() >= 2 && pl.duration > 0;
      if (hasChapters && vertical < 0 && !horizontal && !playerUI.options && !playerUI.download && !playerUI.shelf) {
        // ↑ na barra: abre a lista de capítulos já no capítulo que está tocando
        vertical = 0; playerUI.panel = PlayerUI::CHAPTERS_PANEL; chapterMoveAt = now; chapterOpenAt = now;
        playerUI.panelSel = 0; for (size_t i = 0; i < captions.chapters.size(); ++i) if (captions.chapters[i].start <= pl.position() + .5) playerUI.panelSel = (int)i;
        uiSound.play(uisound::SELECT); any = true;
      }
      int selBefore = playerUI.selected; bool optionsBefore = playerUI.options;
      if (horizontal || vertical) { jump = playerUI.direction(now, horizontal, vertical, optionCount) * 10; any = true; }
      if (horizontal && optionsBefore && playerUI.options && playerUI.selected == selBefore) barBumpAt = now;
      double chapterTo = -1;
      const bool lbHit = in.hit(Input::LB), rbHit = in.hit(Input::RB);
      if ((lbHit || rbHit) && hasChapters && pl.state != player::CONNECTING && pl.state != player::FAILED) {
        // Com capítulos, LB/RB vão ao anterior/seguinte (LB volta ao início do atual se já passaram 3 s).
        const auto& ch = captions.chapters; const double pos = now < jumpShowUntil ? jumpShowTo : pl.position();
        int cur = 0; for (size_t i = 0; i < ch.size(); ++i) if (ch[i].start <= pos + .5) cur = (int)i;
        int to = rbHit ? cur + 1 : (pos - ch[(size_t)cur].start > 3 ? cur : cur - 1);
        if (to < 0 || to >= (int)ch.size()) { uiSound.play(uisound::BUMP); any = true; }
        else { chapterTo = std::max(0.0, ch[(size_t)to].start); chapterToast = to; chapterToastAt = now; jump = chapterTo - pl.position(); if (jump == 0) jump = 1e-3; }
      } else if (lbHit) jump = -60;
      else if (rbHit) jump = 60;
      if (jump != 0) {
        if (pl.state == player::CONNECTING) {
          LOG("player: seek ignored: live status unknown (CONNECTING)");
          toast = tr(K::PlayerSeekWait); toastUntil = now + 2500;
        } else if (pl.live) {
          LOG("player: seek ignored: live");
          toast = tr(K::PlayerLiveSeek); toastUntil = now + 2500;
        } else if (pl.state != player::FAILED) {
          double to = chapterTo >= 0 ? chapterTo : std::clamp(pl.position() + jump, 0.0, pl.duration > 0 ? std::max(0.0, pl.duration - 3) : 1e9);
          if (chapterTo >= 0) LOG("capitulos: salto para %d (%.1f)", chapterToast + 1, to);
          jumpShowFrom = now < jumpShowUntil ? jumpShowFrom : pl.position(); jumpShowTo = to; jumpShowUntil = now + 1500;
          startVideo(playing, to, playerFromRemote);
        }
        any = true;
      }
      if (playerUI.options && playerUI.download && in.fired[Input::A]) {
        in.hit(Input::A); barPressAt = now; barSelAt = now; any = true;
        DownloadEntry e; bool has = downloads.find(playing.id, e);
        if (pl.live) toast = tr(K::DownloadUnavailable);
        else if (!has || e.state == DownloadEntry::FAILED) {
          bool added = downloads.add(playing.id, playing.title, playing.channel, pl.duration > 0 ? int(pl.duration) : playing.dur);
          toast = !added ? tr(K::DownloadFull) : pl.paused ? tr(K::DownloadQueued) : tr(K::DownloadAfterVideo);
          uiSound.play(added ? uisound::ON : uisound::BUMP);
        } else if (e.state == DownloadEntry::DONE) toast = tr(K::DownloadAlready);
        else toast = std::string(tr(K::DownloadActive)) + std::to_string(int(e.progress() * 100)) + "% · " + tr(K::DownloadAfterVideo);
        toastUntil = now + 3500;
      }
      bool pressA = in.hit(Input::A), open = pressA && playerUI.options;
      if (pressA && playerUI.options) barPressAt = now;
      if (open && playerUI.selected != PlayerUI::TRANSPORT) {
        playerUI.panelSel = 0;
        if (playerUI.selected == PlayerUI::TIMER) { sleepPanel = true; playerUI.sleepRow = 0; }
        else if (playerUI.selected == PlayerUI::RATE || playerUI.selected == PlayerUI::DISLIKE) {
          if (account.signedIn()) {
            const char* want = playerUI.selected == PlayerUI::RATE ? "LIKE" : "DISLIKE";
            bool same = likeState == want;
            control.add({5, "/api/video/" + playing.id + "/rate?r=" + (same ? "none" : playerUI.selected == PlayerUI::RATE ? "like" : "dislike"), 0});
          } else { toast = tr(K::RateSignIn); toastUntil = now + 3500; }
        } else if (playerUI.selected == PlayerUI::CC) {
          if (captions.failed || captionLoader.loading || (!captions.live && !captions.tracks.empty())) playerUI.panel = PlayerUI::CAPTIONS;
        } else if (playerUI.selected == PlayerUI::VIDEO) {
          openQuality();
        } else if (playerUI.selected == PlayerUI::AUDIO) {
          playerUI.panel = PlayerUI::SOUND; playerUI.panelSel = pl.nest ? 1 : 0;
        } else if (playerUI.selected == PlayerUI::TRACK && audioTracks.size()>1) {
          playerUI.panel=PlayerUI::TRACKS;
          for (int i=0;i<(int)audioTracks.size();++i) if (audioTracks[i].code==selectedAudio) playerUI.panelSel=i;
        } else if (playerUI.selected == PlayerUI::COMMENTS) {
          playerUI.panel=PlayerUI::COMMENTS_PANEL;
          if (!extras.loaded) extras.request();
        } else if (playerUI.selected == PlayerUI::SPEED) {
          if (pl.live) { toast=tr(K::SpeedLive); toastUntil=now+3000; }
          else if (!pl.waiting()) { playerUI.panel=PlayerUI::SPEED_PANEL; playerUI.panelSel=audio::speedIndex(pl.speed); }
        } else if (playerUI.selected == PlayerUI::LOOP) {
          if (!pl.live) { pl.loop=!pl.loop; LOG("repetição: %d",pl.loop); }
          else { toast=tr(K::SpeedLive); toastUntil=now+3000; }
        } else if (playerUI.selected == PlayerUI::SHARE) {
          progressUI.openShare(playing.id, playing.title.empty() ? pl.title : playing.title); uiSound.play(uisound::SELECT);
        } else if (playerUI.selected == PlayerUI::EDGE) {
          LOG("live: retorno manual à borda"); resumeLive();
        } else openPlayerChannel(captions.channelId, playing.id);
        any = true;
      }
      // Durante a abertura, A não cria uma pausa invisível atrás do carregamento.
      if (((pressA && (!open || playerUI.selected == PlayerUI::TRANSPORT)) || in.hit(Input::START)) && (!pl.waiting() || pl.paused)) {
        if (pl.live && pl.paused) resumeLive(); else pl.setPaused(!pl.paused);
        LOG("player: pause=%d pos=%.2f", pl.paused ? 1 : 0, pl.position());
        any = true;
      }
      if (in.hit(Input::Y)) {
        auto action=(!pl.live && pl.state!=player::FAILED && (pl.state==player::PLAYING || sponsors.canUndo(now))) ? sponsors.press(pl.position(),pl.duration,now,settings.sponsorBlock) : sponsorblock::Action{};
        if (action) sponsorSeek(action);
        else { LOG("player: Y qualidade pos=%.3f modo=%d menu=1 SponsorBlock_ativo=0",pl.position(),settings.videoMode); openQuality(); }
        any=true;
      }
      if (in.hit(Input::X)) {
        if (pl.speed!=1) toast=tr(K::SpeedNest);
        else if (!nestAvailable) toast = tr(K::NoSpeaker);
        else {
          bool row = playerUI.options;
          if (nestOut && (nestSkip || (pl.speakerRequested && !pl.nest))) nestSkip = false;
          else nestOut = !nestOut;
          startVideo(playing, pl.position(), playerFromRemote); playerUI.options = row;
          toast = tr(K::SoundPrefix) + (nestOut ? nestName : std::string(tr(K::TV)));
          saveSettings();
        }
        toastUntil = now + 3000; any = true;
      }
      in.hit(Input::LT);in.hit(Input::RT);
      int trigger=in.held[Input::RT]==in.held[Input::LT]?0:in.held[Input::RT]?1:-1;
      if(trigger && (pl.live || pl.state==player::CONNECTING || pl.state==player::FAILED)) {
        if(pl.state!=player::FAILED){toast=tr(pl.live?K::PlayerLiveSeek:K::PlayerSeekWait);toastUntil=now+2500;}
      } else {
        bool wasActive=seekHold.active;
        bool commit=seekHold.update(now,trigger,pl.position(),pl.duration,pl.paused);
        if(!wasActive && seekHold.active){seekSecond=-1;pl.setPaused(true);LOG("busca: segurando %d desde %.3f",trigger,pl.position());}
        if(seekHold.active){playerUI.options=false;any=true;}
        if(commit){double to=seekHold.target;bool paused=seekHold.wasPaused;LOG("busca: soltou em %.3f",to);startVideo(playing,to,playerFromRemote);pl.setPaused(paused);any=true;}
      }
      if (any) playerUI.touch(now);
      if (in.hit(Input::RS)) {
        // Miniatura: só vídeo (não Music nem Shorts), com 480p ou 360p disponíveis. Toca nessa altura enquanto estiver pequena.
        auto offers = [&](int m) { for (int i = 0; i < offeredQualities.count; ++i) if (offeredQualities.modes[i] == m) return true; return false; };
        const int m = offers(playback::FIXED480) ? playback::FIXED480 : offers(playback::FIXED360) ? playback::FIXED360 : -1;
        if (!qualityKnown || pl.state == player::CONNECTING) { toast = tr(K::PipWait); toastUntil = now + 3500; uiSound.play(uisound::BUMP); }
        else if (m < 0) { toast = tr(K::PipNoLow); toastUntil = now + 5000; uiSound.play(uisound::BUMP); LOG("miniatura: sem 480p/360p (mascara %d modos)", offeredQualities.count); }
        else {
          pip.on = true; pip.mode = m; pip.at = now;
          if (pip.x < 0) { pip.x = ui::W - 384 - 32; pip.y = ui::H - 216 - 64; }
          double pos = pl.live ? 0 : pl.position(); bool paused = pl.paused;
          LOG("miniatura: ligar em %s, %.3f", playback::modeName(m), pos);
          startVideo(playing, pos, playerFromRemote); pl.setPaused(paused);
          ratePanel = sleepPanel = false; playerUI.panel = PlayerUI::NONE; playerUI.options = false; nextAt = 0;
          screen = backTo == PLAYER ? HOME : backTo; uiSound.play(uisound::SELECT);
        }
      }
      else if (in.hit(Input::BACK)) stopVideo();
      else if (in.hit(Input::B)) {
        if(seekHold.active){bool paused=seekHold.wasPaused;seekHold.cancel(true);pl.setPaused(paused);}
        else if(!playerUI.back(now)) {
        if (nav.musicSession) {
          double pos = pl.position(); bool paused = pl.paused;
          nav.musicNow = true; startVideo(playing,pos,playerFromRemote); pl.setPaused(paused);
        } else stopVideo();
        }
      }
      if (pl.state == player::FAILED && pl.nestFailed && !nestSkip) {
        nestSkip = true;
        toast = tr(K::SpeakerFallback); toastUntil = now + 5000;
        startVideo(playing, pl.position(), playerFromRemote);
      }

    }
    if(pl.qualityModesReady.exchange(false)) {
        qualityKnown=true;
        offeredQualities.assign(pl.qualityAvailable.load());
        if(playerUI.panel==PlayerUI::QUALITY)playerUI.panelSel=offeredQualities.index(settings.videoMode);
    }
    if (screen == PLAYER) {
      if(pl.manualQualityWarning.exchange(false)){manualNoticeUntil=now+10000;manualNoticeLines.clear();}
      if (pl.speakerFallback.exchange(false)) {
        toast = tr(nav.musicNow ? K::MusicSpeakerFallback : K::SpeakerFallback); toastUntil = now + 5000;
      }
      bool newTracks=pl.tracksReady.exchange(false);
      if (newTracks) { audioTracks=pl.audioTracks; selectedAudio=pl.selectedAudio; playerUI.tracks=audioTracks.size()>1; }
      if (newTracks || trackLang!=settings.lang) {
        trackLabels.clear(); selectedTrackLabel.clear(); trackLang=settings.lang;
        for (const auto& track : audioTracks) { trackLabels.push_back(audioTrackLabel(track,settings.lang)); if (track.code==selectedAudio) selectedTrackLabel=trackLabels.back(); }
      }
      if (pl.direct && pl.mediaReady.exchange(false)) {
        if (pl.title.empty()) pl.title = pl.media.title;
        pl.duration = pl.media.duration;
        preview.start(previewWorker, playing.id, settings.seekPreview ? pl.media.storyboard : std::string(), pl.media.duration, i18n::code(settings.lang), settings.mostWatched, pl.media.live || pl.live);
        if (!pl.playingAudio && (captionVideo != playing.id || captionInterface != i18n::code(settings.lang) || !captionLoader.native)) {
          captionVideo = playing.id; captionInterface = i18n::code(settings.lang);
          captions = {}; captionIndex = -1; captionLines.clear();
          captionLoader.request(srv, playing.id, i18n::code(settings.lang), settings.captionLang, &pl.media);
        }
      } else if (!pl.playingAudio && !pl.direct && (captionVideo != playing.id || captionInterface != i18n::code(settings.lang) || captionLoader.native)) {
        captionVideo = playing.id; captionInterface = i18n::code(settings.lang);
        captions = {}; captionIndex = -1; captionLines.clear();
        captionLoader.request(srv, playing.id, i18n::code(settings.lang), settings.captionLang);
      }
      if (captionLoader.pop(captions)) {
        captionIndex = -1; captionLines.clear();
        LOG("legendas: %s %s, %u frases, %u idiomas", captionVideo.c_str(), captions.selected.c_str(), (unsigned)captions.cues.size(), (unsigned)captions.tracks.size());
      }

    }
    // Live retomada pelo próprio Nest (toque em cima, Google Home) também volta para o ao vivo.
    if (screen == PLAYER && pl.live) { if (pl.paused) livePaused = true; else if (livePaused) resumeLive(); }
    else livePaused = false;
    if (screen == PLAYER && account.signedIn() && consoleAccount->active() &&
        (pl.shownFrames > 0 || (pl.playingAudio && pl.firstPts >= 0)) && (!historyStarted || now >= historyAt)) {
      Job j{7, "/api/account/watched?id=" + playing.id + "&pos=" + std::to_string(pl.position()) +
          "&progress=" + (historyStarted ? "1" : "0"), 0};
      control.add(j); historyStarted = true; historyAt = now + 30000;
    }
    if(screen==PLAYER && pl.state==player::ENDED && localUI.library.position(playing.id)>0)recordLocal();
    if ((screen==PLAYER || mmini.on) && pl.state==player::ENDED && !shutdownAt && audio::repeatAtEnd(pl.loop,pl.live,sleep.active && sleep.end)) {
      LOG("repetir: %s",playing.id.c_str()); mmini.advance = mmini.on; startVideo(playing,0,playerFromRemote);
    }
    // Fim natural continua sendo informado mesmo com um cartão aberto.
    if ((screen == PLAYER || mmini.on) && nav.localQueue && pl.state == player::ENDED) {
      SDL_LockMutex(remote.mu); remote.ended = playing.id; SDL_UnlockMutex(remote.mu);
      size_t following = 0;
      if (nav.advance(following) && !(sleep.active && sleep.end)) {
        nav.queueIndex = following; if (nav.nowZone != MusicNavigation::ZoneQueue) nav.queueSel = (int)following; mmini.advance = mmini.on; startVideo(nav.queue[following].video(),0,false);
      } else if (nav.autoplay && !nav.queue.empty() && !(sleep.active && sleep.end)) {
        // Reproducción automática: se acabó la cola, sigue con la radio de la última pista (la respuesta cambia la cola)
        if (!nav.continuing) {
          nav.continuing = true; nav.cancelQueue = false; nav.queueStart.clear(); nav.radioFor = playing.id;
          nav.queueTitle = std::string(tr(K::MusicMixOf)) + " " + playing.title;
        }
      } else { endTimerPending = sleep.active && sleep.end; const Screen keep = screen; const bool mini = mmini.on; mmini.on = false; stopVideo(); if (mini) screen = keep; }
    }
    // Faixa da fila do Music que falhou (rede cortou, áudio menor que a duração): segue para a próxima em 2 s; 3 seguidas param
    if ((screen == PLAYER || mmini.on) && nav.localQueue && pl.state == player::FAILED) {
      if (!musicFailAt) musicFailAt = now;
      else if (now - musicFailAt >= 2000 && musicFailStreak < 3) {
        size_t following = 0; musicFailAt = 0;
        if (nav.advance(following) && !(sleep.active && sleep.end)) {
          ++musicFailStreak; LOG("musica: faixa falhou, segue para a proxima (%d seguidas)", musicFailStreak);
          nav.queueIndex = following; if (nav.nowZone != MusicNavigation::ZoneQueue) nav.queueSel = (int)following; mmini.advance = mmini.on; startVideo(nav.queue[following].video(),0,false);
        } else musicFailStreak = 3;
      }
    } else {
      musicFailAt = 0;
      if (pl.state == player::PLAYING && pl.position() > 5) musicFailStreak = 0;
    }
    if (screen == PLAYER && playing.shortForm && !nav.musicNow && !nav.localQueue && pl.state == player::ENDED && !shutdownAt && !playerFromRemote &&
        !pl.loop && !(sleep.active && sleep.end)) shortsEnded();
    if (nav.continuing && !nav.radioFor.empty() && !nav.busy) {
      nav.action(navWorker,"/api/nav/play?kind=radio&id="+net::urlEncode(nav.radioFor)+"&lang="+i18n::code(settings.lang)); nav.radioFor.clear();
    }
    if (screen == PLAYER && pl.state == player::ENDED && !nextDeadline) nextDeadline = now + 8000;
    if (screen == PLAYER && pl.state == player::ENDED && !shutdownAt && !nav.continuing && (playerFromRemote || !nextPending || now >= nextDeadline)) {
      if (!endedSent) {
        SDL_LockMutex(remote.mu); remote.ended = playing.id; SDL_UnlockMutex(remote.mu);
        endTimerPending = sleep.active && sleep.end;
        if (endTimerPending) LOG("timer: fim de video, aguardando desligar");
        if (phonePlaybackSerial && playerFromRemote && !endTimerPending) phone.publish({playing.id, pl.position(), pl.duration, 4, phonePlaybackSerial}, playing.id);
        endedSent = true; ratePanel = sleepPanel = false; playerUI.panel = PlayerUI::NONE;
        // Pedido pelo celular: o app do celular escolhe o próximo. Timer "no fim do vídeo": desliga, não emenda.
        if (!playerFromRemote && !upNext.id.empty() && !(sleep.active && sleep.end)) nextAt = now + 8000;
        if (nextAt) for (size_t i = 0; i < std::min<size_t>(2, upNextList.empty() ? 1 : upNextList.size()); ++i) {
          const Video& v = upNextList.empty() ? upNext : upNextList[i];
          DownloadEntry d; if (downloads.complete(v.id, d)) continue;
          prefetch.want({v.id, quality, settings.videoMode, settings.originalAudio ? "original" : std::string("lang:") + i18n::code(settings.lang)});
        }
        else stopVideo();
      } else if (nextAt && nextView.paused) {
        // contagem pausada enquanto escolhe; volta a contar 4 s depois do último toque
        nextAt = now + nextView.pauseLeft;
        if (now - nextView.idleAt > 4000) nextView.paused = false;
      } else if (nextAt && now >= nextAt && !nextView.zoomAt) nextView.zoomAt = now;
      if (nextAt && nextView.zoomAt && now >= nextView.zoomAt + 550) {
        nextView.zoomAt = 0; nextView.open = 0; Video v = upNext; startVideo(v, 0, false);
      }
    }
    if (screen != loggedScreen) {
      LOG("navegacao: %s -> %s", screenNames[loggedScreen], screenNames[screen]);
      // 6.7: do Início para o vídeo focado: a miniatura cresce do cartão até a tela inteira
      if (loggedScreen == HOME && screen == PLAYER && !homeFocusId.empty() && playing.id == homeFocusId && homeRing[0] >= 0 && !ui::reduced()) {
        openZoomAt = now; openZoomId = playing.id; for (int k = 0; k < 4; ++k) openZoomFrom[k] = homeRingTarget[k];
        openZoomDirect = (inResults ? results : cats[(size_t)cat]).feed.direct;
      }
      loggedScreen = screen;
    }
    // Teclado de busca: espaço, apagar, buscar e teclas têm sons próprios (inclusive X, Y e Menu).
    if (searchUI.lastAction != SearchUI::NONE) {  // só keyboardInput define a ação
      const uisound::Kind keySounds[] = {uisound::KEY, uisound::KEY, uisound::SPACE, uisound::ERASE, uisound::SUBMIT, uisound::ON, uisound::ON};
      uiSound.play(keySounds[searchUI.lastAction]);
      searchUI.lastAction = SearchUI::NONE;
    } else if (soundScreen && (soundDir || soundA || soundB)) {
      bool moved = focusSignature() != soundBefore;
      if (soundDir && cardFocus() && cardFocus() != cardBefore) haptics::ui(haptics::CARD);  // vale antes do toque de menu do som
      if (soundSponsorGrid && soundA && settings.sponsorCategories != soundCategories)
        uiSound.play((settings.sponsorCategories & ~soundCategories) ? uisound::ON : uisound::OFF);
      else if (soundA) uiSound.play(uisound::SELECT);
      else if (soundB) uiSound.play(uisound::BACK);
      else if (soundRailFocus && railFocus && std::abs(railSel - soundRail) == 8) uiSound.play(uisound::WRAP, 1 + railSel * 0.03f);
      else if (moved) uiSound.play(uisound::MOVE, railFocus ? 1 + railSel * 0.04f : 1);
      else { uiSound.play(uisound::BUMP); if (screen == HOME && !railFocus && soundDir) homeBumpAt = now; }
    }
    if (!soundScreen) {  // o reprodutor quase não tem sons: o toque sai do que mudou neste quadro
      if (jumpShowUntil != tapJump) haptics::ui(haptics::JUMP);
      else if (seekHold.active != tapSeek || pl.paused != tapPaused || tapA) haptics::ui(haptics::CLICK);
      else if (soundB) haptics::ui(haptics::BACK);
      else if (soundDir || tapMove) haptics::ui(haptics::MOVE);
    }
    else if (tapMove) haptics::ui(haptics::MOVE);  // abas e categorias com LB/RB não têm som
    else if (tapA) haptics::ui(haptics::CLICK);
    { static bool failedBefore = false; const bool failed = screen == PLAYER && pl.state == player::FAILED;
      if (failed && !failedBefore) haptics::play(haptics::FAIL);
      failedBefore = failed; }
    in.clear();
    Shelf& cur = inResults ? results : cats[(size_t)cat];
    const Video* focusVid = nullptr;
    if (!cur.feed.items.empty()) { cur.sel = std::clamp(cur.sel, 0, (int)cur.feed.items.size() - 1); focusVid = &cur.feed.items[(size_t)cur.sel]; }
    {  // pré-carga do vídeo em foco na Home depois de 1,5 s parado nele
      static std::string dwellId; static uint64_t dwellAt = 0;
      std::string id = screen == HOME && !railFocus && focusVid && !focusVid->shortForm ? focusVid->id : "";
      if (id != dwellId) { dwellId = id; dwellAt = now; }
      else if (!id.empty() && dwellAt && now - dwellAt > 1500) {
        dwellAt = 0; DownloadEntry d;
        if (!downloads.complete(id, d))
          prefetch.want({id, quality, settings.videoMode, settings.originalAudio ? "original" : std::string("lang:") + i18n::code(settings.lang)});
      }
    }

    {  // 6.7: vista previa do cartão focado no Início
      const std::string id = screen == HOME && zone != 2 && !progressUI.open && focusVid && !focusVid->shortForm ? focusVid->id : std::string();
      if (id != homeFocusId) { homeFocusId = id; homeFocusAt = now; }
      if (!id.empty() && id != heroVid.id) { heroPrevId = heroVid.id; heroVid = *focusVid; heroSwapAt = now; heroDirect = cur.feed.direct; }
      else if (!id.empty()) heroVid.pos = focusVid->pos;
      homePreviewOn = !id.empty() && now - homeFocusAt > 1200 && !ui::reduced();
      if (homePreviewOn && heroShots.id != id) {  // pede os três quadros nítidos deste vídeo
        heroShots.id = id; ++heroShots.ticket; for (bool& o : heroShots.ok) o = false; heroShotWorker.drop();
        for (int i = 0; i < 3; ++i) {
          seekprev::Worker::Job j; j.kind = 1; j.id = id; j.url = "https://i.ytimg.com/vi/" + id + "/hq" + std::to_string(i + 1) + ".jpg";
          j.sheet = i; j.w = 480; j.h = 360; j.ticket = heroShots.ticket; heroShotWorker.add(j);
        }
      }
      if (homePreviewOn && homePrev.id != id && now >= homePrevTry) {
        homePrevTry = now + 300;
        yt::Video mv; uint64_t until = 0;
        const std::string audio = settings.originalAudio ? "original" : std::string("lang:") + i18n::code(settings.lang);
        if (diskcache::memo.get(diskcache::MediaMemo::key(id, quality, settings.videoMode, audio), mv, SDL_GetTicks(), until) && !mv.storyboard.empty())
          homePrev.start(homePrevWorker, id, mv.storyboard, mv.duration > 0 ? mv.duration : focusVid->dur, i18n::code(settings.lang), false, false, false, 320, 180);  // portada: o nível maior (320x180) quando há
      }
    }
    SDL_LockMutex(remote.mu);
    remote.playing = screen == PLAYER ? playing.id : ""; remote.pos = pl.position(); remote.dur = pl.duration; remote.paused = pl.paused;
    SDL_UnlockMutex(remote.mu);
    if (now >= phoneStateAt) {
      int state = screen != PLAYER ? -1 : (pl.state == player::ENDED || pl.state == player::FAILED) ? 4 : pl.paused ? 2 : pl.state == player::PLAYING ? 1 : 3;
      auto speaker = pl.directSpeaker.sample();
      bool speakerVolume = nestOut && pl.directSpeaker.configured() && speaker.volume >= 0;
      phone.publish({screen == PLAYER ? playing.id : "", pl.position(), pl.duration, state, phonePlaybackSerial,
                     speakerVolume ? speaker.volume*100 : 100, speakerVolume && speaker.muted, playerPositionRevision});
      phoneStateAt = now + 250;
    }

    if (focusVid && screen == HOME) { if (const Thumbs::Slot* s = thumbs.get(thumbsWorker, focusVid->id, frame, cur.feed.direct)) ambientWant = s->avg; }
    ambient = ui::mix(ambient, ambientWant, ui::ease(0.06f));
    railOpen += ((railFocus ? 1.f : 0.f) - railOpen) * ui::ease(0.25f);

    // ---------------------------------------------------------------- quadro do vídeo
    thumbs.configure(g, thumbsWorker, ui::columns(settings.cols), screen == PLAYER && nav.musicNow,
                     screen == NAV && !nav.pages.empty() && !nav.page().banner.empty());
#ifndef __XSDK__
    // Janela restaurada depois de minimizar/redimensionar: recria o swapchain no mesmo tamanho.
    if (g.outOfDate && !(SDL_GetWindowFlags(g.win) & SDL_WINDOW_MINIMIZED)) {
      g.outOfDate = false;
      LOG("janela: swapchain desatualizado, recriando");
      if (!gfx::output(g, settings.outputHeight) || !loadDisplay()) return startup::fail(K::StartupVideo, "desktop swapchain recreate");
    }
#endif
    gfx::begin(g);
    g.clearColor = ui::BG;  // o fundo vem da limpeza do quadro, sem pintar um retângulo de tela cheia
    if (screen == PLAYER || pip.on || mmini.on || mg.audio) {  // take() também move o reprodutor (áudio, estado): o mini de música precisa dele
      if (player::Frame* f = pl.take()) {
        if (f->surface) gfx::videoUse(g,videoTex,f->surface,f->pts);
        else {
          if (videoTex.surface || f->w != videoTex.w || f->h != videoTex.h) { if (videoTex.set) gfx::videoDestroy(g, videoTex); gfx::videoCreate(g, videoTex, f->w, f->h); LOG("vídeo %dx%d", f->w, f->h); }
          gfx::videoUpload(g, videoTex, f->yuv.data(), f->yuv.size(), f->pts);
        }
        videoTex.bt709 = f->bt709; videoTex.fullRange = f->fullRange;
        pl.recycle(f);
      }
    }

    introOnScreen = false;
    if (introMode >= 2 && (screen != SETTINGS || settingsRow != 26 || settings.intro == intro::OFF)) { introPl.close(); introMode = 0; }
    if (screen == SETTINGS && settingsRow == 26 && settings.intro != intro::OFF && introMode != 1 && (introMode == 0 || introRestart)) {
      // ao chegar na linha toca sem som; ao trocar (ou A) recomeça com som. O player de vídeo pode estar decodificando:
      // então a prévia não usa o pool de fatias dele.
      bool videoBusy = pl.state == player::PLAYING || pl.state == player::BUFFERING || pl.state == player::CONNECTING;
      int n = intro::pick(settings.intro);
      introMode = introPl.open(intro::file(assets, n), n, introRestart, videoBusy) ? 2 : 3;  // 3: arquivo faltando, não tenta a cada quadro
      introRestart = false;
    }
    float introAlpha = 1;
    if (introMode == 1 || introMode == 2) {
      introPl.update(g, introTex);
      if (introMode == 1) {
        if (!introFadeAt && introPl.finished()) introFadeAt = now;
        if (introFadeAt) {
          introAlpha = 1 - float(now - introFadeAt) / 400.f;
          introPl.setGain(introAlpha);
          if (introAlpha <= 0) { introPl.close(); introMode = 0; ultraAt = 0; LOG("intro: fim"); }  // o selo ULTRA da Home entra agora
        }
      }
    }

    // ---------------------------------------------------------------- desenho
    double t = now / 1000.0;
    // ambiente: brilho grande e suave na cor do vídeo em foco, por cima do fundo e do destaque (assim não há emenda)
    auto glow = [&](float k = 1) {
      gfx::rect(g, -160, -220, 860, 600, ui::alpha(ambient, 0.26f * k), 300, 360);
      gfx::rect(g, 820, 380, 560, 420, ui::alpha(ambient, 0.10f * k), 210, 300);
    };
    // Busca: o véu de 55% da cor do fundo que cobria a tela inteira só atenuava estes brilhos sobre o fundo liso;
    // brilho com 45% da opacidade dá a mesma cor final sem uma camada de tela cheia (2 milhões de pixels a 1080p).
    if (screen == SEARCH) glow(0.45f);

    if (screen != HOME || progressUI.open) progressUI.flyFromX = -1;
    if (screen == HOME && !progressUI.open) {
      const int cols = ui::columns(settings.cols);
      const bool strip=homeStripOn();
      const float stripY=128, stripBottom=strip ? stripY+progressUI.stripH(g) : 0;
      const float gap=24, cw=std::floor((ui::W-ui::X0-64-(cols-1)*gap)/cols), th=std::round(cw*9/16), rowH=th+(ui::large ? 128 : 106);
      // 6.7: portada grande del video enfocado; ocupa el lugar de la franja (que vuelve al subir a ella)
      const bool heroWant=zone!=2 && !heroVid.id.empty() && !cur.feed.items.empty() && !cur.feed.loading;
      heroAnim+=((heroWant ? 1.f : 0.f)-heroAnim)*(ui::fxOff() ? 1.f : ui::ease(.2f));
      const float heroH=std::clamp(646-rowH-26-stripY,150.f,250.f);
      const float topBase=strip ? stripBottom+26 : 150, top=topBase+(stripY+heroH+22-topBase)*heroAnim, clipTop=top-10;
      auto& grid=cur.feed.layout;
      if (!inResults && cat==0) {  // vídeo do dia: o primeiro do Início; se sumiu da lista (e o bônus não saiu), escolhe de novo
        bool present=false; for (const auto& v:cur.feed.items) present=present || progress.isDayVideo(v.id);
        if (!present) for (const auto& v:cur.feed.items) if (!v.shortForm && !v.id.empty()) { progress.pickDayVideo(v.id); break; }
      }
      grid.wideItem=dayWide(cur.feed);
      grid.build(cur.feed.items,cur.sel,cols,settings.hideShorts);
      float shortW=std::min(cw*.5f,112.f), shortH=shortW*16/9, shortHeading=std::max(30.f,g.fonts[ui::F_KEY].lineH+8), shortRowH=shortHeading+shortH+(ui::large ? 124 : 100);
      float want=0;
      if (zone==0) for (int row=0;row<grid.gridRow(cur.sel);++row) want+=grid.rows[row].shorts ? shortRowH : rowH;
      scroll+=(want-scroll)*ui::ease(.2f);
      float rowY=top-scroll;
      springDt=springMs ? std::clamp((now-springMs)/1000.f,0.f,.05f) : 1.f/60; springMs=now;
      int focRow=-1, focCol=-1;  // vizinhos do cartão focado se afastam um pouco
      if (zone==0 && !railFocus) for (int ri=0;ri<(int)grid.rows.size() && focRow<0;++ri) for (int ci=0;ci<(int)grid.rows[ri].items.size();++ci) if (grid.rows[ri].items[ci]==cur.sel) { focRow=ri; focCol=ci; break; }
      const float focAn=focRow>=0 ? std::clamp(selAnim[cur.sel%600],0.f,1.2f) : 0.f;
      const float bumpU=homeBumpAt && !ui::reduced() ? std::clamp((now-homeBumpAt)/260.f,0.f,1.f) : 1.f;
      const float bumpX=bumpU<1 ? 7*std::sin(bumpU*3.14159f*3)*(1-bumpU) : 0.f;
      // Anel RGB deslizante: segue o cartão focado registrado no quadro anterior.
      if (homeRingSeen) {
        for (int k=0;k<4;++k) {
          if (homeRing[0]<0) { homeRing[k]=homeRingTarget[k]; homeRingVel[k]=0; }
          else { spring(homeRing[k],homeRingVel[k],homeRingTarget[k],300,22); if (std::abs(homeRingTarget[k]-homeRing[k])<.05f && std::abs(homeRingVel[k])<1) { homeRing[k]=homeRingTarget[k]; homeRingVel[k]=0; } }
        }
        if (homeRing[1]-24>=clipTop && homeRing[1]+homeRing[3]+32<=646) gfx::shadow(g,homeRing[0],homeRing[1]+10,homeRing[2],homeRing[3],14,22,.6f*homeRingAlpha);
        rgbRing(g,homeRing[0],homeRing[1],homeRing[2],homeRing[3],homeRingShort ? 8 : 12,homeRingAlpha);
      } else homeRing[0]=-1;
      // 6.7: de onde sai a EXP voando (centro do cartão focado)
      if (homeRingSeen && homeRing[0]>=0) { progressUI.flyFromX=homeRing[0]+homeRing[2]/2; progressUI.flyFromY=homeRing[1]+homeRing[3]/2; } else progressUI.flyFromX=-1;
      homeRingSeen=false;
      for (const auto& row:grid.rows) {
        float y=rowY;
        rowY+=row.shorts ? shortRowH : rowH;
        if (y<clipTop || y>=646) continue;
        int first=0, visible=(int)row.items.size();
        if (row.shorts) {
          if (y+g.fonts[ui::F_KEY].lineH<=646) gfx::text(g,ui::F_KEY,tr(K::ChannelShorts),ui::X0,y,ui::TEXT);
          y+=shortHeading;
          visible=std::max(1,(int)((ui::W-ui::X0-64+gap)/(shortW+gap)));
          int selected=grid.gridRow(cur.sel)>=0 && grid.rows[grid.gridRow(cur.sel)].shorts ? grid.gridPosition(cur.sel) : grid.shortColumn;
          first=std::clamp(selected-visible+1,0,std::max(0,(int)row.items.size()-visible));
        }
        for (int col=first;col<std::min((int)row.items.size(),first+visible);++col) {
        int i=row.items[col];
        const Video& v=cur.feed.items[(size_t)i];
        const bool wideCard=!row.shorts && i==grid.wideItem && col==0 && grid.gridCols>=2;
        float artW=row.shorts ? shortW : wideCard ? 2*cw+gap : cw, artH=row.shorts ? shortH : th;
        float x=ui::X0+(row.shorts ? (col-first)*(artW+gap) : (col+(col>0 && grid.gridCols>=2 && !row.items.empty() && row.items[0]==grid.wideItem ? 1 : 0))*(cw+gap));
        bool focused=zone==0 && !railFocus && i==cur.sel;
        if (!row.shorts && (int)(&row-&grid.rows[0])==focRow && focCol>=0) {
          if (col==focCol-1) x-=10*focAn; else if (col==focCol+1) x+=10*focAn; else if (focused) x+=bumpX;
        }
        float& an=selAnim[i%600]; spring(an,selVel[i%600],focused ? 1.f : 0.f); if (!focused && an<.002f && std::abs(selVel[i%600])<.01f) { an=0; selVel[i%600]=0; }
        float s=row.shorts ? 1 : 1+(wideCard ? .025f : .045f)*an, w=artW*s, h=artH*s, ix=x-(w-artW)/2, iy=y-(h-artH)/2;
        if (focused) {  // alvo do anel RGB no próximo quadro
          homeRingTarget[0]=ix; homeRingTarget[1]=iy; homeRingTarget[2]=w; homeRingTarget[3]=h;
          homeRingShort=row.shorts; homeRingSeen=true; homeRingAlpha=std::max(an,.35f);
        }
        if (wideCard) {  // vídeo do dia: imagem larga recortada no meio, com brilho dourado e degradê embaixo
          const auto* st=v.id.empty() ? nullptr : thumbs.get(thumbsWorker,v.id,frame,cur.feed.direct);
          const float visH=std::min(h,646-iy);
          if (!ui::reduced()) gfx::rect(g,ix-8,iy-8,w+16,visH+16,ui::alpha(rgb(0xfbbf24),.10f+.06f*float(std::sin(t*2.2))),18,14);
          if (st && visH>0) {
            const float vf=std::min(1.f,(h/w)*16.f/9.f), v0=.5f-vf/2;
            gfx::imagePart(g,st->tex,ix,iy,w,visH,0,v0,1,v0+vf*visH/h,{1,1,1,1});
          } else if (visH>0) gfx::rect(g,ix,iy,w,visH,ui::SURFACE2,12);
          if (visH>=h) gfx::vgrad(g,ix,iy+h*.45f,w,h*.55f,Color{0,0,0,0},Color{0,0,0,.65f},0);
        } else
        Navigation::artwork(g,thumbs,thumbsWorker,v.id,frame,ix,iy,w,h,false,false,cur.feed.direct,row.shorts,646);
        const auto* saved=(!account.signedIn() || cur.kind=="local_later" || cur.kind=="local_history")?local::Library::find(localUI.library.history,v.id):nullptr;
        double shownPos=saved?saved->position:v.pos, shownDuration=saved?saved->duration:v.dur;
        if (shownPos>0 && shownDuration>0 && iy+h<=646) {  // 6.7: barra mais grossa com brilho e "X min restantes"
          const float frac=(float)std::clamp(shownPos/shownDuration,0.0,1.0), bw=std::max(6.f,(w-8)*frac);
          gfx::rect(g,ix+4,iy+h-7,w-8,6,{0,0,0,.6f},3);
          if (!ui::reduced()) gfx::rect(g,ix+4,iy+h-9,bw,10,ui::alpha(ui::A1,.35f),5,6);
          gfx::rect(g,ix+4,iy+h-7,bw,6,ui::A1,3);
          const int left=int((shownDuration-shownPos)/60+.5);
          if (!row.shorts && frac<.97f && left>=1 && v.members==decltype(v.members){} && !progress.isDayVideo(v.id)) {
            const std::string lt=std::to_string(left)+" "+tr(K::HomeTimeLeft);
            const float lh=std::max(20.f,g.fonts[ui::F_TINY].lineH+4), lw=gfx::textWidth(g,ui::F_TINY,lt)+14;
            gfx::rect(g,ix+8,iy+8,lw,lh,ui::A1,5);
            gfx::text(g,ui::F_TINY,lt,ix+8+lw/2,iy+8+(lh-g.fonts[ui::F_TINY].lineH)/2,rgb(0xffffff),1);
          }
        }
        if (cur.kind=="downloads" && iy+h<=646) {
          DownloadEntry de;
          if (downloads.find(v.id,de) && de.state!=DownloadEntry::DONE) {
            gfx::rect(g,ix,iy,w,h,{0,0,0,.45f},12);
            gfx::rect(g,ix+10,iy+h-14,w-20,6,{1,1,1,.2f},3);
            gfx::hgrad(g,ix+10,iy+h-14,std::max(6.f,(w-20)*de.progress()),6,de.state==DownloadEntry::FAILED?ui::A1:XX,de.state==DownloadEntry::FAILED?ui::A2:rgb(0x8b5cff),3);
            std::string pct=de.state==DownloadEntry::FAILED?"!":std::to_string(int(de.progress()*100))+"%";
            gfx::text(g,ui::F_H2,pct,ix+w/2,iy+h/2-g.fonts[ui::F_H2].size*.6f,rgb(0xffffff),1);
          } else if (downloads.find(v.id,de)) {  // baixado: selo verde
            float bs=ui::large ? 36 : 22;
            gfx::rect(g,ix+8,iy+8,bs,bs,XA,bs/2);
            gfx::strokeSegment(g,ix+8+bs*.28f,iy+8+bs*.52f,ix+8+bs*.45f,iy+8+bs*.68f,bs*.13f,ui::INK);
            gfx::strokeSegment(g,ix+8+bs*.45f,iy+8+bs*.68f,ix+8+bs*.74f,iy+8+bs*.34f,bs*.13f,ui::INK);
          }
        }
        if (!row.shorts && iy+h<=646 && v.dur>=0) {
          std::string d=v.dur ? fmtTime(v.dur) : tr(K::Live);
          float dw=gfx::textWidth(g,ui::F_TINY,d)+12, badgeH=ui::large ? 36 : 20, badgeY=iy+h-badgeH-7;
          gfx::rect(g,ix+w-dw-7,badgeY,dw,badgeH,v.dur ? Color{0,0,0,.8f} : ui::A1,5);
          gfx::text(g,ui::F_TINY,d,ix+w-dw/2-7,badgeY+(badgeH-g.fonts[ui::F_TINY].size)/2,rgb(0xffffff),1);
        }
        if (iy+7+(ui::large ? std::max(36.f,g.fonts[ui::F_TINY].size+8) : 20)<=646) memberBadge(g,v.members,settings.lang,ix+7,iy+7);
        if (!row.shorts && iy+h<=646 && settings.progressOn && !progress.active && !account.signedIn() && guest.canEarn()) {  // sem sessão: EXP com cadeado
          const float bh=std::max(20.f,g.fonts[ui::F_TINY].lineH+4), by=iy+h-bh-7;
          const std::string xp="+5 "+std::string(tr(K::ProgXp));
          const float txw=gfx::textWidth(g,ui::F_TINY,xp), ls=std::max(5.f,g.fonts[ui::F_TINY].lineH*.3f), xw=txw+22+2*ls+4;
          gfx::rect(g,ix+8,by,xw,bh,Color{0,0,0,.72f},5);
          gfx::text(g,ui::F_TINY,xp,ix+16,by+(bh-g.fonts[ui::F_TINY].lineH)/2,ui::alpha(rgb(0xffd23f),.85f));
          progui::lock(g,ix+16+txw+6+ls,by+bh/2+ls*.4f,ls,ui::alpha(rgb(0xffd23f),.85f),Color{0,0,0,1});
        }
        if (!row.shorts && iy+h<=646 && progress.active && progress.welcomed) {
          const float bh=std::max(20.f,g.fonts[ui::F_TINY].lineH+4), by=iy+h-bh-7;
          if (progress.isDayVideo(v.id)) {  // vídeo do dia: selo dourado e EXP extra
            const std::string lb=std::string(tr(K::ProgDayVideo))+"  \xC2\xB7  "+tr(K::ProgOnlyToday);
            const float lw=gfx::textWidth(g,ui::F_TINY,lb)+16;
            gfx::hgrad(g,ix+8,iy+8,lw,bh+2,rgb(0xf59e0b),rgb(0xfde047),6);
            gfx::text(g,ui::F_TINY,lb,ix+8+lw/2,iy+9+(bh+2-g.fonts[ui::F_TINY].lineH)/2,ui::INK,1);
            const std::string xp=progress.dayVideoDone ? std::string("\xE2\x9C\x93 +")+std::to_string(progress.dayVideoXp())+" "+tr(K::ProgXp)
                                                       : "+"+std::to_string(progress.dayVideoXp()+progress.videoXpLeft())+" "+tr(K::ProgXp);
            const float xw=gfx::textWidth(g,ui::F_TINY,xp)+14;
            if (progress.dayVideoDone) gfx::rect(g,ix+8,by,xw,bh,rgb(0x14532d),5);
            else gfx::hgrad(g,ix+8,by,xw,bh,rgb(0x7c3aed),rgb(0xc026d3),5);
            gfx::text(g,ui::F_TINY,xp,ix+8+xw/2,by+(bh-g.fonts[ui::F_TINY].lineH)/2,rgb(0xffffff),1);
          } else if (progress.videoXpLeft()>0 && !(v.dur>0 && v.pos>0)) {  // EXP que o vídeo dá
            const std::string xp="+"+std::to_string(progress.videoXpLeft())+" "+tr(K::ProgXp);
            const float xw=gfx::textWidth(g,ui::F_TINY,xp)+14;
            gfx::rect(g,ix+8,by,xw,bh,Color{0,0,0,.72f},5);
            gfx::text(g,ui::F_TINY,xp,ix+8+xw/2,by+(bh-g.fonts[ui::F_TINY].lineH)/2,rgb(0xffd23f),1);
          }
          if (subsBadge.isNew(v.id)) {  // novo das inscrições
            const std::string nw=tr(K::ProgNew);
            const float nwW=gfx::textWidth(g,ui::F_TINY,nw)+14, pulse=ui::reduced() ? 0 : 0.5f+0.5f*float(std::sin(t*4));
            gfx::rect(g,ix+w-nwW-12,iy+4,nwW+8,bh+8,ui::alpha(ui::A1,.25f*pulse),9);
            gfx::rect(g,ix+w-nwW-8,iy+8,nwW,bh,ui::A1,6);
            gfx::text(g,ui::F_TINY,nw,ix+w-nwW/2-8,iy+8+(bh-g.fonts[ui::F_TINY].lineH)/2,rgb(0xffffff),1);
          }
        }
        int titleFont=row.shorts ? ui::F_SMALL : ui::F_CARD, metaFont=row.shorts ? ui::F_TINY : ui::F_SMALL;
        float ty=y+artH+(row.shorts ? 16 : 14);
        for (const auto& line:gfx::wrap(g,titleFont,v.title,artW,2)) {
          if (ty+g.fonts[titleFont].lineH<=646) gfx::textBox(g,titleFont,line,x,ty,artW,focused ? ui::TEXT : rgb(0xe4e4e7));
          ty+=ui::large ? (row.shorts ? 34 : 31) : row.shorts ? 27 : 23;
        }
        std::string meta=v.channel+(v.views.empty() ? "" : "  \xC2\xB7  "+v.views);
        if (ty+3+g.fonts[metaFont].lineH<=646) gfx::textBox(g,metaFont,gfx::ellipsize(g,metaFont,meta,artW),x,ty+3,artW,ui::MUTED);
        }
      }
      if (cur.feed.loadingMore && !cur.feed.items.empty() && rowY>=clipTop && rowY+th<=646) {  // 6.7: tarjetas fantasma con brillo mientras llega más
        for (int c=0;c<cols;++c) {
          const float sx=ui::X0+c*(cw+gap);
          gfx::rect(g,sx,rowY,cw,th,ui::SURFACE2,12);
          gfx::rect(g,sx,rowY+th+16,cw*.85f,14,ui::SURFACE2,7);
          gfx::rect(g,sx,rowY+th+40,cw*.55f,12,ui::alpha(ui::SURFACE2,.7f),6);
          if (!ui::reduced()) {
            const float k=float(std::fmod(t*.8+c*.12,1.4)/1.4), bx=sx-120+(cw+240)*k;
            const float l=std::max(sx,bx), r=std::min(sx+cw,bx+120);
            if (r>l) gfx::hgrad(g,l,rowY,r-l,th,Color{1,1,1,0},Color{1,1,1,.07f},0);
          }
        }
      }
      if (grid.rows.empty()) {
        if (cur.feed.loading || cur.feed.loadingMore) { spinner(g, ui::X0 + (ui::W - ui::X0) / 2 - 32, 380, 22, t); gfx::text(g, ui::F_BODY, tr(K::LoadingVideos), ui::X0 + (ui::W - ui::X0) / 2 - 32, 420, ui::MUTED, 1); }
        else if (cur.feed.error != K::None) {
          float y=190;
          bool serverError=net::serverEnabled && (cur.feed.error==K::NoResponse || cur.feed.error==K::BadResponse);
          K errorTitle=serverError?K::ServerUnavailable:cur.feed.error, errorHelp=serverError?K::RetryServer:K::Refresh;
#ifndef __XSDK__
          capturedFeed=&cur.feed;capturedFeedTitle=errorTitle;capturedFeedHelp=errorHelp;capturedServerError=serverError;
#endif
          for(const auto& line:gfx::wrap(g,ui::F_H2,tr(errorTitle),ui::W-ui::X0-64,4)) {
            gfx::textBox(g,ui::F_H2,line,ui::X0,y,ui::W-ui::X0-64,ui::TEXT);y+=g.fonts[ui::F_H2].lineH+8;
          }
          const auto& errorDetail=serverError?serverAddress:cur.feed.errorDetail;
          if(!errorDetail.empty()){gfx::textBox(g,ui::F_BODY,errorDetail,ui::X0,y+16,ui::W-ui::X0-64,ui::MUTED);y+=48;}
          if(serverError)gfx::text(g,ui::F_BODY,tr(errorHelp),ui::X0,y+16,ui::MUTED);
          else hint(g,ui::X0,y+24,"X",XX,tr(errorHelp));
        } else if (cur.kind == "live") {
          float y = 190;
          for (const auto& line : gfx::wrap(g, ui::F_H2, tr(account.signedIn() ? K::HomeLiveNone : K::HomeLiveSignIn), ui::W - ui::X0 - 64, 3)) {
            gfx::textBox(g, ui::F_H2, line, ui::X0, y, ui::W - ui::X0 - 64, ui::MUTED); y += g.fonts[ui::F_H2].lineH + 8;
          }
        } else gfx::text(g, ui::F_BODY, tr(K::Empty), ui::X0, 190, ui::MUTED);
      }
      if (ui::large || ui::narrow) gfx::rect(g,96,648,ui::W-96,72,ui::BG);
      // topo fixo: o nome e as categorias (a grade passa por baixo)
      const float coverBase = strip ? stripBottom + 10 : 118, coverH = coverBase + (stripY + heroH + 10 - coverBase) * heroAnim;
      gfx::rect(g, 0, 0, ui::W, coverH, ui::BG, 0);
      gfx::vgrad(g, 0, coverH, ui::W, 36, ui::BG, ui::alpha(ui::BG, 0));
      if (strip && heroAnim < .5f) progressUI.drawHomeStrip(g, settings.lang, t, ui::X0, stripY, ui::W - ui::X0 - 64, zone == 2 && !railFocus ? stripSel : -1);
      if (heroAnim > .02f) {  // 6.7: portada
        const float ha = std::clamp(heroAnim * 1.4f - .4f, 0.f, 1.f), hx = ui::X0, hy = stripY, hw = ui::W - ui::X0 - 64, hh = heroH;
        const Color hbg = ui::mix(ui::SURFACE, ambient, .35f);
        gfx::shadow(g, hx, hy + 10, hw, hh, 18, 30, .5f * ha);
        gfx::rect(g, hx, hy, hw, hh, ui::alpha(hbg, ha), 18);
        const float aw = std::min(hw * .62f, hh * 2.4f), ax = hx + hw - aw, ah = hh, r = aw / ah;
        const float baseW = r > 16.f / 9 ? 1.f : r / (16.f / 9), baseH = r > 16.f / 9 ? (16.f / 9) / r : 1.f;
        // recorte com zoom lento (z<1 aproxima) e deslocamento; (b*) = região da textura
        auto kb = [&](const gfx::Tex& tex, float bu0, float bv0, float bu1, float bv1, float z, float px, float py, float alpha) {
          const float fw = baseW * z, fh = baseH * z;
          const float fu0 = std::clamp(.5f + px - fw / 2, 0.f, 1 - fw), fv0 = std::clamp(.5f + py - fh / 2, 0.f, 1 - fh);
          gfx::imagePartRound(g, tex, ax, hy, aw, ah, bu0 + (bu1 - bu0) * fu0, bv0 + (bv1 - bv0) * fv0, bu0 + (bu1 - bu0) * (fu0 + fw), bv0 + (bv1 - bv0) * (fv0 + fh), 18, {1, 1, 1, alpha * ha});
        };
        const float kt = float(now - heroSwapAt) / 1000.f, swap = ui::fxOff() ? 1.f : std::clamp(kt / .35f, 0.f, 1.f);
        const bool calm = ui::reduced();
        const float e = calm ? 0.f : .5f - .5f * std::cos(kt * .35f), z = 1 / (1 + .12f * e), pxk = calm ? 0.f : .04f * std::sin(kt * .23f);
        if (swap < 1 && !heroPrevId.empty()) if (const auto* sp = thumbs.get(thumbsWorker, heroPrevId, frame, heroDirect)) kb(sp->tex, 0, 0, 1, 1, 1, 0, 0, 1);
        if (const auto* st = thumbs.get(thumbsWorker, heroVid.id, frame, heroDirect)) kb(st->tex, 0, 0, 1, 1, z, pxk, 0, swap);
        // vista previa: escenas del video que van pasando con fundido y zoom propio
        int shots[3], nShots = 0;
        if (heroShots.id == heroVid.id) for (int i = 0; i < 3; ++i) if (heroShots.ok[i]) shots[nShots++] = i;
        const bool pvOn = homePreviewOn && homeFocusId == heroVid.id && (nShots > 0 || (homePrev.id == heroVid.id && homePrev.hasLevel && homePrev.dur > 0));
        float pvA = 0, pu = 0;
        if (pvOn) {
          pu = float(now - homeFocusAt - 1200) / 1000.f; pvA = std::clamp(pu / .5f, 0.f, 1.f);
          const float STEP = 1.6f; const int k = int(pu / STEP) % 12; const float sp = std::fmod(pu, STEP) / STEP;
          auto scene = [&](int kk, float s, float alpha) {
            if (nShots > 0) {  // quadros nítidos (sem as faixas pretas de cima e de baixo), alternando com a miniatura
              const float zz = 1 / (1 + .10f * s), px2 = (kk % 2 ? .03f : -.03f) * s, py2 = .02f * s;
              const int slot = kk % (nShots + 1);
              if (slot == nShots) { if (const auto* st2 = thumbs.get(thumbsWorker, heroVid.id, frame, heroDirect)) kb(st2->tex, 0, 0, 1, 1, zz, px2, py2, alpha); else return false; }
              else kb(heroShots.tex[shots[slot]], 0, .125f, 1, .875f, zz, px2, py2, alpha);
              return true;
            }
            int cell = 0; const auto* sh = homePrev.frame(homePrevWorker, homePrev.dur * (.05 + .9 * kk / 11.0), cell, now);
            if (!sh) return false;
            const auto& L = homePrev.level; const int c0 = cell % L.cols, r0 = cell / L.cols;
            kb(sh->tex, float(c0 * L.w) / homePrev.sheetW, float(r0 * L.h) / homePrev.sheetH, float((c0 + 1) * L.w) / homePrev.sheetW, float((r0 + 1) * L.h) / homePrev.sheetH,
               1 / (1 + .10f * s), (kk % 2 ? .03f : -.03f) * s, .02f * s, alpha);
            return true;
          };
          if (!scene(k, sp, pvA)) pvA = 0;
          else if (sp > .78f) scene((k + 1) % 12, 0, pvA * (sp - .78f) / .22f);
        }
        // degradês: da cor da portada sobre a esquerda da imagem, e escuro embaixo
        gfx::hgrad(g, ax - 1, hy, aw * .45f, hh, ui::alpha(hbg, ha), ui::alpha(hbg, 0), 0);
        gfx::vgrad(g, ax + aw * .2f, hy + hh * .6f, aw * .8f, hh * .4f, Color{0, 0, 0, 0}, Color{0, 0, 0, .4f * ha}, 0);
        if (heroVid.dur > 0) {
          const std::string d = fmtTime(heroVid.dur);
          const float dw = gfx::textWidth(g, ui::F_TINY, d) + 14, bh = std::max(22.f, g.fonts[ui::F_TINY].lineH + 6);
          gfx::rect(g, hx + hw - dw - 14, hy + hh - bh - 14, dw, bh, Color{0, 0, 0, .8f * ha}, 6);
          gfx::text(g, ui::F_TINY, d, hx + hw - dw / 2 - 14, hy + hh - bh - 14 + (bh - g.fonts[ui::F_TINY].lineH) / 2, ui::alpha(rgb(0xffffff), ha), 1);
        }
        if (pvA > 0) {  // selo e linha vermelha
          const std::string pv = tr(K::HomePreview);
          const float ph = std::max(24.f, g.fonts[ui::F_TINY].lineH + 8), pw = gfx::textWidth(g, ui::F_TINY, pv) + ph + 14, bx = hx + hw - pw - 14, by = hy + 14;
          gfx::rect(g, bx, by, pw, ph, Color{0, 0, 0, .7f * pvA * ha}, ph / 2);
          gfx::rect(g, bx + ph * .32f, by + ph * .35f, ph * .3f, ph * .3f, ui::alpha(rgb(0xef4444), (.55f + .45f * float(std::sin(t * 6))) * pvA * ha), ph * .15f);
          gfx::text(g, ui::F_TINY, pv, bx + ph * .8f, by + (ph - g.fonts[ui::F_TINY].lineH) / 2, ui::alpha(ui::TEXT, pvA * ha));
          gfx::rect(g, ax + 18, hy + hh - 4, (aw - 36) * std::fmod(pu / 19.2f, 1.f), 4, ui::alpha(rgb(0xef4444), pvA * ha), 2);
        }
        // textos à esquerda, centrados na vertical; sem espaço, some o botão e depois a linha de dados
        const float tx = hx + 28, tw = hw * .46f, ta = ha * (ui::fxOff() ? 1.f : .35f + .65f * swap), rise = (1 - swap) * 8;
        const int left = heroVid.dur > 0 && heroVid.pos > 0 ? int((heroVid.dur - heroVid.pos) / 60 + .5) : 0;
        const std::string tag = left >= 1 ? std::to_string(left) + " " + tr(K::HomeTimeLeft) : std::string(tr(K::HomeFeatured));
        const std::string meta = heroVid.channel + (heroVid.views.empty() ? "" : "  \xC2\xB7  " + heroVid.views);
        const float tagH = g.fonts[ui::F_TINY].lineH, tl = g.fonts[ui::F_H2].lineH, mh = g.fonts[ui::F_SMALL].lineH, bh = std::max(40.f, g.fonts[ui::F_SMALL].lineH + 16);
        auto lines = gfx::wrap(g, ui::F_H2, heroVid.title, tw, 2);
        float need = tagH + 8 + lines.size() * tl + 6 + mh + 14 + bh;
        bool btn = true, showMeta = true;
        if (need > hh - 28) { btn = false; need -= 14 + bh; }
        if (need > hh - 28 && lines.size() > 1) { lines.resize(1); lines[0] = gfx::ellipsize(g, ui::F_H2, lines[0] + "\xE2\x80\xA6", tw); need -= tl; }
        if (need > hh - 28) { showMeta = false; need -= 6 + mh; }
        float ty = hy + (hh - need) / 2 + rise;
        gfx::text(g, ui::F_TINY, tag, tx, ty, ui::alpha(left >= 1 ? ui::A1 : rgb(0xffd23f), ta)); ty += tagH + 8;
        for (const auto& l : lines) { gfx::textBox(g, ui::F_H2, l, tx, ty, tw, ui::alpha(ui::TEXT, ta)); ty += tl; }
        if (showMeta) { ty += 6; gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, meta, tw), tx, ty, ui::alpha(ui::MUTED, ta)); ty += mh; }
        if (btn) {
          ty += 14;
          const char* wl = tr(K::HomeWatchNow);
          const float gs = bh - 14, bw = gs + 10 + gfx::textWidth(g, ui::F_SMALL, wl) + 30;
          gfx::rect(g, tx, ty, bw, bh, ui::alpha(rgb(0xffffff), ta), bh / 2);
          gfx::rect(g, tx + 7, ty + 7, gs, gs, ui::alpha(XA, ta), gs / 2);
          gfx::text(g, ui::F_SMALL, "A", tx + 7 + gs / 2, ty + (bh - g.fonts[ui::F_SMALL].lineH) / 2, ui::alpha(rgb(0xffffff), ta), 1);
          gfx::text(g, ui::F_SMALL, wl, tx + gs + 18, ty + (bh - g.fonts[ui::F_SMALL].lineH) / 2, ui::alpha(ui::INK, ta));
        }
      }
      const float brandW = wordmark(g, ui::X0, 22, 1, ui::BG);
      {
        float hw = 24 + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::Refresh)) + 26 + 24 + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::Search)) + 26 + 24 + 8 + gfx::textWidth(g, ui::F_SMALL, tr(K::MoreOptions));
        float lx = ui::W - 88 - hw, pillRight = lx - 18;
        if (ui::narrow || ui::large) lx=ui::X0;
        float hintY=(ui::narrow || ui::large) ? 680 : 32;
        auto pill = [&](const std::string& label, Color color) {
          std::string txt = gfx::ellipsize(g, ui::F_SMALL, label, 218);
          float w = gfx::textWidth(g, ui::F_SMALL, txt) + 32;
          gfx::rect(g, pillRight - w, 30, w, 28, ui::alpha(color, 0.16f), 14);
          gfx::rect(g, pillRight - w + 10, 41, 6, 6, color, 3);
          gfx::text(g, ui::F_SMALL, txt, pillRight - w + 22, 34, ui::TEXT);
          pillRight -= w + 10;
        };
        // a contagem do timer entra na fileira de pílulas (sozinha à direita, cobria a legenda do X)
        if (sleep.active && !ui::narrow && !ui::large) {
          std::string value = sleep.end ? tr(K::SleepEnd) : fmtTime(std::ceil(sleepLeft));
          if (sleep.end && sleepLeft >= 0) value += " · " + fmtTime(std::ceil(sleepLeft));
          pill(std::string(tr(K::SleepTimer)) + " · " + value, ui::A1);
        }
        if (!castWho.empty() && !ui::narrow && !ui::large) pill(tr(K::PhonePrefix) + castWho, rgb(0x34c759));
        accountPhoto();
        {  // chip do Progresso ao lado do logo: nível, EXP animada, racha e posição da semana
          const float cx = ui::X0 + brandW + 18, right = (ui::narrow || ui::large) ? (account.signedIn() && !account.avatar.empty() ? ui::W - 90 : ui::W - 40) : pillRight - 6;
          if (introMode != 1) progressUI.drawChip(g, settings.lang, t, cx, 18, right - cx);
        }
        float hx3 = hint(g, lx, hintY, "X", XX, tr(K::Refresh));
        float hx4 = hint(g, hx3, hintY, "Y", XY, tr(K::Search));
        hint(g, hx4, hintY, "Menu", XG, tr(K::MoreOptions));
      }
      if (inResults) {
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, cur.feed.title, ui::W-ui::X0-220), ui::X0, 78, ui::TEXT);
        hint(g, ui::W - 64 - 120, 80, "B", XB, tr(K::Home));
      } else {
        // Chips: posições contínuas; a fileira rola suavemente e a cápsula desliza com mola.
        const int chipCount = std::min((int)cats.size(), 64);
        float chipPos[64], chipWidth[64], total = 0;
        for (int c = 0; c < chipCount; c++) { chipWidth[c] = gfx::textWidth(g, ui::F_BODY, cats[(size_t)c].title) + 34; chipPos[c] = total; total += chipWidth[c] + 10; }
        float view = ui::W - 64 - ui::X0, sel = cat < chipCount ? chipPos[cat] : 0, selW = cat < chipCount ? chipWidth[cat] : 0;
        float wantOff = std::clamp(chipOff, sel + selW - view, sel);  // mantém o selecionado inteiro na tela
        wantOff = std::clamp(wantOff, 0.f, std::max(0.f, total - 10 - view));
        chipOff += (wantOff - chipOff) * ui::ease(0.22f);
        bool chipsFocused = zone == 1 && !railFocus;
        float targetX = ui::X0 + sel - chipOff;
        if (chipX < 0) { chipX = targetX; chipW = selW; }
        for (chipAcc += ui::dt60; chipAcc >= 1; chipAcc -= 1) { chipV = (chipV + (targetX - chipX) * 0.24f) * 0.6f; chipX += chipV; }
        if (ui::fxOff()) { chipX = targetX; chipV = 0; }
        if (std::abs(targetX - chipX) < 0.05f && std::abs(chipV) < 0.05f) { chipX = targetX; chipV = 0; }
        chipW += (selW - chipW) * ui::ease(0.3f);
        float press = std::clamp((now - ui::cardPressAt) / 260.f, 0.f, 1.f), pulse = chipsFocused && press < 1 ? std::sin(3.1415926f * press) : 0.f;
        auto edgeFade = [&](float x, float w) {  // some aos poucos nas bordas da fileira
          float left = std::clamp((x + w - ui::X0 + 10) / 40, 0.f, 1.f), right = std::clamp((ui::W - 64 + 10 - x) / 40, 0.f, 1.f);
          return std::min(left, right);
        };
        // 1) fundos translúcidos
        for (int c = 0; c < chipCount; c++) {
          float x = ui::X0 + chipPos[c] - chipOff, w = chipWidth[c], a = edgeFade(x, w);
          if (a <= 0) continue;
          chipHot[c] += ((chipsFocused && c == cat ? 1.f : 0.f) - chipHot[c]) * ui::ease(0.25f);
          float grow = 2 * chipHot[c];
          gfx::rect(g, x - grow, 76 - grow, w + 2 * grow, 40 + 2 * grow, ui::alpha(rgb(0xffffff), 0.09f * a), 20 + grow);
        }
        // 2) cápsula deslizante: estica com a velocidade, borda RGB com foco, afunda ao apertar
        {
          float stretch = std::min(std::abs(chipV) * 1.2f, 26.f), grow = chipsFocused ? 2 : 0;
          float px = chipX - stretch * 0.5f - grow + pulse * 3, pw = chipW + stretch + 2 * grow - pulse * 6;
          float py = 76 - grow + pulse * 2, ph = 40 + 2 * grow - pulse * 4, a = edgeFade(px, pw);
          if (chipsFocused) {
            gfx::shadow(g, px, py + 5, pw, ph, 20, 14, 0.5f * a);
            if (ui::rgbSelector) rgbRing(g, px, py, pw, ph, ph / 2 - 4, a, 9999);
          }
          gfx::rect(g, px, py, pw, ph, ui::alpha(rgb(0xffffff), (chipsFocused ? 1.f : 0.9f) * a), ph / 2);
        }
        // 3) textos: escurecem conforme a cápsula passa por cima
        int last = -1;
        for (int c = 0; c < chipCount; c++) {
          float x = ui::X0 + chipPos[c] - chipOff, w = chipWidth[c], a = edgeFade(x, w);
          if (a <= 0) continue;
          float ov = std::max(0.f, std::min(x + w, chipX + chipW) - std::max(x, chipX)) / w;
          float lift = 1.5f * chipHot[c] + (c == cat ? pulse * 2 : 0);
          gfx::text(g, ui::F_BODY, cats[(size_t)c].title, x + w / 2, 85 - lift + (c == cat ? pulse * 2 : 0), ui::alpha(ui::mix(ui::TEXT, ui::INK, std::clamp(ov, 0.f, 1.f)), a), 1);
          if (cats[(size_t)c].feed.loading && cats[(size_t)c].feed.items.empty())  // carregando: três pontos que pulsam
            for (int d = 0; d < 3; d++) {
              float k = 0.5f + 0.5f * float(std::sin(t * 8 - d * 0.9));
              gfx::rect(g, x + w - 22 + d * 6, 83 - k * 2, 4, 4, ui::alpha(ui::A1, (0.4f + 0.6f * k) * a), 2);
            }
          if (x + w <= ui::W - 64 + 1) last = c;
        }
        if (chipOff > 1) gfx::text(g, ui::F_SMALL, tr(K::BtnHorizontal), ui::X0 - 34, 88, ui::FAINT);
        if (last + 1 < chipCount) gfx::triangle(g, ui::W - 36, 89, ui::W - 29, 96, ui::W - 36, 103, ui::MUTED);
      }
    } else if (screen == SEARCH) {
      searchUI.draw(g,query,keys,settings.lang,searchMusic,railFocus,t);
      // 6.4: o QR do celular foi para o menu Teléfono; aqui fica só uma pista de onde encontrá-lo.
      if (!searchUI.filterOpen && !phoneSearch.url().empty()) {
        const std::string tip = tr(K::PhoneSearchMoved);
        // 4:3: el teclado ocupa todo el ancho; la pista va en la fila del título, entre "Buscar" y los filtros
        const float titleEnd = ui::X0 + gfx::textWidth(g, ui::F_BIG, tr(K::Search)) + 28, filtersX = ui::W - 270;
        const float lh = g.fonts[ui::F_SMALL].lineH;
        const float tw = ui::narrow ? std::max(160.f, std::min(gfx::textWidth(g, ui::F_SMALL, castWho.empty() ? tip : tr(K::PhoneSearchLinked)) + 64, filtersX - titleEnd)) : std::min(652.f, gfx::textWidth(g, ui::F_SMALL, castWho.empty() ? tip : tr(K::PhoneSearchLinked)) + 64);
        const float px = ui::narrow ? titleEnd : ui::X0;
        const auto lines = gfx::wrap(g, ui::F_SMALL, tip, tw - 60, ui::narrow ? 2 : 1);
        const float py = ui::narrow ? std::max(14.f, 40 + g.fonts[ui::F_BIG].lineH / 2 - std::max(44.f, lines.size() * lh + 18) / 2) : 540.f;
        const float th = std::max(44.f, lines.size() * lh + 18);
        // 7.1.6: llamativa: borde de color que gira, brillo que respira y el teléfono que se mece; verde si ya está conectado
        const bool linked = !castWho.empty(); const float ft = float(t), calm = ui::reduced() ? 0.f : 1.f;
        const Color c1 = linked ? rgb(0x34c759) : ui::A1, c2 = linked ? rgb(0x14b8a6) : rgb(0x7c3aed);
        const float sw = 0.5f + 0.5f * std::sin(ft * 2.2f) * calm, breath = 0.5f + 0.5f * std::sin(ft * 3.f) * calm;
        gfx::rect(g, px - 6, py - 6, tw + 12, th + 12, ui::alpha(c1, 0.10f + 0.10f * breath), 20, 10);
        gfx::hgrad(g, px - 2, py - 2, tw + 4, th + 4, ui::mix(c1, c2, sw), ui::mix(c2, c1, sw), 16);
        gfx::rect(g, px, py, tw, th, rgb(0x17171c), 14);
        const float bx = px + 10, by = py + th / 2 - 13, bob = std::sin(ft * 4.f) * 2.f * calm, tilt = std::sin(ft * 4.f + 1.f) * 1.5f * calm;
        if (calm > 0) { const float w = std::fmod(ft, 1.8f) / 1.8f; progui::circle(g, bx + 13, by + 13, 13 + 12 * w, ui::alpha(c1, .35f * (1 - w)), 3); }
        gfx::rect(g, bx + tilt, by + bob, 26, 26, ui::alpha(c1, .45f), 8);
        icon(g, 2, px + 23 + tilt, py + th / 2 + bob, rgb(0xffffff), ui::mix(ui::SURFACE, c1, .45f));
        const std::string tip2 = linked ? tr(K::PhoneSearchLinked) : tip;
        const auto lines2 = gfx::wrap(g, ui::F_SMALL, tip2, tw - 60, ui::narrow ? 2 : 1);
        float ly = py + (th - lines2.size() * lh) / 2;
        for (const auto& line : lines2) { gfx::textBox(g, ui::F_SMALL, line, px + 48, ly, tw - 60, linked ? rgb(0x86efac) : ui::TEXT); ly += lh; }
      }
    }

    if (screen == SETTINGS && sponsorUI.open) { glow(); sponsorUI.drawSettings(g,settings.sponsorBlock,settings.sponsorCategories,settings.lang); }
    if (screen == SETTINGS && !speakerPicker.open && !sponsorUI.open) {
      glow();
      // Configurações agrupadas: abas LB/RB (0), categorias + detalhe (1) ou mosaico de cartões (2). Tudo com mola,
      // entrada em cascata, pulso ao apertar A e ícones animados; com Animações desligadas tudo vai direto ao destino.
      const K labels[] = {K::YouTubeAccount,K::VideosPerRow,K::DefaultQuality,K::Sound,K::SpeakerSync,K::Language,K::SleepTimer,K::SettingShowShorts,K::SettingErrorReports,K::DisplayOutput,K::AudioPreference,K::LargeText,K::VideoFit,K::SearchSpeakers,K::Updates,K::SponsorBlock,K::ClearLocalHistory,K::ClearLocalLater,K::SettingUiSounds,K::SettingSelector,K::SettingPlayerBar,K::SettingAnimations,K::SettingCache,K::SettingMonitor,K::SettingSurround,K::SettingUltra,K::SettingIntro,K::SettingAndroidColor,K::SettingLayout,K::SettingFps,K::SettingVolume,K::SettingSaver,K::SettingClock,K::SettingLinkXbox,K::SettingSeekPreview,K::SettingMostWatched,K::SettingHintStyle,K::SettingRecap,K::SettingMusicLevel,K::SettingMusicFade,K::SettingMusicVisual,K::SettingMusicSync,K::SettingMusicButtons,K::SettingVisBars,K::SettingVisAura,K::SettingVisPulse,K::SettingVisEq,K::SettingMenuIcons,K::SettingMusicMini,K::SettingSurroundLevel,K::SettingSpeakerTest,K::SettingSpkCenter,K::SettingSpkRear,K::SettingSpkSub,K::SettingProgress,K::SettingKeyboard,K::SettingReport,K::SettingDetailed,K::SettingVibration,K::SettingVibrationScope,K::SettingNoticeSound};
      static const K groupNames[SET_GROUPS] = {K::GroupAccount,K::GroupPlayback,K::GroupSound,K::GroupHome,K::GroupLook,K::GroupDisplay,K::GroupStorage,K::GroupYtMusic};
      static const Color groupColors[SET_GROUPS] = {rgb(0x3b82f6),rgb(0xef4444),rgb(0xf59e0b),rgb(0x22c55e),rgb(0xa855f7),rgb(0x06b6d4),rgb(0x64748b),rgb(0xff2d55)};
      const int layout = std::clamp(settings.settingsLayout, 0, 2);
      const bool listActive = layout == 0 || setInside;
      const Color gc = groupColors[std::clamp(setGroup, 0, SET_GROUPS - 1)];
      auto approach=[](float& v, float target, float k) { v+=(target-v)*ui::ease(k); if (std::abs(target-v)<.002f) v=target; };
      // Mola com leve passada do alvo (como a cápsula da barra lateral), em passos de 60 Hz.
      struct Spring { float x = -1e6f, v = 0; };
      auto spring=[](Spring& s, float target, float k = .2f, float damp = .62f) {
        if (s.x < -1e5f || ui::fxOff()) { s.x = target; s.v = 0; return; }
        for (float left = ui::dt60; left > 0; left -= 1) {
          float h = std::min(left, 1.f);
          s.v = (s.v + (target - s.x) * k * h) * std::pow(damp, h); s.x += s.v * h;
        }
        if (std::abs(target - s.x) < .05f && std::abs(s.v) < .05f) { s.x = target; s.v = 0; }
      };
      auto easeOut=[](float u) { u = std::clamp(u, 0.f, 1.f); return 1 - (1 - u) * (1 - u) * (1 - u); };
      auto since=[&](uint64_t at, float delayMs, float lenMs) { return ui::fxOff() ? 1.f : easeOut((float(now - at) - delayMs) / lenMs); };
      // Pulso ao apertar A (ou mudar um valor): 1 -> 0 em 260 ms.
      float press = ui::fxOff() ? 0.f : std::clamp(1 - float(now - setPressAt) / 260.f, 0.f, 1.f); press = press * press;
      auto valueOf=[&](int i) -> std::string {
        std::string value;
        if (i==49) { static const K n[3] = {K::SurroundLevelClassic, K::SurroundLevelNormal, K::SurroundLevelIntense}; return std::string(tr(n[std::clamp(settings.surroundLevel, 0, 2)])); }
        if (i==50) return std::string(tr(spkTest.on ? K::SpeakerTestStop : K::SpeakerTestStart));
        if (i>=51 && i<=53) { const int db = i==51 ? settings.spkCenter : i==52 ? settings.spkRear : settings.spkSub; return (db > 0 ? "+" : "") + std::to_string(db) + " dB"; }
        if (i==28) { const K names[]={K::LayoutTabs,K::LayoutCategories,K::LayoutTiles}; return tr(names[std::clamp(settings.settingsLayout,0,2)]); }
        if (i==30) return std::to_string(settings.volume) + " %";
        if (i==32) return std::string(tr(settings.clock12 ? K::Clock12 : K::Clock24));
        if (i==33) return std::string(tr(!progress.active ? K::LinkXboxSignIn : progress.linked ? K::LinkXboxOn : K::LinkXboxOff));
        if (i==34) return std::string(tr(settings.seekPreview ? K::SettingOn : K::SettingOff));
        if (i==60) { const K names[]={K::SettingOff,K::SoundCrystal,K::SoundBubble,K::SoundArcade}; return std::string(tr(names[std::clamp(settings.noticeSound,0,3)])); }
        if (i==59) return std::string(tr(settings.vibrationScope==haptics::SPECIAL ? K::VibrateSpecial : settings.vibrationScope==haptics::THUMBS ? K::VibrateThumbs : settings.vibrationScope==haptics::MUSIC ? K::VibrateMusic : K::VibrateMenus));
        if (i==58) { const K names[]={K::SettingOff,K::VibrationSoft,K::VibrationMedium,K::VibrationStrong,K::VibrationUltra}; return std::string(tr(names[std::clamp(settings.vibration,0,4)])); }
        if (i==57) return std::string(tr(settings.detailedReports ? K::SettingOn : K::SettingOff));
        if (i==56) return std::string(tr(K::Open));
        if (i==55) return settings.pcKeyboard ? std::string(tr(K::KeyboardPc)) : std::string("ABC");
        if (i==54) return std::string(tr(settings.progressOn ? K::SettingOn : K::SettingOff));
        if (i==35) return std::string(tr(settings.mostWatched ? K::SettingOn : K::SettingOff));
        if (i==37) return std::to_string(recapYear());
        if (i==38) return std::string(tr(settings.musicLevel ? K::SettingOn : K::SettingOff));
        if (i==39) return settings.musicFade ? std::to_string(settings.musicFade) + " s" : std::string(tr(K::SettingOff));
        if (i==40) return std::string(tr(settings.musicVisual ? K::SettingOn : K::SettingOff));
        if (i==41) return std::string(tr(settings.musicSync ? K::SettingOn : K::SettingOff));
        if (i>=43 && i<=46) { const bool on = i==43 ? settings.visBars : i==44 ? settings.visAura : i==45 ? settings.visPulse : settings.visEq; return std::string(tr(!settings.musicVisual ? K::SettingOff : on ? K::SettingOn : K::SettingOff)); }
        if (i==48) { static const K n[4] = {K::MusicMiniOff, K::MusicMiniCard, K::MusicMiniDisc, K::MusicMiniIsland}; return std::string(tr(n[std::clamp(settings.musicMini, 0, 3)])); }
        if (i==47) { static const K n[RAIL_ICON_STYLES] = {K::MenuIconsClassic, K::MenuIconsMedia, K::MenuIconsGamer, K::MenuIconsTiles}; return std::string(tr(n[std::clamp(settings.menuIcons, 0, RAIL_ICON_STYLES - 1)])); }
        if (i==42) return std::string(tr(settings.musicButtons == 0 ? K::MusicButtonsClassic : settings.musicButtons == 1 ? K::MusicButtonsA : K::MusicButtonsB));
        if (i==36) { static const K names[HINTS_STYLES] = {K::HintStyleClassic, K::HintStyleMini, K::HintStylePointer, K::HintStyleAnimated}; return std::string(tr(names[std::clamp(settings.hintStyle, 0, HINTS_STYLES - 1)])); }
        if (i==31) return settings.saver ? std::to_string(settings.saver) + " " + tr(K::SaverMinutes) : std::string(tr(K::SettingOff));
        if (i==29) return std::to_string(settings.fps) + (settings.fps == 75 ? " fps · beta" : " fps");
        if (i==0) value=accountFailed ? tr(K::AccountUnavailable) : !accountKnown && accountBusy ? tr(K::Loading) : account.signedIn() ? tr(K::SignedInAs)+account.name : account.state==Account::PENDING ? tr(K::Pending) : tr(K::SignInAction);
        else if (i==1) value=tr(ui::columns(settings.cols)==2 ? K::Two : ui::columns(settings.cols)==3 ? K::Three : K::Four);
        else if (i==2) value=tr(videoModeLabel(settings.videoMode));
        else if (i==3) value=nestAvailable && nestOut ? nestName : tr(K::TV);
        else if (i==4) value=(nestOffsetMs>0 ? "+" : "")+std::to_string(nestOffsetMs)+tr(K::Milliseconds);
        else if (i==5) value=tr(settings.lang==i18n::Lang::AR ? K::Arabic : settings.lang==i18n::Lang::ES ? K::Spanish : settings.lang==i18n::Lang::PT ? K::Portuguese : K::English);
        else if (i==6) value=sleepLabel(sleepChoice);
        else if (i==7) value=tr(settings.hideShorts ? K::SettingShortsHide : K::SettingShortsRow);
        else if (i==8) value=tr(settings.errorReports ? K::SettingOn : K::SettingOff);
        else if (i==9) value=std::to_string(g.extent.width)+"×"+std::to_string(g.extent.height);
        else if (i==10) value=tr(settings.originalAudio ? K::AudioAlwaysOriginal : K::AudioInterface);
        else if (i==11) { const K sizes[]={K::TextNormal,K::TextLarge,K::TextLarger}; value=tr(sizes[std::clamp(std::max(settings.textSize, g.extent.height<=576 ? 1 : 0),0,2)]); }
        else if (i==13) value=tr(K::Open);
        else if (i==14) value=updateUI.settingsValue(settings.lang);
        else if(i==21){const K names[]={K::AnimationsFull,K::AnimationsAuto,K::AnimationsReduced,K::AnimationsOff};value=tr(names[std::clamp(settings.animations,0,3)]);}
        else if(i==22){static uint64_t cacheAt=0; static std::string cacheValue;
          if(now>=cacheAt){char b[48];std::snprintf(b,sizeof b,"%lld / %lld MB",(diskcache::thumbs.used()+diskcache::media.used())>>20,(thumbsCacheBytes+mediaCacheBytes)>>20);cacheValue=b;cacheAt=now+1000;}
          value=cacheValue;}
        else if(i==23)value=tr(settings.monitor==3 ? K::MonitorMini : settings.monitor==2 ? K::MonitorFull : settings.monitor==1 ? K::MonitorCompact : K::SettingOff);
        else if(i==24){const K names[]={K::SurroundStereo,K::SurroundWide,K::Surround3D,K::Surround51};value=tr(names[std::clamp(settings.surround,0,3)]);}
        else if(i==25){const K names[]={K::UltraRainbow,K::UltraRed,K::UltraType,K::UltraGold,K::UltraXbox,K::UltraWave,K::UltraGlitch};value=tr(names[std::clamp(settings.ultraStyle,0,ULTRA_COUNT-1)]);}
        else if(i==26){const K names[]={K::IntroOff,K::IntroParticles,K::IntroRings,K::IntroWarp,K::IntroSweep,K::IntroOrb,K::IntroTv,K::IntroBounce,K::IntroFireworks,K::IntroRandom};value=tr(names[std::clamp(settings.intro,0,intro::CHOICES-1)]);}
        else if(i==27){const K names[]={K::ColorPink,K::ColorRed,K::ColorBlue,K::ColorPurple,K::ColorRgb};value=tr(names[std::clamp(settings.androidColor,0,4)]);}
        else if(i==20){const K names[]={K::BarClassic,K::BarAndroid,K::BarGlass,K::BarMinimal,K::BarX360,K::BarNeon};value=tr(names[std::clamp(settings.playerBar,0,5)]);}
        else if(i==19)value=tr(settings.rgbSelector ? K::SelectorRgb : K::SelectorClassic);
        else if(i==18)value=tr(settings.uiSounds==0 ? K::SettingOff : settings.uiSounds==2 ? K::SoundBubble : K::SoundClassic);
        else if(i>=16)value=i18n::localCount(settings.lang,i==16?localUI.library.history.size():localUI.library.later.size(),i==16);
        else if (i==15) value=tr(sponsorblock::modeLabel(settings.sponsorBlock));
        else value=tr(settings.videoFill ? K::VideoFitFill : K::VideoFitLetterbox);
        return value;
      };
      // Ícone de cada grupo (24x24 centrado). Os da barra Android trazem as microanimações (ondas, estrelas, ponteiro).
      auto groupIcon=[&](int gi, float cx, float cy, float s, Color c, bool focused) {
        float k = s / 24;
        switch (gi) {
          case 0: androidIcon(g, 9, cx, cy, s, c, focused, t, false, -1); break;
          case 1: {  // play que "respira" com foco
            float b = focused && !ui::reduced() ? 1 + .08f * std::sin(float(t) * 5) : 1;
            gfx::triangle(g, cx - 6 * k * b, cy - 8 * k * b, cx - 6 * k * b, cy + 8 * k * b, cx + 8.5f * k * b, cy, c); break;
          }
          case 2: androidIcon(g, 2, cx, cy, s, c, focused, t, false, -1); break;
          case 3: {  // casinha com a porta
            float hop = focused && !ui::reduced() ? std::max(0.f, std::sin(float(t) * 4)) * 2 * k : 0;
            gfx::triangle(g, cx - 10 * k, cy - 1 * k - hop, cx + 10 * k, cy - 1 * k - hop, cx, cy - 10 * k - hop, c);
            gfx::rect(g, cx - 7 * k, cy - 2 * k - hop, 14 * k, 11 * k, c, 2 * k);
            gfx::rect(g, cx - 2 * k, cy + 3 * k - hop, 4 * k, 6 * k, ui::alpha(ui::BG, .75f), 1 * k); break;
          }
          case 4: androidIcon(g, 3, cx, cy, s, c, focused, t, false, -1); break;
          case 5: androidIcon(g, 7, cx, cy, s, c, focused, t, false, -1); break;
          case 7: {  // YT Music: círculo con una nota que salta
            float hop = focused && !ui::reduced() ? std::max(0.f, std::sin(float(t) * 5)) * 1.8f * k : 0;
            gfx::rect(g, cx - 10 * k, cy - 10 * k, 20 * k, 20 * k, c, 10 * k);
            gfx::rect(g, cx - 4.5f * k, cy + 1 * k - hop, 6 * k, 5 * k, ui::alpha(ui::BG, .9f), 3 * k);
            gfx::rect(g, cx + .5f * k, cy - 6 * k - hop, 2 * k, 10 * k, ui::alpha(ui::BG, .9f), 1 * k);
            gfx::rect(g, cx + .5f * k, cy - 6 * k - hop, 5 * k, 2.2f * k, ui::alpha(ui::BG, .9f), 1 * k);
            break;
          }
          default: for (int j = 0; j < 3; ++j) {  // discos empilhados que "pulam" um de cada vez
            float lift = focused && !ui::reduced() ? std::max(0.f, std::sin(float(t) * 4 - j * .9f)) * 1.6f * k : 0;
            gfx::rect(g, cx - 9 * k, cy - 9 * k + j * 6.5f * k - lift, 18 * k, 5 * k, c, 2.5f * k);
          }
        }
      };
      auto summary=[&](int gi) {
        std::string s; int n = 0;
        for (int i : settingsGroupRows(gi)) { if (i == 13 || n >= 3) continue; if (!s.empty()) s += "  ·  "; s += valueOf(i); n++; }
        return s;
      };
      auto rowLabels=[&](int gi) {
        std::string s;
        for (int i : settingsGroupRows(gi)) { if (!s.empty()) s += ", "; s += tr(labels[i]); }
        return s;
      };
      const float PW = ui::narrow ? 340.f : ui::large ? 420.f : 440.f, PX = ui::W - 64 - PW;
      float listX = ui::X0, listY = 136, listW = PX - 24 - ui::X0;
      bool drawRows = true;
      static float catOpen = 1;
      approach(catOpen, layout == 1 && setInside ? 0.f : 1.f, .2f);

      if (layout == 0) {
        // ---- Abas LB/RB: a cápsula branca desliza (e estica) até o grupo; as filas entram vindas do lado da troca.
        gfx::textBox(g, ui::F_BIG, tr(K::Settings), ui::X0, 32, ui::W-ui::X0-64, ui::TEXT);
        static Spring tabX, tabW;
        float by = ui::large ? 80 : 84, bh = ui::large ? 40 : 34;
        bool icons = !ui::large && !ui::narrow;
        float xs[SET_GROUPS], ws[SET_GROUPS], lbw = 0, total = 0;
        for (int pass = 0; pass < 2; ++pass) {
          total = 0;
          for (int gi = 0; gi < SET_GROUPS; ++gi) total += gfx::textWidth(g, ui::F_CHAN, tr(groupNames[gi])) + 28 + (icons ? 24 : 0) + 6;
          if (total + 120 < ui::W - 64 - ui::X0 || !icons) break;
          icons = false;
        }
        float bx = ui::X0;
        lbw = buttonGlyph(g, bx, by + (bh - 24) / 2, "LB", XG); bx += lbw + 10;
        for (int gi = 0; gi < SET_GROUPS; ++gi) { xs[gi] = bx; ws[gi] = gfx::textWidth(g, ui::F_CHAN, tr(groupNames[gi])) + 28 + (icons ? 24 : 0); bx += ws[gi] + 6; }
        buttonGlyph(g, bx + 4, by + (bh - 24) / 2, "RB", XG);
        spring(tabX, xs[setGroup], .22f, .6f); spring(tabW, ws[setGroup], .22f, .6f);
        float stretch = std::min(std::abs(tabX.v) * 1.2f, 30.f);  // a cápsula estica enquanto corre
        gfx::rect(g, tabX.x - 6, by - 6, tabW.x + stretch + 12, bh + 12, ui::alpha(gc, .25f), (bh + 12) / 2, 10);
        gfx::rect(g, tabX.x - (tabX.v < 0 ? stretch : 0), by, tabW.x + stretch, bh, rgb(0xffffff), bh / 2);
        for (int gi = 0; gi < SET_GROUPS; ++gi) {
          float cover = std::clamp(1 - std::abs(tabX.x - xs[gi]) / std::max(ws[gi], 1.f), 0.f, 1.f);
          Color c = ui::mix(ui::MUTED, ui::INK, cover);
          float tx = xs[gi] + 14;
          if (icons) { groupIcon(gi, tx + 8, by + bh / 2, 16, ui::mix(ui::MUTED, groupColors[gi], .35f + .65f * cover), gi == setGroup); tx += 24; }
          gfx::text(g, ui::F_CHAN, tr(groupNames[gi]), tx, by + (bh - g.fonts[ui::F_CHAN].size) / 2 - 2, c);
        }
        listY = by + bh + 18;
      } else if (layout == 1) {
        // ---- Categorias: coluna de grupos com resumo; ao entrar ela encolhe para só os ícones e o detalhe desliza.
        float tw = gfx::text(g, ui::F_BIG, tr(K::Settings), ui::X0, 32, ui::TEXT);
        float crumb = since(setEnterAt, 0, 260) * (setInside ? 1 : 0);
        if (setInside) {
          gfx::text(g, ui::F_BIG, ">", ui::X0 + tw + 12, 32, ui::alpha(ui::FAINT, crumb));
          gfx::text(g, ui::F_BIG, tr(groupNames[setGroup]), ui::X0 + tw + 40 + (1 - crumb) * 30, 32, ui::alpha(gc, crumb));
        }
        if (!ui::large) gfx::textBox(g, ui::F_BODY, tr(K::SettingsIntro), ui::X0, 89, ui::W-ui::X0-64, ui::MUTED);
        float cardStep = ui::large ? 68 : 66, cardH = cardStep - 8, colW = 72 + (380 - 72) * catOpen, cy0 = 120;
        static Spring catY;
        spring(catY, cy0 + setGroup * cardStep, .2f, .6f);
        for (int gi = 0; gi < SET_GROUPS; ++gi) {
          float e = since(setEnterAt, gi * 30.f, 260), y = cy0 + gi * cardStep + (1 - e) * 16;
          bool sel = gi == setGroup;
          Color c = groupColors[gi];
          gfx::rect(g, ui::X0, y, colW, cardH, ui::alpha(sel ? ui::SURFACE2 : ui::SURFACE, e), 16);
          if (sel && setInside) gfx::rect(g, ui::X0, y + 10, 4, cardH - 20, ui::alpha(c, e), 2);
          float ib = 36 * (1 + (sel ? .08f * press : 0));
          gfx::rect(g, ui::X0 + 14 + (36 - ib) / 2, y + (cardH - ib) / 2, ib, ib, ui::alpha(c, (sel ? .30f : .16f) * e), 11);
          groupIcon(gi, ui::X0 + 32, y + cardH / 2, 22, ui::alpha(c, e), sel);
          if (catOpen > .05f) {
            float a = e * std::clamp((catOpen - .3f) / .7f, 0.f, 1.f), tw2 = colW - 62 - 44;
            if (tw2 > 40) {
              gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, tr(groupNames[gi]), tw2), ui::X0 + 62, y + 8, ui::alpha(ui::TEXT, a));
              if (!ui::large) gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, summary(gi), tw2), ui::X0 + 62, y + 33, ui::alpha(ui::MUTED, a));
              gfx::text(g, ui::F_SMALL, (std::to_string(settingsGroupRows(gi).size()) + "  >").c_str(), ui::X0 + colW - 16, y + cardH / 2 - 9, ui::alpha(ui::FAINT, a), 2);
            }
          }
        }
        // Aro de foco com mola por cima (só enquanto se escolhe o grupo).
        float ringA = setInside ? 0.f : 1.f;
        if (ringA > 0) {
          float sq = press * 4;
          gfx::rectHollow(g, ui::X0 - 3 + sq, catY.x - 3 + sq, colW + 6 - sq * 2, cardH + 6 - sq * 2, ui::A1, 19, 1,
                          ui::X0 + sq, catY.x + sq, ui::X0 + colW - sq, catY.x + cardH - sq);
        }
        listY = 120;
        float outer = ui::X0 + 380 + 24;
        listX = outer + (ui::X0 + 72 + 20 - outer) * (1 - catOpen);
        float wOut = ui::W - 64 - listX, wIn = PX - 24 - listX;
        listW = wOut + (wIn - wOut) * (1 - catOpen);
      } else if (!setInside) {
        // ---- Mosaico: cartões grandes que crescem com o foco, brilho que atravessa e "afunda" ao apertar A.
        drawRows = false;
        gfx::textBox(g, ui::F_BIG, tr(K::Settings), ui::X0, 32, ui::W-ui::X0-64, ui::TEXT);
        gfx::textBox(g, ui::F_BODY, tr(K::SettingsPick), ui::X0, 89, ui::W-ui::X0-64, ui::MUTED);
        static float tileHot[SET_GROUPS] = {};
        float gap = 16, gw = ui::W - 64 - ui::X0, tw = (gw - 3 * gap) / 4, th = ui::large ? 196 : 200, gy0 = 130;
        int order[SET_GROUPS]; for (int i = 0; i < SET_GROUPS; ++i) order[i] = i;
        std::swap(order[std::clamp(setGroup,0,SET_GROUPS-1)], order[SET_GROUPS - 1]);  // o cartão em foco por cima
        for (int oi = 0; oi < SET_GROUPS; ++oi) {
          int gi = order[oi];
          approach(tileHot[gi], gi == setGroup ? 1.f : 0.f, .2f);
          int col = gi < 4 ? gi : gi - 4, row = gi < 4 ? 0 : 1;
          float w = tw, x0 = ui::X0 + col * (tw + gap), y0 = gy0 + row * (th + gap);
          float e = since(setEnterAt, gi * 45.f, 340), hot = tileHot[gi];
          float sc = (.86f + .14f * e) * (1 + .055f * hot - (gi == setGroup ? .05f * press : 0));
          float W2 = w * sc, H2 = th * sc, x = x0 + (w - W2) / 2, y = y0 + (th - H2) / 2 + (1 - e) * 24;
          Color c = groupColors[gi];
          if (hot > .02f) {
            gfx::shadow(g, x, y + 10, W2, H2, 22, 30, .55f * hot * e);
            gfx::rect(g, x - 4, y - 4, W2 + 8, H2 + 8, ui::alpha(rgb(0xffffff), hot * e), 24);
          }
          float lit = .55f + .45f * hot;
          gfx::rectGrad(g, x, y, W2, H2, ui::alpha(ui::mix(ui::BG, c, .95f * lit), e), ui::alpha(ui::mix(ui::BG, c, .70f * lit), e),
                        ui::alpha(ui::mix(ui::BG, c, .30f * lit), e), ui::alpha(ui::mix(ui::BG, c, .55f * lit), e), 20);
          if (hot > .5f && !ui::reduced()) {  // brilho diagonal que atravessa o cartão em foco a cada 2,4 s
            float ph = std::fmod(float(t), 2.4f) / 1.1f;
            if (ph < 1) {
              float sx = x - 120 + (W2 + 240) * ph;
              float lo = std::max(x, sx - 60), hi = std::min(x + W2, sx + 60);
              if (hi > lo) gfx::hgrad(g, lo, y, (hi - lo) / 2, H2, ui::alpha(rgb(0xffffff), 0), ui::alpha(rgb(0xffffff), .14f * hot), 0),
                           gfx::hgrad(g, lo + (hi - lo) / 2, y, (hi - lo) / 2, H2, ui::alpha(rgb(0xffffff), .14f * hot), ui::alpha(rgb(0xffffff), 0), 0);
            }
          }
          float isz = 40 * sc * (1 + .12f * hot * (ui::reduced() ? 0 : .5f + .5f * std::sin(float(t) * 3)));
          groupIcon(gi, x + 22 + 20 * sc, y + 22 + 20 * sc, isz, ui::alpha(rgb(0xffffff), e), gi == setGroup);
          std::string cnt = std::to_string(settingsGroupRows(gi).size());
          gfx::rect(g, x + W2 - 50, y + 16, 34, 24, ui::alpha(rgb(0x000000), .35f * e), 12);
          gfx::text(g, ui::F_SMALL, cnt, x + W2 - 33, y + 18, ui::alpha(rgb(0xffffff), e), 1);
          gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(groupNames[gi]), W2 - 40), x + 20, y + H2 - 74, ui::alpha(rgb(0xffffff), e));
          gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, summary(gi), W2 - 40), x + 20, y + H2 - 36, ui::alpha(rgb(0xffffff), .8f * e));
        }
      } else {
        // ---- Página do grupo no mosaico: faixa na cor do grupo que desce e o título que entra deslizando.
        float e = since(setEnterAt, 0, 320);
        gfx::vgrad(g, 0, 0, ui::W, 150 * (.6f + .4f * e), ui::alpha(gc, .42f * e), ui::alpha(gc, 0));
        groupIcon(setGroup, ui::X0 + 18, 52, 30, ui::alpha(rgb(0xffffff), e), true);
        gfx::text(g, ui::F_BIG, tr(groupNames[setGroup]), ui::X0 + 48 + (1 - e) * 40, 32, ui::alpha(ui::TEXT, e));
        if (!ui::large) gfx::text(g, ui::F_BODY, std::string(tr(K::Settings)) + "  >  " + tr(groupNames[setGroup]), ui::X0, 89, ui::alpha(ui::MUTED, e));
        listY = 136;
      }

      if (drawRows) {
        // ---- Filas do grupo: entram em cascata (de lado nas abas, de baixo nos outros) e a barra de foco é uma mola.
        auto rows = settingsGroupRows(setGroup);
        int n = (int)rows.size(), focusIdx = listActive ? std::clamp(setIdx, 0, n - 1) : -1;
        int visible = ui::large ? 4 : 7;
        float step = ui::large ? 94 : 59, rowH = step - 6, x = listX, w = listW;
        static int lastGroup = -1; static bool lastActive = false; static Spring focusY;
        int first = std::clamp(std::max(focusIdx, 0) - visible + 1, 0, std::max(0, n - visible));
        if (lastGroup != setGroup || lastActive != listActive) {
          settingsScroll = float(first); focusY = Spring{}; lastGroup = setGroup; lastActive = listActive;
        }
        approach(settingsScroll, float(first), .22f);
        spring(focusY, float(std::max(focusIdx, 0)), .24f, .58f);
        float dim = listActive ? 1.f : .45f;
        float slideX = layout == 0 ? 70.f * setDir : 0.f, riseY = layout == 0 ? 0.f : 18.f;
        auto rowAnim = [&](int j) { return since(setEnterAt, j * 45.f, 280); };
        int from = std::max(0, int(std::floor(settingsScroll))), to = std::min(n, int(std::ceil(settingsScroll)) + visible);
        for (int j = from; j < to; ++j) {
          float rel = j - settingsScroll, fade = std::clamp(std::min(rel + 1, float(visible) - rel), 0.f, 1.f) * dim;
          float e = rowAnim(j);
          if (fade * e > .01f) gfx::rect(g, x + (1 - e) * slideX, listY + rel * step + (1 - e) * riseY, w, rowH, ui::alpha(ui::SURFACE, fade * e), 18);
        }
        if (focusIdx >= 0) {
          float rel = focusY.x - settingsScroll, fade = std::clamp(std::min(rel + 1, float(visible) - rel), 0.f, 1.f) * rowAnim(focusIdx);
          float stretch = std::min(std::abs(focusY.v) * 14, 10.f), sq = press * 3;
          float sx = x + (1 - rowAnim(focusIdx)) * slideX + sq, sy = listY + rel * step - stretch / 2 + sq, sw = w - sq * 2, sh = rowH + stretch - sq * 2;
          if (fade > 0) {
            gfx::rect(g, sx - 8, sy - 8, sw + 16, sh + 16, ui::alpha(layout == 0 || layout == 2 ? gc : ui::A1, (.10f + .25f * press) * fade), 24, 14);
            gfx::rect(g, sx - 3, sy - 3, sw + 6, sh + 6, ui::alpha(ui::A1, fade), 20);
            gfx::rect(g, sx, sy, sw, sh, ui::alpha(ui::SURFACE2, fade), 18);
          }
        }
        for (int j = from; j < to; ++j) {
          int i = rows[j];
          float rel = j - settingsScroll, fade = std::clamp(std::min(rel + 1, float(visible) - rel), 0.f, 1.f) * dim * rowAnim(j);
          if (fade <= .01f) continue;
          float e = rowAnim(j), rx = x + (1 - e) * slideX, y = listY + rel * step + (1 - e) * riseY;
          bool selected = j == focusIdx, disabled = i == 3 && !nestAvailable;
          auto fc = [&](Color c) { return ui::alpha(c, fade); };
          std::string value = valueOf(i);
          float right = rx + w - 66;
          if (ui::large) {
            gfx::textBox(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, tr(labels[i]), w - 56), rx + 28, y + 10, w - 56, fc(disabled ? ui::MUTED : ui::TEXT));
            gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, value, w - 112), g.rtlText ? right : rx + 28, y + 47, fc(disabled ? ui::MUTED : selected ? ui::A2 : ui::TEXT), g.rtlText ? 2 : 0);
          } else {
            std::string shown = gfx::ellipsize(g, ui::F_KEY, value, w * .5f);
            float vw = gfx::textWidth(g, ui::F_KEY, shown), lw = std::max(60.f, w - 66 - vw - 24 - 28);
            gfx::textBox(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, tr(labels[i]), lw), rx + 28, y + 17, lw, fc(disabled ? ui::MUTED : ui::TEXT));
            float pop = selected ? press * 3 : 0;  // o valor "salta" ao mudar
            gfx::text(g, ui::F_KEY, shown, right, y + 15 - pop, fc(disabled ? ui::MUTED : selected ? ui::A2 : ui::TEXT), 2);
          }
          if (selected && ((i > 0 && i < 13) || i >= 18) && !disabled) {
            float nudge = ui::reduced() ? 0 : std::sin(float(t) * 4) * 1.5f;
            gfx::text(g, ui::F_KEY, "< >", rx + w - 20 + nudge, y + (ui::large ? 47 : 15), fc(ui::MUTED), 2);
          }
        }
      }

      // ---- Ajuda e botões.
      if (listActive) {
        K help=settingsRow==16 || settingsRow==17?K::LocalLimit:settingsRow==2?K::ManualQualityHelp:settingsRow==9 ? (gfx::fixedOutput()?K::SafeOutputHelp:g.extent.height<=576 ? K::DisplaySDHelp : K::Display1080Help) : settingsRow==11 || settingsRow==1 ? K::LargeTextHelp : settingsRow==4 ? K::SyncHelp : settingsRow==21 ? K::AnimationsHelp : settingsRow==22 ? K::CacheHelp : settingsRow==23 ? K::MonitorHelp : settingsRow==25 ? K::UltraHelp : settingsRow==26 ? K::IntroHelp : settingsRow==28 ? K::LayoutHelp : settingsRow==29 ? (FPS_RATE_COUNT > 3 ? K::FpsHelp : K::FpsHelpXbox) : settingsRow==30 ? K::VolumeHelp : settingsRow==31 ? K::SaverHelp : settingsRow==32 ? K::ClockHelp : settingsRow==33 ? K::LinkXboxHelp : settingsRow==34 ? K::SeekPreviewHelp : settingsRow==35 ? K::MostWatchedHelp : settingsRow==54 ? K::SettingProgressHelp : settingsRow==55 ? K::SettingKeyboardHelp : settingsRow==56 ? K::SettingReportHelp : settingsRow==60 ? K::SettingNoticeSoundHelp : settingsRow==59 ? K::SettingVibrationScopeHelp : settingsRow==58 ? K::SettingVibrationHelp : settingsRow==57 ? K::SettingDetailedHelp : settingsRow==36 ? K::HintStyleHelp : settingsRow==37 ? K::RecapHelp : settingsRow==38 ? K::MusicLevelHelp : settingsRow==39 ? K::MusicFadeHelp : settingsRow==40 ? K::MusicVisualHelp : settingsRow==41 ? K::MusicSyncHelp : settingsRow==42 ? K::MusicButtonsHelp : settingsRow==43 ? K::VisBarsHelp : settingsRow==44 ? K::VisAuraHelp : settingsRow==45 ? K::VisPulseHelp : settingsRow==46 ? K::VisEqHelp : settingsRow==48 ? K::MusicMiniHelp : settingsRow==49 ? K::SurroundLevelHelp : settingsRow==50 ? K::SpeakerTestHelp : settingsRow>=51 && settingsRow<=53 ? K::SpkLevelHelp : settingsRow==47 ? K::MenuIconsHelp : settingsRow==24 ? (settings.surround==audio::SURROUND51 ? K::SurroundHelp : settings.surround==audio::HEADPHONES ? K::Surround3DHelp : settings.surround==audio::WIDE ? K::SurroundWideHelp : K::SurroundStereoHelp) : settingsRow==3 && !nestAvailable ? (nestChecked ? K::NoSpeaker : K::SpeakerChecking) : K::SavedAutomatically;
        float hy=ui::large ? 608 : 610;
        for (const auto& line:gfx::wrap(g,ui::F_SMALL,tr(help),ui::W-ui::X0-64,2)) { gfx::textBox(g,ui::F_SMALL,line,ui::X0,hy,ui::W-ui::X0-64,ui::MUTED); hy+=ui::large ? 26 : 22; }
        float hx=hint(g,ui::X0,678,tr(K::BtnVertical),XG,tr(K::ChooseRow));
        hx=hint(g,hx,678,tr(K::BtnHorizontal),XG,tr(K::ChangeValue));
        if (settingsRow==0 || settingsRow==13 || settingsRow==14 || settingsRow==56 || (settingsRow>=15 && settingsRow<=17)) hx=hint(g,hx,678,"A",XA,tr(K::Open));
        float lbw=buttonGlyph(g,hx,678,"LB",XG); hx=hint(g,hx+lbw+4,678,"RB",XG,tr(K::SettingsGroup));
        hint(g,hx,678,"B",XB,tr(K::Back));
      } else {
        float hy = ui::large ? 608 : 610;
        for (const auto& line : gfx::wrap(g, ui::F_SMALL, rowLabels(setGroup), ui::W-ui::X0-64, 2)) { gfx::textBox(g, ui::F_SMALL, line, ui::X0, hy, ui::W-ui::X0-64, ui::MUTED); hy += ui::large ? 26 : 22; }
        float hx = ui::X0;
        if (layout == 2) { float bw = buttonGlyph(g, hx, 678, tr(K::BtnHorizontal), XG); hx += bw + 4; }
        hx = hint(g, hx, 678, tr(K::BtnVertical), XG, tr(K::ChooseRow));
        hx = hint(g, hx, 678, "A", XA, tr(K::Open));
        hint(g, hx, 678, "B", XB, tr(K::Back));
      }

      // ---- Painel da direita quando a linha não tem prévia própria: ícone do grupo, nome e valor; na linha do
      // layout, uma miniatura animada dos três desenhos.
      static const bool hasPreview[49] = {0,1,1,0,0,1,1,1,1,1,0,1,1,0,0,1,0,0,1,1,1,1,1,0,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
      if (listActive && (settingsRow == 54 || settingsRow == 55 || settingsRow == 56 || settingsRow == 57 || settingsRow == 58 || settingsRow == 59 || settingsRow == 60 || (settingsRow >= 0 && settingsRow < 49 && !hasPreview[settingsRow]))) {
        float e = since(std::max(setEnterAt, playerBarAt), 60, 260), ph = PW * 720 / 1280 + 38, py = listY + (1 - e) * 14;
        gfx::rect(g, PX, py, PW, ph, ui::alpha(rgb(0x0b0b0d), e), 18);
        gfx::rect(g, PX - 1, py - 1, PW + 2, ph + 2, ui::alpha(rgb(0x2a2a31), e * .6f), 19);
        gfx::rect(g, PX, py, PW, ph, ui::alpha(rgb(0x0b0b0d), e), 18);
        gfx::rect(g, PX + PW / 2 - 140, py + 20, 280, 160, ui::alpha(gc, .10f * e), 80, 90);
        if (settingsRow == 28) {
          // miniatura do layout escolhido
          float mx = PX + 30, my = py + 26, mw = PW - 60, mh = ph - 90, k = since(playerBarAt, 0, 360);
          int lay = std::clamp(settings.settingsLayout, 0, 2);
          float wob = ui::reduced() ? 0 : std::sin(float(t) * 2.2f);
          if (lay == 0) {
            float pxl = mx + (2 + wob) * (mw / 8);
            for (int c = 0; c < 6; ++c) gfx::rect(g, mx + c * (mw / 6.2f), my, mw / 7, 16, ui::alpha(rgb(0x27272a), e), 8);
            gfx::rect(g, pxl, my, mw / 7, 16, ui::alpha(rgb(0xffffff), e), 8);
            for (int r = 0; r < 4; ++r) gfx::rect(g, mx + (1 - k) * 40, my + 30 + r * 30 * k, mw, 24, ui::alpha(r == 1 ? ui::SURFACE2 : ui::SURFACE, e * k), 8);
          } else if (lay == 1) {
            for (int r = 0; r < 6; ++r) gfx::rect(g, mx, my + r * 22, mw * .36f, 18, ui::alpha(r == 2 ? groupColors[2] : rgb(0x27272a), e), 6);
            for (int r = 0; r < 5; ++r) gfx::rect(g, mx + mw * .42f + (1 - k) * 30, my + r * 26, mw * .58f, 20, ui::alpha(ui::SURFACE, e * k), 6);
          } else {
            float tw2 = (mw - 18) / 4, th2 = (mh - 10) / 2;
            for (int gi = 0; gi < SET_GROUPS; ++gi) {
              int col = gi < 4 ? gi : gi - 4, row = gi < 4 ? 0 : 1;
              float ww = gi == 6 ? tw2 * 2 + 6 : tw2, s2 = .8f + .2f * since(playerBarAt, gi * 40.f, 300), hot = gi == int(std::fmod(t * 1.2, 7.0)) ? 1.f : 0.f;
              float xx = mx + col * (tw2 + 6), yy = my + row * (th2 + 10);
              gfx::rect(g, xx + ww * (1 - s2) / 2, yy + th2 * (1 - s2) / 2, ww * s2, th2 * s2, ui::alpha(ui::mix(ui::BG, groupColors[gi], .45f + .5f * hot), e), 8);
            }
          }
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 28, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(28), PX + PW - 16, py + ph - 28, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 23) {  // TV pequena com um vídeo andando e o monitor escolhido entrando por cima
          static float on[4] = {1, 0, 0, 0};  // desligado, compacto, completo, mini
          const bool calm = ui::reduced(); const float tt = calm ? 0.f : float(t);
          for (int k = 0; k < 4; ++k) on[k] += ((settings.monitor == k ? 1.f : 0.f) - on[k]) * ui::ease(.16f);
          const float vh = ph - 72, vw = std::min(PW - 48, vh * 16 / 9), vx = PX + (PW - vw) / 2, vy = py + 24, u = vw / 400;
          gfx::rect(g, vx - 4, vy - 4, vw + 8, vh + 8, ui::alpha(rgb(0x2a2a31), e), 12);
          gfx::rect(g, vx, vy, vw, vh, ui::alpha(rgb(0x10202b), e), 8);
          gfx::rect(g, vx, vy + vh * .62f, vw, vh * .38f, ui::alpha(rgb(0x14532d), e), 8);  // campo
          for (int k = 0; k < 5; ++k) {  // jogadores correndo, com sombra
            const float q = std::fmod(k * .23f + tt * (.05f + .012f * k), 1.f), xx = vx + 14 * u + q * (vw - 30 * u), yy = vy + vh * (.56f + .07f * (k % 4)) + std::sin(tt * 9 + k * 2) * 2 * u, edge = std::min(1.f, std::min(q, 1 - q) * 12);
            const Color shirt = k % 2 ? rgb(0xf4f4f5) : rgb(0xef4444);
            gfx::rect(g, xx - 3 * u, yy + 27 * u, 15 * u, 4 * u, ui::alpha(rgb(0x000000), .3f * edge * e), 2 * u);
            gfx::rect(g, xx + 1 * u, yy - 8 * u, 7 * u, 7 * u, ui::alpha(rgb(0xd6a77a), edge * e), 3.5f * u);
            gfx::rect(g, xx, yy, 9 * u, 15 * u, ui::alpha(shirt, edge * e), 3 * u);
            gfx::rect(g, xx + 1 * u, yy + 14 * u, 3 * u, 12 * u, ui::alpha(rgb(0x27272a), edge * e), 1); gfx::rect(g, xx + 5 * u, yy + 14 * u, 3 * u, 12 * u, ui::alpha(rgb(0x27272a), edge * e), 1);
          }
          gfx::rect(g, vx + 14 * u, vy + vh - 12 * u, vw - 28 * u, 4 * u, ui::alpha(rgb(0xffffff), .25f * e), 2 * u);
          gfx::rect(g, vx + 14 * u, vy + vh - 12 * u, (vw - 28 * u) * (calm ? .4f : std::fmod(tt * .03f + .2f, 1.f)), 4 * u, ui::alpha(ui::A1, e), 2 * u);
          auto load = [&](int k) { static const float base[3] = {46, 34, 60}; return base[k] + (calm ? 0.f : (k == 2 ? 3.f : 18.f) * std::sin(tt * (1.3f + .4f * k) + k * 2)); };
          auto bar = [&](float x0, float y0, float bw2, float bh, int k, float a) {
            gfx::rect(g, x0, y0, bw2, bh, ui::alpha(rgb(0xffffff), .2f * a), bh / 2);
            gfx::rect(g, x0, y0, std::max(bh, bw2 * load(k) / 100), bh, ui::alpha(k == 2 ? rgb(0xc084fc) : monitorColor(load(k)), a), bh / 2);
          };
          const Color glass = rgb(0x0c0c10);
          if (on[3] > .01f) {  // mini: tira que desce da borda
            const float a = on[3] * e, sw2 = 210 * u, sh2 = 15 * u, sx2 = vx + (vw - sw2) / 2, sy2 = vy - (1 - on[3]) * 8 * u;
            gfx::rect(g, sx2, sy2, sw2, sh2, ui::alpha(glass, .9f * a), 6 * u);
            gfx::rect(g, sx2 + 9 * u, sy2 + 4.5f * u, 6 * u, 6 * u, ui::alpha(monitorColor(0), a), 3 * u);
            for (int k = 0; k < 3; ++k) bar(sx2 + (27 + k * 60) * u, sy2 + 5 * u, 50 * u, 5 * u, k, a);
          }
          for (int full = 0; full < 2; ++full) {  // compacto e completo: cartão que entra pela direita
            const float o = on[1 + full]; if (o <= .01f) continue;
            const float a = o * e, cw = (full ? 132 : 104) * u, chh = (full ? 150 : 74) * u, cx0 = vx + vw - cw - 10 * u + (1 - o) * 10 * u, cy0 = vy + 10 * u;
            gfx::rect(g, cx0, cy0, cw, chh, ui::alpha(glass, .9f * a), 8 * u);
            gfx::rect(g, cx0 + 9 * u, cy0 + 9 * u, 6 * u, 6 * u, ui::alpha(monitorColor(0), a), 3 * u);
            gfx::rect(g, cx0 + 20 * u, cy0 + 10 * u, 34 * u, 4 * u, ui::alpha(rgb(0xe4e4e7), a), 2 * u);
            for (int k = 0; k < 3; ++k) bar(cx0 + 9 * u, cy0 + (26 + k * 15) * u, cw - 18 * u, 6 * u, k, a);
            if (full) {
              for (int i = 1; i < 16; ++i) {
                auto yAt = [&](int n) { return cy0 + (106 - 14 * std::sin(tt * 1.6f + n * .55f) * std::sin(n * .31f + 1)) * u; };
                gfx::strokeSegment(g, cx0 + (9 + (i - 1) * 7.6f) * u, yAt(i - 1), cx0 + (9 + i * 7.6f) * u, yAt(i), 2, ui::alpha(rgb(0xff5a52), a));
              }
              gfx::rect(g, cx0 + 9 * u, cy0 + 130 * u, 72 * u, 4 * u, ui::alpha(rgb(0xa1a1aa), a), 2 * u); gfx::rect(g, cx0 + 9 * u, cy0 + 139 * u, 50 * u, 4 * u, ui::alpha(rgb(0x71717a), a), 2 * u);
            }
          }
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(23), PX + PW - 16, py + ph - 32, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 60) {  // la sala vista desde arriba: el sonido da la vuelta por los altavoces del modo elegido
          const bool on = settings.noticeSound != nsound::OFF, calm = ui::reduced(); const float tt = float(t), cx = PX + PW / 2, cy = py + (ph - 34) / 2, R = std::min(PW * .3f, (ph - 92) / 2), turn = calm ? -.6f : tt * 1.9f;
          const Color tint = settings.noticeSound == nsound::CRYSTAL ? rgb(0x7dd3fc) : settings.noticeSound == nsound::ARCADE ? rgb(0x4ade80) : rgb(0xc084fc), dim = rgb(0x3f3f46);
          if (on && !calm) for (int k = 0; k < 2; ++k) { const float u = std::fmod(tt * .7f + k * .5f, 1.f); gfx::arc(g, cx, cy, 22 + (R - 22) * u, 2.5f, 1, ui::alpha(tint, e * .5f * (1 - u)), ui::alpha(tint, e * .5f * (1 - u))); }
          progui::circle(g, cx, cy, 17, ui::alpha(rgb(0xd4d4d8), e)); progui::circle(g, cx, cy - 16, 4.5f, ui::alpha(rgb(0xd4d4d8), e));
          static const float five[] = {0, 30, 110, -110, -30}, two[] = {-35, 35}, ear[] = {-90, 90};
          const bool s51 = settings.surround == audio::SURROUND51, phones = settings.surround == audio::HEADPHONES; const float* az = s51 ? five : phones ? ear : two;
          for (int k = 0; k < (s51 ? 5 : 2); ++k) {
            const float an = az[k] * .0174533f, rr = phones ? 25.f : R, sx = cx + std::sin(an) * rr, sy = cy - std::cos(an) * rr, near = on ? std::max(0.f, std::cos(turn - an)) : 0.f, hot = near * near * near;
            gfx::rect(g, sx - 10, sy - (phones ? 13 : 10), 20, phones ? 26 : 20, ui::alpha(ui::mix(dim, tint, hot), e), 6);
            if (!phones) progui::circle(g, sx, sy, 5, ui::alpha(rgb(0x0b0b0d), e));
          }
          if (s51) { const float b = on && !calm ? std::pow(.5f + .5f * std::sin(tt * 3.8f), 6.f) : 0.f; gfx::rect(g, cx - R * 1.02f - 13, cy - R * .25f - 13, 26, 26, ui::alpha(ui::mix(dim, rgb(0xef4444), b), e), 5); progui::circle(g, cx - R * 1.02f, cy - R * .25f, 8 + 2 * b, ui::alpha(rgb(0x0b0b0d), e)); }
          if (on) { const float q = phones ? 52.f : R - 30, ox = cx + std::sin(turn) * q, oy = cy - std::cos(turn) * q; progui::circle(g, ox, oy, 18, ui::alpha(tint, .25f * e), 12); if (settings.noticeSound == nsound::CRYSTAL) progui::star(g, ox, oy, 12, ui::alpha(tint, e)); else if (settings.noticeSound == nsound::ARCADE) gfx::rect(g, ox - 7, oy - 7, 14, 14, ui::alpha(tint, e), 1); else { progui::circle(g, ox, oy, 8, ui::alpha(tint, e)); progui::circle(g, ox - 2.5f, oy - 3, 2.5f, ui::alpha(rgb(0xffffff), .8f * e)); } }
          gfx::text(g, ui::F_SMALL, valueOf(60), PX + 16, py + ph - 32, ui::alpha(ui::TEXT, e));
          gfx::text(g, ui::F_SMALL, valueOf(24), PX + PW - 16, py + ph - 32, ui::alpha(ui::MUTED, e), 2);
        } else if (settingsRow == 59) {  // cada opção tem a sua cena
          static int shownScope = -1; static uint64_t sceneAt = 0, sceneSeen = 0;
          const int wanted = std::clamp(settings.vibrationScope, 0, haptics::SCOPES - 1);
          if (wanted != shownScope || now - sceneSeen > 250) { shownScope = wanted; sceneAt = now; }
          sceneSeen = now;
          vibrationScene(g, wanted, settings.vibration / float(haptics::ULTRA), gc, PX, py, PW, ph, now, sceneAt, e);
          if (gfx::textWidth(g, ui::F_SMALL, tr(K::PreviewLabel)) + gfx::textWidth(g, ui::F_SMALL, valueOf(59)) + 48 < PW) gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(59), PX + PW - 16, py + ph - 32, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 58) {  // o controle treme junto com o de verdade; parado, um toque de exemplo de vez em quando
          const bool on = settings.vibration > 0; const float tt = float(t), beat = std::fmod(tt, 2.6f);
          const float idle = beat < .12f || (beat > .24f && beat < .5f) ? std::min(1.f, .25f * settings.vibration) : 0.f;
          const float k = on && !ui::reduced() ? std::max(haptics::amount, idle) : 0.f;
          const float pw = std::min(PW * .46f, (ph - 92) * 1.45f), cx = PX + PW / 2 + std::sin(tt * 92) * 5 * k, cy = py + (ph - 32) / 2;
          for (int side = -1; side <= 1; side += 2) for (int r = 0; r < 3; ++r) {
            const float h2 = (26 + r * 18) * .9f, x2 = PX + PW / 2 + side * (pw / 2 + 20 + r * 16);
            gfx::rect(g, x2 - 2.5f, cy - h2 / 2, 5, h2, ui::alpha(on ? ui::mix(rgb(0x3f3f46), gc, std::clamp(k * 1.6f - r * .25f, 0.f, 1.f)) : rgb(0x27272a), e), 2.5f);
          }
          miniPad(g, cx - pw / 2, cy - padHeight(pw) / 2, pw, -1, ui::TEXT, e * (on ? 1.f : .4f), -1);
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(58), PX + PW - 16, py + ph - 32, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 55) {  // miniatura do teclado escolhido, com as teclas no lugar de verdade
          const float mw = PW - 48, u = mw / 652, mx = PX + 24, my = py + 24, v = std::min(u, (ph - 80) / 302);
          const bool pcOn = settings.pcKeyboard;
          auto key = [&](int rr, int c, const std::string& label, Color face) {
            float r[4]; SearchUI::keyBox(pcOn, rr, c, r);
            const float a = e * since(playerBarAt, rr * 40.f + c * 8.f, 240);
            gfx::rect(g, mx + r[0] * u, my + r[1] * v + (1 - a) * 8, r[2] * u, r[3] * v, ui::alpha(face, a), 5);
            if (!label.empty()) gfx::text(g, ui::F_TINY, label, mx + (r[0] + r[2] / 2) * u, my + (r[1] + r[3] / 2) * v - g.fonts[ui::F_TINY].lineH / 2 + (1 - a) * 8, ui::alpha(ui::TEXT, a), 1);
          };
          for (int rr = 0; rr < 4; ++rr) { const char* row = keys[rr]; size_t i = 0; int c = 0; while (row[i]) { size_t s0 = i; gfx::utf8(row, i); key(rr, c++, std::string(row + s0, i - s0), rgb(0x2a2a31)); } }
          if (pcOn) { key(0, 10, "", rgb(0x3f3f46)); key(1, 10, "", ui::A1); key(4, 0, "", rgb(0x2a2a31)); key(3, 11, "", rgb(0x3f3f46)); }
          else for (int c = 0; c < 4; ++c) key(4, c, "", c == 3 ? ui::A1 : c == 0 ? rgb(0x3f3f46) : rgb(0x2a2a31));
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(55), PX + PW - 16, py + ph - 32, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 54) {  // 8.0.1: EXP, racha e cofre vivos; desligado, cinzas e quietos, só fica o vídeo
          static float lit = 1; lit += ((settings.progressOn ? 1.f : 0.f) - lit) * ui::ease(.14f);
          const float cw = (PW - 60 - 24) / 3, ch = ph - 76, cy = py + 26, live = ui::reduced() ? 0.f : lit, tt = float(t);
          const Color gold = rgb(0xffd23f), grey = rgb(0x52525b);
          for (int k = 0; k < 3; ++k) {
            const float cx = PX + 30 + k * (cw + 12), mx = cx + cw / 2, my = cy + ch * .42f + std::sin(tt * 2.4f + k) * 4 * live;
            gfx::rect(g, cx, cy, cw, ch, ui::alpha(ui::mix(rgb(0x141417), rgb(0x1f1f25), lit), e), 14);
            const float r = std::min(cw, ch) * .24f;
            if (k == 0) { progui::circle(g, mx, my, r * 1.25f, ui::alpha(ui::mix(rgb(0x26262b), rgb(0x3b2a0a), lit), e)); progui::star(g, mx, my, r, ui::alpha(ui::mix(grey, gold, lit), e)); }
            else if (k == 1) progui::flame(g, mx, my, r * 1.15f, ui::alpha(ui::mix(grey, rgb(0xff7a00), lit), e), ui::alpha(ui::mix(rgb(0x71717a), gold, lit), e), settings.progressOn ? t : 0);
            else progui::chestIcon(g, mx, my + r * .2f, r, ui::alpha(ui::mix(rgb(0x3f3f46), rgb(0x9a3412), lit), e), ui::alpha(ui::mix(rgb(0x71717a), rgb(0xfbbf24), lit), e), 0, 1);
            gfx::rect(g, cx + cw * .2f, cy + ch - 24, cw * .6f, 7, ui::alpha(rgb(0x2c2c33), e), 3.5f);
            const float fill = cw * .6f * (.45f + .2f * k) * lit;
            if (fill > 7) gfx::rect(g, cx + cw * .2f, cy + ch - 24, fill, 7, ui::alpha(gold, lit * e), 3.5f);
          }
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(54), PX + PW - 16, py + ph - 32, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 48) {
          // 48: una pantalla de Inicio en miniatura con el mini reproductor elegido funcionando; abajo, los cuatro estilos.
          const int st = std::clamp(settings.musicMini, 0, 3);
          const float sx = PX + 24, sy = py + 22, sw = PW - 48, sh = 156, tt = float(t);
          gfx::rect(g, sx, sy, sw, sh, ui::alpha(rgb(0x0b0b0d), e), 12);
          const float cw = (sw - 40) / 3, chh = (sh - 34) / 2;
          for (int i = 0; i < 6; ++i) gfx::rect(g, sx + 10 + (i % 3) * (cw + 10), sy + 12 + (i / 3) * (chh + 10), cw, chh, ui::alpha(ui::mix(rgb(0x1c1c21), ui::A1, .08f * (i % 3)), e), 6);
          const float fr = std::fmod(tt * .05f, 1.f);
          if (st == 1) {
            const float w = sw * .46f, h = 46, x = sx + sw - w - 10, y = sy + sh - h - 10;
            gfx::shadow(g, x, y + 4, w, h, 9, 12, .5f * e);
            gfx::hgrad(g, x - 2, y - 2, w + 4, h + 4, ui::alpha(ui::A1, e), ui::alpha(ui::A2, e), 10);
            gfx::hgrad(g, x, y, w, h, ui::alpha(rgb(0x2a0b12), e), ui::alpha(rgb(0x141418), e), 9);
            gfx::rect(g, x + 6, y + 6, 34, 34, ui::alpha(rgb(0xc4161c), e), 5); gfx::rect(g, x + 17, y + 17, 12, 12, ui::alpha(rgb(0x1a0606), e), 6);
            gfx::rect(g, x + 48, y + 10, w * .45f, 6, ui::alpha(rgb(0xffffff), .85f * e), 3);
            gfx::rect(g, x + 48, y + 21, w * .3f, 5, ui::alpha(ui::MUTED, e), 2);
            gfx::rect(g, x + 48, y + 34, w - 60, 3, ui::alpha(rgb(0xffffff), .18f * e), 1);
            gfx::hgrad(g, x + 48, y + 34, (w - 60) * fr, 3, ui::alpha(ui::A1, e), ui::alpha(ui::A2, e), 1);
          } else if (st == 2) {
            const float r = 30, cx = sx + sw - r - 18, cy = sy + sh - r - 14, ang = tt * 2;
            gfx::arc(g, cx, cy, r + 4, 3, 1, ui::alpha(rgb(0xffffff), .14f * e), ui::alpha(rgb(0xffffff), .14f * e));
            gfx::arc(g, cx, cy, r + 4, 3, std::max(.02f, fr), ui::alpha(ui::A1, e), ui::alpha(ui::A2, e));
            gfx::rect(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(0x0c0c0e), e), r);
            gfx::strokeSegment(g, cx + std::cos(ang) * r * .5f, cy + std::sin(ang) * r * .5f, cx + std::cos(ang) * r * .9f, cy + std::sin(ang) * r * .9f, 2.5f, ui::alpha(rgb(0xffffff), .25f * e));
            gfx::rect(g, cx - 12, cy - 12, 24, 24, ui::alpha(rgb(0xc4161c), e), 12); gfx::rect(g, cx - 3, cy - 3, 6, 6, ui::alpha(rgb(0x0c0c0e), e), 3);
            const float tw = 120, th = 34, a = .5f + .5f * std::sin(tt * 1.2f);
            gfx::rect(g, cx - r - tw + 8, cy - th / 2, tw, th, ui::alpha(rgb(0x18181c), a * e), th / 2);
            gfx::rect(g, cx - r - tw + 24, cy - 8, 60, 5, ui::alpha(rgb(0xffffff), .8f * a * e), 2); gfx::rect(g, cx - r - tw + 24, cy + 2, 40, 4, ui::alpha(ui::MUTED, a * e), 2);
          } else if (st == 3) {
            const float grow = .5f + .5f * std::sin(tt * 1.1f), w = 150 + 70 * grow, h = 26, x = sx + (sw - w) / 2, y = sy + 6;
            gfx::rect(g, x - 1, y - 1, w + 2, h + 2, ui::alpha(rgb(0x2b2b31), e), h / 2 + 1);
            gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x000000), e), h / 2);
            gfx::rect(g, x + 4, y + 4, 18, 18, ui::alpha(rgb(0xc4161c), e), 9);
            gfx::rect(g, x + 30, y + 10, 80, 6, ui::alpha(rgb(0xffffff), .85f * e), 3);
            for (int i = 0; i < 3; ++i) { const float v = .35f + .65f * std::fabs(std::sin(tt * (3 + i))); gfx::rect(g, x + 118 + i * 5, y + 19 - 12 * v, 3, 12 * v, ui::alpha(ui::A1, e), 1.5f); }
          } else gfx::text(g, ui::F_SMALL, tr(K::MusicMiniOff), sx + sw / 2, sy + sh / 2 - 10, ui::alpha(ui::FAINT, e), 1);
          const K names[4] = {K::MusicMiniOff, K::MusicMiniCard, K::MusicMiniDisc, K::MusicMiniIsland};
          const float bw = (sw - 18) / 4, by = sy + sh + 14;
          for (int k = 0; k < 4; ++k) {
            const bool sel = k == st; const float x0 = sx + k * (bw + 6);
            gfx::rect(g, x0, by, bw, 30, ui::alpha(sel ? gc : rgb(0x1c1c21), e), 15);
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(names[k]), bw - 12), x0 + bw / 2, by + 7, ui::alpha(sel ? rgb(0xffffff) : ui::MUTED, e), 1);
          }
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 28, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(48), PX + PW - 16, py + ph - 28, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 47) {
          // 47: os nove ícones do menu no estilo escolhido; a cápsula pula de um em um e cada ícone faz a sua animação
          // ao recebê-la. Embaixo, os quatro estilos com o escolhido aceso.
          const int st = std::clamp(settings.menuIcons, 0, RAIL_ICON_STYLES - 1);
          const float mx = PX + 24, mw = PW - 48, step = mw / 9, cy = py + 96;
          const double period = .9; const int hopI = int(std::fmod(t / period, 9.0));
          const float since0 = float(std::fmod(t, period));
          static float pillX = -1; const float tx = mx + step * (hopI + .5f);
          if (pillX < 0 || ui::fxOff()) pillX = tx;
          pillX += (tx - pillX) * ui::ease(.3f);
          gfx::rect(g, pillX - 23, cy - 23, 46, 46, ui::alpha(rgb(0xffffff), e), 23);
          for (int i = 0; i < 9; ++i) {
            const float x = mx + step * (i + .5f), cover = std::clamp(1 - std::abs(pillX - x) / 40, 0.f, 1.f);
            const bool on = i == hopI;
            const Color ic = ui::alpha(ui::mix(i == 6 ? rgb(0xffd23f) : ui::TEXT, ui::INK, cover), e);
            const Color cut = ui::mix(rgb(0x0b0b0d), rgb(0xffffff), cover);
            railIcon(g, st, i, x, cy, st == 3 ? ui::alpha(rgb(0xffffff), e) : ic, cut, on ? 1.f : 0.f, on ? since0 / .7f : 1.f, t);
          }
          const K names[RAIL_ICON_STYLES] = {K::MenuIconsClassic, K::MenuIconsMedia, K::MenuIconsGamer, K::MenuIconsTiles};
          const float cw = (mw - 18) / 4, by = cy + 48;
          for (int k = 0; k < RAIL_ICON_STYLES; ++k) {
            const bool sel = k == st; const float x0 = mx + k * (cw + 6);
            gfx::rect(g, x0, by, cw, 30, ui::alpha(sel ? gc : rgb(0x1c1c21), e), 15);
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(names[k]), cw - 12), x0 + cw / 2, by + 7, ui::alpha(sel ? rgb(0xffffff) : ui::MUTED, e), 1);
          }
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 28, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(47), PX + PW - 16, py + ph - 28, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 29) {
          // Fotogramas por segundo: as três opções, uma bola que anda no ritmo escolhido e a fita dos retraços de
          // 60 Hz da TV com os que recebem quadro novo aceso (60: todos; 45: dois de cada três; 30: um sim, um não).
          // 75 (beta): o Xbox só apresenta com vsync a 60 Hz; no lugar da fita, o aviso âmbar pulsando.
          const int* rates = FPS_RATES; const int N = FPS_RATE_COUNT;  // no Xbox só 30/45/60: a saída é 60 Hz
          const int sel = settings.fps == 30 ? 0 : settings.fps == 45 ? 1 : settings.fps == 75 && N > 3 ? 3 : 2;
          float mx = PX + 30, mw = PW - 60, k = since(playerBarAt, 0, 300);
          static float pill = -1; if (pill < 0) pill = float(sel);
          pill += (float(sel) - pill) * ui::ease(0.2f);
          float cw = (mw - 10 * float(N - 1)) / float(N), cy = py + 24;
          const Color amber = rgb(0xffb800);
          gfx::rect(g, mx + pill * (cw + 10), cy, cw, 40, ui::alpha(sel == 3 ? amber : gc, e), 20);
          for (int r = 0; r < N; ++r) {
            char s[16]; std::snprintf(s, sizeof s, "%d fps", rates[r]);
            gfx::text(g, ui::F_SMALL, s, mx + r * (cw + 10) + cw / 2, cy + 9, ui::alpha(r == sel ? ui::INK : ui::MUTED, e), 1);
          }
          // bola: a posição avança em degraus do ritmo escolhido (na tela já é esse o ritmo real)
          float lane = py + 96, period = 1.6f, tt = float(std::fmod(t, double(period * 2)));
          float u = tt < period ? tt / period : 2 - tt / period; u = u * u * (3 - 2 * u);
          gfx::rect(g, mx, lane - 2, mw, 4, ui::alpha(rgb(0x27272a), e), 2);
          gfx::rect(g, mx + u * (mw - 28), lane - 14, 28, 28, ui::alpha(ui::A1, e), 14);
          // fita de retraços: 24 marcas rolando
          float ty = py + 140, step = mw / 24, scroll = ui::reduced() ? 0.f : float(std::fmod(t * 6.0, 1.0));
          if (sel == 3) {
            float wy = py + 122, wh = ph - 122 - 40, pulse = ui::reduced() ? 0.f : .5f + .5f * std::sin(float(t) * 3.1415926f);
            gfx::rect(g, mx, wy, mw, wh, ui::alpha(amber, (.12f + .06f * pulse) * e), 12);
            gfx::rect(g, mx, wy, 5, wh, ui::alpha(amber, e), 2.5f);
            gfx::triangle(g, mx + 30, wy + 12, mx + 18, wy + 34, mx + 42, wy + 34, ui::alpha(amber, e));
            gfx::text(g, ui::F_BADGE, "!", mx + 30, wy + 17, ui::alpha(ui::INK, e), 1);
            gfx::text(g, ui::F_SMALL, tr(K::Fps75Title), mx + 54, wy + 10, ui::alpha(amber, e));
            auto warn = gfx::wrap(g, ui::F_TINY, tr(K::Fps75Line), mw - 66, 3);
            float ly = wy + 12 + g.fonts[ui::F_SMALL].lineH;
            for (auto& l : warn) { gfx::text(g, ui::F_TINY, l, mx + 54, ly, ui::alpha(ui::TEXT, .9f * e)); ly += g.fonts[ui::F_TINY].lineH; }
          } else
          for (int i = 0; i < 25; ++i) {
            long long n = (long long)(t * 6.0) + i;
            bool lit = sel >= 2 || (sel == 0 ? n % 2 == 0 : n % 3 != 2);
            float x = mx + (i - scroll) * step;
            if (x < mx - 1 || x > mx + mw - step * 0.6f) continue;
            gfx::rect(g, x, ty + (1 - k) * 10, step * 0.6f, 22, ui::alpha(lit ? gc : rgb(0x27272a), e), 4);
          }
          char ms[48]; std::snprintf(ms, sizeof ms, "%.1f ms", 1000.f / float(rates[sel]));
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 28, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, ms, PX + PW - 16, py + ph - 28, ui::alpha(ui::TEXT, e), 2);
        } else if (settingsRow == 34 || settingsRow == 35 || settingsRow == 36) {
          // Prévias das opções do reprodutor: um mini reprodutor no painel que mostra a opção funcionando
          // (34 miniatura ao adiantar, 35 "lo más visto", 36 pistas do controle no estilo escolhido).
          const float sx = PX + 14, sy = py + 14, sw = PW - 28, sh = ph - 56;
          const Color blue = rgb(0xa8c7fa), gold = rgb(0xffd23f), white = rgb(0xffffff);
          const bool calm = ui::reduced();
          const double DUR = 213;
          gfx::vgrad(g, sx, sy, sw, sh, ui::alpha(rgb(0x3d57a0), e), ui::alpha(rgb(0x0b0e1f), e), 12);
          for (float xx = sx + 20; xx < sx + sw - 30; xx += 52) gfx::rect(g, xx, sy, 26, sh, ui::alpha(white, .03f * e), 0);
          gfx::vgrad(g, sx, sy + sh * .45f, sw, sh * .55f, {0, 0, 0, 0}, ui::alpha(rgb(0x000000), .72f * e), 12);
          const float bx = sx + 14, bw = sw - 28, by = sy + sh - 16;
          auto bar = [&](float f) {
            gfx::rect(g, bx, by, bw, 3, ui::alpha(white, .22f * e), 1.5f);
            gfx::rect(g, bx, by, bw * f, 3, ui::alpha(blue, e), 1.5f);
            gfx::rect(g, bx + bw * f - 2.5f, by - 5, 5, 13, ui::alpha(blue, e), 2.5f);
          };
          auto glowGlyph = [&](float x, float y, const char* b, Color c, float glow) {  // botão com brilho quando "apertado"
            const float gw = glyphWidth(g, b);
            if (glow > 0) gfx::rect(g, x - 4, y - 4, gw + 8, 32, ui::alpha(c, .45f * glow * e), 16);
            buttonGlyph(g, x, y, b, c);
          };
          if (settingsRow == 34) {
            // segura RT: a barra anda e a miniatura acompanha o destino; solta e salta
            const float p = calm ? 2.f : float(std::fmod(t, 5.2)), st = .25f;
            float k = std::clamp((p - .7f) / 2.4f, 0.f, 1.f); k = k * k * (3 - 2 * k);
            const float f = st + k * .58f;
            const bool hold = p >= .7f && p < 3.6f;
            glowGlyph(sx + sw - 48, sy + 10, "RT", blue, hold ? 1.f : 0.f);
            if (hold && settings.seekPreview) {
              const float tw = 136, th = 76, cx = std::clamp(bx + bw * f, bx + tw / 2, bx + bw - tw / 2), ty = by - 26 - th;
              gfx::rect(g, cx - tw / 2 - 2, ty - 2, tw + 4, th + 4, ui::alpha(white, e), 9);
              gfx::vgrad(g, cx - tw / 2, ty, tw, th, ui::alpha(hsv(.55f + f * .45f, .55f, .62f), e), ui::alpha(hsv(.66f + f * .3f, .5f, .2f), e), 7);
              const std::string tl = fmtTime(f * DUR); const float lw = gfx::textWidth(g, ui::F_TINY, tl) + 10;
              gfx::rect(g, cx + tw / 2 - lw - 4, ty + th - 22, lw, 18, ui::alpha(rgb(0x000000), .78f * e), 5);
              gfx::text(g, ui::F_TINY, tl, cx + tw / 2 - 4 - lw / 2, ty + th - 21, ui::alpha(white, e), 1);
              gfx::text(g, ui::F_TINY, "+" + fmtTime(std::round((f - st) * DUR)), cx, ty - 20, ui::alpha(white, e), 1);
            } else if (hold) {  // desligada: só o texto de sempre
              gfx::text(g, ui::F_H2, std::string(tr(K::SeekTarget)) + fmtTime(f * DUR), sx + sw / 2, sy + sh / 2 - 24, ui::alpha(white, e), 1);
            }
            bar(f);
          } else if (settingsRow == 35) {
            // a curva aparece, a estrela marca o pico, L3 "aperta" e a barra salta para lá com o aviso
            static const float H[25] = {.95f, .55f, .35f, .3f, .28f, .3f, .34f, .42f, .55f, .7f, .86f, 1, .9f, .7f, .5f, .38f, .33f, .3f, .36f, .45f, .4f, .32f, .28f, .3f, .26f};
            const float p = calm ? 4.f : float(std::fmod(t, 5.4)), peak = 11.5f / 25;
            const bool jumped = p >= 3.f;
            auto heat = [&](float fx) {
              const float x = std::clamp(fx, 0.f, 1.f) * 25 - .5f; const int i0 = std::clamp(int(std::floor(x)), 0, 24), i1 = std::min(i0 + 1, 24);
              const float kk = (1 - std::cos(std::clamp(x - std::floor(x), 0.f, 1.f) * 3.14159f)) * .5f;
              return H[i0] * (1 - kk) + H[i1] * kk;
            };
            if (settings.mostWatched) {
              const float hh = 36, base = by - 4, reveal = std::clamp(p / 1.3f, 0.f, 1.f);
              float lx = bx, ly = base - heat(0) * hh;
              for (float x = bx; x < bx + bw * reveal; x += 3) {
                const float v = heat((x + 1.5f - bx) / bw), top = base - std::max(1.5f, v * hh);
                gfx::rect(g, x, top, 3.6f, base - top, ui::alpha(white, .14f * e), 0);
                gfx::strokeSegment(g, lx, ly, x + 1.5f, top, 1.4f, ui::alpha(white, .6f * e));
                lx = x + 1.5f; ly = top;
              }
              if (p >= 1.4f && !jumped) {
                const float kx = bx + bw * peak, ky = base - heat(peak) * hh - 12, pop = std::min(1.f, (p - 1.4f) / .3f);
                gfx::rect(g, kx - 8 * pop, ky - 8 * pop, 16 * pop, 16 * pop, ui::alpha(gold, e), 8 * pop);
                if (pop >= 1) progui::star(g, kx, ky, 5.5f, rgb(0x18181b));
              }
              glowGlyph(sx + sw - 46, sy + 10, "L3", gold, p >= 2.6f && p < 3.f ? 1.f : 0.f);
              if (jumped) {
                const std::string msg = std::string(tr(K::MostWatchedJump)) + " \xC2\xB7 " + fmtTime(peak * DUR);
                const float mw = gfx::textWidth(g, ui::F_TINY, msg) + 24, a = std::min(1.f, (p - 3.f) / .3f) * e;
                gfx::rect(g, sx + sw / 2 - mw / 2, sy + 12, mw, 24, ui::alpha(rgb(0x18181b), .92f * a), 12);
                gfx::text(g, ui::F_TINY, msg, sx + sw / 2, sy + 15, ui::alpha(white, a), 1);
              }
            }
            bar(settings.mostWatched && jumped ? peak : .12f);
          } else {
            // pistas do controle no estilo escolhido, no tamanho real; se não cabem as três, mostra menos
            PadHint hs[3] = {{"Y", XY, tr(K::PlayerQuality), 0, tr(K::HintWhereY)}, {"R3", blue, tr(K::PipHint), 1, tr(K::HintWhereRS)},
                             {"L3", gold, tr(K::MostWatched), 2, tr(K::HintWhereLS)}};
            const int st = std::clamp(settings.hintStyle, 0, HINTS_STYLES - 1);
            auto widthOf = [&](int m) {
              float w = st == HINTS_POINTER ? 110.f : 0.f;
              for (int i = 0; i < m; ++i) {
                float lw = gfx::textWidth(g, ui::F_SMALL, hs[i].label);
                if (st == HINTS_ANIMATED) lw = std::max(lw, gfx::textWidth(g, ui::F_TINY, hs[i].where));
                w += glyphWidth(g, hs[i].btn) + 8 + lw + (st == HINTS_MINI ? 81 : 26);
              }
              return w;
            };
            int n = 3; while (n > 1 && widthOf(n) > sw - 20) --n;
            const uint64_t since0 = now - playerBarAt, loop = st == HINTS_POINTER ? 1600ull * 3 * uint64_t(n) : 4000ull;
            padHints(g, sx + 12, by - 44, hs, n, st, now, now - since0 % loop);
            bar(.4f);
            // os quatro estilos, o escolhido em destaque
            static const K names[HINTS_STYLES] = {K::HintStyleClassic, K::HintStyleMini, K::HintStylePointer, K::HintStyleAnimated};
            float tot = 0; for (K nk : names) tot += gfx::textWidth(g, ui::F_TINY, tr(nk)) + 18 + 6;
            float nx = PX + PW / 2 - (tot - 6) / 2;
            for (int i = 0; i < HINTS_STYLES; ++i) {
              const float nw = gfx::textWidth(g, ui::F_TINY, tr(names[i])) + 18;
              gfx::rect(g, nx, py + ph - 34, nw, 22, ui::alpha(i == st ? white : rgb(0x18181b), e), 11);
              gfx::text(g, ui::F_TINY, tr(names[i]), nx + nw / 2, py + ph - 31, ui::alpha(i == st ? ui::INK : ui::MUTED, e), 1);
              nx += nw + 6;
            }
          }
          if (settingsRow != 36) gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
        } else if (settingsRow == 38 || settingsRow == 39 || settingsRow == 40 || settingsRow == 41 || settingsRow == 42 || (settingsRow >= 43 && settingsRow <= 46)) {
          // 38: tres canciones a volúmenes distintos; igualadas, quedan a la misma altura.
          // 39: dos canciones seguidas; con transición, la primera baja y la siguiente entra suave.
          const float sx = PX + 22, sy = py + 26, sw = PW - 44, sh = ph - 84, tt = float(t);
          const Color white = rgb(0xffffff);
          if (settingsRow == 38) {
            static const float vol[3] = {.32f, 1.f, .58f}; static const uint32_t cols[3] = {0xa855f7, 0xff5a52, 0x22d3ee};
            static float shown[3] = {.32f, 1.f, .58f};
            const float cw = (sw - 24) / 3;
            for (int c = 0; c < 3; ++c) {
              const float target = settings.musicLevel ? .62f : vol[c];
              shown[c] += (target - shown[c]) * std::min(1.f, .08f * ui::dt60);
              for (int i = 0; i < 16; ++i) {
                const float a = .5f + .5f * std::sin(tt * 6 + i * .9f + c * 2.1f), bh = std::max(4.f, sh * shown[c] * (.3f + .7f * a));
                gfx::rect(g, sx + c * (cw + 12) + i * (cw / 16), sy + sh - bh, cw / 16 - 3, bh, ui::alpha(rgb(cols[c]), e), 2);
              }
            }
            if (settings.musicLevel) gfx::rect(g, sx, sy + sh - sh * .62f - 2, sw, 2, ui::alpha(white, .55f * e), 1);
          } else if (settingsRow == 39) {
            const float F = float(settings.musicFade), cut = sx + sw * .5f, ramp = sw * .045f * F;
            auto volA = [&](float x) { return x < cut - ramp ? 1.f : x > cut ? 0.f : (cut - x) / std::max(1.f, ramp); };
            auto volB = [&](float x) { return x < cut ? 0.f : x > cut + ramp * .6f ? 1.f : (x - cut) / std::max(1.f, ramp * .6f); };
            const float play = sx + std::fmod(tt * .18f, 1.f) * sw;
            for (float x = sx; x < sx + sw; x += 6) {
              const float w1 = .55f + .45f * std::sin(x * .13f + tt * 4), a = volA(x), b = volB(x);
              if (a > 0) gfx::rect(g, x, sy + sh / 2 - sh * .4f * a * w1, 4, sh * .8f * a * w1, ui::alpha(rgb(0xff5a52), (x < play ? 1.f : .45f) * e), 2);
              if (b > 0) gfx::rect(g, x, sy + sh / 2 - sh * .4f * b * w1, 4, sh * .8f * b * w1, ui::alpha(rgb(0x22d3ee), (x < play ? 1.f : .45f) * e), 2);
            }
            gfx::rect(g, play - 1, sy - 6, 2, sh + 12, ui::alpha(white, .8f * e), 1);
          } else if (settingsRow == 42) {
            // 42: las tres disposiciones en miniatura; la elegida se ve encendida y su foco salta de botón en botón.
            const float cw = (sw - 24) / 3, ch = sh;
            const int hop = int(tt * 1.6f);
            for (int k = 0; k < 3; ++k) {
              const bool selK = settings.musicButtons == k; const float x0 = sx + k * (cw + 12), a = selK ? 1.f : .4f;
              gfx::rect(g, x0, sy, cw, ch, ui::alpha(selK ? rgb(0x26262c) : rgb(0x18181b), e), 12);
              if (selK) { gfx::rect(g, x0 - 2, sy - 2, cw + 4, 3, ui::alpha(rgb(0xff2d55), e), 1); }
              const float m = x0 + cw / 2, ty = sy + 16, by = sy + 42;
              gfx::rect(g, x0 + 10, ty, cw * .5f, 7, ui::alpha(white, .8f * a * e), 3);
              gfx::rect(g, x0 + 10, ty + 11, cw * .3f, 5, ui::alpha(ui::MUTED, a * e), 2);
              gfx::rect(g, x0 + 10, by, cw - 20, 3, ui::alpha(rgb(0x3f3f46), e), 1);
              gfx::rect(g, x0 + 10, by, (cw - 20) * .35f, 3, ui::alpha(rgb(0xff2d55), a * e), 1);
              std::vector<std::pair<float, float>> dots; std::vector<float> sizes;
              auto dot = [&](float x, float y, float r) { dots.push_back({x, y}); sizes.push_back(r); };
              const float r1 = by + 30;
              if (k == 0) { for (int i = 0; i < 10; ++i) dot(x0 + 14 + i * (cw - 28) / 9, r1, i == 2 ? 9 : 4); }
              else if (k == 1) {
                dot(x0 + cw - 30, ty + 6, 4); dot(x0 + cw - 16, ty + 6, 4);
                for (int i = -2; i <= 2; ++i) dot(m + i * 22, r1, i == 0 ? 12 : 5);
                for (int i = -1; i <= 1; ++i) dot(m + i * 20, r1 + 30, 4);
              } else {
                dot(x0 + 16, r1, 4); dot(x0 + 30, r1, 4);
                for (int i = -1; i <= 1; ++i) dot(m + i * 22, r1, i == 0 ? 11 : 5);
                dot(x0 + cw - 30, r1, 4); dot(x0 + cw - 16, r1, 4);
              }
              if (k == 1) gfx::rect(g, m - 32, r1 + 22, 64, 16, ui::alpha(rgb(0x2e2e35), a * e), 8);
              const int focusI = selK ? hop % (int)dots.size() : -1;
              for (size_t i = 0; i < dots.size(); ++i) {
                const float r = sizes[i]; const bool play = r >= 9;
                if ((int)i == focusI) gfx::rect(g, dots[i].first - r - 4, dots[i].second - r - 4, 2 * r + 8, 2 * r + 8, ui::alpha(white, .9f * e), r + 4);
                gfx::rect(g, dots[i].first - r, dots[i].second - r, 2 * r, 2 * r, ui::alpha(play ? rgb(0xff2d55) : rgb(0xd4d4d8), a * e), r);
              }
              static const K names[3] = {K::MusicButtonsClassic, K::MusicButtonsA, K::MusicButtonsB};
              gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(names[k]), cw - 12), m, sy + ch - 22, ui::alpha(selK ? white : ui::MUTED, e), 1);
            }
          } else if (settingsRow >= 43 && settingsRow <= 46) {
            // 43-46: pantalla de canción en miniatura; solo la animación de esta fila se mueve (gris si está apagada).
            const bool on = settings.musicVisual && (settingsRow==43 ? settings.visBars : settingsRow==44 ? settings.visAura : settingsRow==45 ? settings.visPulse : settings.visEq);
            static float lit = 1; lit += ((on ? 1.f : 0.f) - lit) * std::min(1.f, .1f * ui::dt60);
            const float beat = std::pow(.5f + .5f * std::sin(tt * 7.f), 6.f);
            const Color hue = ui::mix(rgb(0xff2d55), rgb(0xa855f7), .5f + .5f * std::sin(tt * .7f));
            const float cs0 = 104, ccx = sx + 70, ccy = sy + 62;
            if (settingsRow == 43) {  // barras bajo la portada
              const int N = 22; const float bw = 150.f / N, base = sy + sh;
              for (int i = 0; i < N; ++i) {
                const float lv = .5f + .5f * std::sin(tt * 5 + i * .6f) * std::sin(tt * 2.1f + i * .3f), bh = 6 + 46 * (lit * lv + (1 - lit) * .08f);
                gfx::rect(g, sx + i * bw, base - bh, bw - 2, bh, ui::alpha(ui::mix(rgb(0x52525b), hue, lit), (.35f + .5f * lit) * e), 2);
              }
            }
            if (settingsRow == 44) for (int r = 3; r >= 1; --r) {  // brillo alrededor
              const float gr = (r * 9 + beat * 10) * lit;
              gfx::rect(g, ccx - cs0 / 2 - gr, ccy - cs0 / 2 - gr, cs0 + 2 * gr, cs0 + 2 * gr, ui::alpha(hue, .13f * lit * e), 14 + gr);
            }
            const float cs = cs0 * (settingsRow == 45 ? 1 + .07f * beat * lit : 1.f);
            gfx::rect(g, ccx - cs / 2, ccy - cs / 2, cs, cs, ui::alpha(rgb(0x3b3b44), e), 10);
            gfx::rect(g, ccx - 8, ccy + 4, 12, 10, ui::alpha(white, .8f * e), 5);
            gfx::rect(g, ccx + 2, ccy - 18, 4, 26, ui::alpha(white, .8f * e), 2);
            gfx::rect(g, ccx + 2, ccy - 18, 12, 4, ui::alpha(white, .8f * e), 2);
            gfx::rect(g, ccx - 46, ccy + 64, 92, 7, ui::alpha(white, .7f * e), 3);
            const float qx = sx + 160, qw = sw - 160;
            for (int r = 0; r < 4; ++r) {  // cola; la fila actual lleva el ecualizador
              const float ry = sy + 8 + r * 38; const bool cur = r == 0;
              if (cur) gfx::rect(g, qx - 6, ry - 4, qw + 6, 36, ui::alpha(rgb(0x26262c), e), 8);
              gfx::rect(g, qx, ry, 28, 28, ui::alpha(rgb(0x3f3f46), e), 5);
              gfx::rect(g, qx + 38, ry + 5, qw * (cur ? .55f : .45f), 7, ui::alpha(cur ? rgb(0xff5a52) : rgb(0xd4d4d8), .8f * e), 3);
              gfx::rect(g, qx + 38, ry + 17, qw * .3f, 5, ui::alpha(ui::MUTED, e), 2);
              if (cur && settingsRow == 46) for (int k = 0; k < 4; ++k) {
                const float h = 4 + 16 * (lit * (.5f + .5f * std::sin(tt * 9 + k * 1.7f)) + (1 - lit) * .15f);
                gfx::rect(g, qx + 4 + k * 6, ry + 24 - h, 4, h, ui::alpha(ui::mix(rgb(0x71717a), rgb(0xff2d55), lit), e), 1);
              }
            }
          } else if (settingsRow == 40) {
            // 40: carátula con brillo que late y barras que bailan; apagado, todo quieto y gris.
            static float on40 = 1; on40 += ((settings.musicVisual ? 1.f : 0.f) - on40) * std::min(1.f, .1f * ui::dt60);
            const float beat = std::pow(.5f + .5f * std::sin(tt * 7.f), 6.f) * on40, cs = 92 * (1 + .05f * beat);
            const float ccx = sx + sw / 2, ccy = sy + 54;
            const Color hue = ui::mix(rgb(0xff2d55), rgb(0xa855f7), .5f + .5f * std::sin(tt * .7f));
            for (int r = 3; r >= 1; --r) gfx::rect(g, ccx - cs / 2 - r * 9 * on40 - beat * 8, ccy - cs / 2 - r * 9 * on40 - beat * 8, cs + 2 * (r * 9 * on40 + beat * 8), cs + 2 * (r * 9 * on40 + beat * 8), ui::alpha(hue, .10f * on40 * e), 18 + r * 9);
            gfx::rect(g, ccx - cs / 2, ccy - cs / 2, cs, cs, ui::alpha(ui::mix(rgb(0x3f3f46), rgb(0xff2d55), .35f + .4f * on40), e), 12);
            gfx::rect(g, ccx - 9, ccy + 4, 14, 11, ui::alpha(white, e), 6);
            gfx::rect(g, ccx + 2, ccy - 20, 4, 30, ui::alpha(white, e), 2);
            gfx::rect(g, ccx + 2, ccy - 20, 14, 5, ui::alpha(white, e), 2);
            const int N = 28; const float bw = sw / N, base = sy + sh;
            for (int i = 0; i < N; ++i) {
              const float lv = .5f + .5f * std::sin(tt * 5 + i * .55f) * std::sin(tt * 2.3f + i * .21f);
              const float bh = 6 + (sh * .34f) * (on40 * (lv * (1 - i / float(N) * .45f) + beat * .25f) + (1 - on40) * .08f);
              gfx::rect(g, sx + i * bw, base - bh, bw - 3, bh, ui::alpha(ui::mix(rgb(0x52525b), ui::mix(rgb(0xff2d55), rgb(0xffd23f), i / float(N)), on40), e), 2);
            }
          } else {
            // 41: letra estilo karaoke; activada, la línea actual se llena palabra por palabra; apagada, texto plano.
            static const char* lines[4] = {"La la la, esta es la canci\xC3\xB3n", "que suena en tu Xbox", "canta conmigo esta noche", "hasta que salga el sol"};
            const float cyc = std::fmod(tt / 2.6f, 4.f); const int cur = int(cyc); const float frac = cyc - cur;
            const float cx2 = sx + sw / 2;
            if (settings.musicSync) {
              for (int k = -1; k <= 1; ++k) {
                const int li = (cur + k + 4) % 4; const float y = sy + sh / 2 - 14 + k * 62;
                if (k == 0) {
                  musicfun::karaokeLine(g, ui::F_H2, lines[li], cx2, y - 6, std::min(1.f, frac * 1.15f), ui::alpha(rgb(0xff5aa0), e), ui::alpha(rgb(0xffffff), .4f * e));
                } else gfx::text(g, ui::F_CHAN, lines[li], cx2, y + 10, ui::alpha(ui::MUTED, .75f * e), 1);
              }
              gfx::rect(g, PX + PW / 2 - 70, py + ph - 36, 140, 22, ui::alpha(rgb(0xff2d55), .9f * e), 11);
              gfx::text(g, ui::F_TINY, "KARAOKE \xC2\xB7 LRCLIB", PX + PW / 2, py + ph - 33, ui::alpha(white, e), 1);
            } else {
              const float off = std::fmod(tt * 14.f, 56.f);
              for (int k = 0; k < 5; ++k) {
                const float y = sy + 6 + k * 40 - off * .7f;
                if (y < sy - 4 || y > sy + sh - 16) continue;
                gfx::text(g, ui::F_CHAN, lines[(k + int(tt * 14.f / 56.f)) % 4], cx2, y, ui::alpha(ui::MUTED, e), 1);
              }
            }
          }
          gfx::text(g, ui::F_SMALL, tr(K::PreviewLabel), PX + 16, py + ph - 32, ui::alpha(ui::MUTED, e));
          gfx::text(g, ui::F_SMALL, valueOf(settingsRow), PX + PW - 16, py + ph - 32, ui::alpha(ui::TEXT, e), 2);
        } else {
          groupIcon(setGroup, PX + PW / 2, py + 78, 56 * (1 + .06f * press), ui::alpha(gc, e), true);
          gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, tr(labels[settingsRow]), PW - 40), PX + PW / 2, py + 132, ui::alpha(ui::TEXT, e), 1);
          gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, valueOf(settingsRow), PW - 40), PX + PW / 2, py + 164 - press * 4, ui::alpha(gc, e), 1);
        }
      }
      if (settingsRow==19) {  // prévia do estilo do seletor
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f); appear=1-(1-appear)*(1-appear);
        float pw=PW;
        selectorPreview(g,settings.rgbSelector,ui::W-64-pw,listY,pw,appear,tr(K::PreviewLabel),tr(settings.rgbSelector ? K::SelectorRgb : K::SelectorClassic));
      }
      if (settingsRow==2 || settingsRow==5 || settingsRow==6 || settingsRow==7 || settingsRow==8 || settingsRow==9 || settingsRow==15 || settingsRow==18 || settingsRow==22) {  // prévias de utilidade média
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f); appear=1-(1-appear)*(1-appear);
        float pw=PW, px=ui::W-64-pw, py=listY;
        static float shortsShown=-1, timerFill=0; if (shortsShown<0) shortsShown=settings.hideShorts ? 0.f : 1.f;
        if (settingsRow==2) {
          int h=playback::ceiling(settings.videoMode);
          qualityPreview(g,settings.videoMode,px,py,pw,appear,tr(K::PreviewLabel),tr(videoModeLabel(settings.videoMode)),tr(K::QualityLoad),
                         tr(h>=720 ? K::LevelHigh : h>=480 ? K::LevelMedium : K::LevelLow),tr(K::QualityData),tr(K::OutputRecommended));
        } else if (settingsRow==5) {
          languagePreview(g,settings.lang,px,py,pw,appear,now,playerBarAt,tr(K::PreviewLabel),
                          tr(settings.lang==i18n::Lang::AR ? K::Arabic : settings.lang==i18n::Lang::ES ? K::Spanish : settings.lang==i18n::Lang::PT ? K::Portuguese : K::English));
        } else if (settingsRow==6) {
          int minutes=sleepChoice==0 ? 0 : sleepChoice==7 ? -1 : sleepMinutes[std::clamp(sleepChoice,0,6)];
          std::string line;
          if (minutes==0) line=tr(K::SleepStaysOn);
          else if (minutes<0) line=tr(K::SleepAtEnd);
          else { std::string at=clockIn(minutes*60.0); line=at.empty() ? std::string(tr(K::SleepIn))+std::to_string(minutes)+" min" : std::string(tr(K::SleepAtTime))+at; }
          timerPreview(g,minutes,timerFill,px,py,pw,appear,tr(K::PreviewLabel),sleepLabel(sleepChoice).c_str(),line);
        } else if (settingsRow==9) {
          outputPreview(g,settings.outputHeight,px,py,pw,appear,now,playerBarAt,tr(K::PreviewLabel),(std::to_string(settings.outputHeight)+"p").c_str(),
                        tr(K::OutputPixels),tr(K::OutputGpuLoad),tr(K::OutputRecommended),tr(K::Output1080Warn),tr(K::Output1080Line));
        } else if (settingsRow==7) {
          shortsPreview(g,settings.hideShorts,shortsShown,px,py,pw,appear,tr(K::PreviewLabel),tr(settings.hideShorts ? K::SettingShortsHide : K::SettingShortsRow));
        } else if (settingsRow==8) {
          reportsPreview(g,settings.errorReports,px,py,pw,appear,now,tr(K::PreviewLabel),tr(settings.errorReports ? K::SettingOn : K::SettingOff));
        } else if (settingsRow==15) {
          sponsorPreview(g,settings.sponsorBlock,px,py,pw,appear,now,tr(K::PreviewLabel),tr(sponsorblock::modeLabel(settings.sponsorBlock)),tr(K::SponsorSkip));
        } else if (settingsRow==18) {
          soundPreview(g,settings.uiSounds,px,py,pw,appear,now,playerBarAt,tr(K::PreviewLabel),
                       tr(settings.uiSounds==0 ? K::SettingOff : settings.uiSounds==2 ? K::SoundBubble : K::SoundClassic));
        } else {
          static uint64_t sizeAt=0; static long long thumbsUsed=0, mediaUsed=0;
          if (now>=sizeAt) { thumbsUsed=diskcache::thumbs.used(); mediaUsed=diskcache::media.used(); sizeAt=now+1000; }
          std::string total=std::to_string((thumbsUsed+mediaUsed)>>20)+" / "+std::to_string((thumbsCacheBytes+mediaCacheBytes)>>20)+" MB";
          cachePreview(g,thumbsUsed,mediaUsed,px,py,pw,appear,tr(K::PreviewLabel),total.c_str(),tr(K::CacheThumbs),tr(K::CacheVideo),tr(K::CacheFree));
        }
      }
      if (settingsRow==1 || settingsRow==11 || settingsRow==12 || settingsRow==21) {  // prévias novas
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f); appear=1-(1-appear)*(1-appear);
        float pw=PW, px=ui::W-64-pw, py=listY;
        static float fitShown=-1; static AnimPreview animState; if (fitShown<0) fitShown=settings.videoFill ? 1.f : 0.f;
        if (settingsRow==1) gridPreview(g,ui::columns(settings.cols),px,py,pw,appear,now,playerBarAt,tr(K::PreviewLabel),std::to_string(settings.cols).c_str());
        else if (settingsRow==11) textPreview(g,ui::large,px,py,pw,appear,now,playerBarAt,tr(K::PreviewLabel),tr(std::max(settings.textSize, g.extent.height<=576 ? 1 : 0)==2 ? K::TextLarger : ui::large ? K::TextLarge : K::TextNormal),
                                              tr(K::PreviewSampleTitle),tr(K::PreviewSampleMeta),tr(K::Home),tr(K::Search),tr(K::Settings));
        else if (settingsRow==12) fitPreview(g,settings.videoFill,fitShown,px,py,pw,appear,tr(K::PreviewLabel),tr(settings.videoFill ? K::VideoFitFill : K::VideoFitLetterbox),tr(K::PreviewCut));
        else {
          const K names[]={K::AnimationsFull,K::AnimationsAuto,K::AnimationsReduced,K::AnimationsOff};
          const K lines[]={K::AnimLineFull,K::AnimLineAuto,K::AnimLineReduced,K::AnimLineOff};
          int level=std::clamp(settings.animations,0,3);
          animPreview(g,animState,level,px,py,pw,appear,now,tr(K::PreviewLabel),tr(names[level]),tr(lines[level]));
        }
      }
      if (settingsRow==24 || (settingsRow>=49 && settingsRow<=53)) {  // prévia do som envolvente: sala vista de cima com os alto-falantes do modo
        const K names[]={K::SurroundStereo,K::SurroundWide,K::Surround3D,K::Surround51};
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f); appear=1-(1-appear)*(1-appear);
        float pw=PW;
        std::string name=tr(names[std::clamp(settings.surround,0,3)]);
        int focus=0x3F;
        if (settingsRow==49) name=valueOf(49);
        if (settingsRow>=50 && settingsRow<=53) {  // 6.6: acende o alto-falante que está tocando a prueba
          static const K spk[6]={K::SpkFL,K::SpkFR,K::SpkC,K::SpkLFE,K::SpkBL,K::SpkBR};
          const bool sounding = spkTest.on || now-spkTest.litAt < 1100;
          focus = sounding ? spkTest.mask : 0x3F;
          if (sounding && spkTest.on) for (int c=0;c<6;++c) if (spkTest.mask==1<<c) name=tr(spk[c]);
          if (settingsRow>=51) name=std::string(tr(settingsRow==51?K::SpkC:settingsRow==52?K::SpkRears:K::SpkLFE))+" · "+valueOf(settingsRow);
        }
        int depth = settingsRow==49 || (settingsRow==24 && settings.surround==audio::SURROUND51) ? settings.surroundLevel : -1;
        float testU = -1;
        if (settingsRow>=50 && settingsRow<=53) {
          if (spkTest.on) testU = std::clamp(1.f - float(int64_t(spkTest.next) - int64_t(now)) / 1500.f, 0.f, 1.f);
          else if (now - spkTest.litAt < 1100) testU = float(now - spkTest.litAt) / 1000.f;
        }
        surroundPreview(g,settingsRow>=50?int(audio::SURROUND51):settings.surround,ui::W-64-pw,listY,pw,appear,now,playerBarAt,tr(K::PreviewLabel),name.c_str(),focus,depth,testU);
      }
      if (settingsRow==25) {  // prévia do selo ULTRA: o topo da Home com o estilo escolhido
        const K names[]={K::UltraRainbow,K::UltraRed,K::UltraType,K::UltraGold,K::UltraXbox,K::UltraWave,K::UltraGlitch};
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f); appear=1-(1-appear)*(1-appear);
        float pw=PW, px=ui::W-64-pw, py=listY;
        float k=previewFrame(g,px,py,pw,appear,tr(K::PreviewLabel),tr(names[std::clamp(settings.ultraStyle,0,ULTRA_COUNT-1)]));
        wordmark(g,px+26,py+(720*k-40)/2-6,appear,rgb(0x111115));
        for (int c=0;c<4;++c) gfx::rect(g,px+26+c*86,py+(720*k)/2+44,74,26,ui::alpha(c==0 ? rgb(0xffffff) : rgb(0x27272a),appear),13);
      }
      if (settingsRow==26) {  // prévia da intro: o próprio vídeo dentro da moldura
        const K names[]={K::IntroOff,K::IntroParticles,K::IntroRings,K::IntroWarp,K::IntroSweep,K::IntroOrb,K::IntroTv,K::IntroBounce,K::IntroFireworks,K::IntroRandom};
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f); appear=1-(1-appear)*(1-appear);
        float pw=PW, px=ui::W-64-pw, py=listY;
        float k=previewFrame(g,px,py,pw,appear,tr(K::PreviewLabel),tr(names[std::clamp(settings.intro,0,intro::CHOICES-1)]));
        if (settings.intro==intro::OFF) gfx::text(g,ui::F_SMALL,tr(K::IntroOffPreview),px+pw/2,py+720*k/2-10,ui::alpha(ui::MUTED,appear),1);
        else if (introMode==2 && introTex.ready) { introOnScreen=true; g.video=&introTex; gfx::videoQuad(g,px,py,pw,720*k,appear); }
      }
      if (settingsRow==20 || settingsRow==27) {  // prévia do estilo da barra: aparece e "pula" a cada troca
        const K names[]={K::BarClassic,K::BarAndroid,K::BarGlass,K::BarMinimal,K::BarX360,K::BarNeon};
        float since=float(now-playerBarAt)/1000.f, appear=std::clamp(since/0.25f,0.f,1.f);
        appear=1-(1-appear)*(1-appear);
        float pw=PW;
        barPreview(g,settings.playerBar,ui::W-64-pw,listY,pw,t,appear,tr(K::PreviewLabel),tr(names[std::clamp(settings.playerBar,0,5)]));
      }
    }

    if (screen == SETTINGS && speakerPicker.open) { glow(); speakerPicker.draw(g,settings.lang,speakerChoice); }

    if (screen == NAV) {
      nav.draw(g, thumbs, thumbsWorker, frame, now, settings.lang, !railFocus, settings.hideShorts); accountPhoto();
      // Música: el mismo chip del Progreso de Inicio, entre el título y las pestañas
      if (!nav.pages.empty() && nav.page().kind == "music" && !ui::narrow && !ui::large && introMode != 1) {
        const auto& mp = nav.page();
        const std::string mt = mp.displayTitle.empty() ? std::string(tr(K::Music)) : mp.displayTitle;
        const float cx = 136 + std::max(gfx::textWidth(g, ui::F_BIG, mt), mp.musicLabel.empty() ? 0.f : gfx::textWidth(g, ui::F_TINY, mp.musicLabel)) + 28;
        progressUI.drawChip(g, settings.lang, t, cx, 22, 650 - 24 - cx);
      }
    }

    if (screen == PLAYER && nav.musicNow) {
      nav.rating = likeState; nav.railHasFocus = railFocus;
      nav.drawNow(g, thumbs, thumbsWorker, playing, pl.position(), pl.duration, pl.paused, pl.waiting(),
          pl.state == player::FAILED ? i18n::playerError(pl.error) : K::None, frame, settings.lang);
      // Pistas: A, B y Start siempre; las demás mientras quepan (4:3 y texto grande)
      const NowLayout L = nowLayout(g.rtlText);
      const bool queue = nav.nowZone == MusicNavigation::ZoneQueue, move = queue && nav.tab == 0 && nav.localQueue;
      struct NowHint { const char* btn; Color c; std::string text; int priority; bool hot = false, fresh = false; };  // 6.4: hot = pílula animada (Karaoke, Fiesta); fresh = ainda dá +EXP na primeira vez
      std::vector<NowHint> row = {{"A", XA, tr(K::Open), 0}, {"B", XB, tr(K::Back), 0}, {"Start", XG, tr(pl.paused ? K::Resume : K::Pause), 1},  // 6.5.1: sem espaço, sai antes de Karaoke e Fiesta (o Play grande pausa)
                                  {"LB RB", XG, tr(K::CtlPrevNext), 2}, {"LT RT", XG, tr(K::ShelfTabs), 3},
                                  {"View", XG, tr(move ? K::MusicMoveTrack : K::CtlSongVideo), 1}, {"Y", XY, tr(K::Karaoke), 1, true, progress.firstTryOpen(0)}};
      if (!(queue && nav.tab == 2 && nav.localQueue)) row.push_back({"X", XX, tr(K::Party), 1, true, progress.firstTryOpen(1)});
      if (queue && nav.tab == 2 && nav.localQueue) row.push_back({"X", XX, tr(K::CtlAddQueue), 1});
      if (nav.nowZone == MusicNavigation::ZoneSeek) row.push_back({tr(K::BtnHorizontal), XG, tr(K::MusicSeekBar), 0});
      const std::string freshXp = "+" + std::to_string(prog::Progress::FIRST_TRY_XP) + " EXP";
      const float freshW = gfx::textWidth(g, ui::F_BADGE, freshXp) + 14 + 10, hotW = 26;  // selo; folga da pílula
      auto widthOf = [&]() { float w = 0; for (const auto& h : row) w += gfx::textWidth(g, ui::F_KEY, h.btn) + gfx::textWidth(g, ui::F_SMALL, h.text.c_str()) + 60 + (h.hot ? hotW : 0) + (h.fresh ? freshW : 0); return w; };
      while (row.size() > 3 && ui::X0 + widthOf() > ui::W - 48) {
        size_t drop = 0;
        for (size_t k = 1; k < row.size(); ++k) if (row[k].priority > row[drop].priority) drop = k;
        if (row[drop].priority <= 1) {  // antes de tirar uma pista, tira o selo "+20 EXP" (Karaoke e Fiesta continuam à vista)
          bool shrunk = false;
          for (auto& h : row) if (h.fresh) { h.fresh = false; shrunk = true; break; }
          if (shrunk) continue;
        }
        row.erase(row.begin() + (long)drop);
      }
      float hx = ui::X0;
      for (const auto& h : row) {
        if (!h.hot) { hx = hint(g, hx, L.hintY, h.btn, h.c, h.text.c_str()); continue; }
        // 6.4: Karaoke e Fiesta: pílula na cor do botão que respira e texto claro; até a primeira abertura, selo dourado "+20 EXP"
        const float d = ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24.f, gw = glyphWidth(g, h.btn);
        const float lw = gfx::textWidth(g, ui::F_SMALL, h.text.c_str()), xw = gfx::textWidth(g, ui::F_BADGE, freshXp) + 14, bh = g.fonts[ui::F_BADGE].lineH + 6;
        const float x0 = hx - 8, y0 = L.hintY - 5, ph = d + 10, pw = gw + 8 + lw + (h.fresh ? 10 + xw : 0) + 14;
        const float pulse = ui::reduced() ? .5f : .5f + .5f * std::sin(float(t) * 3.2f + (h.c.b > h.c.r ? 1.6f : 0.f));
        if (!ui::reduced()) gfx::rect(g, x0 - 4, y0 - 4, pw + 8, ph + 8, ui::alpha(h.c, .10f + .16f * pulse), ph / 2 + 4, 8);
        gfx::hgrad(g, x0, y0, pw, ph, ui::alpha(h.c, .30f + .10f * pulse), ui::alpha(h.c, .10f), ph / 2);
        buttonGlyph(g, hx, L.hintY, h.btn, h.c);
        gfx::text(g, ui::F_SMALL, h.text.c_str(), hx + gw + 8, L.hintY + 2, ui::TEXT);
        const float bx = hx + gw + 8 + lw + 10, by = L.hintY + (d - bh) / 2 - (ui::reduced() ? 0.f : 1.5f * pulse);
        if (h.fresh) gfx::hgrad(g, bx, by, xw, bh, rgb(0xffd23f), rgb(0xff9f0a), bh / 2);
        if (h.fresh) gfx::text(g, ui::F_BADGE, freshXp, bx + xw / 2, by + (bh - g.fonts[ui::F_BADGE].lineH) / 2, rgb(0x3b2300), 1);
        hx = x0 + pw + 26;
      }
      if (progress.active && progress.welcomed && !kara.open) {
        // Reto musical del día, arriba a la derecha: anillo, qué falta y la EXP; al completarlo brilla en dorado
        const int kind = progress.musicChalKind(), target = prog::Progress::musicChalTarget(kind), val = std::min(progress.musicChalValue(), target);
        static const K keys[3] = {K::MusicChalMin, K::MusicChalSongs, K::MusicChalArtists};
        char line[120]; std::snprintf(line, sizeof line, tr(keys[kind]), target);
        const bool done = progress.mDayDone; const Color gold = rgb(0xffd23f);
        const float w = 340, h = 52, x = ui::W - 40 - w, y = 12, fr = float(val) / float(std::max(1, target));
        if (done) gfx::rect(g, x - 6, y - 6, w + 12, h + 12, ui::alpha(gold, .10f + .06f * float(std::sin(now / 300.0))), 22);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, .94f), 16);
        const float cx = x + 28, cy = y + h / 2;
        gfx::arc(g, cx, cy, 15, 5, 1, ui::SURFACE2, ui::SURFACE2);
        gfx::arc(g, cx, cy, 15, 5, std::max(.02f, fr), done ? gold : ui::A1, done ? gold : ui::A2);
        if (done) { gfx::strokeSegment(g, cx - 6, cy, cx - 1, cy + 5, 3, gold); gfx::strokeSegment(g, cx - 1, cy + 5, cx + 7, cy - 5, 3, gold); }
        else gfx::text(g, ui::F_BADGE, std::to_string(val), cx, cy - g.fonts[ui::F_BADGE].size / 2 - 1, ui::TEXT, 1);
        const std::string xp = done ? std::string(tr(K::MusicChalDone)) : "+" + std::to_string(progress.musicChalXp()) + " EXP";
        const float xw = gfx::textWidth(g, ui::F_SMALL, xp);
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(K::MusicChallenge), w - 80 - xw), x + 54, y + 7, gold);
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, done ? progui::ProgressUI::fmtS(tr(K::MusicChalIn), prog::countdown(prog::secsToMidnight())) : std::string(line), w - 80 - xw), x + 54, y + 25, ui::TEXT);
        gfx::text(g, ui::F_SMALL, xp, x + w - 14, y + 16, done ? gold : ui::A2, 2);
      }
    }
    if (screen == PLAYER && nav.musicNow && kara.open) {
      musicfun::StageInfo st;
      st.title = playing.title; st.artist = playing.channel; st.synced = &kara.synced; st.plain = &kara.plain; st.searching = kara.searching;
      st.pos = pl.position(); st.duration = pl.duration; st.paused = pl.paused; st.sung = progress.mKar; st.lang = settings.lang; st.now = now; st.openAt = kara.openAt;
      musicfun::drawStage(g, musicVis, st, [&](float cx, float cy, float cs) { Navigation::artwork(g, thumbs, thumbsWorker, nav.nowImage.empty() ? playing.id : nav.nowImage, frame, cx, cy, cs, cs, true); });
      float hx = ui::W - 40;
      const std::pair<const char*, std::pair<Color, K>> hs[4] = {{"B", {XB, K::Back}}, {"X", {XX, K::Party}}, {"LB RB", {XG, K::CtlPrevNext}}, {"Start", {XG, pl.paused ? K::Resume : K::Pause}}};
      float tw = 0; for (const auto& h : hs) tw += gfx::textWidth(g, ui::F_KEY, h.first) + gfx::textWidth(g, ui::F_SMALL, tr(h.second.second)) + 60;
      hx = ui::W - 40 - tw;
      for (const auto& h : hs) hx = hint(g, hx, 30, h.first, h.second.first, tr(h.second.second));
    }
    if (screen == PLAYER && nav.musicNow && party.panel)
      musicfun::drawParty(g, musicVis, partyQr, partyQrUrl, party.log, party.total, settings.lang, now, party.panelAt);

    if (screen == HOME && !progressUI.open && !ui::fxOff()) {
      // Partículas da Home: a data comemorativa (se ligada) ou o efeito escolhido em Progreso → Objetos.
      const bool fest = progress.season && progress.seasonal;
      const auto& si = prog::seasonInfo(progress.season);
      const auto& ei = prog::effectInfo(progress.effect);
      const prog::Fx fx = fest ? si.fx : ei.fx;
      progui::particles(g, fx, fest ? rgb(si.c1) : ei.c1 ? rgb(ei.c1) : ui::A1, fest ? rgb(si.c2) : ei.c1 ? rgb(ei.c2) : ui::A2, t, 0.55f, ui::reduced() ? 10 : 22, ui::RAIL, 0, ui::W - ui::RAIL, ui::H);
    }
    if (screen == HOME) progressUI.draw(g, settings.lang, t);
    const bool profileFull = screen == HOME && progressUI.open && progressUI.profOpen;  // o perfil de um jogador ocupa a tela toda
    if (!profileFull && (screen == HOME || screen == SEARCH || screen == SETTINGS || screen == NAV || (screen == PLAYER && nav.musicNow && !kara.open))) {
      // barra lateral: ícones; com foco, abre com os nomes
      float railExtra=ui::large ? 270 : 200;
      float rw = ui::RAIL + railExtra * railOpen;
      if (railOpen > 0.01f) {
        gfx::rect(g, 0, 0, rw, ui::H, ui::alpha(ui::BG, 0.96f * railOpen), 0);
        gfx::hgrad(g, rw - 1, 0, 200, ui::H, ui::alpha(ui::BG, 0.96f * railOpen), ui::alpha(ui::BG, 0));
      }
      const char* names[] = {tr(K::Home), tr(K::Search), tr(K::Subscriptions), tr(K::Library), tr(K::Music), tr(K::Phone), tr(K::Progress), tr(K::Settings), tr(K::Exit)};
      int page = railPage();
      const bool noProg = !settings.progressOn;  // 8.0.1: sem o item Progreso; os de baixo sobem
      auto itemY = [noProg](int i) { return 138.f + (i - (noProg && i > 6 ? 1 : 0)) * 61; };
      // Cápsula de foco: mola levemente amortecida, nasce no item ao entrar no menu.
      float targetY = itemY(railSel);
      if (!railWasFocused || railY < 0) { railY = targetY; railV = 0; }
      railWasFocused = railFocus;
      if (!railFocus) railLastSel = -1;
      static float railAcc = 0;
      for (railAcc += ui::dt60; railAcc >= 1; railAcc -= 1) {
        railV = (railV + (targetY - railY) * 0.22f) * 0.62f;
        railY += railV;
      }
      if (ui::fxOff()) { railY = targetY; railV = 0; }
      if (std::abs(targetY - railY) < 0.05f && std::abs(railV) < 0.05f) { railY = targetY; railV = 0; }
      railPress *= std::pow(0.82f, ui::dt60);
      float actTarget = itemY(page);
      if (railActY < 0) railActY = actTarget;
      railActY += (actTarget - railActY) * ui::ease(0.25f);
      // Indicador vermelho da página atual desliza entre os itens.
      if (!railFocus || std::abs(railY - railActY) > 30) gfx::vgrad(g, 16, railActY - 12, 4, 24, ui::A1, ui::A2, 2);
      float exitCover = 0;
      if (railFocus) {
        float stretch = std::min(std::abs(railV) * 1.4f, 18.f), squeeze = railPress * 5;
        float pw = 52 + (railExtra - 32) * railOpen - squeeze * 2, ph = 48 + stretch - squeeze;
        exitCover = std::clamp(1 - std::abs(railY - itemY(8)) / 48, 0.f, 1.f);
        Color pill = ui::mix(rgb(0xffffff), ui::A1, exitCover);
        // Brilho suave atrás da cápsula; pisca ao apertar A.
        gfx::rect(g, 30 + squeeze - 10, railY - ph / 2 - 10, pw + 20, ph + 20,
                  ui::alpha(exitCover > 0.5f ? ui::A1 : rgb(0xffffff), 0.10f + 0.25f * railPress), (ph + 20) / 2, 14);
        gfx::rect(g, 30 + squeeze, railY - ph / 2, pw, ph, pill, ph / 2);
      }
      for (int i = 0; i < 9; i++) {
        if (i == 6 && noProg) continue;
        float y = itemY(i);
        bool f = railFocus && railSel == i, act = i == page;
        railHot[i] += ((f ? 1.f : 0.f) - railHot[i]) * ui::ease(0.25f);
        // Quanto a cápsula cobre este item: as cores acompanham a cápsula enquanto ela passa.
        float cover = railFocus ? std::clamp(1 - std::abs(railY - y) / 48, 0.f, 1.f) : 0.f;
        if (act && !railFocus) gfx::rect(g, 30, y - 24, 52, 48, ui::alpha(rgb(0xffffff), 0.1f), 24);
        Color focusInk = i == 8 ? rgb(0xffffff) : ui::INK;
        Color base = act ? ui::TEXT : ui::MUTED;
        Color ic = ui::mix(base, focusInk, cover);
        Color pillBg = ui::mix(rgb(0xffffff), ui::A1, exitCover);
        Color cut = ui::mix(act && !railFocus ? ui::mix(ui::BG, rgb(0xffffff), 0.1f) : ui::BG, pillBg, cover);
        float nudge = railHot[i] * 4;
        if (f) {
          if (railLastSel != i) { railLastSel = i; railSelAt = now; }
          float p = std::min(1.f, (now - railSelAt) / 380.f);
          if (p < 1) {  // onda que se expande e some atrás do ícone
            float r = 14 + 22 * (1 - (1 - p) * (1 - p));
            gfx::rect(g, 56 + nudge - r, y - r, 2 * r, 2 * r, ui::alpha(ui::A1, 0.35f * (1 - p)), r, 6);
          }
        }
        if (i == 5 && (!castWho.empty() || (phoneLinkAt && now - phoneLinkAt < 1600))) {
          // 7.1.6: Teléfono activo: halo verde que respira y ondas que salen del icono; al conectar, tres ondas seguidas
          const Color green = rgb(0x34c759); const float calm = 1 - cover, ft = float(t);
          if (!ui::reduced() && calm > 0.01f) {
            const float breath = 0.5f + 0.5f * std::sin(ft * 3.f);
            if (!castWho.empty()) progui::circle(g, 56 + nudge, y, 21 + 3 * breath, ui::alpha(green, (0.10f + 0.10f * breath) * calm), 12);
            const bool burst = phoneLinkAt && now - phoneLinkAt < 1600;
            for (int k = 0; k < (burst ? 3 : 1); ++k) {
              const float w = burst ? std::clamp((float(now - phoneLinkAt) - k * 260.f) / 900.f, 0.f, 1.f) : std::fmod(ft + k, 2.4f) / 1.4f;
              if (w > 0 && w < 1) progui::circle(g, 56 + nudge, y, 16 + 22 * w, ui::alpha(green, (burst ? .5f : .3f) * (1 - w) * calm), 3);
            }
          }
          if (!castWho.empty() && (!act || railFocus)) ic = ui::mix(ui::mix(green, ui::TEXT, 0.35f), focusInk, cover);
        }
        if (i == 6) {
          // Progresso chama atenção: halo dourado que respira, onda a cada 4 s, troféu dourado e brilhos.
          const Color gold = rgb(0xffd23f);
          const float calm = 1 - cover, ft = float(t);
          if (!ui::reduced() && calm > 0.01f) {
            const float breath = 0.5f + 0.5f * std::sin(ft * 2.2f);
            progui::circle(g, 56 + nudge, y, 22 + 4 * breath, ui::alpha(gold, (0.10f + 0.10f * breath) * calm), 12);
            const float wave = std::fmod(ft, 4.f) / 1.2f;
            if (wave < 1) progui::circle(g, 56 + nudge, y, 16 + 20 * wave, ui::alpha(gold, 0.28f * (1 - wave) * calm), 3);
            for (int s = 0; s < 2; ++s) {
              const float tw = std::max(0.f, std::sin(ft * 2.6f + s * 2.4f));
              progui::star(g, 56 + nudge + (s ? -17 : 16), y + (s ? 12 : -15), 2 + 3 * tw, ui::alpha(gold, tw * calm));
            }
          }
          if (!act || railFocus) ic = ui::mix(ui::mix(gold, ui::TEXT, act ? 0.3f : 0.f), focusInk, cover);
        }
        {  // ícone no estilo escolhido; ao receber o foco faz a sua animação (kick) uma vez
          const float kick = f ? std::min(1.f, float(now - railSelAt) / 700.f) : 1.f;
          railIcon(g, settings.menuIcons, i, 56 + nudge, y, settings.menuIcons == 3 ? Color{1, 1, 1, 1} : ic, cut, railHot[i], kick, t);
        }
        if (i == 2) {  // vídeos novos das inscrições: contador e, com novidades, uma onda que sai do ícone
          subsRailX = 70 + nudge; subsRailY = y - 13;
          if (subsBadge.count > 0 && !ui::reduced() && !subsNote.open) {
            const float w = std::fmod(float(t), 1.8f) / 1.8f;
            gfx::arc(g, 56 + nudge, y, 24 + 14 * w, 2.5f, 1, ui::alpha(ui::A1, .55f * (1 - w)), ui::alpha(ui::A2, .55f * (1 - w)));
          }
          countBadge(g, 70 + nudge, y - 13, subsBadge.count, cut, subsPop.scale(subsBadge.count, now));
        }
        if (i == 6 && progress.active) { const int bc = progress.badgeCount() + (int)progressUI.fr.reqs.size(); countBadge(g, 72 + nudge, y - 15, bc, cut, trophyPop.scale(bc, now)); }  // baús e novidades
        if (i == 6 && !progress.active) {  // Progresso sem sessão: cadeado no troféu
          progui::circle(g, 68 + nudge, y + 12, 8, ui::mix(ui::SURFACE2, cut, 0.3f));
          progui::lock(g, 68 + nudge, y + 14, 5.5f, ui::mix(ui::TEXT, focusInk, cover), ui::mix(ui::SURFACE2, cut, 0.3f));
        } else if (i == 6) {  // com sessão: o nível numa plaquinha
          const std::string lv = std::to_string(progress.level());
          const float bw = std::max(16.f, gfx::textWidth(g, ui::F_BADGE, lv) + 8), bh = g.fonts[ui::F_BADGE].lineH + 2;
          const auto& rk = prog::rankInfo(progress.rank());
          gfx::hgrad(g, 70 + nudge - bw / 2, y + 7, bw, bh, rgb(rk.c1), rgb(rk.c2), bh / 2);
          gfx::text(g, ui::F_BADGE, lv, 70 + nudge, y + 8, ui::INK, 1);
        }
        if (railOpen > 0.05f) {
          // Etiquetas entram em cascata, de cima para baixo.
          float a = std::clamp((railOpen - i * 0.04f) / 0.72f, 0.f, 1.f);
          a = a * a * (3 - 2 * a);
          float lx = 94 - (1 - a) * 22 + railHot[i] * 8;
          const float nw = gfx::text(g, ui::F_BODY, names[i], lx, y - 12, ui::alpha(ui::mix(i == 6 ? rgb(0xffd23f) : ui::TEXT, focusInk, cover), a));
          if (i == 6 && (!progress.active || (!progress.referred && progress.invited == 0))) {  // novidade: convites
            const char* nu = i18n::get(settings.lang, K::ProgNew);
            const float bw = gfx::textWidth(g, ui::F_BADGE, nu) + 12, bh = g.fonts[ui::F_BADGE].lineH + 4;
            gfx::hgrad(g, lx + nw + 8, y - bh / 2, bw, bh, ui::alpha(rgb(0xffd23f), a), ui::alpha(rgb(0xff9f1c), a), bh / 2);
            gfx::text(g, ui::F_BADGE, nu, lx + nw + 8 + bw / 2, y - bh / 2 + 2, ui::alpha(ui::INK, a), 1);
          }
        }
        if (i == 5) {  // punto de estado: verde que late con el teléfono conectado
          const float pd = !castWho.empty() && !ui::reduced() ? 9 + 2.5f * (0.5f + 0.5f * std::sin(float(t) * 5.f)) : 9.f;
          gfx::rect(g, 70.5f + nudge - pd / 2, y - 13.5f - pd / 2, pd, pd, !castWho.empty() ? rgb(0x34c759) : remoteOnline ? rgb(0xd4d4d8) : ui::FAINT, pd / 2);
        }
      }
    }

    if (screen == PLAYER && nav.musicNow) {}  // dibujada antes del riel
    else {
    const bool shortsView = screen == PLAYER && playing.shortForm &&
        !(ratePanel || sleepPanel || playerUI.panel != PlayerUI::NONE || sleepWarning || shutdownAt || nextAt);
    if (shortsView) {
      // Player de Shorts: vídeo em pé no centro (altura toda), título e canal embaixo, ações ao lado e dicas à direita.
      g.clearColor = rgb(0x000000); pl.uiBusy = false;
      float scale=g.scale, scaleX=g.scaleX, insetX=g.insetX, insetY=g.insetY;
      g.scaleX=g.scale=1; g.insetX=g.insetY=0;
      gfx::videoQuad(g,0,0,g.extent.width,g.extent.height,1,false);
      g.scale=scale; g.scaleX=scaleX; g.insetX=insetX; g.insetY=insetY;
      const float vw = std::floor(ui::H * 9 / 16), vx = (ui::W - vw) / 2;
      const int focus = shortsFocus;
      const std::string& title = !captions.title.empty() ? captions.title : pl.title.empty() ? playing.title : pl.title;
      const std::string& channel = captions.channel.empty() ? playing.channel : captions.channel;
      gfx::vgrad(g, vx, ui::H - 220, vw, 220, {0,0,0,0}, {0,0,0,0.85f});
      if (shortTitle != title || shortLang != settings.lang) {
        shortTitle = title; shortLang = settings.lang;
        shortLines = gfx::wrap(g, ui::F_BODY, title, vw - 44, 2);
      }
      // O canal fica sempre acima da 1ª linha do título, com 1 ou 2 linhas.
      const float bodyH = g.fonts[ui::F_BODY].lineH + 2, titleY = ui::H - 36 - (float)shortLines.size() * bodyH;
      float ty = titleY;
      for (const auto& line : shortLines) { gfx::textBox(g, ui::F_BODY, line, vx + 22, ty, vw - 44, ui::TEXT); ty += bodyH; }
      if (!channel.empty()) gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, channel, vw - 44), vx + 22, titleY - g.fonts[ui::F_H2].lineH - 8, ui::TEXT);
      double dur = pl.duration, pos = pl.position();
      float frac = dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0;
      gfx::rect(g, vx, ui::H - 4, vw, 4, {1,1,1,0.25f});
      if (frac > 0) gfx::rect(g, vx, ui::H - 4, vw * frac, 4, ui::A1);
      if (pl.paused && !pl.waiting()) {
        gfx::rect(g, ui::W/2 - 36, ui::H/2 - 36, 72, 72, {0,0,0,0.6f}, 36);
        gfx::rect(g, ui::W/2 - 14, ui::H/2 - 17, 9, 34, rgb(0xffffff), 3);
        gfx::rect(g, ui::W/2 + 5, ui::H/2 - 17, 9, 34, rgb(0xffffff), 3);
      }
      const bool rtl = g.rtlText;
      // Ações ao lado, como no celular: botões redondos com o rótulo embaixo, sobre um fundo escuro (legível sobre vídeo claro).
      const float cx = rtl ? vx - 56 : vx + vw + 56;
      const float step = 58 + g.fonts[ui::F_TINY].lineH + 26, top = ui::H / 2 - step * 1.5f;
      struct Action { int icon; const char* label; bool marked; };
      const Action actions[] = {{4, tr(K::Like), likeState == "LIKE"}, {5, tr(K::Dislike), likeState == "DISLIKE"},
                                {6, tr(K::Comments), false}, {9, tr(K::Channel), false}};
      float labelW = 58;
      for (const auto& a : actions) labelW = std::max(labelW, gfx::textWidth(g, ui::F_TINY, a.label));
      const float colTop = top - 39, colBottom = top + 3 * step + 42 + g.fonts[ui::F_TINY].lineH;
      gfx::rect(g, cx - labelW / 2 - 12, colTop, labelW + 24, colBottom - colTop, {0,0,0,0.82f}, 16);
      for (int i = 0; i < 4; ++i) {
        float cy = top + (float)i * step; bool f = focus == i + 1;
        gfx::rect(g, cx - 29, cy - 29, 58, 58, f ? rgb(0xf5f5f7) : ui::SURFACE2, 29);
        androidIcon(g, actions[i].icon, cx, cy, 24, f ? ui::INK : rgb(0xf4f4f5), f, t, actions[i].marked, -1);
        gfx::text(g, ui::F_TINY, actions[i].label, cx, cy + 34, f ? ui::TEXT : ui::MUTED, 1);
      }
      // Dicas do controle do outro lado da coluna de ações.
      const float hw = 300, hx = rtl ? std::max(16.f, vx - 150 - hw) : vx + vw + 140, hy = ui::H / 2 - 110;
      gfx::rect(g, hx - 14, hy - 12, std::min(hw, ui::W - hx - 10), 5 * 40 + 8, {0,0,0,0.82f}, 16);
      hint(g, hx, hy, tr(K::BtnVertical), XG, focus ? tr(K::ChooseRow) : tr(K::ShortsStep));
      hint(g, hx, hy + 40, "A", XA, focus ? tr(K::Open) : pl.paused ? tr(K::Resume) : tr(K::Pause));
      hint(g, hx, hy + 80, "B", XB, focus ? tr(K::Close) : tr(K::Back));
      hint(g, hx, hy + 120, tr(K::BtnTriggers), XG, tr(K::SettingVolume));
      hint(g, hx, hy + 160, tr(K::BtnHorizontal), XG, focus ? tr(K::Close) : tr(K::ChooseRow));
      if (pl.waiting()) spinner(g, ui::W / 2, ui::H / 2, 26, t);
      if (pl.state == player::FAILED) {
        const auto lines = gfx::wrap(g, ui::F_SMALL, tr(i18n::playerError(pl.error)), vw - 80, 3);
        const float lineH = g.fonts[ui::F_SMALL].lineH + 2, h = 96 + lineH * (float)lines.size() + 44, ftop = (ui::H - h) / 2;
        gfx::rect(g, vx + 20, ftop, vw - 40, h, ui::SURFACE, 18);
        gfx::text(g, ui::F_H2, tr(K::VideoFailed), ui::W / 2, ftop + 22, ui::TEXT, 1);
        float ly = ftop + 66;
        for (const auto& line : lines) { gfx::text(g, ui::F_SMALL, line, ui::W / 2, ly, ui::MUTED, 1); ly += lineH; }
        hint(g, vx + 40, ftop + h - 44, "B", XB, tr(K::Back));
      }
    } else if (screen == PLAYER) {
      // fundo preto (faixas do letterbox) pela limpeza do quadro: antes eram 3 camadas de tela cheia sob o vídeo
      g.clearColor = rgb(0x000000);
      float scale=g.scale, scaleX=g.scaleX, insetX=g.insetX, insetY=g.insetY;
      g.scaleX=g.scale=1; g.insetX=g.insetY=0;
      gfx::videoQuad(g,0,0,g.extent.width,g.extent.height,1,settings.videoFill);
      g.scale=scale; g.scaleX=scaleX; g.insetX=insetX; g.insetY=insetY;
      bool panelOpen = ratePanel || sleepPanel || progressUI.shareOpen || playerUI.panel != PlayerUI::NONE || sleepWarning || shutdownAt || nextAt;
      pl.uiBusy = panelOpen;  // trabalhador do H.264 sai do HW 0 enquanto um painel está aberto (só no console)
      bool show = playerUI.visible(now) || panelOpen;
      if (show) {
        const Color red = rgb(0xff0033), island = {0,0,0,0.63f};
        gfx::vgrad(g, 0, 420, ui::W, 300, {0,0,0,0}, {0,0,0,0.87f});
        bool dlFocus = playerUI.options && !panelOpen && playerUI.download;
        bool options = playerUI.options && !panelOpen && !playerUI.download;
        bool transportFocus = options && playerUI.selected == PlayerUI::TRANSPORT;
        const std::string& title = !captions.title.empty() ? captions.title : pl.title.empty() ? playing.title : pl.title;
        const std::string& channel = captions.channel.empty() ? playing.channel : captions.channel;
        if (metaChannel != channel || metaDate != captions.date || metaLang != settings.lang) {
          metaChannel = channel; metaDate = captions.date; metaLang = settings.lang;
          std::string meta = channel;
          if (!metaDate.empty()) {
            if (!meta.empty()) meta += " · ";
            meta += i18n::shortDate(metaDate, metaLang);
          }
          overlayMeta.update(g, ui::F_META, meta.c_str(), ui::W-80);
        }
        overlayTitle.update(g, ui::F_VIDEO_TITLE, title.c_str(), options && !transportFocus ? ui::W-520 : ui::W-80);
        if(!panelOpen && pl.state!=player::FAILED){
          static uint64_t hintsAt = 0, hintsSeen = 0;  // a animação recomeça cada vez que a barra aparece
          if (now - hintsSeen > 400) hintsAt = now;
          hintsSeen = now;
          PadHint ph[3] = {{"Y", XY, tr(K::PlayerQuality), 0, tr(K::HintWhereY)}, {"R3", rgb(0xa8c7fa), tr(K::PipHint), 1, tr(K::HintWhereRS)}};
          int pn = 2;
          if(settings.mostWatched && !pl.live && preview.id==playing.id && preview.hasHeat()) ph[pn++] = {"L3", rgb(0xffd23f), tr(K::MostWatched), 2, tr(K::HintWhereLS)};
          padHints(g, 40, ui::large?508:523, ph, pn, settings.hintStyle, now, hintsAt);
        }
        if (progress.active && progress.welcomed && !panelOpen && !pl.live) {  // 8.1.5: combo y hora feliz, a la derecha
          float rx = ui::W - 40; const float py = ui::large ? 508 : 523, ph = g.fonts[ui::F_SMALL].lineH + 10;
          auto pill = [&](const std::string& txt, Color c1, Color c2, bool fire) {
            const float w = gfx::textWidth(g, ui::F_SMALL, txt) + (fire ? 44 : 26), x = rx - w;
            gfx::hgrad(g, x, py, w, ph, ui::alpha(c1, .92f), ui::alpha(c2, .92f), ph / 2);
            if (fire) progui::flame(g, x + 20, py + ph / 2, 8, rgb(0xffffff), rgb(0xffe08a), ui::reduced() ? 0 : t);
            gfx::text(g, ui::F_SMALL, txt, x + (fire ? 34 : 13), py + 5, rgb(0xffffff));
            rx = x - 10;
          };
          if (progress.xpRush()) pill(progress.boostNow() && !progress.happyNow() ? std::string("EXP x2") : std::string(tr(K::HappyPill)), rgb(0xf59e0b), rgb(0xd97706), false);
          if (const int c = progress.comboLive()) pill("Combo x" + progui::ProgressUI::comboText(c, settings.lang), rgb(0xff5a1f), rgb(0xd61f69), true);
        }
        gfx::textBox(g, ui::F_VIDEO_TITLE, overlayTitle.text, 40, ui::large ? 548 : 563, ui::W-80, ui::TEXT);
        gfx::textBox(g, ui::F_META, overlayMeta.text, 40, 591, ui::W-80, rgb(0xd4d4d8));

        const bool live = pl.live;
        double pos = seekHold.active?seekHold.target:pl.position(), dur = pl.duration;
        const float bx = 40, by = 624, bw = ui::W-80;
        float frac = live ? 1.f : dur > 0 ? (float)std::clamp(pos / dur, 0.0, 1.0) : 0;
        const int bs = ui::playerBar; const auto barTheme = barstyle::theme(bs);
        barWave += ((pl.paused || pl.waiting() ? 0.4f : 4.f) - barWave) * ui::ease(0.1f);
        barstyle::thumbH += ((pl.paused ? 14.f : 22.f) - barstyle::thumbH) * ui::ease(0.25f);
        if (!live && dur > 0 && settings.mostWatched && preview.id == playing.id && preview.hasHeat()) {
          // "Lo más visto": área suave sobre a barra (parte já vista na cor do app) e uma estrela no pico.
          const float hh = 16, base = by - 4, step = 3;
          float px = bx, py = base - preview.heatAt(0) * hh;
          for (float x = bx; x < bx + bw; x += step) {
            const float f = (x + step * 0.5f - bx) / bw, v = preview.heatAt(f), top = base - std::max(1.5f, v * hh);
            const bool seen = f <= frac;
            gfx::rect(g, x, top, step + 0.6f, base - top, seen ? ui::alpha(ui::A1, .32f) : ui::alpha(rgb(0xffffff), .16f), 0);
            gfx::strokeSegment(g, px, py, x + step * 0.5f, top, 1.6f, ui::alpha(rgb(0xffffff), seen ? .55f : .42f));
            px = x + step * 0.5f; py = top;
          }
        }
        barTrack(g, bs, bx, by, bw, frac, barWave, t);
        if (!live) sponsorUI.timeline(g,sponsors,settings.sponsorBlock,dur,bx,by,bw);
        const cc::Chapter* currentChapter = nullptr;
        if (!live && dur > 0) {
          size_t ci = 0;
          for (size_t i = 0; i < captions.chapters.size(); ++i) if (captions.chapters[i].start <= pos) { currentChapter = &captions.chapters[i]; ci = i; }
          if (captions.chapters.size() >= 2) {  // barra em tramos: cortes entre capítulos e o tramo atual mais grosso
            const double a = captions.chapters[ci].start, b = ci + 1 < captions.chapters.size() ? captions.chapters[ci + 1].start : dur;
            const float x0 = bx + bw * (float)std::clamp(a / dur, 0.0, 1.0), x1 = bx + bw * (float)std::clamp(b / dur, 0.0, 1.0);
            const float xf = std::clamp(bx + bw * frac, x0, x1);
            (void)xf;
            if (x1 - x0 > 6) gfx::rect(g, x0 + 1, by - 4, x1 - x0 - 2, 12, ui::alpha(rgb(0xffffff), .16f), 6);
          }
          for (const auto& chapter : captions.chapters) {
            float x = bx + bw * (float)(chapter.start / dur);
            if (x > bx && x < bx + bw) gfx::rect(g, x - 1.5f, by - 3, 3, 10, island);
          }
        }
        if (!live && dur > 0 && settings.mostWatched && preview.id == playing.id && preview.hasHeat() && !seekHold.active) {
          const double pk = preview.peak();  // estrela amarela no pico, em cima da barra
          const float kx = bx + bw * float(pk / dur);
          if (std::abs(kx - (bx + bw * frac)) > 14) { gfx::rect(g, kx - 8, by - 6, 16, 16, rgb(0xffd23f), 8); progui::star(g, kx, by + 2, 5.5f, rgb(0x18181b)); }
        }
        barThumb(g, bs, bx + bw * frac, by, t);

        if (!live && (clockSecond != (int)pos || clockDuration != (int)dur)) {
          clockSecond = (int)pos; clockDuration = (int)dur;
          clockLabel = fmtTime(pos);
          if (dur > 0) clockLabel += " / " + fmtTime(dur);
          clockWidth = gfx::textWidth(g, ui::F_CLOCK, clockLabel);
        }
        const char* liveLabel = tr(K::Live);
        float leftW = 78 + (live ? 14 + gfx::textWidth(g, ui::F_CLOCK, liveLabel) : clockWidth);
        const bool ab = bs == barstyle::ANDROID;
        float focusX = 60;
        {
          // ======== Barra do player (todos os estilos): animações de mockups/barra-android-interactiva.html ========
          // Cada estilo muda só a "pele": ilhas, forma do foco, cores dos ícones, partículas e onda ao apertar.
          const auto pal = barstyle::android();
          struct Skin { Color iconBase, iconInk, label, ripple, particle, badge, badgeInk; };
          float neonHue = float(std::fmod(t * 0.3, 1.0));
          Skin skin = {rgb(0xf4f4f5), ui::INK, ui::INK, rgb(0xffffff), rgb(0xff0033), rgb(0xff0033), rgb(0xffffff)};
          switch (bs) {
            case barstyle::ANDROID: skin = {pal.iconBase, pal.focusInk, pal.focusInk, pal.focus, pal.tone, pal.tone, pal.onTone}; break;
            case barstyle::GLASS: skin = {rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), ui::alpha(rgb(0xffffff), .85f), rgb(0x000000)}; break;
            case barstyle::MINIMAL: skin = {ui::alpha(rgb(0xffffff), .63f), rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), {0,0,0,0}, {0,0,0,0}}; break;
            case barstyle::X360: skin = {rgb(0x333333), rgb(0xffffff), rgb(0xffffff), rgb(0x7ab800), rgb(0x7ab800), rgb(0x7ab800), rgb(0xffffff)}; break;
            case barstyle::NEON: skin = {rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), hsv(neonHue, .8f, 1), hsv(neonHue, .8f, 1), rgb(0xff0033), rgb(0xffffff)}; break;
            default: break;
          }
          // Forma do foco por estilo (x, largura e altura da pílula; iconCx = centro do ícone).
          auto focusShape = [&](float x, float w, float h, float press, float iconCx) {
            float y = 666 - h / 2;
            switch (bs) {
              case barstyle::ANDROID: gfx::rect(g, x, y, w, h, pal.focus, 16 * press); break;
              case barstyle::GLASS:
                gfx::rect(g, x - 1, y - 1, w + 2, h + 2, {1,1,1,.5f}, 17); gfx::rect(g, x, y, w, h, {1,1,1,.25f}, 16); break;
              case barstyle::MINIMAL: gfx::rect(g, iconCx - 10, 666 + 20, 20, 3, rgb(0xffffff), 1.5f); break;
              case barstyle::X360:
                gfx::rect(g, x - 4, y - 4, w + 8, h + 8, ui::alpha(rgb(0x7ab800), .6f), 14, 8);
                gfx::vgrad(g, x, y, w, h, rgb(0xa6dc3a), rgb(0x6aa300), 10); break;
              case barstyle::NEON: {
                bool keep = ui::rgbSelector; ui::rgbSelector = true;
                rgbRing(g, x + 3, y + 3, w - 6, h - 6, h / 2 - 3, 1, 9999);
                ui::rgbSelector = keep;
                gfx::rect(g, x + 3, y + 3, w - 6, h - 6, rgb(0x0b0b0e), h / 2 - 3); break;
              }
              default: gfx::rect(g, x, y, w, h, rgb(0xf4f4f5), h / 2);
            }
          };
          int sel = std::clamp(playerUI.selected, 0, 15);
          if (sel != barSel) { barSel = sel; barSelAt = now; }
          // Rebote da barra inteira (keyframes 25% -8, 50% +5, 75% -2 em 350 ms).
          float bp = (now - barBumpAt) / 350.f, shake = barBumpAt && bp < 1 ? keyframes(bp, {{0, 0}, {.25f, -8}, {.5f, 5}, {.75f, -2}, {1, 0}}) : 0.f;
          bool pressedNow = now - barPressAt < 140;
          // Molas a 60 Hz (curvas com "passada" da maqueta).
          float playTarget = options && sel == 0 ? 28.f : 18.f;
          std::string pillLabel; float pillLabelW = 0;
          if (options && sel > 0) {
            const K names[] = {K::Pause, K::Captions, K::PlayerQuality, K::Sound, K::AudioTrack, K::SleepTimer, K::Like, K::Dislike, K::Comments, K::PlaybackSpeed, K::RepeatVideo, K::ShareDo, K::Channel, K::ChannelLive};
            pillLabel = tr(names[sel]);
            if (sel == PlayerUI::AUDIO) pillLabel += std::string(" · ") + (pl.nest ? nestName.c_str() : tr(K::TV));
            else if (sel == PlayerUI::SPEED && !live) pillLabel += std::string(" · ") + audio::speedLabels[audio::speedIndex(pl.speed)];
            else if (sel == PlayerUI::LOOP) pillLabel += std::string(" · ") + tr(pl.loop ? K::RepeatOn : K::RepeatOff);
            else if (sel == PlayerUI::RATE && extras.votes.available) pillLabel += std::string(" · ") + extras.likesLabel;
            pillLabel = gfx::ellipsize(g, ui::F_CARD, pillLabel, 240);
            pillLabelW = gfx::textWidth(g, ui::F_CARD, pillLabel);
          }
          int slotOf[16] = {}, slots = 0, order[16]; int count = 0;
          for (int i = PlayerUI::CC; i < optionCount && i < 16; i++) { if (playerUI.hidden(i)) continue; slotOf[i] = slots++; order[count++] = i; }
          for (aSpringAcc += ui::dt60; aSpringAcc >= 1; aSpringAcc -= 1) {
            aPlayRv = (aPlayRv + (playTarget - aPlayR) * .2f) * .62f; aPlayR += aPlayRv;
            for (int n = 0; n < count; ++n) {
              int i = order[n]; auto& m = aItem[i];
              float wantW = options && i == sel ? 44 + pillLabelW + 20 : 44;
              int d = std::abs(slotOf[i] - slotOf[sel]);
              float wantL = options && sel > 0 && i != sel ? (d == 1 ? 1.12f : d == 2 ? 1.05f : 1.f) : 1.f;
              m.wv = (m.wv + (wantW - m.w) * .16f) * .66f; m.w += m.wv;         // cubic-bezier(.25,1.45,.45,1) 380 ms
              m.lensv = (m.lensv + (wantL - m.lens) * .22f) * .6f; m.lens += m.lensv;  // cubic-bezier(.3,1.5,.5,1) 250 ms
              if (ui::fxOff()) { m.w = wantW; m.lens = wantL; m.wv = m.lensv = 0; }
            }
            if (ui::fxOff()) { aPlayR = playTarget; aPlayRv = 0; }
          }
          aPlayRing += ((options && sel == 0 ? 1.f : 0.f) - aPlayRing) * ui::ease(.2f);
          // Botão play: quadrado tonal 60x52 que arredonda (18 → 28) com foco, anel claro e sombra.
          float px0 = 32 + shake, pressK = sel == 0 && pressedNow ? .9f : 1.f;
          float pw = 60 * pressK, ph = 52 * pressK, pxc = ab ? px0 + 30 : 60 + shake, pyc = 666;
          aItem[0].hot += ((options && sel == 0 ? 1.f : 0.f) - aItem[0].hot) * ui::ease(.25f);
          float leftEnd = 32 + leftW + shake, dlShift = playerUI.downloadSlot ? 62.f : 0.f;
          if (!ab) {  // ilha do estilo com play/pausa, relógio e capítulo
            barIsland(g, bs, 32 + shake, 640, leftW, 52, true);
            if (options && sel == 0) focusShape(pxc - 22 * pressK, 44 * pressK, 44 * pressK, pressK, pxc);
            Color pc = ui::mix(skin.iconBase, skin.iconInk, aItem[0].hot);
            float sc = pressK * (1 + .07f * aItem[0].hot * std::sin(float(t) * 6));
            if (pl.paused) gfx::triangle(g, pxc - 6 * sc, pyc - 8.5f * sc, pxc - 6 * sc, pyc + 8.5f * sc, pxc + 8.5f * sc, pyc, pc);
            else { gfx::rect(g, pxc - 7 * sc, pyc - 8.5f * sc, 4 * sc, 17 * sc, pc, 1); gfx::rect(g, pxc + 3 * sc, pyc - 8.5f * sc, 4 * sc, 17 * sc, pc, 1); }
            if (live) {
              Color status = behindLive ? ui::MUTED : red;
              gfx::rect(g, 92 + shake, 662, 8, 8, status, 4);
              gfx::text(g, ui::F_CLOCK, liveLabel, 106 + shake, 657, status);
            } else gfx::text(g, ui::F_CLOCK, clockLabel, 92 + shake, 657, barTheme.clock);
            if (currentChapter && !options && !panelOpen) {
              overlayChapter.update(g, ui::F_META, currentChapter->title.c_str(), 400);
              const float chx = 46 + leftW + shake + dlShift;
              gfx::text(g, ui::F_META, overlayChapter.text, chx, 658, ui::TEXT);
              if (captions.chapters.size() >= 2) {  // ↑ abre a lista
                const float ax = chx + gfx::textWidth(g, ui::F_META, overlayChapter.text) + 12;
                gfx::rect(g, ax, 657, 22, 22, ui::alpha(rgb(0xffffff), .16f), 11);
                gfx::triangle(g, ax + 6, 672, ax + 16, 672, ax + 11, 662, ui::TEXT);
              }
            }
          } else {
          if (aPlayRing > .01f) {
            gfx::shadow(g, pxc - pw / 2, pyc - ph / 2 + 8, pw, ph, aPlayR, 24, .55f * aPlayRing);
            gfx::rect(g, pxc - pw / 2 - 4, pyc - ph / 2 - 4, pw + 8, ph + 8, ui::alpha(rgb(0xffffff), .19f * aPlayRing), aPlayR + 4);
          }
          gfx::rect(g, pxc - pw / 2, pyc - ph / 2, pw, ph, pal.tone, std::max(4.f, aPlayR * pressK));
          if (pl.paused) gfx::triangle(g, pxc - 6, pyc - 8.5f, pxc - 6, pyc + 8.5f, pxc + 8.5f, pyc, pal.onTone);
          else { gfx::rect(g, pxc - 7, pyc - 8.5f, 4, 17, pal.onTone, 1); gfx::rect(g, pxc + 3, pyc - 8.5f, 4, 17, pal.onTone, 1); }
          // Pílula do tempo.
          float timeW = (live ? 14 + gfx::textWidth(g, ui::F_CARD, liveLabel) : gfx::textWidth(g, ui::F_CARD, clockLabel)) + 32, timeX = px0 + 72;
          gfx::rect(g, timeX, 646, timeW, 40, pal.island, 20);
          leftEnd = timeX + timeW;
          if (live) {
            Color status = behindLive ? ui::MUTED : red;
            gfx::rect(g, timeX + 16, 662, 8, 8, status, 4);
            gfx::text(g, ui::F_CARD, liveLabel, timeX + 30, 656, status);
          } else gfx::text(g, ui::F_CARD, clockLabel, timeX + 16, 656, pal.iconBase);
          if (currentChapter && !options && !panelOpen) {
            overlayChapter.update(g, ui::F_META, currentChapter->title.c_str(), 400);
            const float chx = timeX + timeW + 14 + dlShift;
            gfx::text(g, ui::F_META, overlayChapter.text, chx, 658, ui::TEXT);
            if (captions.chapters.size() >= 2) {  // ↑ abre a lista
              const float ax = chx + gfx::textWidth(g, ui::F_META, overlayChapter.text) + 12;
              gfx::rect(g, ax, 657, 22, 22, ui::alpha(rgb(0xffffff), .16f), 11);
              gfx::triangle(g, ax + 6, 672, ax + 16, 672, ax + 11, 662, ui::TEXT);
            }
          }
          }  // fim do lado esquerdo do Android
          if (playerUI.downloadSlot) {
            // Botão Descargar: seta (nada), anel de progresso (baixando), visto verde (baixado), "!" (falhou).
            static float dlHot = 0; static uint64_t dlStateAt = 0; static int dlLastState = -2;
            DownloadEntry de; bool has = downloads.find(playing.id, de);
            int state = has ? de.state : -1;
            if (state != dlLastState) { dlLastState = state; dlStateAt = now; }
            dlHot += ((dlFocus ? 1.f : 0.f) - dlHot) * ui::ease(.25f);
            float dx = leftEnd + 10, dcx = dx + 26, dcy = 666, press = dlFocus && pressedNow ? .9f : 1.f;
            if (ab) { gfx::shadow(g, dx, 648, 52, 52, 26, 24, .45f); gfx::rect(g, dx, 640, 52, 52, pal.island, 26); }
            else barIsland(g, bs, dx, 640, 52, 52, true);
            if (dlFocus) { focusShape(dx + 4 + 22 * (1 - press), 44 * press, 44 * press, press, dcx); focusX = dcx; }
            Color ink = ui::mix(skin.iconBase, skin.iconInk, dlHot);
            float pop = std::clamp((now - dlStateAt) / 350.f, 0.f, 1.f), popS = 1 + .35f * std::sin(pop * 3.1415926f) * (1 - pop);
            if (state == DownloadEntry::DONE) {
              float r = 12 * popS;
              gfx::rect(g, dcx - r, dcy - r, 2 * r, 2 * r, XA, r);
              gfx::strokeSegment(g, dcx - 5 * popS, dcy, dcx - 1.5f * popS, dcy + 4 * popS, 2.6f, ui::INK);
              gfx::strokeSegment(g, dcx - 1.5f * popS, dcy + 4 * popS, dcx + 5.5f * popS, dcy - 4 * popS, 2.6f, ui::INK);
            } else if (state == DownloadEntry::FAILED) {
              gfx::rect(g, dcx - 12, dcy - 12, 24, 24, ui::A1, 12);
              gfx::rect(g, dcx - 1.5f, dcy - 7, 3, 9, rgb(0xffffff), 1.5f); gfx::rect(g, dcx - 1.5f, dcy + 4, 3, 3, rgb(0xffffff), 1.5f);
            } else {
              float bob = 0;
              if (has) {  // anel de progresso; a seta balança enquanto baixa de verdade
                gfx::arc(g, dcx, dcy, 14, 3, 1, ui::alpha(ink, .25f), ui::alpha(ink, .25f));
                gfx::arc(g, dcx, dcy, 14, 3, std::max(.02f, de.progress()), XX, rgb(0x8b5cff));
                if (!downloads.hold && !ui::reduced()) bob = 2 * std::sin(float(t) * 6);
              }
              float k = has ? .7f : 1.f;
              gfx::strokeSegment(g, dcx, dcy - 9 * k + bob, dcx, dcy + 4 * k + bob, 2.4f, ink);
              gfx::strokeSegment(g, dcx - 6 * k, dcy - 2 * k + bob, dcx, dcy + 4 * k + bob, 2.4f, ink);
              gfx::strokeSegment(g, dcx + 6 * k, dcy - 2 * k + bob, dcx, dcy + 4 * k + bob, 2.4f, ink);
              if (!has) gfx::strokeSegment(g, dcx - 9, dcy + 9, dcx + 9, dcy + 9, 2.4f, ink);
            }
          }
          const bool jumpShow = !seekHold.active && now < jumpShowUntil;  // salto de ←/→/LB/RB: mostra onde caiu
          const bool thumbOn = (seekHold.active || jumpShow) && !live && dur > 0 && settings.seekPreview && preview.id == playing.id && preview.hasLevel;
          if (seekHold.active && !thumbOn) {  // destino ao segurar LT/RT
            if (seekSecond != int(seekHold.target)) { seekSecond = int(seekHold.target); seekLabel = std::string(tr(K::SeekTarget)) + fmtTime(seekHold.target); }
            gfx::text(g, ui::F_H2, seekLabel, ui::W / 2, 490, ui::TEXT, 1);
          } else if (thumbOn) {  // 5.7.2: miniatura do destino em cima da barra, com tempo, capítulo e quanto salta
            const double to = jumpShow ? jumpShowTo : seekHold.target, from = jumpShow ? jumpShowFrom : pl.position();
            const float tw = 288, th = 162, cx = std::clamp(bx + bw * float(to / dur), bx + tw / 2, bx + bw - tw / 2), ty = by - 50 - th;
            gfx::shadow(g, cx - tw / 2, ty + 10, tw, th, 14, 30, .7f);
            gfx::rect(g, cx - tw / 2 - 3, ty - 3, tw + 6, th + 6, rgb(0xffffff), 14);
            gfx::rect(g, cx - tw / 2, ty, tw, th, rgb(0x111114), 11);
            int cell = 0;
            if (const auto* sh = preview.frame(previewWorker, to, cell, now)) preview.draw(g, *sh, cell, cx - tw / 2, ty, tw, th, 11, {1, 1, 1, 1});
            else gfx::text(g, ui::F_META, "\xE2\x80\xA6", cx, ty + th / 2 - 12, ui::MUTED, 1);
            const std::string tl = fmtTime(to); const float tlw = gfx::textWidth(g, ui::F_CARD, tl) + 16;
            gfx::rect(g, cx + tw / 2 - tlw - 8, ty + th - 34, tlw, 26, ui::alpha(rgb(0x000000), .78f), 7);
            gfx::text(g, ui::F_CARD, tl, cx + tw / 2 - 8 - tlw / 2, ty + th - 33, rgb(0xffffff), 1);
            const double pk = settings.mostWatched && preview.hasHeat() ? preview.peak() : -1;
            if (pk >= 0 && std::abs(to - pk) < std::max(8.0, dur / 100)) {
              const std::string hot = std::string("\xE2\x98\x85 ") + tr(K::MostWatched); const float hw = gfx::textWidth(g, ui::F_BADGE, hot) + 14;
              gfx::rect(g, cx - tw / 2 + 8, ty + 8, hw, 20, rgb(0xffd23f), 6);
              gfx::text(g, ui::F_BADGE, hot, cx - tw / 2 + 8 + hw / 2, ty + 11, rgb(0x111111), 1);
            }
            std::string chap;
            for (const auto& c : captions.chapters) if (c.start <= to) chap = c.title;
            const double d = to - from;
            std::string line = (d >= 0 ? "+" : "\xE2\x88\x92") + fmtTime(std::round(std::abs(d)));
            if (!chap.empty()) line = gfx::ellipsize(g, ui::F_META, chap, 320) + "  \xC2\xB7  " + line;
            gfx::text(g, ui::F_META, line, cx, ty - 30, ui::TEXT, 1);
            if (pk >= 0 && !jumpShow) {
              const std::string yh = std::string("Y  ") + tr(K::MostWatched); const float yw = gfx::textWidth(g, ui::F_BADGE, yh) + 16;
              gfx::rect(g, cx - yw / 2, ty - 56, yw, 20, ui::alpha(rgb(0x000000), .6f), 10);
              gfx::text(g, ui::F_BADGE, yh, cx, ty - 53, rgb(0xfde047), 1);
            }
          }
          // Ilha dos ícones: largura = soma dos itens (o focado abre com o nome) + margens da maqueta.
          float islandW = 12;
          for (int n = 0; n < count; ++n) islandW += std::max(44.f, aItem[order[n]].w) + 4;  // min-width: 44px como na maqueta
          float islandX = ui::W - 32 - islandW + shake;
          if (ab) { gfx::shadow(g, islandX, 640 + 8, islandW, 52, 26, 24, .45f); gfx::rect(g, islandX, 640, islandW, 52, pal.island, 26); }
          else barIsland(g, bs, islandX, 640, islandW, 52, true);
          const int iconIndex[] = {-1, 0, 1, 2, 2, 3, 4, 5, 6, 7, 8, 10, 9, 2};  // opção → ícone da maqueta
          float x = islandX + 6;
          for (int n = 0; n < count; ++n) {
            int i = order[n]; auto& m = aItem[i];
            bool focused = options && i == sel;
            m.hot += ((focused ? 1.f : 0.f) - m.hot) * ui::ease(.25f);
            float itemX = x + 2, w = std::max(44.f, m.w), cxIcon = itemX + 22;
            float press = focused && pressedNow ? .9f : 1.f, lens = m.lens * press;
            if (focused) {  // pílula clara com o nome
              float pwid = w * press, phgt = 44 * press, pxL = itemX + (w - pwid) / 2;
              focusShape(pxL, pwid, phgt, press, cxIcon);
              float la = std::clamp((float(now - barSelAt) - 80) / 200.f, 0.f, 1.f);
              if (!pillLabel.empty() && w > 60) gfx::text(g, ui::F_CARD, pillLabel, itemX + 44 - 6 * (1 - la), 656, ui::alpha(skin.label, la * std::clamp((w - 60) / 30, 0.f, 1.f)));
              focusX = itemX + w / 2;
            }
            Color ink = ui::mix(skin.iconBase, skin.iconInk, m.hot);
            bool filled = (i == PlayerUI::RATE && likeState == "LIKE") || (i == PlayerUI::DISLIKE && likeState == "DISLIKE") || (i == PlayerUI::AUDIO && pl.nest);
            float spin = i == PlayerUI::LOOP && aRepeatAt ? (now - aRepeatAt) / 600.f : -1;
            int icon = iconIndex[std::clamp(i, 0, int(sizeof iconIndex / sizeof *iconIndex) - 1)];
            if (icon >= 0) androidIcon(g, icon, cxIcon, 666, 24 * lens, ink, focused, t, filled, spin);
            if (i == PlayerUI::VIDEO) {  // "1080" no canto do engrenagem
              int height = playback::labelHeight(videoTex.w, pl.actualHeight.load());
              const char* badge = height>=1080?"1080":height>=720?"720":height>=480?"480":height>=360?"360":height>=240?"240":height>0?"144":"?";
              float bw = gfx::textWidth(g, ui::F_BADGE, badge) + 8;
              if (skin.badge.a > 0) {
                gfx::rect(g, itemX + 22, 647, bw, 12, skin.badge, 4);
                gfx::text(g, ui::F_BADGE, badge, itemX + 22 + bw / 2, 647, skin.badgeInk, 1);
              }
            }
            if ((i == PlayerUI::LOOP && pl.loop) || (i == PlayerUI::AUDIO && pl.nest))  // ponto verde de "ligado"
              gfx::rect(g, itemX + 44 - 15, 644 + 9, 7, 7, rgb(0x22c55e), 3.5f);
            x += w + 4;
          }
          if (options && sel == 0) focusX = pxc;
          // Onda ao apertar: círculo claro que cresce 2,6x e some em 550 ms.
          float rp = (now - barPressAt) / 550.f;
          if (barPressAt && rp < 1 && options && !ui::reduced()) {
            float r = 28 * (.2f + 2.4f * (1 - (1 - rp) * (1 - rp)));
            float rx = sel == 0 ? pxc : focusX - (aItem[std::min(sel, 15)].w - 44) / 2;
            gfx::rect(g, rx - r, 666 - r, 2 * r, 2 * r, ui::alpha(skin.ripple, .5f * (1 - rp)), r);
          }
          // Partículas: ♥ no Gostei, ♪♫ no Som, • no Play, ✦• no resto (voam para cima e somem em 900 ms).
          if (barPressAt != aPressSeen) {
            aPressSeen = barPressAt;
            if (sel == PlayerUI::LOOP) aRepeatAt = now;
            float ox = sel == 0 ? pxc : focusX - (aItem[std::min(sel, 15)].w - 44) / 2, oy = 656;
            int n = ui::reduced() ? 0 : sel == PlayerUI::RATE ? 12 : sel == 0 ? 6 : 8;  // partículas só com animações completas
            for (int q = 0; q < n && aParts.size() < 96; ++q) {
              float ang = -1.5708f + (float(SDL_rand(1000)) / 1000 - .5f) * 2.2f, dist = 50 + float(SDL_rand(1000)) / 1000 * 70;
              int kind = sel == PlayerUI::RATE ? (q % 3 == 2 ? 0 : 1) : sel == PlayerUI::AUDIO ? (q % 2 ? 4 : 3) : sel == 0 ? 2 : (q % 2 ? 2 : 0);
              aParts.push_back({ox, oy, std::cos(ang) * dist, std::sin(ang) * dist, (float(SDL_rand(1000)) / 1000 - .5f) * 2.1f, now, kind});
            }
          }
          aParts.erase(std::remove_if(aParts.begin(), aParts.end(), [&](const AParticle& a) { return now - a.born >= 900; }), aParts.end());
          for (const auto& a : aParts) {
            float u = (now - a.born) / 900.f, e = 1 - (1 - u) * (1 - u) * (1 - u);  // cubic-bezier(.2,.8,.3,1)
            Color pc = bs == barstyle::NEON ? hsv(a.rot * .3f + float(a.born % 1000) / 1000, .8f, 1) : skin.particle;
            androidSymbol(g, a.kind, a.x + a.dx * e, a.y + a.dy * e, 1 - .6f * e, a.rot * e, ui::alpha(pc, 1 - u));
          }
          // A dica segue o foco com mola (transição left 350 ms com "passada").
          if (aTipX < 0 || !options) { aTipX = focusX; aTipV = 0; }
          static float tipAcc = 0;
          for (tipAcc += ui::dt60; tipAcc >= 1; tipAcc -= 1) { aTipV = (aTipV + (focusX - aTipX) * .2f) * .64f; aTipX += aTipV; }
          if (ui::fxOff()) { aTipX = focusX; aTipV = 0; }
          focusX = aTipX;
        }
        if (dlFocus) {
          DownloadEntry de; bool has = downloads.find(playing.id, de);
          std::string value;
          if (!has) value = tr(videoModeLabel(settings.videoMode));
          else if (de.state == DownloadEntry::DONE) value = std::string(tr(K::DownloadDone)) + " · " + std::to_string(de.height) + "p";
          else if (de.state == DownloadEntry::FAILED) value = tr(K::DownloadRetry);
          else value = downloads.hold ? std::string(std::to_string(int(de.progress() * 100))) + "% · " + tr(K::DownloadAfterVideo)
                                      : std::string(tr(K::DownloadActive)) + std::to_string(int(de.progress() * 100)) + "%";
          tipLabel.update(g, ui::F_CARD, tr(has ? K::Downloads : K::DownloadVideo), 310);
          tipValue.update(g, ui::F_DETAIL, value.c_str(), 360);
          float appear = std::clamp((now - barSelAt) / 160.f, 0.f, 1.f); appear = 1 - (1 - appear) * (1 - appear);
          playerTip(g, focusX, tipLabel, tipValue, false, appear);
        }
        if (options) {
          const K labels[] = {pl.paused ? K::Resume : K::Pause, K::Captions, K::PlayerQuality, K::Sound,
                              K::AudioTrack, K::SleepTimer, K::Like, K::Dislike, K::Comments, K::PlaybackSpeed, K::RepeatVideo, K::ShareDo, K::Channel, K::ChannelLive};
          const char* value = "";
          std::string timerValue;
          switch (playerUI.selected) {
            case PlayerUI::CC:
              value = tr(captionLoader.loading ? K::Loading : captions.failed ? K::CaptionsFailed :
                         captions.reason == "live_clock" ? K::CaptionsLiveClock : captions.tracks.empty() ?
                         (live ? K::CaptionsLiveNone : K::CaptionsNone) : settings.captions ? K::CaptionsOn : K::CaptionsOff);
              break;
            case PlayerUI::VIDEO: {
              int resolution = playback::labelHeight(videoTex.w,pl.actualHeight.load()), sourceFps = pl.actualFps.load();
              int targetFps = std::min(sourceFps, pl.presentFps.load());
              const char* mode = pl.waiting() ? nullptr : tr(pl.direct ? K::Console : pl.original ? K::ServerOriginal : K::ServerConverted);
              if (resolution != lastQuality || sourceFps != lastSourceFps || targetFps != lastTargetFps || lastOutput != (int)g.extent.height || mode != lastMode) {
                resolutionLabel = resolution ? std::to_string(resolution) + "p" : tr(K::Loading);
                if (sourceFps) resolutionLabel += std::to_string(sourceFps);
                if (sourceFps > targetFps) resolutionLabel += " -> " + std::to_string(targetFps) + " fps";
                qualityLabel = resolutionLabel + " · " + std::to_string(g.extent.height) + "p";
                if (mode) { qualityLabel += " · "; qualityLabel += mode; }
                lastQuality = resolution; lastSourceFps = sourceFps; lastTargetFps = targetFps;
                lastOutput = (int)g.extent.height; lastMode = mode;
              }
              value = qualityLabel.c_str(); break;
            }
            case PlayerUI::AUDIO: value = pl.nest ? nestName.c_str() : tr(K::TV); break;
            case PlayerUI::TRACK: value = selectedTrackLabel.c_str(); break;
            case PlayerUI::TIMER:
              if (sleep.active && !sleep.end) { timerValue = fmtTime(std::ceil(sleepLeft)); value = timerValue.c_str(); }
              else value = tr(sleep.active ? K::SleepEnd : K::SleepOff);
              break;
            case PlayerUI::RATE:
              if (extras.votes.available) value=extras.likesLabel.c_str();
              else if (likeState == "LIKE") value=tr(K::Liked);
              break;
            case PlayerUI::DISLIKE:
              if (extras.votes.available) value=extras.dislikesLabel.c_str();
              else if (likeState == "DISLIKE") value=tr(K::Disliked);
              break;
            case PlayerUI::COMMENTS: break;
            case PlayerUI::SPEED: value=tr(K::SpeedLive); if (!live) value=audio::speedLabels[audio::speedIndex(pl.speed)]; break;
            case PlayerUI::LOOP: value=tr(live ? K::SpeedLive : pl.loop ? K::RepeatOn : K::RepeatOff); break;
            case PlayerUI::SHARE: value = tr(K::ShareHelp); break;
            case PlayerUI::CHANNEL: value = channel.c_str(); break;
            case PlayerUI::EDGE: value = tr(K::GoLive); break;
          }
          tipLabel.update(g, ui::F_CARD, tr(labels[playerUI.selected]), 310);
          tipValue.update(g, ui::F_DETAIL, value, 360);
          float appear = std::clamp((now - barSelAt) / 160.f, 0.f, 1.f); appear = 1 - (1 - appear) * (1 - appear);
          if (ab) appear = 1;
          playerTip(g, focusX, tipLabel, tipValue, transportFocus, appear);
          if (playerUI.selected==PlayerUI::DISLIKE && extras.votes.available)
            gfx::text(g,ui::F_DETAIL,tr(K::DislikeEstimate),40,533,ui::MUTED);
        }
      }
      if (!panelOpen && !pl.live && pl.state==player::PLAYING)
        sponsorUI.hud(g,sponsors,settings.sponsorBlock,pl.position(),pl.duration,now,settings.lang);
      if (settings.captions && !captions.failed && !panelOpen && videoTex.ready) {
        int index = captions.at(pl.position());
        if (index != captionIndex) {
          captionIndex = index; captionLines.clear(); captionWidth = 0;
          if (index >= 0) {
            captionLines = gfx::wrap(g, ui::F_H2, captions.cues[(size_t)index].text, ui::W-120, 2);
            for (size_t i = 0; i < captionLines.size(); i++) {
              captionLineWidths[i] = gfx::textWidth(g, ui::F_H2, captionLines[i]);
              captionWidth = std::max(captionWidth, captionLineWidths[i]);
            }
          }
        }
        if (!captionLines.empty()) {
          float lineH=g.fonts[ui::F_H2].lineH+4;
          float height = (float)captionLines.size() * lineH + 16, bottom = show ? 482 : 674;
          gfx::rect(g, (ui::W - captionWidth) / 2 - 18, bottom - height, captionWidth + 36, height, {0, 0, 0, 0.78f}, 8);
          float cy = bottom - height + 8;
          for (size_t i = 0; i < captionLines.size(); i++) {
            gfx::text(g, ui::F_H2, captionLines[i], (ui::W - captionLineWidths[i]) / 2, cy, ui::TEXT); cy += lineH;
          }
        }
      }
      drawComments(g,commentsView,extras,playerUI.panel==PlayerUI::COMMENTS_PANEL,settings.lang,now);
      if (chapterToast >= 0 && chapterToast < (int)captions.chapters.size() && now < chapterToastAt + 2200 && playerUI.panel == PlayerUI::NONE) {
        // aviso do salto de capítulo: número grande + "Capítulo 4 de 7" + título
        const float k = std::min(1.f, (now - chapterToastAt) / 220.f), out = now > chapterToastAt + 1900 ? 1 - (now - chapterToastAt - 1900) / 300.f : 1, a = k * out;
        const std::string num = std::to_string(chapterToast + 1);
        const std::string sub = std::string(tr(K::Chapter)) + " " + num + " " + tr(K::ChapterOf) + " " + std::to_string(captions.chapters.size());
        const std::string title = gfx::ellipsize(g, ui::F_H2, captions.chapters[(size_t)chapterToast].title, 560);
        const float nw = std::max(36.f, gfx::textWidth(g, ui::F_BIG, num)), tw = std::max(gfx::textWidth(g, ui::F_SMALL, sub), gfx::textWidth(g, ui::F_H2, title));
        const float w = nw + tw + 66, x = (ui::W - w) / 2, y = 56 - 10 * (1 - k);
        gfx::shadow(g, x, y + 6, w, 74, 20, 24, .5f * a);
        gfx::rect(g, x, y, w, 74, ui::alpha(rgb(0x18181b), .95f * a), 20);
        gfx::text(g, ui::F_BIG, num, x + 22 + nw / 2, y + 37 - g.fonts[ui::F_BIG].size * .62f, ui::alpha(rgb(0xa8c7fa), a), 1);
        gfx::text(g, ui::F_SMALL, sub, x + nw + 44, y + 12, ui::alpha(ui::MUTED, a));
        gfx::text(g, ui::F_H2, title, x + nw + 44, y + 34, ui::alpha(ui::TEXT, a));
      }
      if (playerUI.panel == PlayerUI::CHAPTERS_PANEL) {
        // painel lateral com os capítulos e a miniatura de cada um (das mesmas tiras da prévia ao adiantar)
        const auto& ch = captions.chapters; const int n = (int)ch.size();
        const float k = ui::fxOff() ? 1.f : std::min(1.f, (now - chapterOpenAt) / 260.f), e = 1 - (1 - k) * (1 - k) * (1 - k);
        const float w = 500, x = ui::W - w * e, rowH = 86, top = 108;
        gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .35f * e});
        gfx::rect(g, x, 0, w, ui::H, ui::alpha(rgb(0x0c0c0f), .96f), 0);
        gfx::rect(g, x, 0, 1, ui::H, ui::alpha(rgb(0xffffff), .1f), 0);
        gfx::text(g, ui::F_BIG, std::string(tr(K::Chapters)) + " \xC2\xB7 " + std::to_string(n), x + 32, 44, ui::TEXT);
        const int visible = 6, sel = std::clamp(playerUI.panelSel, 0, std::max(0, n - 1));
        const int first = std::clamp(sel - visible / 2, 0, std::max(0, n - visible));
        int playingNow = 0; for (int i = 0; i < n; ++i) if (ch[(size_t)i].start <= pl.position() + .5) playingNow = i;
        if (preview.id == playing.id) { std::vector<double> starts; starts.reserve(ch.size()); for (const auto& c : ch) starts.push_back(c.start); preview.wantThumbs(starts); }
        for (int i = first; i < std::min(n, first + visible); ++i) {
          const float ry = top + (i - first) * rowH; const bool focused = i == sel, cur = i == playingNow;
          if (focused) { gfx::rect(g, x + 20, ry, w - 40, rowH - 8, ui::TEXT, 14); }
          const float iw = 112, ih = 63, ix = x + 30, iy = ry + (rowH - 8 - ih) / 2;
          gfx::rect(g, ix, iy, iw, ih, rgb(0x1c1c22), 8);
          int cell = 0; const gfx::Tex* own = preview.id == playing.id ? preview.chapterThumb((size_t)i) : nullptr;
          if (own) gfx::imagePart(g, *own, ix, iy, iw, ih, 0, 0, 1, 1, {1, 1, 1, 1});
          else if (const auto* sh = preview.id == playing.id ? preview.frame(previewWorker, ch[(size_t)i].start + 1, cell, now) : nullptr) preview.draw(g, *sh, cell, ix, iy, iw, ih, 8, {1, 1, 1, 1});
          else gfx::rect(g, ix, iy, iw, ih, rgb(0x1c1c22), 8);
          const Color tc = focused ? ui::INK : ui::TEXT, mc = focused ? ui::alpha(ui::INK, .7f) : cur ? rgb(0xa8c7fa) : ui::MUTED;
          const auto lines = gfx::wrap(g, ui::F_BODY, ch[(size_t)i].title, w - 220, 2);
          float ty = iy + 2;
          for (const auto& l : lines) { gfx::text(g, ui::F_BODY, l, ix + iw + 18, ty, tc); ty += g.fonts[ui::F_BODY].lineH; }
          const std::string meta = fmtTime(ch[(size_t)i].start);
          gfx::text(g, ui::F_SMALL, meta, ix + iw + 18, ty + 2, mc);
          if (cur) {  // o que está tocando: triângulo de play depois do tempo
            const float tx = ix + iw + 18 + gfx::textWidth(g, ui::F_SMALL, meta) + 10, tyc = ty + 2 + g.fonts[ui::F_SMALL].size * .62f;
            gfx::triangle(g, tx, tyc - 6, tx, tyc + 6, tx + 10, tyc, mc);
          }
        }
        float hx = hint(g, x + 32, ui::H - 56, tr(K::BtnVertical), XG, tr(K::ChooseRow));
        hx = hint(g, hx, ui::H - 56, "A", XA, tr(K::ChapterJump));
        hint(g, hx, ui::H - 56, "B", XB, tr(K::Back));
      }
      if (playerUI.panel!=PlayerUI::SPEED_PANEL) speedView = SpeedView{};
      if (playerUI.panel!=PlayerUI::QUALITY) qualityView = QualityView{};
      if (playerUI.panel==PlayerUI::SPEED_PANEL) {
        int current=0; for (int i=0;i<8;++i) if (audio::speeds[i]==pl.speed) current=i;
        drawSpeed(g,speedView,playerUI.panelSel,current,pl.duration,pl.live,nestOut,settings.lang,now);
      } else if (playerUI.panel==PlayerUI::QUALITY) {
        std::string live;
        if (pl.actualHeight>0) {
          int source=playback::labelHeight(videoTex.w,pl.actualHeight.load());
          live=std::to_string(source)+"p"+(pl.actualFps>0 ? std::to_string(pl.actualFps.load()) : "");
        }
        const Thumbs::Slot* ts=thumbs.get(thumbsWorker,playing.id,frame,pl.direct);
        static std::vector<std::string> help; static float helpW=0; static i18n::Lang helpLang=i18n::Lang::EN;
        float sideW=std::min(ui::W-60,860.f)-30-std::min(470.f,std::min(ui::W-60,860.f)*.56f)-60;
        if (helpW!=sideW || helpLang!=settings.lang) { help=gfx::wrap(g,ui::F_TINY,tr(K::ManualQualityHelp),sideW,3); helpW=sideW; helpLang=settings.lang; }
        drawQuality(g,qualityView,offeredQualities,playerUI.panelSel,settings.videoMode,live,pl.actualHeight>0 ? playback::labelHeight(videoTex.w,pl.actualHeight.load()) : 0,
                    ts ? &ts->tex : nullptr,help,settings.lang,now);
      } else if (playerUI.panel != PlayerUI::NONE && playerUI.panel != PlayerUI::COMMENTS_PANEL && playerUI.panel != PlayerUI::CHAPTERS_PANEL) {
        bool list=playerUI.panel==PlayerUI::TRACKS || playerUI.panel==PlayerUI::QUALITY;
        float w = 720, h = playerUI.panel==PlayerUI::QUALITY?490:list?430:330, x = (ui::W - w) / 2, y = playerUI.panel==PlayerUI::QUALITY?100:list?140:190;
        gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.55f});
        gfx::shadow(g, x, y + 10, w, h, 24, 32, 0.6f);
        gfx::rect(g, x, y, w, h, ui::SURFACE, 24);
        bool ccPanel = playerUI.panel == PlayerUI::CAPTIONS;
        gfx::text(g, ui::F_BIG, tr(ccPanel ? K::Captions : playerUI.panel == PlayerUI::QUALITY ? K::PlayerQuality : playerUI.panel==PlayerUI::TRACKS ? K::AudioTrack : K::Sound), x + 36, y + 28, ui::TEXT);
        if (playerUI.panel==PlayerUI::QUALITY && pl.actualHeight>0) {
          int source=playback::labelHeight(videoTex.w,pl.actualHeight.load());
          if (source!=lastQuality || pl.actualFps!=lastSourceFps) {
            resolutionLabel=std::to_string(source)+"p"+(pl.actualFps>0 ? std::to_string(pl.actualFps.load()) : "");
            lastQuality=source;lastSourceFps=pl.actualFps.load();lastOutput=-1;
          }
          gfx::text(g,ui::F_H2,resolutionLabel,x+w-36,y+35,ui::A2,2);
        }
        if (ccPanel && (captionLoader.loading || captions.failed || captions.tracks.empty())) {
          gfx::text(g, ui::F_BODY, tr(captionLoader.loading ? K::CaptionsLoading : captions.failed ? K::CaptionsFailed : captions.reason == "live_clock" ? K::CaptionsLiveClock : pl.live ? K::CaptionsLiveNone : K::CaptionsNone), x + 36, y + 110, ui::MUTED);
        } else {
          int count = ccPanel ? 2 : playerUI.panel == PlayerUI::QUALITY ? offeredQualities.count : playerUI.panel==PlayerUI::TRACKS ? (int)audioTracks.size() : 2;
          int first=list ? std::max(0,playerUI.panelSel-3) : 0;
          for (int i = first; i < std::min(count,first+4); i++) {
            float ry = y + 90 + (i-first) * 58;
            bool focused = playerUI.panelSel == i;
            bool disabled = playerUI.panel == PlayerUI::SOUND && i == 1 && !nestAvailable;
            gfx::rect(g, x + 30, ry, w - 60, 50, focused ? ui::TEXT : ui::SURFACE2, 10);
            std::string label;
            if (ccPanel && !i) label = tr(settings.captions ? K::CaptionsOn : K::CaptionsOff);
            else if (ccPanel) {
              label = tr(K::CaptionsLanguage);
              for (const auto& track : captions.tracks) if (track.code == captions.selected)
                label = track.name + " · " + tr(track.automatic ? K::CaptionsAuto : K::CaptionsManual);
            } else if (playerUI.panel == PlayerUI::QUALITY) label = tr(videoModeLabel(offeredQualities.modes[i]));
            else if (playerUI.panel==PlayerUI::TRACKS) label=trackLabels[i];
            else label = i ? nestName : tr(K::TV);
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, label, w - 132), x + 50, ry + (playerUI.panel==PlayerUI::QUALITY?(50-g.fonts[ui::F_BODY].size)/2:14), disabled ? ui::FAINT : focused ? ui::INK : ui::TEXT);
          }
        }
        if(playerUI.panel==PlayerUI::QUALITY) {
          float hy=y+330;
          for(const auto& line:qualityHelpLines){gfx::textBox(g,ui::F_SMALL,line,x+36,hy,w-72,ui::MUTED);hy+=g.fonts[ui::F_SMALL].lineH+2;}
        }
        float hx = hint(g, x + 36, y + h - 42, tr(K::BtnVertical), XG, tr(K::ChooseRow));
        hx = hint(g, hx, y + h - 42, "A", XA, tr(K::SleepApply));
        hint(g, hx, y + h - 42, "B", XB, tr(K::Back));
      }
      if (ratePanel) {
        // dois botões redondos com o joinha, como no YouTube: aceso (cheio, na cor de destaque) o que está marcado
        float w = 560, h = 252, x = (ui::W - w) / 2, y = ui::H - 456;
        gfx::shadow(g, x, y + 10, w, h, 24, 32, 0.6f);
        gfx::rect(g, x, y, w, h, ui::SURFACE, 24);
        gfx::text(g, ui::F_H2, tr(K::RateTitle), x + 32, y + 26, ui::TEXT);
        const float d = 96, gap = 56;
        for (int i = 0; i < 2; i++) {
          float bx = x + w / 2 + (i == 0 ? -gap / 2 - d : gap / 2), bt = y + 78;
          bool sel = rateSel == i, on = likeState == (i == 0 ? "LIKE" : "DISLIKE");
          if (sel) gfx::rect(g, bx - 4, bt - 4, d + 8, d + 8, ui::alpha(rgb(0xffffff), 0.9f), d / 2 + 4);
          gfx::rect(g, bx, bt, d, d, on ? ui::A1 : sel ? ui::SURFACE2 : ui::alpha(rgb(0xffffff), 0.08f), d / 2);
          int which = i == 0 ? (on ? icons::THUMB_UP_FILL : icons::THUMB_UP) : (on ? icons::THUMB_DOWN_FILL : icons::THUMB_DOWN);
          glyph(g, which, true, bx + (d - 48) / 2, bt + (d - 48) / 2, on || sel ? rgb(0xffffff) : ui::MUTED);
        }
        float hx = hint(g, x + 32, y + 206, tr(K::BtnHorizontal), XG, tr(K::ChangeValue));
        hx = hint(g, hx, y + 206, "A", XA, tr(K::SleepApply));
        hint(g, hx, y + 206, "B", XB, tr(K::Close));
      }
      if (playerUI.shelf && !nextAt && !panelOpen) {
        // Estantería: vídeo atenuado, pestañas sobre la fila y tarjetas como en Inicio (la siguiente asoma a la derecha).
        if (upNextList.empty() && !upNext.id.empty()) upNextList.push_back(upNext);
        float k = ui::reduced() ? 1.f : std::clamp((now - playerUI.shelfAt) / 260.f, 0.f, 1.f), e = 1 - (1 - k) * (1 - k) * (1 - k);
        gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.45f});
        gfx::vgrad(g, 0, 300, ui::W, 80, {0, 0, 0, 0}, {0, 0, 0, 1});
        gfx::rect(g, 0, 380, ui::W, ui::H - 380, {0, 0, 0, 1});
        const K tabs[3] = {K::UpNext, K::ShelfChannel, K::ShelfRelated};
        float tx = 64, ty = 392;
        for (int i = 0; i < 3; ++i) {
          bool on = i == playerUI.shelfTab;
          float w = gfx::text(g, ui::F_VIDEO_TITLE, tr(tabs[i]), tx, ty, on ? ui::TEXT : ui::MUTED);
          if (on) gfx::hgrad(g, tx, ty + g.fonts[ui::F_VIDEO_TITLE].lineH + 4, w, 4, ui::A1, ui::A2, 2);
          tx += w + 40;
        }
        const auto& list = shelfList(playerUI.shelfTab);
        float cw = 288, ch = 162, gap = 26, cy = ty + g.fonts[ui::F_VIDEO_TITLE].lineH + 26 + 24 * (1 - e);
        int sel = std::clamp(playerUI.shelfSel, 0, std::max(0, (int)list.size() - 1)), first = std::max(0, sel - 2);
        if (list.empty()) {
          bool loading = playerUI.shelfTab == 1 ? channelLoading : nextPending;
          if (loading) spinner(g, ui::W / 2, cy + ch / 2, 22, t);
          else gfx::text(g, ui::F_BODY, tr(K::ShelfEmpty), ui::W / 2, cy + ch / 2 - 12, ui::MUTED, 1);
        }
        for (int i = first; i < (int)list.size(); ++i) {
          float cx = 64 + (i - first) * (cw + gap);
          if (cx > ui::W) break;
          const Video& v = list[(size_t)i];
          bool fo = i == sel;
          if (fo) rgbRing(g, cx, cy, cw, ch, 12, e, ui::H);
          gfx::rect(g, cx, cy, cw, ch, ui::SURFACE2, 12);
          if (const Thumbs::Slot* s = thumbs.get(thumbsWorker, v.id, frame, pl.direct)) gfx::image(g, s->tex, cx, cy, cw, ch, 12, {1, 1, 1, e});
          if (v.dur > 0) {
            std::string d = fmtTime(v.dur); float dw = gfx::textWidth(g, ui::F_BADGE, d) + 10, dh = g.fonts[ui::F_BADGE].lineH + 4;
            gfx::rect(g, cx + cw - dw - 6, cy + ch - dh - 6, dw, dh, {0, 0, 0, 0.8f}, 4);
            gfx::text(g, ui::F_BADGE, d, cx + cw - dw - 1, cy + ch - dh - 4, ui::TEXT);
          }
          float ly = cy + ch + 10;
          for (const auto& line : gfx::wrap(g, ui::F_CARD, v.title, cw, 2)) { gfx::text(g, ui::F_CARD, line, cx, ly, fo ? ui::TEXT : rgb(0xd4d4d8)); ly += g.fonts[ui::F_CARD].lineH; }
          std::string by = v.channel; if (!v.views.empty()) by += (by.empty() ? "" : " \xC2\xB7 ") + v.views;
          if (ly + g.fonts[ui::F_TINY].lineH < 678) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, by, cw), cx, ly + 2, ui::MUTED);
        }
        float hx = 64, hy = 684;
        float lbw = buttonGlyph(g, hx, hy, "LB", XG); hx = hint(g, hx + lbw + 4, hy, "RB", XG, tr(K::ShelfTabs));
        if (!list.empty()) hx = hint(g, hx, hy, "A", XA, tr(K::WatchNow));
        hint(g, hx, hy, "B", XB, tr(K::ShelfHide));
      }
      if (nextAt || nextView.open > 0) {
        if (upNextList.empty() && !upNext.id.empty()) upNextList.push_back(upNext);
        double left = nextAt > now ? (nextAt - now) / 1000.0 : 0;
        if (nextView.paused) left = nextView.pauseLeft / 1000.0;
        drawNext(g, nextView, nextAt != 0, upNextList, left, 8.0, [&](const std::string& id) -> const gfx::Tex* {
          const Thumbs::Slot* s = thumbs.get(thumbsWorker, id, frame, pl.direct); return s ? &s->tex : nullptr; }, settings.lang, now);
      }
      if (pl.waiting() && !panelOpen) {
        spinner(g, ui::W / 2, ui::H / 2, 26, t);
        gfx::text(g, ui::F_BODY, pl.state == player::CONNECTING ? tr(pl.direct ? K::Loading : K::RequestingVideo) : tr(K::Loading), ui::W / 2, ui::H / 2 + 46, ui::TEXT, 1);
      }
      if (pl.state == player::FAILED && !panelOpen) {
        float w=std::min(900.f,ui::W-100), y=ui::H/2-95;
        gfx::rect(g,(ui::W-w)/2,y,w,190,ui::SURFACE,22);
        gfx::text(g,ui::F_H2,tr(K::VideoFailed),ui::W/2,y+24,ui::TEXT,1);
        float lineY=y+76;
        for (const auto& line:gfx::wrap(g,ui::F_BODY,tr(i18n::playerError(pl.error)),w-64,3)) {
          gfx::text(g,ui::F_BODY,line,ui::W/2,lineY,ui::MUTED,1); lineY+=g.fonts[ui::F_BODY].lineH+4;
        }
        if(playback::manual(settings.videoMode))hint(g,(ui::W-w)/2+32,y+152,"Y",XY,tr(K::PlayerQuality));
      }
    }

    }

    if (sleep.active && screen == PLAYER && nav.musicNow) {
      std::string value = sleep.end ? tr(K::SleepEnd) : fmtTime(std::ceil(sleepLeft));
      if (sleep.end && sleepLeft >= 0) value += " · " + fmtTime(std::ceil(sleepLeft));
      std::string label = std::string(tr(K::SleepTimer)) + " · " + value;
      // esquina de arriba del lado de la cola, sobre las pestañas (en árabe a la izquierda)
      float w = gfx::textWidth(g, ui::F_SMALL, label) + 30, x = g.rtlText ? nowLayout(true).rightX : ui::W - 48 - w;
      float y = 24;
      gfx::rect(g, x, y, w, 32, ui::SURFACE2, 16);
      gfx::text(g, ui::F_SMALL, label, x + 15, y + 7, ui::MUTED);
    }
    if (nav.menu) {
      DownloadEntry e;
      if (!downloads.find(nav.menuItem.id, e)) nav.menuDownload = std::string(tr(K::DownloadVideo)) + " (" + tr(videoModeLabel(settings.videoMode)) + ")";
      else if (e.state == DownloadEntry::DONE) nav.menuDownload = tr(K::DownloadDelete);
      else if (e.state == DownloadEntry::FAILED) nav.menuDownload = tr(K::DownloadRetry);
      else nav.menuDownload = std::string(tr(K::DownloadCancel)) + " · " + std::to_string(int(e.progress() * 100)) + "%";
      nav.drawMenu(g, settings.lang);
    }
    localUI.draw(g,settings.lang);
    if (quitPanel) {
      gfx::rect(g, 0, 0, ui::W, 720, {0, 0, 0, 0.78f});
      float pw = 780, ph = 196, px = (ui::W - pw) / 2, py = (720 - ph) / 2;
      gfx::rect(g, px, py, pw, ph, ui::SURFACE, 28);
      gfx::hgrad(g, px + 48, py + 24, 56, 4, ui::A1, ui::A2, 2);
      gfx::text(g, ui::F_BIG, tr(K::QuitTitle), px + 48, py + 52, ui::TEXT);
      float hx = hint(g, px + 48, py + ph - 62, "A", XA, tr(K::AnswerYes));
      hint(g, hx, py + ph - 62, "B", XB, tr(K::AnswerNo));
    }
    if (nav.unsubscribe) {
      gfx::rect(g, 0, 0, ui::W, 720, {0,0,0,0.8f}); gfx::rect(g, (ui::W-780)/2, 250, 780, 210, ui::SURFACE, 24);
      gfx::text(g, ui::F_H2, tr(K::SubscribeConfirm), (ui::W-700)/2, 290, ui::TEXT);
      float hx = hint(g, (ui::W-700)/2, 398, "A", XA, tr(K::Confirm)); hint(g, hx, 398, "B", XB, tr(K::Cancel));
    }
    if (nav.busy && screen != PLAYER) {
      gfx::rect(g, (ui::W-460)/2, 615, 460, 48, ui::SURFACE2, 24);
      gfx::text(g, ui::F_CHAN, tr(nav.actionPath.rfind("/api/nav/play?",0) == 0 ? K::StartingQueue : K::Saving), ui::W/2, 630, ui::TEXT, 1);
    }
    if (phonePanel) {
      // 6.4: painel Teléfono com as duas formas de usar o celular. À esquerda (ou em cima, em 4:3 e texto grande), o
      // controle pelo celular como opção recomendada: QR grande da página local com uma linha de leitura, borda RGB,
      // selo "Recomendado", vantagens e passos. Ao lado, transmitir pelo app do YouTube com o código da TV, como antes.
      {
        auto url = phoneSearch.url();
        if (url != phoneQrUrl) { phoneQrUrl = url; phoneQr = url.empty() ? qr::Code{} : qr::encode(url); }
      }
      const float ft = float(t);
      const float ek = ui::fxOff() ? 1.f : std::clamp(float(now - phonePanelAt) / 420.f, 0.f, 1.f), ee = 1 - (1 - ek) * (1 - ek) * (1 - ek);
      gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.74f * ee});
      gfx::Shift panelIn(g, 0, (1 - ee) * 26, ee);
      const bool two = !ui::large && ui::W - 80 >= 1000;
      const float pw = two ? std::min(1060.f, ui::W - 80) : std::min(900.f, ui::W - 48), ph = std::min(ui::H - 36.f, 640.f);
      const float px = (ui::W - pw) / 2, py = (ui::H - ph) / 2;
      gfx::shadow(g, px, py + 10, pw, ph, 30, 40, 0.6f);
      gfx::rect(g, px, py, pw, ph, rgb(0x17171b), 30);
      const float bigH = g.fonts[ui::F_BIG].lineH, smH = g.fonts[ui::F_SMALL].lineH, tyH = g.fonts[ui::F_TINY].lineH;
      icon(g, 2, px + 52, py + 26 + bigH / 2, ui::TEXT, rgb(0x17171b));
      gfx::text(g, ui::F_BIG, gfx::ellipsize(g, ui::F_BIG, tr(K::PhonePanelTitle), pw - 120), px + 84, py + 24, ui::TEXT);
      gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::PhonePanelSub), pw - 80), px + 40, py + 30 + bigH, ui::MUTED);
      const float top = py + 30 + bigH + smH + 22, hintsY = py + ph - 50, bottom = hintsY - 16, gap = 22;
      const float recW = two ? std::floor((pw - 80 - gap) * .62f) : pw - 80;
      const float recH = two ? bottom - top : std::floor((bottom - top - 16) * .64f);
      const float rx = px + 40, ry = top;
      const float cx0 = two ? rx + recW + gap : rx, cy0 = two ? top : ry + recH + 16, cw = two ? pw - 80 - recW - gap : recW, ch = bottom - cy0;
      // ---- opção recomendada: brilho que respira, borda RGB e cartão em degradê
      if (!ui::reduced()) gfx::rect(g, rx - 18, ry - 18, recW + 36, recH + 36, ui::alpha(ui::A1, .10f + .07f * std::sin(ft * 2.6f)), 40, 24);
      rgbRing(g, rx, ry, recW, recH, 24, 1, 9999, true);
      gfx::hgrad(g, rx, ry, recW, recH, rgb(0x2a0b16), rgb(0x0c1a2c), 24);
      const float pad = 22;
      // QR grande; a linha vermelha de leitura sobe e desce
      const float capH = smH + tyH + 10;
      float q = std::min(two ? 250.f : 176.f, recH - 2 * pad - capH);
      // altura do bloco de texto (títulos, parágrafo, vantagens e passos) para centrar tudo na vertical do cartão
      const float tw0 = rx + recW - pad - (rx + pad + q + 24), fh0 = std::max(40.f, tyH + 22);
      const float textH = 2 * g.fonts[ui::F_H2].lineH + 6 + gfx::wrap(g, ui::F_SMALL, tr(K::PhoneRemoteBody), tw0, two ? 3 : 2).size() * (smH + 1) + 10 + 2 * (fh0 + 10) * (tw0 >= 300 ? 1 : 2) + 4 + tyH + 8;
      const float dy = std::max(0.f, (recH - 2 * pad - std::max(q + capH, textH)) / 2);
      const float qx = rx + pad, qy = ry + pad + std::max(0.f, dy + (textH - q - capH) / 2 * (textH > q + capH ? 1.f : 0.f));
      gfx::rect(g, qx, qy, q, q, rgb(0xffffff), 16);
      if (phoneQr.size) {
        const int quiet = 2; const float mod = std::floor((q - 16) / float(phoneQr.size + 2 * quiet) * 4) / 4;
        const float side = mod * (phoneQr.size + 2 * quiet), ox = qx + (q - side) / 2, oy = qy + (q - side) / 2;
        for (int y = 0; y < phoneQr.size; ++y)
          for (int x = 0; x < phoneQr.size;) {
            if (!phoneQr.at(x, y)) { ++x; continue; }
            int run = x; while (run < phoneQr.size && phoneQr.at(run, y)) ++run;
            gfx::rect(g, ox + (quiet + x) * mod, oy + (quiet + y) * mod, (run - x) * mod, mod, rgb(0x0b0b0e));
            x = run;
          }
        if (!ui::reduced()) {
          const float sy = qy + 9 + (q - 21) * (.5f - .5f * std::cos(ft * 2.6f));
          gfx::rect(g, qx + 6, sy - 4, q - 12, 11, ui::alpha(ui::A1, .22f), 5, 5);
          gfx::rect(g, qx + 6, sy, q - 12, 3, ui::alpha(ui::A1, .95f), 1.5f);
        }
      } else spinner(g, qx + q / 2, qy + q / 2, 16, t);
      gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::PhoneScanCam), q + 30), qx + q / 2, qy + q + 8, rgb(0xd4d4d8), 1);
      if (phoneQrUrl.size() > 7) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, phoneQrUrl.substr(7, phoneQrUrl.find('/', 7) - 7), q + 30), qx + q / 2, qy + q + 10 + smH, ui::FAINT, 1);
      // selo "Recomendado" pendurado na borda, com uma estrela que gira e um leve pulo
      {
        const std::string rec = std::string(tr(K::PhoneRecommended));
        const float bw = gfx::textWidth(g, ui::F_SMALL, rec) + 46, bh = smH + 12, bob = ui::reduced() ? 0.f : std::abs(std::sin(ft * 2.2f)) * 2.5f;
        const float bx = rx + recW - pad - bw, by = ry - bh / 2 - bob;
        gfx::shadow(g, bx, by + 4, bw, bh, bh / 2, 14, .45f);
        gfx::hgrad(g, bx, by, bw, bh, rgb(0xffd23f), rgb(0xff9f0a), bh / 2);
        progui::star(g, bx + 18, by + bh / 2, 7 + (ui::reduced() ? 0.f : std::sin(ft * 4) * 1.2f), rgb(0x3b2300));
        gfx::text(g, ui::F_SMALL, rec, bx + 32, by + (bh - g.fonts[ui::F_SMALL].size) / 2 - 2, rgb(0x3b2300));
      }
      // textos e vantagens
      const float tx = qx + q + 24, tw = rx + recW - pad - tx, h2 = g.fonts[ui::F_H2].lineH;
      float ty = ry + pad + 4 + std::max(0.f, dy + (q + capH - textH) / 2 * (q + capH > textH ? 1.f : 0.f));
      gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(K::PhoneRemoteTitle1), tw), tx, ty, ui::TEXT); ty += h2;
      gfx::textGrad(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(K::PhoneRemoteTitle2), tw), tx, ty, rgb(0xff5a7a), rgb(0xffb03b)); ty += h2 + 6;
      for (const auto& line : gfx::wrap(g, ui::F_SMALL, tr(K::PhoneRemoteBody), tw, two ? 3 : 2)) { gfx::textBox(g, ui::F_SMALL, line, tx, ty, tw, rgb(0xc4c4cc)); ty += smH + 1; }
      ty += 10;
      {
        const K feats[4] = {K::PhoneFeatRemote, K::PhoneFeatVoice, K::PhoneFeatType, K::PhoneFeatSongs};
        const uint32_t tint[4] = {0xff2d55, 0x0a84ff, 0x34c759, 0xbf5af2};
        const int cols = tw >= 300 ? 2 : 1;
        const float fw = (tw - (cols - 1) * 10) / cols, fh = std::max(40.f, tyH + 22);
        const int hot = ui::reduced() ? -1 : int(std::fmod(ft / 1.1f, 4.f));
        for (int i = 0; i < 4; ++i) {
          const float fx = tx + (i % cols) * (fw + 10), fy = ty + (i / cols) * (fh + 10);
          if (fy + fh > ry + recH - pad + 4) break;
          const bool lit = i == hot; const float lift = lit ? 2.f : 0.f;
          gfx::rect(g, fx, fy - lift, fw, fh, ui::alpha(rgb(0xffffff), lit ? .11f : .06f), 13);
          const Color tc = rgb(tint[i]); const float ix = fx + 8 + 14, iy = fy - lift + fh / 2;
          gfx::rect(g, ix - 14, iy - 14, 28, 28, ui::alpha(tc, lit ? .55f : .3f), 9);
          const Color w = rgb(0xffffff), cut = ui::mix(rgb(0x1d1420), tc, lit ? .55f : .3f);
          if (i == 0) { gfx::rect(g, ix - 2.5f, iy - 8, 5, 16, w, 1.5f); gfx::rect(g, ix - 8, iy - 2.5f, 16, 5, w, 1.5f); }
          else if (i == 1) {
            gfx::rect(g, ix - 3.5f, iy - 9, 7, 11, w, 3.5f);
            gfx::strokeSegment(g, ix - 6, iy - 2, ix - 6, iy + 1, 1.8f, w); gfx::strokeSegment(g, ix + 6, iy - 2, ix + 6, iy + 1, 1.8f, w);
            gfx::strokeSegment(g, ix - 6, iy + 1, ix, iy + 5, 1.8f, w); gfx::strokeSegment(g, ix, iy + 5, ix + 6, iy + 1, 1.8f, w);
            gfx::rect(g, ix - 1, iy + 5, 2, 4, w); gfx::rect(g, ix - 4, iy + 8, 8, 2, w, 1);
          } else if (i == 2) {
            gfx::rect(g, ix - 10, iy - 7, 20, 14, w, 3); gfx::rect(g, ix - 8.5f, iy - 5.5f, 17, 11, cut, 2);
            for (int r = 0; r < 2; ++r) for (int c = 0; c < 4; ++c) gfx::rect(g, ix - 6.5f + c * 3.8f, iy - 3.5f + r * 3.2f, 2.2f, 2.2f, w, .5f);
            gfx::rect(g, ix - 4, iy + 3, 8, 1.8f, w, .9f);
          } else icon(g, 5, ix, iy, w, cut);
          gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(feats[i]), fw - 50), fx + 44, fy - lift + (fh - tyH) / 2, ui::TEXT);
        }
        ty += 2 * (fh + 10) * (cols == 2 ? 1 : 2) + 4;
      }
      if (ty + tyH + 8 <= ry + recH - pad + 6) {  // passos 1-2-3
        const K steps[3] = {K::PhoneStep1, K::PhoneStep2, K::PhoneStep3};
        float sx = tx;
        for (int i = 0; i < 3; ++i) {
          const std::string s = tr(steps[i]); const float sw = gfx::textWidth(g, ui::F_TINY, s) + 30;
          if (sx + sw > tx + tw) break;
          progui::circle(g, sx + 10, ty + tyH / 2, 10, ui::A1);
          gfx::text(g, ui::F_BADGE, std::to_string(i + 1), sx + 10, ty + tyH / 2 - g.fonts[ui::F_BADGE].lineH / 2, rgb(0xffffff), 1);
          gfx::text(g, ui::F_TINY, s, sx + 26, ty, ui::MUTED);
          sx += sw + 14;
        }
      }
      // ---- transmitir pelo app do YouTube (como antes, mais discreto)
      gfx::rect(g, cx0 - 1, cy0 - 1, cw + 2, ch + 2, rgb(0x2a2a31), 25);
      gfx::rect(g, cx0, cy0, cw, ch, rgb(0x1f1f25), 24);
      {
        const float cp = 22, cx = cx0 + cp, ccw = cw - 2 * cp, keyH = g.fonts[ui::F_KEY].lineH;
        railGlyph(g, 15, cx + 13, cy0 + cp + keyH / 2, ui::TEXT, rgb(0x1f1f25), 0, 1, t);
        gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::PhoneCastTitle), ccw - 40), cx + 38, cy0 + cp, ui::TEXT);
        float yy = cy0 + cp + keyH + 10;
        const int codeFont = !castCode.empty() && gfx::textWidth(g, ui::F_CODE, castCode) <= ccw ? ui::F_CODE : ui::F_BIG;
        if (two) {
          for (const auto& line : gfx::wrap(g, ui::F_SMALL, std::string(tr(K::CastChoose)) + "YouTube 360.", ccw, 3)) { gfx::textBox(g, ui::F_SMALL, line, cx, yy, ccw, rgb(0xd4d4d8)); yy += smH; }
          for (const auto& line : gfx::wrap(g, ui::F_TINY, tr(K::CastPath), ccw, 3)) { gfx::textBox(g, ui::F_TINY, line, cx, yy + 4, ccw, ui::MUTED); yy += tyH; }
          yy += 18;
          if (!castCode.empty()) gfx::textGrad(g, codeFont, castCode, cx, yy, ui::A1, ui::A2);
          else gfx::text(g, ui::F_SMALL, tr(K::CastLoading), cx, yy + 8, ui::FAINT);
          yy += g.fonts[codeFont].lineH + 6;
          for (const auto& line : gfx::wrap(g, ui::F_TINY, tr(K::CastRemember), ccw, 3)) { gfx::textBox(g, ui::F_TINY, line, cx, yy, ccw, ui::FAINT); yy += tyH; }
        } else {  // em cima o código, embaixo como escolher
          if (!castCode.empty()) gfx::textGrad(g, ui::F_BIG, castCode, cx, yy - 2, ui::A1, ui::A2);
          else gfx::text(g, ui::F_SMALL, tr(K::CastLoading), cx, yy + 4, ui::FAINT);
          yy += bigH + 2;
          // só se couber acima da linha de estado (4:3 com texto grande deixa o cartão baixo)
          if (yy + tyH + 6 <= cy0 + ch - cp - tyH) gfx::textBox(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, std::string(tr(K::CastChoose)) + "YouTube 360.", ccw), cx, yy, ccw, ui::MUTED);
        }
        // estado do celular, no pé do cartão
        const std::string phoneLabel = !castWho.empty() ? tr(K::PhoneConnected) + castWho : std::string(tr(phoneStatus.online ? K::NoPhone : K::CastOffline));
        const float sy = cy0 + ch - cp - tyH;
        if (two) gfx::rect(g, cx, sy - 12, ccw, 1, ui::alpha(rgb(0xffffff), .08f));
        progui::circle(g, cx + 5, sy + tyH / 2, 4.5f, !castWho.empty() ? rgb(0x34c759) : rgb(0x52525b));
        gfx::textBox(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, phoneLabel, ccw - 18), cx + 18, sy, ccw - 18, !castWho.empty() ? rgb(0x34c759) : ui::MUTED);
      }
      float hx = hint(g, px + 40, hintsY, "A", XA, tr(K::Close));
      hint(g, hx, hintsY, "B", XB, tr(K::Back));
    }
    if (mg.mode && screen == NAV) {  // 7.1: juegos y listas de la Música
      const bool loading = mg.audio && (pl.state != player::PLAYING || pl.waiting());
      const auto cv = hubCover(g); const double ts = now / 1000.0;
      if (mg.mode == musichub::DISCOVER) musichub::drawDiscover(g, mg, settings.lang, now, mg.played, loading, ts, cv);
      else if (mg.mode == musichub::BOARD) { musichub::HubInfo hi; hi.lang = settings.lang; hi.now = now; hi.t = ts; hi.weekLeft = musichub::weekDaysLeft(musicDay());
        musichub::drawBoard(g, hub, hi, musicStats, mg.at, cv); musichub::hints(g, {{"A", XA, tr(K::MusicListen)}, {"B", XB, tr(K::Back)}}); }
      else if (mg.mode == musichub::WEEKLY) { musichub::HubInfo hi; hi.lang = settings.lang; hi.now = now; hi.t = ts; hi.weekLeft = musichub::weekDaysLeft(musicDay());
        musicStats.roll(musicDay()); musichub::drawWeekly(g, hub, hi, musicStats, mg.at); musichub::hints(g, {{"A", XA, tr(K::MusicWeeklyGo)}, {"B", XB, tr(K::Back)}}); }
      else if (mg.mode == musichub::QUIZ) musichub::drawQuiz(g, mg, settings.lang, now, std::max(0.f, float(musichub::QUIZ_MS) - mg.played), loading && !mg.answerAt, ts);
    }
    if (accountsPanel) {  // 7.1: Cuentas
      gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.78f});
      const int n = (int)savedAccounts.size(), rows = n + (n < 6 ? 1 : 0);
      const float kH = g.fonts[ui::F_KEY].lineH, tH = g.fonts[ui::F_TINY].lineH, bigH = g.fonts[ui::F_BIG].lineH, hintH = std::max(48.f, g.fonts[ui::F_SMALL].lineH + 26);
      const float pw = std::min(880.f, ui::W - 80), head = 48 + bigH + 22, foot = hintH + 30;
      const float rh = std::min(std::max(58.f, kH + 24), (ui::H - 60 - head - foot) / std::max(1, rows) - 10);
      const float ph = head + rows * (rh + 10) + foot, px = (ui::W - pw) / 2, py = (ui::H - ph) / 2;
      const float in = ui::fxOff() ? 1.f : std::clamp((now - accountsOpenAt) / 220.f, 0.f, 1.f), lift = (1 - in) * (1 - in) * 24;
      gfx::shadow(g, px, py + 12 + lift, pw, ph, 28, 40, 0.7f);
      gfx::rect(g, px, py + lift, pw, ph, ui::SURFACE, 28);
      gfx::hgrad(g, px + 48, py + 24 + lift, 56, 4, ui::A1, ui::A2, 2);
      gfx::text(g, ui::F_BIG, tr(K::AccountsTitle), px + 48, py + 44 + lift, ui::TEXT);
      // molas (passo fixo, como o resto da interface)
      const float dt = accAnimMs ? std::clamp((now - accAnimMs) / 1000.f, 0.f, .05f) : 1.f / 60; accAnimMs = now;
      auto spr = [&](float& x, float& v, float target, float k, float d) {
        if (ui::reduced()) { x = target; v = 0; return; }
        for (float left = dt; left > 0; left -= 1.f / 120) { const float hh = std::min(left, 1.f / 120); v += (k * (target - x) - d * v) * hh; x += v * hh; }
      };
      const float top0 = py + head + lift;
      if (!accRowsInit) { for (int i = 0; i < 8; ++i) { accRowY[i] = top0 + i * (rh + 10); accRowV[i] = 0; accPop[i] = 0; accPopV[i] = 0; } accRowsInit = true; }
      const float shake = accShakeAt && !ui::reduced() && now - accShakeAt < 320 ? 8 * std::sin((now - accShakeAt) / 320.f * 3.14159f * 4) * (1 - (now - accShakeAt) / 320.f) : 0.f;
      // resaltado que desliza entre as filas
      const float fyT = top0 + accountsSel * (rh + 10);
      if (accFocusY < 0) { accFocusY = fyT; accFocusV = 0; } else spr(accFocusY, accFocusV, fyT, 320, 24);
      const float rx = px + 32, rw = pw - 64;
      if (accountsAsk < 0) {
        rgbRing(g, rx + shake, accFocusY, rw, rh, 14, 1, 9999);
        gfx::rect(g, rx + shake, accFocusY, rw, rh, ui::SURFACE2, 14);
      }
      for (int i = 0; i < rows; ++i) {
        const bool f = i == accountsSel && accountsAsk < 0, add = i >= n;
        spr(accRowY[i & 7], accRowV[i & 7], top0 + i * (rh + 10), 260, 22);
        spr(accPop[i & 7], accPopV[i & 7], f ? 1.f : 0.f, 300, 16);
        // entrada: cada fila chega da direita, uma depois da outra
        const float ent = ui::fxOff() ? 1.f : std::clamp((float(now - accountsOpenAt) - 60.f * i - 80) / 260.f, 0.f, 1.f), ee = 1 - (1 - ent) * (1 - ent) * (1 - ent);
        const float ox = (1 - ee) * 60 + (f ? shake : 0), ry = accRowY[i & 7], al = ee;
        if (al <= 0.01f) continue;
        if (!f) gfx::rect(g, rx + ox, ry, rw, rh, ui::alpha(ui::SURFACE2, .45f * al), 14);
        const float pop = accPop[i & 7], cr = std::min(rh * .34f, 22.f) * (1 + .14f * pop), ccx = rx + ox + 18 + std::min(rh * .34f, 22.f), ccy = ry + rh / 2;
        if (add) {
          progui::circle(g, ccx, ccy, cr, ui::alpha(f ? ui::A1 : rgb(0xffffff), (f ? .9f : .12f) * al));
          const float ang = ui::reduced() ? 0.f : pop * 1.5708f + (f ? float(t) * .8f : 0), ca = std::cos(ang) * cr * .48f, sa = std::sin(ang) * cr * .48f;
          gfx::strokeSegment(g, ccx - ca, ccy - sa, ccx + ca, ccy + sa, 3, ui::alpha(ui::TEXT, al));
          gfx::strokeSegment(g, ccx + sa, ccy - ca, ccx - sa, ccy + ca, 3, ui::alpha(ui::TEXT, al));
          gfx::text(g, ui::F_KEY, tr(K::AccountsAdd), ccx + std::min(rh * .34f, 22.f) + 16 + 6 * pop, ccy - kH / 2, ui::alpha(f ? ui::TEXT : ui::MUTED, al));
        } else {
          const auto& a = savedAccounts[(size_t)i];
          const Color ac = accColor(a.name);
          if (f && !ui::reduced()) progui::circle(g, ccx, ccy, cr + 6 + 2 * float(std::sin(t * 4)), ui::alpha(ac, .25f * al), 8);
          progui::circle(g, ccx, ccy, cr, ui::alpha(ac, al));
          gfx::text(g, ui::F_KEY, accInitial(a.name), ccx, ccy - kH / 2, ui::alpha(rgb(0xffffff), al), 1);
          if (accountBusy && accSwitchSlot == a.slot && !ui::fxOff()) {  // trocando: arco girando em volta do avatar
            const float a0 = float(t) * 6;
            for (int d = 0; d < 10; ++d) { const float aa = a0 + d * .25f; progui::circle(g, ccx + std::cos(aa) * (cr + 7), ccy + std::sin(aa) * (cr + 7), 2.6f, ui::alpha(rgb(0xffffff), (d + 1) / 10.f * al)); }
          }
          float tagW = 0;
          if (a.active) {
            const std::string tg = tr(K::AccountsInUse); tagW = gfx::textWidth(g, ui::F_TINY, tg) + 34;
            const float th2 = tH + 8, tx0 = rx + ox + rw - 16 - tagW;
            gfx::rect(g, tx0, ccy - th2 / 2, tagW, th2, ui::alpha(rgb(0x22c55e), .2f * al), th2 / 2);
            const float pulse = ui::reduced() ? 0.f : .5f + .5f * float(std::sin(t * 3));
            progui::circle(g, tx0 + 13, ccy, 4 + 3 * pulse, ui::alpha(rgb(0x4ade80), .3f * al));
            progui::circle(g, tx0 + 13, ccy, 4, ui::alpha(rgb(0x4ade80), al));
            gfx::text(g, ui::F_TINY, tg, tx0 + 24, ccy - tH / 2, ui::alpha(rgb(0x4ade80), al));
          }
          const float nx = ccx + std::min(rh * .34f, 22.f) + 16 + 6 * pop;
          gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, a.name.empty() ? std::string("YouTube") : a.name, rx + ox + rw - 32 - tagW - nx), nx, ccy - kH / 2, ui::alpha(f || a.active ? ui::TEXT : ui::MUTED, al));
        }
      }
      if (accountBusy) spinner(g, px + pw - 60, py + 44 + lift + bigH / 2, 14, t);
      const float hy = py + ph - hintH - 8 + lift + (hintH - 40) / 2;
      const bool onAdd = accountsSel >= n, onActive = !onAdd && savedAccounts[(size_t)accountsSel].active;
      float hx = hint(g, px + 48, hy, "A", XA, tr(onAdd ? K::AccountsAdd : onActive ? K::Close : K::AccountsUse));
      if (!onAdd) hx = hint(g, hx, hy, "X", XX, tr(K::AccountsRemove));
      hint(g, hx, hy, "B", XB, tr(K::Back));
      if (accountsAsk >= 0 && accountsAsk < n) {  // confirmar eliminar
        gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.55f});
        const float bH = g.fonts[ui::F_BODY].lineH, cw2 = std::min(720.f, ui::W - 120);
        auto tl = gfx::wrap(g, ui::F_H2, tr(K::AccountsRemoveTitle), cw2 - 96, 2);
        auto bl = gfx::wrap(g, ui::F_BODY, tr(K::AccountsRemoveBody), cw2 - 96, 3);
        const float h2 = g.fonts[ui::F_H2].lineH, ch2 = 44 + tl.size() * h2 + 12 + kH + 14 + bl.size() * bH + 24 + hintH + 20;
        const float au = ui::fxOff() ? 1.f : std::clamp((now - accAskAt) / 320.f, 0.f, 1.f), bounce = (1 - au) * std::cos(au * 9.f) * 40;
        const float cx2 = (ui::W - cw2) / 2, cy2 = (ui::H - ch2) / 2 + bounce;
        gfx::shadow(g, cx2, cy2 + 10, cw2, ch2, 24, 36, .7f);
        gfx::rect(g, cx2, cy2, cw2, ch2, ui::SURFACE, 24);
        gfx::rect(g, cx2 + 48, cy2 + 22, 56, 4, rgb(0xef4444), 2);
        float yy = cy2 + 40;
        for (const auto& l : tl) { gfx::text(g, ui::F_H2, l, cx2 + 48, yy, ui::TEXT); yy += h2; }
        yy += 12; gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, savedAccounts[(size_t)accountsAsk].name, cw2 - 96), cx2 + 48, yy, ui::A2); yy += kH + 14;
        for (const auto& l : bl) { gfx::text(g, ui::F_BODY, l, cx2 + 48, yy, ui::MUTED); yy += bH; }
        if (accountBusy) spinner(g, cx2 + cw2 - 60, cy2 + 52, 14, t);
        const float hy2 = cy2 + ch2 - hintH - 6 + (hintH - 40) / 2;
        float hx2 = hint(g, cx2 + 48, hy2, "A", XA, tr(K::AccountsRemove));
        hint(g, hx2, hy2, "B", XB, tr(K::Cancel));
      }
    }
    if (accSwitchAt && now - accSwitchAt < 1900) {  // 7.1: cambio de cuenta: avatar grande, ondas, chispas y "Ahora usas"
      const float el = float(now - accSwitchAt), u = el / 1900.f;
      const float fade = std::min(std::clamp(el / 200.f, 0.f, 1.f), std::clamp((1900 - el) / 350.f, 0.f, 1.f));
      gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, .82f * fade});
      const Color ac = accColor(accSwitchName);
      const float cx = ui::W / 2, cy = ui::H * .42f, k = std::clamp(el / 520.f, 0.f, 1.f);
      const float sc = k >= 1 ? 1.f : 1 - std::cos(k * 7.5f) * std::exp(-k * 5.f), R = 72 * sc;
      for (int wv = 0; wv < 3; ++wv) {  // ondas
        const float kk = std::clamp((el - wv * 160.f) / 900.f, 0.f, 1.f);
        if (kk <= 0 || kk >= 1) continue;
        const float rr = 76 + kk * 150;
        for (int d = 0; d < 32; ++d) { const float a = d * .19635f + wv * .1f; progui::circle(g, cx + std::cos(a) * rr, cy + std::sin(a) * rr, 2.6f * (1 - kk) + .6f, ui::alpha(ac, (1 - kk) * fade)); }
      }
      for (int i = 0; i < 18; ++i) {  // chispas
        const float a = i * .349f + .2f, kk = std::clamp((el - 120) / 800.f, 0.f, 1.f), dist = 90 + kk * (120 + 40 * (i % 3));
        if (kk > 0 && kk < 1) progui::circle(g, cx + std::cos(a) * dist, cy + std::sin(a) * dist, 4 * (1 - kk) + 1, ui::alpha(i % 2 ? rgb(0xffd23f) : rgb(0xffffff), (1 - kk) * fade));
      }
      progui::circle(g, cx, cy, R + 10, ui::alpha(ac, .3f * fade), 14);
      progui::circle(g, cx, cy, R, ui::alpha(ac, fade));
      if (R > 20) gfx::text(g, ui::F_HERO, accInitial(accSwitchName), cx, cy - g.fonts[ui::F_HERO].lineH / 2, ui::alpha(rgb(0xffffff), fade), 1);
      const float tu = std::clamp((el - 260) / 300.f, 0.f, 1.f), rise = (1 - tu) * 16;
      gfx::text(g, ui::F_SMALL, tr(K::AccountsNow), cx, cy + 100 + rise, ui::alpha(ui::MUTED, tu * fade), 1);
      gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, accSwitchName, ui::W - 160), cx, cy + 104 + g.fonts[ui::F_SMALL].lineH + rise, ui::alpha(ui::TEXT, tu * fade), 1);
      (void)u;
    } else accSwitchAt = 0;
    if (reportUI.open) reportUI.draw(g, settings.lang, now, t);
    if (loginPanel || logoutPanel) {
      gfx::rect(g, 0, 0, ui::W, ui::H, {0, 0, 0, 0.78f});
      float pw = 880, ph = logoutPanel ? 330 : 488 + 96, px = (ui::W - pw) / 2, py = (ui::H - ph) / 2;
      gfx::shadow(g, px, py + 12, pw, ph, 28, 40, 0.7f);
      gfx::rect(g, px, py, pw, ph, ui::SURFACE, 28);
      gfx::hgrad(g, px + 48, py + 24, 56, 4, ui::A1, ui::A2, 2);
      gfx::text(g, ui::F_BIG, tr(logoutPanel ? K::SignOutTitle : K::SignInTitle), px + 48, py + 48, ui::TEXT);
      if (logoutPanel) {
        gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, account.name, pw - 96), px + 48, py + 106, ui::A2);
        gfx::textBox(g, ui::F_BODY, gfx::ellipsize(g,ui::F_BODY,tr(K::SignOutBody),pw-96), px + 48, py + 152, pw-96, ui::MUTED);
        if (accountBusy) spinner(g, ui::W / 2, py + 218, 14, t);
        float hx = hint(g, px + 48, py + ph - 58, "A", XA, tr(K::Confirm));
        hint(g, hx, py + ph - 58, "B", XB, tr(K::Cancel));
      } else {
        // QR para google.com/device à direita (o celular abre a página sem digitar); o texto centra no espaço que sobra.
        static const qr::Code loginQr = qr::encode("https://www.google.com/device");
        float cx = ui::W / 2;
        if (loginQr.size) {
          const int quiet = 3; const float mod = 5, box = (loginQr.size + 2 * quiet) * mod;
          const float qx = px + pw - 48 - box, qy = py + 112;
          gfx::rect(g, qx, qy, box, box, rgb(0xffffff), 10);
          for (int y = 0; y < loginQr.size; ++y)
            for (int x = 0; x < loginQr.size;) {
              if (!loginQr.at(x, y)) { ++x; continue; }
              int run = x; while (run < loginQr.size && loginQr.at(run, y)) ++run;
              gfx::rect(g, qx + (quiet + x) * mod, qy + (quiet + y) * mod, (run - x) * mod, mod, rgb(0x0b0b0e));
              x = run;
            }
          float sy = qy + box + 12;  // a legenda quebra em até duas linhas com texto grande
          for (const auto& line : gfx::wrap(g, ui::F_TINY, tr(K::SignInScan), box + 40, 2)) { gfx::text(g, ui::F_TINY, line, qx + box / 2, sy, ui::MUTED, 1); sy += g.fonts[ui::F_TINY].lineH; }
          cx = (px + 48 + qx - 24) / 2;
        }
        gfx::text(g, ui::F_BODY, tr(K::SignInStep), cx, py + 114, ui::MUTED, 1);
        gfx::text(g, ui::F_BIG, tr(K::DeviceURL), cx, py + 148, ui::TEXT, 1);
        gfx::text(g, ui::F_SMALL, tr(K::EnterCode), cx, py + 214, ui::MUTED, 1);
        if (!account.code.empty() && loginError != K::LoginExpired) {
          float w = gfx::textWidth(g, ui::F_CODE, account.code);
          gfx::textGrad(g, ui::F_CODE, account.code, cx - w / 2, py + 252, ui::A1, ui::A2);
        } else if (accountBusy) spinner(g, cx, py + 286, 22, t);
        gfx::text(g, ui::F_BODY, tr(loginError != K::None ? loginError : K::LoginWaiting), cx, py + 352, ui::MUTED, 1);
        if (settings.progressOn) {  // o que a conta desbloqueia (e a EXP de convidado que vai junto)
          const float ly = py + 404, tH = g.fonts[ui::F_TINY].lineH, sH = g.fonts[ui::F_SMALL].lineH;
          gfx::rect(g, px + 48, ly - 14, pw - 96, 1, ui::alpha(rgb(0xffffff), 0.08f));
          gfx::text(g, ui::F_SMALL, tr(K::ProgUnlockTitle), px + 48, ly, ui::MUTED);
          if (progressUI.guestXp() > 0) gfx::text(g, ui::F_SMALL, progui::ProgressUI::fmtN(tr(K::ProgGuestSaves), progressUI.guestXp()), px + pw - 48, ly, rgb(0xffd23f), 2);
          const K perks[4] = {K::ProgPerkGift, K::ProgPerkStreak, K::ProgPerkLeague, K::ProgPerkChest};
          const float gap = 10, cwp = (pw - 96 - 3 * gap) / 4, ch = std::max(48.f, tH + 28), cy = ly + sH + 10;
          for (int i = 0; i < 4; ++i) {
            const float x = px + 48 + i * (cwp + gap);
            gfx::rect(g, x, cy, cwp, ch, ui::SURFACE2, 14);
            const float icx = x + 26, icy = cy + ch / 2;
            const Color gold = rgb(0xffd23f);
            if (i == 0) progui::chestIcon(g, icx, icy + 2, 12, rgb(0x9a3412), rgb(0xfbbf24), 0, 1);
            else if (i == 1) progui::flame(g, icx, icy, 13, rgb(0xff7a00), gold, t);
            else if (i == 2) progui::shieldIcon(g, icx, icy, 12, rgb(0xfbbf24), rgb(0x3b2a0a));
            else progui::chestIcon(g, icx, icy + 2, 11, rgb(0x57534e), rgb(0xa8a29e), 0, 1);
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(perks[i]), cwp - 56), x + 48, cy + (ch - tH) / 2, i == 0 ? gold : ui::TEXT);
          }
        }
        float hx = px + 48;
        if (loginError != K::None) hx = hint(g, hx, py + ph - 58, "A", XA, tr(K::Refresh));
        hint(g, hx, py + ph - 58, "B", XB, tr(K::Back));
      }
    }
    if (searchUI.filterOpen) searchUI.drawFilters(g,settings.lang);
    if(screen==PLAYER && now<manualNoticeUntil) {
      float w=std::min(880.f,ui::W-80),x=(ui::W-w)/2;
      if(manualNoticeLines.empty() || manualNoticeFont!=g.fontRevision || manualNoticeLang!=settings.lang || manualNoticeWidth!=w) {
        manualNoticeLines=gfx::wrap(g,ui::F_SMALL,std::to_string(playback::labelHeight(videoTex.w,pl.actualHeight.load()))+"p · "+tr(K::ManualQualityPressure),w-40,3);
        manualNoticeFont=g.fontRevision;manualNoticeLang=settings.lang;manualNoticeWidth=w;
      }
      float lineH=g.fonts[ui::F_SMALL].lineH+2;
      gfx::rect(g,x,24,w,24+lineH*manualNoticeLines.size(),ui::SURFACE2,16);
      float y=36;for(const auto& line:manualNoticeLines){gfx::textBox(g,ui::F_SMALL,line,x+20,y,w-40,ui::TEXT);y+=lineH;}
    }
    if (pip.on && screen != PLAYER) {
      // Miniatura: moldura em degradê, sombra, o vídeo, barra de progresso e as dicas embaixo.
      const float pw = 384, ph = 216, x = pip.x, y = pip.y;
      const float in = ui::fxOff() ? 1.f : std::min(1.f, float(now - pip.at) / 260.f), grow = 0.85f + 0.15f * in;
      const float w = pw * grow, h = ph * grow, bx = x + (pw - w) / 2, by = y + (ph - h) / 2;
      gfx::shadow(g, bx, by + 8, w, h, 16, 24, 0.6f * in);
      gfx::hgrad(g, bx - 3, by - 3, w + 6, h + 6, ui::alpha(ui::A1, in), ui::alpha(ui::A2, in), 16);
      gfx::rect(g, bx, by, w, h, ui::alpha(rgb(0x000000), in), 13);
      g.video = &videoTex; pl.uiBusy = false;
      if (videoTex.ready) gfx::videoQuad(g, bx, by, w, h, in, false);
      else gfx::text(g, ui::F_SMALL, tr(K::Loading), bx + w / 2, by + h / 2 - 10, ui::alpha(ui::MUTED, in), 1);
      if (!pl.live && pl.duration > 0) {
        const float f = std::clamp(float(pl.position() / pl.duration), 0.f, 1.f);
        gfx::rect(g, bx + 10, by + h - 10, w - 20, 4, ui::alpha(rgb(0xffffff), 0.25f * in), 2);
        gfx::hgrad(g, bx + 10, by + h - 10, (w - 20) * f, 4, ui::alpha(ui::A1, in), ui::alpha(ui::A2, in), 2);
      }
      if (pl.paused) { gfx::rect(g, bx + w / 2 - 22, by + h / 2 - 22, 44, 44, ui::alpha(rgb(0x000000), 0.55f * in), 22);
        gfx::rect(g, bx + w / 2 - 9, by + h / 2 - 10, 6, 20, ui::alpha(ui::TEXT, in), 2); gfx::rect(g, bx + w / 2 + 3, by + h / 2 - 10, 6, 20, ui::alpha(ui::TEXT, in), 2); }
      const char* q = pip.mode == playback::FIXED480 ? "480p" : "360p";
      const float qw = gfx::textWidth(g, ui::F_TINY, q) + 16;
      gfx::rect(g, bx + w - qw - 8, by + 8, qw, 22, ui::alpha(rgb(0x000000), 0.6f * in), 11);
      gfx::text(g, ui::F_TINY, q, bx + w - qw / 2 - 8, by + 11, ui::alpha(ui::TEXT, in), 1);
      if (in > 0.6f) {
        const float hy = by + h + 10;
        float hx = hint(g, bx, hy, "R3", XG, tr(K::PipExpand));
        hint(g, hx, hy, "L3", XG, tr(K::PipClose));
      }
    }
    if (mmini.on && screen != PLAYER) {
      // 6.5: mini reproductor de música. A: tarjeta flotante como la miniatura de vídeo; C: vinilo que gira con la portada
      // y el progreso alrededor; D: isla arriba al centro. Solo formas y la portada que ya está en caché: cuesta poco.
      const float tt = float(t), in = ui::fxOff() ? 1.f : std::min(1.f, float(now - mmini.at) / 320.f), eo = 1 - (1 - in) * (1 - in);
      const NavItem* cur = nav.queueIndex < nav.queue.size() ? &nav.queue[nav.queueIndex] : nullptr;
      const std::string img = cur && !cur->image.empty() ? cur->image : playing.id;
      const std::string title = playing.title.empty() ? pl.title : playing.title, artist = musicfun::cleanArtist(playing.channel);
      const float frac = !pl.live && pl.duration > 0 ? std::clamp(float(pl.position() / pl.duration), 0.f, 1.f) : 0.f;
      const bool live = pl.state == player::PLAYING && !pl.paused, loading = pl.waiting() && !pl.paused;
      if (playing.id != mmini.songId) { mmini.songId = playing.id; mmini.songAt = now; }
      const float fresh = std::max(now - mmini.songAt < 4500 ? 1.f : 0.f, now - mmini.at < 4500 ? 1.f : 0.f);
      static float tagShow = 1; tagShow += (fresh - tagShow) * ui::ease(.12f);
      auto eq = [&](float x, float y, float h, float a) {  // ecualizador de 4 barras; quieto en pausa
        for (int i = 0; i < 4; ++i) {
          const float v = live && !ui::reduced() ? .35f + .65f * std::fabs(std::sin(tt * (3.1f + i * .7f) + i * 1.3f)) : .3f;
          gfx::vgrad(g, x + i * 6, y + h * (1 - v), 4, h * v, ui::alpha(ui::A2, a), ui::alpha(ui::A1, a), 2);
        }
      };
      auto clock = [&](double s) { int v = int(std::max(0.0, s)); char b[16]; std::snprintf(b, sizeof b, "%d:%02d", v / 60, v % 60); return std::string(b); };
      const int st = std::clamp(settings.musicMini, 1, 3);
      if (st == 1) {
        const float w = std::min(384.f + (ui::large ? 40.f : 0.f), ui::W - 48), h = miniCardH(), x = mmini.x, y = mmini.y + (1 - eo) * 24, br = 16;
        gfx::shadow(g, x, y + 10, w, h, br, 26, .6f * eo);
        if (!ui::reduced()) gfx::rect(g, x - 8, y - 8, w + 16, h + 16, ui::alpha(ui::A1, (.08f + .07f * std::sin(tt * 2.6f)) * eo), br + 8, 14);
        gfx::hgrad(g, x - 3, y - 3, w + 6, h + 6, ui::alpha(ui::A1, eo), ui::alpha(ui::A2, eo), br + 3);
        gfx::hgrad(g, x, y, w, h, ui::alpha(rgb(0x2a0b12), eo), ui::alpha(rgb(0x141418), eo), br);
        const float cs = std::min(h - 24, w * .34f), cx = x + 12, cy = y + (h - cs) / 2, bob = live && !ui::reduced() ? 1.5f * std::sin(tt * 2.6f) : 0.f;
        gfx::shadow(g, cx, cy + 6, cs, cs, 12, 16, .5f * eo);
        Navigation::artwork(g, thumbs, thumbsWorker, img, frame, cx - bob, cy - bob, cs + 2 * bob, cs + 2 * bob, true);
        if (!live) {
          gfx::rect(g, cx + cs / 2 - 20, cy + cs / 2 - 20, 40, 40, ui::alpha(rgb(0x000000), .6f * eo), 20);
          if (loading) spinner(g, cx + cs / 2, cy + cs / 2, 10, t);
          else { gfx::rect(g, cx + cs / 2 - 8, cy + cs / 2 - 9, 5, 18, ui::alpha(ui::TEXT, eo), 2); gfx::rect(g, cx + cs / 2 + 3, cy + cs / 2 - 9, 5, 18, ui::alpha(ui::TEXT, eo), 2); }
        }
        const float tx = cx + cs + 16, tw = x + w - 16 - tx;
        gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, title, tw), tx, y + 16, ui::alpha(ui::TEXT, eo));
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, artist, tw), tx, y + 16 + g.fonts[ui::F_KEY].lineH, ui::alpha(ui::MUTED, eo));
        const float py = y + h - 14 - g.fonts[ui::F_TINY].lineH - 12;
        gfx::rect(g, tx, py, tw, 4, ui::alpha(rgb(0xffffff), .18f * eo), 2);
        gfx::hgrad(g, tx, py, tw * frac, 4, ui::alpha(ui::A1, eo), ui::alpha(ui::A2, eo), 2);
        if (pl.duration > 0) gfx::text(g, ui::F_TINY, clock(pl.position()) + " / " + clock(pl.duration), tx, py + 12, ui::alpha(ui::FAINT, eo));
        eq(x + w - 40, py + 10, std::min(18.f, g.fonts[ui::F_TINY].lineH), eo);
        if (in > .6f) { const float hy = y + h + 10; float hx = hint(g, x, hy, "R3", XG, tr(K::Open)); hint(g, hx, hy, "L3", XG, tr(K::PipClose)); }
      } else if (st == 2) {
        const float D = 132, R = D / 2, cx = mmini.x + R, cy = mmini.y + R, sc = .7f + .3f * eo;
        static float spin = 0; if (live && !ui::reduced()) spin += .035f * ui::dt60;
        // etiqueta con el título a la izquierda: aparece al abrir y al cambiar de canción, luego se esconde
        if (tagShow > .02f) {
          const float tw = std::min(std::min(300.f + (ui::large ? 80.f : 0.f), ui::W * .45f), std::max(gfx::textWidth(g, ui::F_KEY, title), gfx::textWidth(g, ui::F_SMALL, artist)) + 70);
          const float th = std::max(86.f, 12 + g.fonts[ui::F_KEY].lineH + g.fonts[ui::F_SMALL].lineH + 6 + miniHintH() + 10);
          const float right = mmini.x < ui::W / 2 ? 0.f : 1.f;  // del lado con más espacio
          const float lx = right > 0 ? cx - tw + 10 : cx - 10, ly = cy - th / 2, a = tagShow * eo;
          gfx::shadow(g, lx, ly + 6, tw, th, th / 2, 18, .45f * a);
          gfx::rect(g, lx, ly, tw, th, ui::alpha(rgb(0x141418), .96f * a), th / 2);
          const float t0 = right > 0 ? lx + 22 : lx + 82, w0 = tw - 104;
          gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, title, w0), t0, ly + 12, ui::alpha(ui::TEXT, a));
          gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, artist, w0), t0, ly + 12 + g.fonts[ui::F_KEY].lineH, ui::alpha(ui::MUTED, a));
          float hx = hint(g, t0, ly + th - miniHintH() - 8, "R3", XG, tr(K::Open)); hint(g, hx, ly + th - miniHintH() - 8, "L3", XG, tr(K::PipClose));
        }
        const float r = R * sc;
        gfx::shadow(g, cx - r, cy - r + 8, 2 * r, 2 * r, r, 26, .65f * eo);
        if (!ui::reduced()) gfx::rect(g, cx - r - 12, cy - r - 12, 2 * r + 24, 2 * r + 24, ui::alpha(ui::A1, (.10f + .08f * std::sin(tt * 2.4f)) * eo), r + 12, 16);
        gfx::arc(g, cx, cy, r + 7, 5, 1, ui::alpha(rgb(0xffffff), .14f * eo), ui::alpha(rgb(0xffffff), .14f * eo));
        gfx::arc(g, cx, cy, r + 7, 5, std::max(.01f, frac), ui::alpha(ui::A1, eo), ui::alpha(ui::A2, eo));
        gfx::rect(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(0x0c0c0e), eo), r);
        for (int k = 0; k < 5; ++k) gfx::arc(g, cx, cy, r * (.56f + k * .085f), 1.2f, 1, ui::alpha(rgb(0xffffff), .07f * eo), ui::alpha(rgb(0xffffff), .07f * eo));
        for (int k = 0; k < 2; ++k) {  // brillo que gira: así se ve que el disco da vueltas
          const float ang = spin + k * 3.14159f, ca = std::cos(ang), sa = std::sin(ang);
          gfx::strokeSegment(g, cx + ca * r * .55f, cy + sa * r * .55f, cx + ca * r * .9f, cy + sa * r * .9f, 3, ui::alpha(rgb(0xffffff), .16f * eo));
        }
        const float lr = r * .42f;
        Navigation::artwork(g, thumbs, thumbsWorker, img, frame, cx - lr, cy - lr, 2 * lr, 2 * lr, true, true);
        gfx::rect(g, cx - 5, cy - 5, 10, 10, ui::alpha(rgb(0x0c0c0e), eo), 5);
        if (!live) {
          gfx::rect(g, cx - 20, cy - 20, 40, 40, ui::alpha(rgb(0x000000), .6f * eo), 20);
          if (loading) spinner(g, cx, cy, 10, t);
          else { gfx::rect(g, cx - 8, cy - 9, 5, 18, ui::alpha(ui::TEXT, eo), 2); gfx::rect(g, cx + 3, cy - 9, 5, 18, ui::alpha(ui::TEXT, eo), 2); }
        }
        if (live && !ui::reduced()) for (int k = 0; k < 2; ++k) {  // notas que salen volando
          const float ph = std::fmod(tt / 2.6f + k * .5f, 1.f), a = (ph < .15f ? ph / .15f : 1 - (ph - .15f) / .85f) * eo;
          const float nx = cx - r * .5f - 30 * ph + k * 24, ny = cy - r * .6f - 90 * ph;
          const Color nc = ui::alpha(k ? ui::A1 : ui::A2, a);
          gfx::rect(g, nx - 5, ny - 4, 10, 8, nc, 4); gfx::rect(g, nx + 3, ny - 20, 2.5f, 17, nc, 1);
          gfx::strokeSegment(g, nx + 4, ny - 20, nx + 11, ny - 15, 2.5f, nc);
        }
      } else {
        const float h = std::max(52.f, std::max(g.fonts[ui::F_SMALL].lineH, miniHintH()) + 22), cs = h - 12, open = tagShow;
        const float hintsW = (gfx::textWidth(g, ui::F_SMALL, tr(K::Open)) + gfx::textWidth(g, ui::F_SMALL, tr(K::PipClose)) + 130) * open;
        const std::string line = artist.empty() ? title : title + "  \xC2\xB7  " + artist;
        const float textW = std::min(std::min(360.f, ui::W * .34f), gfx::textWidth(g, ui::F_SMALL, line)), w = 8 + cs + 14 + textW + 16 + 22 + 18 + hintsW;
        const float x = (ui::W - w) / 2, y = 10 - (1 - eo) * 70;
        gfx::shadow(g, x, y + 8, w, h, h / 2, 22, .6f * eo);
        gfx::rect(g, x - 1, y - 1, w + 2, h + 2, ui::alpha(rgb(0x2b2b31), eo), h / 2 + 1);
        gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x000000), eo), h / 2);
        gfx::rect(g, x + h / 2, y + h - 3, (w - h) * frac, 2, ui::alpha(ui::A1, .9f * eo), 1);
        Navigation::artwork(g, thumbs, thumbsWorker, img, frame, x + 6, y + 6, cs, cs, true, true);
        if (!live) { gfx::rect(g, x + 6, y + 6, cs, cs, ui::alpha(rgb(0x000000), .55f * eo), cs / 2);
          if (loading) spinner(g, x + 6 + cs / 2, y + 6 + cs / 2, 8, t);
          else { gfx::rect(g, x + 6 + cs / 2 - 6, y + 6 + cs / 2 - 7, 4, 14, ui::alpha(ui::TEXT, eo), 1.5f); gfx::rect(g, x + 6 + cs / 2 + 2, y + 6 + cs / 2 - 7, 4, 14, ui::alpha(ui::TEXT, eo), 1.5f); } }
        const float tx = x + 8 + cs + 14;
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, line, textW + 1), tx, y + (h - g.fonts[ui::F_SMALL].lineH) / 2, ui::alpha(ui::TEXT, eo));
        eq(tx + textW + 16, y + (h - 18) / 2, 18, eo);
        if (open > .05f) {
          const float hx0 = tx + textW + 16 + 22 + 18;
          float hx = hint(g, hx0, y + (h - miniHintH()) / 2, "R3", XG, tr(K::Open)); hint(g, hx, y + (h - miniHintH()) / 2, "L3", XG, tr(K::PipClose));
        }
      }
    }
    if (openZoomAt && screen == PLAYER && playing.id == openZoomId) {  // 6.7: a miniatura cresce do cartão até a tela inteira e some
      const float u = std::clamp((now - openZoomAt) / 460.f, 0.f, 1.f), e = 1 - (1 - u) * (1 - u) * (1 - u);
      if (u >= 1) openZoomAt = 0;
      else if (const auto* st = thumbs.get(thumbsWorker, openZoomId, frame, openZoomDirect)) {
        const float zx = openZoomFrom[0] * (1 - e), zy = openZoomFrom[1] * (1 - e);
        const float zw = openZoomFrom[2] + (ui::W - openZoomFrom[2]) * e, zh = openZoomFrom[3] + (ui::H - openZoomFrom[3]) * e;
        const float a = u < .7f ? 1.f : 1 - (u - .7f) / .3f;
        gfx::rect(g, 0, 0, ui::W, ui::H, Color{0, 0, 0, .55f * e * a});
        gfx::image(g, st->tex, zx, zy, zw, zh, 12 * (1 - e), {1, 1, 1, a});
      }
    } else openZoomAt = 0;
    if (castWho != phoneSeen) { if (!castWho.empty() && phoneSeen.empty()) { if (viewing()) LOG("telefono: conectado (sin aviso: video)"); else { phoneLinkAt = now; progressUI.announce(nsound::LINK, haptics::N_LINK); LOG("telefono: conectado (animacion)"); } } phoneSeen = castWho; }
    // Teléfono conectado y textos cortos: las mismas cápsulas de los avisos, una encima de otra. En el reproductor y en
    // Configuración van arriba, para no tapar la barra del vídeo ni la ayuda.
    {
      const bool top = screen == PLAYER || screen == SETTINGS; float edge = top ? 22 : progressUI.above(ui::H - 40);
      auto place = [&](const progui::Card& k, float el, float hold) { progui::drawCard(g, k, el, hold, edge, t); const float h = progui::cardHeight(g, k) + 14; edge += top ? h : -h; };
      if (phoneLinkAt && now - phoneLinkAt < 3800 && !castWho.empty() && !viewing()) {
        progui::Card k; k.glyph = progui::GL_PHONE; k.burst = progui::BU_RING; k.c = rgb(0x2fb350); k.d = rgb(0x14692b); k.title = tr(K::PhoneLinkedTitle); k.sub = castWho; k.top = top; k.seed = uint32_t(phoneLinkAt) | 1u;
        place(k, float(now - phoneLinkAt), 3800);
      }
      static uint64_t toastAt = 0, toastEnd = 0; static std::string toastShown;
      if (!toast.empty() && now < toastUntil) {
        const bool fresh = !toastAt || now > toastEnd + 60, changed = fresh || toast != toastShown;
        auto is = [&](K k) { const std::string s = tr(k); return !s.empty() && toast.compare(0, s.size(), s) == 0; };
        const bool bad = is(K::SaveFailed) || is(K::ActionFailed) || is(K::PageError) || is(K::AccountError) || is(K::AccountsFull) || is(K::SleepError) || is(K::LocalCorrupt) || is(K::NoSpeaker) || is(K::PartyNotFound) || is(K::MusicNoSongs);
        if (fresh) toastAt = now;
        if (changed && bad) progressUI.announce(nsound::ERR, haptics::FAIL, 0, false);
        else if (fresh && !top) noticeSound.play(nsound::TICK, 0, .01f);
        toastShown = toast; toastEnd = now;
        progui::Card k; k.small = true; k.top = top; k.title = toast; k.glyph = bad ? progui::GL_WARN : progui::GL_INFO; k.c = bad ? rgb(0xe5484d) : rgb(0x6f6f86); k.d = bad ? rgb(0x6e1216) : rgb(0x3a3a48);
        place(k, float(now - toastAt), float(toastUntil - toastAt));
      }
    }

    {
      SleepInfo info; info.active = sleep.active; info.end = sleep.end; info.left = sleepLeft; info.applied = sleep.active ? sleepApplied : 0;
      drawSleep(g, sleepView, sleepPanel, sleepWarning, shutdownAt, sleepChoice, info, sleepLeft, settings.lang, now);
    }

    if ((screen==HOME && !phonePanel && !loginPanel && !logoutPanel && !accountsPanel && !nav.menu && !localUI.resume && localUI.clear<0 && !sleepPanel && !sleepWarning && !shutdownAt) || (screen==SETTINGS && updateUI.showing())) updateUI.draw(g,settings.lang);
    thanksUI.rewardXp = progress.active && progress.updBuild >= int(updates::buildId) ? prog::UPDATE_XP : 0;
    thanksUI.draw(g,settings.lang);  // por cima de tudo menos da intro
    {
      const bool guideSpot = (screen == HOME || screen == SETTINGS || screen == SEARCH || screen == NAV) && introMode != 1 && !progressUI.welcomeOpen && !progressUI.open &&
                             !usbNotice.open && !thanksUI.open && !cacheNotice.open && !updateUI.showing() && !quitPanel && !phonePanel && !loginPanel && !logoutPanel && !accountsPanel;
      progressUI.drawGuide(g, settings.lang, guideSpot);
      progressUI.drawToast(g, settings.lang, t);
    }
    usbNotice.draw(g,settings.lang); cacheNotice.draw(g,settings.lang);
    if (subsNote.open && !subsBadge.fresh.empty()) {  // 8.1.6: aviso animado dos vídeos novos das inscrições
      const bool still = ui::fxOff(), calm = ui::reduced();
      const float el = still ? 1e5f : float(now - subsNote.at), out = subsNote.closing ? std::min(1.f, float(now - subsNote.closeAt) / 350.f) : 0.f;
      auto ease = [](float k) { k = std::clamp(k, 0.f, 1.f); return 1 - (1 - k) * (1 - k) * (1 - k); };
      auto back = [](float k) { k = std::clamp(k, 0.f, 1.f) - 1; return 1 + k * k * (2.7f * k + 1.7f); };
      const float kin = calm ? ease(el / 250) : back(el / 650), a = std::clamp(el / 250, 0.f, 1.f) * (1 - out);
      const auto& fr = subsBadge.fresh; const int total = std::max(subsBadge.count, (int)fr.size());
      std::vector<std::pair<std::string, int>> chans; std::vector<std::string> faces;
      for (auto& f : fr) { bool hit = false; for (size_t c = 0; c < chans.size(); ++c) if (chans[c].first == f.channel) { ++chans[c].second; hit = true; } if (!hit && !f.channel.empty()) { chans.push_back({f.channel, 1}); faces.push_back(f.avatar); } }
      gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, .74f * a}, 0);
      // Medidas a partir das fontes (texto grande e 4:3 cabem): cabeçalho, canais, miniaturas, botões.
      int numFont = ui::F_H2; for (int f : {ui::F_BIG, ui::F_HERO}) if (g.fonts[f].lineH > g.fonts[numFont].lineH && g.fonts[f].lineH < 2.4f * g.fonts[ui::F_H2].lineH) numFont = f;
      const float lhN = g.fonts[numFont].lineH, lhS = g.fonts[ui::F_SMALL].lineH, lhT = g.fonts[ui::F_TINY].lineH;
      const float gd = ui::large ? std::max(36.f, g.fonts[ui::F_TINY].size + 10) : 24.f;  // diâmetro do botão (buttonGlyph)
      const float headH = std::max(76.f, lhN + lhS - 2), chH = 72 + 10 + lhT, hintH = std::max(gd, lhS) + 8;
      float fanS = 1; const float fixedH = 28 + headH + 22 + chH + 20 + 20 + hintH + 26;
      if (fixedH + 176 > ui::H - 24) fanS = std::max(.62f, (ui::H - 24 - fixedH) / 176);
      const float fanH = 176 * fanS;
      const float P = std::min(820.f, ui::W - 90), L = (ui::W - P) / 2, PH = fixedH + fanH, T = (ui::H - PH) / 2 + (1 - kin) * 50 + out * 30;
      const float yHead = T + 28, yCh = yHead + headH + 22, yFan = yCh + chH + 20, yHint = yFan + fanH + 20;
      const float sc = calm ? 1 : .86f + .14f * kin;
      const float cx0 = L + P / 2, cy0 = T + PH / 2, CW = P * sc, CH = PH * sc, CL = cx0 - CW / 2, CT = cy0 - CH / 2;
      gfx::shadow(g, CL, CT + 16, CW, CH, 30, 50, .75f * a);
      {  // borde con colores que giran
        const Color cs[4] = {rgb(0x8b5cf6), rgb(0xff2f6d), rgb(0xffd23f), rgb(0x22d3ee)};
        const int r0 = calm ? 0 : int(el / 500) % 4; const float f = calm ? 0 : std::fmod(el / 500, 1.f);
        auto cc = [&](int i) { return ui::alpha(ui::mix(cs[(i + r0) % 4], cs[(i + r0 + 1) % 4], f), a); };
        gfx::rectGrad(g, CL - 3, CT - 3, CW + 6, CH + 6, cc(0), cc(1), cc(2), cc(3), 31);
      }
      gfx::rectGrad(g, CL, CT, CW, CH, ui::alpha(rgb(0x3b1d72), a), ui::alpha(rgb(0x1c1530), a), ui::alpha(rgb(0x121117), a), ui::alpha(rgb(0x1a1424), a), 28);
      if (!calm && el > 500 && el < 1900) {  // brillo que cruza la tarjeta
        const float u = (el - 500) / 1400, bx = CL + 30 + (CW - 160) * u;
        gfx::hgrad(g, bx, CT + 24, 50, CH - 48, Color{1, 1, 1, 0}, Color{1, 1, 1, .10f * a}, 10);
        gfx::hgrad(g, bx + 50, CT + 24, 50, CH - 48, Color{1, 1, 1, .10f * a}, Color{1, 1, 1, 0}, 10);
      }
      // campana que suena
      const float bx = L + 34, by = yHead, bs = 76, bcx = bx + bs / 2, bcy = by + bs / 2;
      for (int w = 0; w < 2 && !calm; ++w) {
        const float wk = std::fmod(std::max(0.f, el - 400 - w * 350) / 1400.f, 1.f);
        if (el > 400 + w * 350 && el < 400 + w * 350 + 1400 * 3) gfx::arc(g, bcx, bcy, bs / 2 + 4 + 26 * wk, 2.5f, 1, ui::alpha(rgb(0xff8a3d), .8f * (1 - wk) * a), ui::alpha(rgb(0xff2f6d), .8f * (1 - wk) * a));
      }
      if (!calm) gfx::rect(g, bx - 6, by + 4, bs + 12, bs + 12, ui::alpha(rgb(0xff2f6d), .25f * a), 26, 16);
      gfx::rectGrad(g, bx, by, bs, bs, ui::alpha(rgb(0xff2f6d), a), ui::alpha(rgb(0xff6a3d), a), ui::alpha(rgb(0xff8a3d), a), ui::alpha(rgb(0xff3d5a), a), 22);
      {
        const float rk = calm ? 1 : std::clamp((el - 350) / 1100.f, 0.f, 1.f), rk2 = calm ? 1 : std::clamp((el - 1450) / 1100.f, 0.f, 1.f);
        const float ang = calm ? 0 : .42f * std::sin(rk * 25.f) * (1 - rk) + .3f * std::sin(rk2 * 25.f) * (1 - rk2) * (rk2 > 0 && rk2 < 1);
        const float s = 24, px = bcx, py = bcy - s * 1.0f, ca = std::cos(ang), sa = std::sin(ang);
        auto P2 = [&](float x, float y) { const float dx = x * s, dy = y * s + s * 1.0f; return std::pair<float, float>{px + dx * ca - dy * sa, py + dx * sa + dy * ca}; };
        const float prof[][2] = {{.13f, -.92f}, {.42f, -.74f}, {.58f, -.38f}, {.6f, .18f}, {.7f, .42f}, {.86f, .58f}, {.86f, .66f}};
        std::vector<std::pair<float, float>> pts; for (auto& q : prof) pts.push_back(P2(q[0], q[1]));
        for (int i = 6; i >= 0; --i) pts.push_back(P2(-prof[i][0], prof[i][1]));
        const auto c = P2(0, 0); const Color wh = ui::alpha(rgb(0xffffff), a);
        for (size_t i = 0; i + 1 < pts.size(); ++i) gfx::triangle(g, c.first, c.second, pts[i].first, pts[i].second, pts[i + 1].first, pts[i + 1].second, wh);
        gfx::triangle(g, c.first, c.second, pts.back().first, pts.back().second, pts.front().first, pts.front().second, wh);
        const auto top = P2(0, -1.02f), cl = P2(0, .84f);
        progui::circle(g, top.first, top.second, s * .15f, wh); progui::circle(g, cl.first, cl.second, s * .18f, wh);
      }
      subsNote.fromX = bcx; subsNote.fromY = bcy;
      // número que cuenta y textos
      const int shown = calm ? total : std::min(total, int(std::max(0.f, el - 250) / 110) + 1);
      const float pop = calm ? 1 : 1 + .35f * std::max(0.f, 1 - std::fmod(std::max(0.f, el - 250), 110.f) / 110.f) * (shown < total || el < 250 + 110.f * total);
      const std::string nn = std::to_string(shown), title = tr(total == 1 ? K::SubsNewVideo : K::SubsNewVideos);
      const float tx = bx + bs + 22, ty = by + std::max(0.f, (76 - lhN - lhS) / 2), nw = gfx::textWidth(g, numFont, nn);
      (void)pop;
      gfx::textGrad(g, numFont, nn, tx, ty, ui::alpha(rgb(0xffffff), a), ui::alpha(rgb(0xffd6e3), a));
      gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, title, L + P - 34 - tx - nw - 14), tx + nw + 14, ty + lhN - g.fonts[ui::F_H2].lineH - lhN * .08f, ui::alpha(ui::TEXT, a));
      char sub[160]; std::snprintf(sub, sizeof sub, tr(chans.size() == 1 ? K::SubsNewFrom1 : K::SubsNewFrom), (int)chans.size());
      gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, sub, L + P - 34 - tx), tx, ty + lhN - 2, ui::alpha(ui::MUTED, a));
      // canales que suben, con anillo de colores y cuántos vídeos
      {
        const float cw = 92, cy = yCh, ax = L + 34; const int nc = std::min<int>(std::min(6, int((P - 120) / cw)), (int)chans.size());
        for (int c = 0; c < nc; ++c) {
          const float k = calm ? 1 : back((el - 450 - c * 90) / 550), ca = std::clamp((el - 450 - c * 90) / 200, 0.f, 1.f) * a * (calm ? 1 : 1);
          if (ca <= 0) continue;
          const float ccx = ax + c * cw + 36, ccy = cy + 36 + (1 - k) * 22, R = 34 * (calm ? 1 : .6f + .4f * k);
          const float hue = calm ? 0 : el / 400;
          gfx::rectGrad(g, ccx - R, ccy - R, 2 * R, 2 * R, ui::alpha(ui::mix(rgb(0xff2f6d), rgb(0xffd23f), .5f + .5f * std::sin(hue)), ca), ui::alpha(rgb(0xffd23f), ca), ui::alpha(rgb(0x8b5cf6), ca), ui::alpha(rgb(0xff2f6d), ca), R);
          progui::circle(g, ccx, ccy, R - 3, ui::alpha(rgb(0x1a1424), ca));
          const uint32_t hs = uint32_t(std::hash<std::string>{}(chans[c].first));
          if (!faces[c].empty()) Navigation::artwork(g, thumbs, thumbsWorker, faces[c], frame, ccx - R + 6, ccy - R + 6, 2 * R - 12, 2 * R - 12, true, true);
          else {
            const Color h1 = rgb(0x404040 + (hs & 0x7f7f7f)), h2 = rgb(0x202020 + ((hs >> 8) & 0x5f5f5f));
            gfx::rectGrad(g, ccx - R + 6, ccy - R + 6, 2 * R - 12, 2 * R - 12, ui::alpha(h1, ca), ui::alpha(h2, ca), ui::alpha(h1, ca), ui::alpha(h2, ca), R - 6);
            std::string ini = chans[c].first.substr(0, 1); gfx::text(g, ui::F_H2, ini, ccx, ccy - g.fonts[ui::F_H2].lineH / 2, ui::alpha(rgb(0xffffff), ca), 1);
          }
          const std::string cnt = std::to_string(chans[c].second); const float bw2 = std::max(24.f, gfx::textWidth(g, ui::F_TINY, cnt) + 12);
          gfx::rect(g, ccx + R - bw2 + 6, ccy + R - 20, bw2, 24, ui::alpha(rgb(0xffffff), ca), 12);
          gfx::text(g, ui::F_TINY, cnt, ccx + R - bw2 / 2 + 6, ccy + R - 20 + (24 - g.fonts[ui::F_TINY].lineH) / 2, ui::alpha(rgb(0x111111), ca), 1);
          gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, chans[c].first, cw - 6), ccx, cy + 80, ui::alpha(ui::TEXT, ca), 1);  // 72 do anel + 8
        }
        if ((int)chans.size() > nc) { const std::string more = "+" + std::to_string(chans.size() - nc); gfx::text(g, ui::F_H2, more, ax + nc * cw + 20, cy + 22, ui::alpha(ui::MUTED, a)); }
      }
      // miniaturas en abanico (la del centro delante, con ▶ que late)
      {
        const int nf = std::min<int>(3, (int)fr.size()); const float fy = yFan, fcx = L + P / 2;
        const float fk = calm ? 1 : back((el - 600) / 650), fa = std::clamp((el - 600) / 250, 0.f, 1.f) * a;
        const int order[3] = {2, 1, 0};
        for (int oi = 0; oi < 3; ++oi) {
          const int i = order[oi]; if (i >= nf || fa <= 0) continue;
          const float w = (i ? 232 : 280) * fanS, h = w * 9 / 16, off = (i == 0 ? 0 : i == 1 ? -1 : 1) * 196 * fanS * fk, dy = (i ? 18 : 0) * fanS * fk;
          const float x = fcx - w / 2 + off, y = fy + dy + (1 - fk) * 30;
          gfx::shadow(g, x, y + 10, w, h, 16, 26, .6f * fa);
          Navigation::artwork(g, thumbs, thumbsWorker, fr[i].id, frame, x, y, w, h);
          if (i) gfx::rect(g, x, y, w, h, Color{0, 0, 0, .28f * fa}, 12);
          gfx::vgrad(g, x, y + h * .5f, w, h * .5f, Color{0, 0, 0, 0}, Color{0, 0, 0, .78f * fa}, 12);
          const std::string nw2 = tr(K::ProgNew); const float lw = gfx::textWidth(g, ui::F_TINY, nw2) + 14, lh = g.fonts[ui::F_TINY].lineH + 4;
          gfx::rect(g, x + 8, y + 8, lw, lh, ui::alpha(rgb(0xff2f6d), fa), 6);
          gfx::text(g, ui::F_TINY, nw2, x + 8 + lw / 2, y + 10, ui::alpha(rgb(0xffffff), fa), 1);
          if (fr[i].dur > 0) { const std::string d = fmtTime(fr[i].dur); const float dw = gfx::textWidth(g, ui::F_TINY, d) + 12; gfx::rect(g, x + w - dw - 8, y + 8, dw, lh, Color{0, 0, 0, .7f * fa}, 6); gfx::text(g, ui::F_TINY, d, x + w - dw / 2 - 8, y + 10, ui::alpha(rgb(0xffffff), fa), 1); }
          gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, fr[i].title, w - 20), x + 10, y + h - g.fonts[ui::F_TINY].lineH - 8, ui::alpha(rgb(0xffffff), fa));
          if (i == 0) {
            const float br = calm ? 0 : .5f + .5f * std::sin(el / 1000 * 3.9f), pr = 23 * (1 + .1f * br), pcx = x + w / 2, pcy = y + h * .42f;
            if (!calm) progui::circle(g, pcx, pcy, pr + 10 * br, ui::alpha(rgb(0xffffff), .18f * fa));
            progui::circle(g, pcx, pcy, pr, ui::alpha(rgb(0xffffff), .95f * fa));
            gfx::triangle(g, pcx - 6, pcy - 9, pcx - 6, pcy + 9, pcx + 10, pcy, ui::alpha(rgb(0x111111), fa));
          }
        }
      }
      // botones y tiempo que queda
      {
        float hx = L + 36; const float hy = yHint + (hintH - gd) / 2;
        auto hint = [&](const char* gl, Color gc, K k) { const float gw = buttonGlyph(g, hx, hy, gl, ui::alpha(gc, a)); gfx::text(g, ui::F_SMALL, tr(k), hx + gw + 10, hy + gd / 2 - lhS / 2, ui::alpha(ui::TEXT, a)); hx += gw + 10 + gfx::textWidth(g, ui::F_SMALL, tr(k)) + 30; };
        hint("A", XA, K::SubsWatchNow); hint("Y", XY, K::SubsSeeAll); hint("B", XB, K::UpdateLater);
        const float left = still ? 1 : std::clamp(1 - (el - 1000) / 11000.f, 0.f, 1.f);
        gfx::hgrad(g, L + 28, T + PH - 10, (P - 56) * left, 4, ui::alpha(rgb(0x8b5cf6), a), ui::alpha(rgb(0xff2f6d), a), 2);
      }
      // confeti y estrellas desde la campana
      if (!calm && el > 380 && el < 3400) {
        progui::burst(g, progui::BU_CONFETTI, bcx, bcy, rgb(0xff2f6d), 77, el - 380, a);
        progui::burst(g, progui::BU_STAR, bcx, bcy, rgb(0xffd23f), 78, el - 380, a);
      }
      // al cerrarse, una bolita vuela hasta el icono de Suscripciones
      if (subsNote.closing) {
        const float u = still ? 1 : std::clamp(float(now - subsNote.closeAt) / 650.f, 0.f, 1.f), e = u < .5f ? 2 * u * u : 1 - 2 * (1 - u) * (1 - u);
        const float x0 = subsNote.fromX, y0 = subsNote.fromY, x1 = subsRailX, y1 = subsRailY, mx = (x0 + x1) / 2, my = std::min(y0, y1) - 90;
        const float qx = (1 - e) * (1 - e) * x0 + 2 * (1 - e) * e * mx + e * e * x1, qy = (1 - e) * (1 - e) * y0 + 2 * (1 - e) * e * my + e * e * y1, r = 14 - 5 * e;
        if (u < 1) { if (!calm) progui::circle(g, qx, qy, r + 10, ui::alpha(rgb(0xff2f6d), .3f), 10); progui::circle(g, qx, qy, r, rgb(0xff4d5e)); }
      }
    }
    progressUI.drawShare(g, settings.lang, t);
    progressUI.drawWelcome(g, settings.lang, t);
    progressUI.drawGuestToast(g, settings.lang, t);
    progressUI.drawChest(g, settings.lang, t);
    progressUI.drawSpin(g, settings.lang, t);
    if (recap.open && !recap.slides.empty()) {
      const int kind = recap.slides[(size_t)std::clamp(recap.slide, 0, (int)recap.slides.size() - 1)];
      const uint64_t dur = RecapView::duration(kind);
      if (dur && now >= recap.slideAt + dur && recap.slide + 1 < (int)recap.slides.size()) { ++recap.slide; recap.slideAt = now; }
      const gfx::Tex* rt = nullptr;
      if (!recap.s.topVideo.id.empty()) if (const auto* slot = thumbs.get(thumbsWorker, recap.s.topVideo.id, frame)) rt = &slot->tex;
      drawRecap(g, recap, rt, settings.lang, now);
    } else if (recap.prompt) drawRecapPrompt(g, recapYear(), settings.lang, recapPromptAt, now);
    if (saverFade > 0) {
      saver::Info si;
      si.lang = settings.lang;
      si.style = saverStyle(); si.h12 = settings.clock12;
      si.paused = (screen == PLAYER && pl.paused && pl.state != player::IDLE && pl.state != player::ENDED && pl.state != player::FAILED) || (saverForced && *saverForced == 'p');
      if (progress.active) {
        const int lv = progress.level(); const auto& rk = prog::rankInfo(progress.rank());
        si.level = lv; si.rank = rk.name.get(settings.lang); si.rankC1 = rk.c1; si.rankC2 = rk.c2; si.streak = progress.streak;
        si.xpIn = progress.xp - prog::xpAt(lv); si.xpNeed = std::max(1, prog::xpAt(lv + 1) - prog::xpAt(lv));
        if (lv >= prog::MAX_LEVEL) si.xpIn = si.xpNeed;
      } else si.level = 0;
      si.title = playing.title; si.channel = playing.channel; si.pos = pl.position(); si.dur = pl.duration;
      if (saverForced && *saverForced == 'p' && si.title.empty()) { si.title = "Replay 360 Ultra"; si.channel = "Replay 360"; si.pos = 504; si.dur = 1197; }
      if (!playing.id.empty() && !si.paused) {
        si.lastTitle = playing.title; si.lastChannel = playing.channel;
        if (const auto* slot = thumbs.get(thumbsWorker, playing.id, frame)) si.lastThumb = &slot->tex;
      }
      std::vector<const Video*> pics;
      if (!cats.empty()) for (const auto& v : cats[0].feed.items) if (!v.shortForm && pics.size() < 24) pics.push_back(&v);
      si.thumbCount = int(pics.size());
      si.thumb = [&](int i) -> const gfx::Tex* { const auto* slot = thumbs.get(thumbsWorker, pics[size_t(i)]->id, frame); return slot ? &slot->tex : nullptr; };
      si.brand = [&](float x, float y, float a) { return wordmark(g, x, y, a, rgb(0x050508)); };
      si.hintA = tr(K::SaverPress); si.hintRest = tr(si.paused ? K::SaverResume : K::SaverBack);
      si.hintPlay = tr(K::SaverPlay); si.hintShort = tr(K::SaverShort);
      static const double saverShift = std::getenv("XT_SAVER_T") ? std::atof(std::getenv("XT_SAVER_T")) : 0;
      saver::draw(g, si, double(now - saverAt) / 1000.0 + saverShift, saverFade);
    }

    if (g.arabicAttempted && !g.arabicAtlas.img) {
      gfx::rect(g,ui::X0,8,ui::W-ui::X0-32,88,ui::SURFACE2,14);
      float fy=18;
      for (const auto& line:gfx::wrap(g,ui::F_SMALL,i18n::get(settings.lang==i18n::Lang::AR ? i18n::Lang::EN : settings.lang,K::ArabicFontMissing),ui::W-ui::X0-64,2)) {
        gfx::text(g,ui::F_SMALL,line,ui::X0+16,fy,ui::TEXT); fy+=g.fonts[ui::F_SMALL].lineH+2;
      }
    }
    g.monitor = settings.monitor != 0; if (!settings.monitor) monitorReveal(0);
    if (settings.monitor) {
      // trabalho da interface neste quadro: do começo até aqui, sem a espera da GPU (fence)
      static double uiBusyMs = 0, frameSumMs = 0, gpuSumMs = 0; static int frames = 0, gpuFrames = 0;
      static uint64_t monAt = 0; static long long droppedSeen = -1; static MonitorStats mon;
      double busy = std::max(0.0, (SDL_GetTicksNS() - ui::frameStartNs - g.fenceNs) / 1e6);
      uiBusyMs += busy; frameSumMs += ui::dt60 * 16.6667; ++frames;
      if (g.gpuFrameMs >= 0) { gpuSumMs += g.gpuFrameMs; ++gpuFrames; }
      if (now >= monAt) {
        monAt = now + 500;
        int cores = std::max(1, SDL_GetNumLogicalCPUCores());
        mon.frameMs = frames ? float(frameSumMs / frames) : 0; mon.fps = mon.frameMs > 0 ? 1000.f / mon.frameMs : 0;
        mon.cpuUi = frames && frameSumMs > 0 ? float(uiBusyMs / frameSumMs * 100 / cores) : 0;
        bool videoOn = screen == PLAYER && pl.state == player::PLAYING && !pl.paused;
        mon.cpuVideo = videoOn ? pl.statVideoCpu.load() : 0;
        mon.gpuMs = gpuFrames ? float(gpuSumMs / gpuFrames) : 0;
        mon.gpuPct = g.frameQueries && gpuFrames && mon.frameMs > 0 ? std::min(100.f, mon.gpuMs / mon.frameMs * 100) : -1;
        video::memoryUse(mon.ramUsed, mon.ramTotal, mon.ramApp);
        mon.thumbs = (long long)thumbs.slots.size() * (long long)thumbs.slotBytes + (long long)thumbs.bannerBytes;
        mon.text = (long long)(g.textCache.bytes + g.fitCache.bytes);
        long long lost = pl.droppedFrames;
        mon.dropped = droppedSeen < 0 || lost < droppedSeen ? 0 : int(lost - droppedSeen); droppedSeen = lost;
        if (mon.histN < 40) { mon.hist[mon.histN] = mon.cpuVideo; mon.histUi[mon.histN++] = mon.cpuUi; }
        else { std::memmove(mon.hist, mon.hist + 1, 39 * sizeof(float)); std::memmove(mon.histUi, mon.histUi + 1, 39 * sizeof(float));
               mon.hist[39] = mon.cpuVideo; mon.histUi[39] = mon.cpuUi; }
        long long freeRam = mon.ramTotal - mon.ramUsed;
        mon.tip = !mon.ramApp && mon.ramTotal && freeRam < (48LL << 20) ? K::MonitorTipRam
                : mon.dropped > 5 && mon.cpuUi > 12 ? K::MonitorTipUi
                : mon.cpuVideo > 55 || mon.dropped > 5 ? K::MonitorTipVideo
                : mon.gpuPct > 70 ? K::MonitorTipGpu
                : mon.cpuUi > 15 ? K::MonitorTipUi : K::MonitorTipOk;
        if (frames) LOG("monitor: %.0f fps, cpu video %.0f%% interface %.0f%%, gpu %.1f ms (%.0f%%), ram %lld/%lld MB, perdidos %d",
                        mon.fps, mon.cpuVideo, mon.cpuUi, mon.gpuMs, mon.gpuPct, mon.ramUsed >> 20, mon.ramTotal >> 20, mon.dropped);
        uiBusyMs = frameSumMs = gpuSumMs = 0; frames = gpuFrames = 0;
      }
      mon.target = float(settings.fps);
      const float reveal = monitorReveal(settings.monitor);
      if (settings.monitor == 3) drawMonitorMini(g, mon, reveal); else drawMonitor(g, mon, settings.monitor == 2, settings.lang, reveal);
    }
    if (introMode == 1) {  // tela cheia por cima da Home; some em 0,4 s no fim (ou ao pular)
      gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, ui::alpha(rgb(0x0a0a0d), std::clamp(introAlpha, 0.f, 1.f)), 0);
      if (introTex.ready) { introOnScreen = true; g.video = &introTex; gfx::videoQuad(g, 0, 0, ui::W, ui::H, std::clamp(introAlpha, 0.f, 1.f)); }
      if (!introFadeAt && introPl.clock() > 0.6) {  // "Saltar" no idioma do app (o vídeo vem sem texto)
        const char* label = tr(K::IntroSkip);
        hint(g, ui::W - 64 - 32 - gfx::textWidth(g, ui::F_SMALL, label), 668, "A", XA, label);
      }
    }
    if (introOnScreen || ((introMode == 1 || introMode == 2) && introTex.ready)) g.video = &introTex;  // o envio do quadro da intro sai neste quadro
    bool shoot = shotPath && (int)frame == shotFrame;
#ifndef __XSDK__
    if (shotPath && std::getenv("XT_SHOT_MS")) shoot = now - runStart >= (uint64_t)std::atoi(std::getenv("XT_SHOT_MS"));
    // Série de quadros para GIF (só PC): XT_GIF_DIR recebe t<ms>.ppm de XT_GIF_START a XT_SHOT_MS, a cada XT_GIF_STEP ms.
    static const char* gifDir = std::getenv("XT_GIF_DIR");
    static uint64_t gifNext = std::getenv("XT_GIF_START") ? (uint64_t)std::atoi(std::getenv("XT_GIF_START")) : 0;
    static const uint64_t gifStep = std::getenv("XT_GIF_STEP") ? (uint64_t)std::max(1, std::atoi(std::getenv("XT_GIF_STEP"))) : 80;
    std::string gifPath;
    if (gifDir && shotPath && !shoot && now - runStart >= gifNext) {
      char name[32]; std::snprintf(name, sizeof(name), "/t%07llu.ppm", (unsigned long long)(now - runStart));
      gifPath = std::string(gifDir) + name; gifNext = now - runStart + gifStep;
    }
#else
    std::string gifPath;
#endif
    gfx::end(g, shoot ? shotPath : gifPath.empty() ? nullptr : gifPath.c_str());
    g.video = &videoTex;
    if (shoot) {
      LOG("captura: frame %llu, tempo %llu ms, tela %d, vídeo %s, posição %.2f", (unsigned long long)frame, (unsigned long long)(now - runStart), (int)screen, playing.id.c_str(), pl.position());
      LOG("captura conta: conectada=%d foto=%d", account.signedIn(), !account.avatar.empty());
#ifndef __XSDK__
      if(screen==PLAYER){
        LOG("captura qualidade: modo=%s fixa=%d mascara=%x painel=%d selecao=%d fonte=%d pausa=%d aviso=%d estado=%d erro=%s",playback::modeName(settings.videoMode),playback::manual(settings.videoMode),pl.qualityAvailable.load(),playerUI.panel,playerUI.panelSel,pl.actualHeight.load(),pl.paused.load(),now<manualNoticeUntil,pl.state.load(),pl.state==player::FAILED?pl.error.c_str():"");
        if(playerUI.panel==PlayerUI::QUALITY)for(int i=0;i<offeredQualities.count;++i)LOG("captura opcao qualidade: %s | %s",playback::modeName(offeredQualities.modes[i]),tr(videoModeLabel(offeredQualities.modes[i])));
      }
      if(capturedFeed)LOG("captura erro Home: preferencia=%d efetivo=%d | %s | %s | %s",settings.server,int(net::serverEnabled.load()),
          tr(capturedFeedTitle),tr(capturedFeedHelp),capturedServerError?serverAddress.c_str():capturedFeed->errorDetail.c_str());
#endif
      LOG("captura busca: painel=%d tipo=%d duracao=%d data=%d ordem=%d sugestoes=%u lista=%d selecao=%d recentes=%u",
          searchUI.filterOpen,searchUI.filterOpen ? searchUI.draft.type : searchUI.filters.type,
          searchUI.filterOpen ? searchUI.draft.duration : searchUI.filters.duration,
          searchUI.filterOpen ? searchUI.draft.date : searchUI.filters.date,
          searchUI.filterOpen ? searchUI.draft.order : searchUI.filters.order,
          (unsigned)searchUI.remote.size(),searchUI.listFocus,searchUI.selected,(unsigned)recent.size());
      if (screen == NAV && !nav.pages.empty()) LOG("captura navegação: %s sel=%d canal=%d zona=%d pilha=%u menu=%d prateleira=%d",
          nav.page().kind.c_str(), nav.page().sel, nav.page().channelSel, nav.page().zone, (unsigned)nav.pages.size(), railFocus, nav.page().shelf);
      quit = true;
    }
    if (updateUI.closeRequested && !quit) {  // "Cerrar Tube360": avisa que é preciso abrir de novo e fecha sem relançar
      static uint64_t closeAt = 0;
      if (!closeAt) { closeAt = now; toast = tr(K::UpdateClosing); toastUntil = now + 5000; LOG("update: fechar pedido (o usuario reabre)"); }
      else if (now - closeAt > 2500) quit = true;
    }
    if (updateUI.restartRequested && !quit) {  // deixa o som de "pronto" tocar e mostra "Reiniciando…" antes de fechar
      static uint64_t restartAt = 0;
      if (!restartAt) { restartAt = now; toast = tr(K::UpdateRestarting); toastUntil = now + 5000; LOG("update: reinicio pedido"); }
      else if (now - restartAt > 900) { quit = true; restartAfterExit = true; }
    }
    frame++;
#ifdef TUBE360_F33_BENCH
    if (f33Playback.update(pl,now)) quit=true;
#endif
#ifdef TUBE360_F40_BENCH
    if (f40Playback.update(pl,now)) quit=true;
#endif
    if (frame % 600 == 0 && screen == PLAYER) LOG("player: %s pos %.1f quadros %lld perdidos %lld", playing.id.c_str(), pl.position(), (long long)pl.shownFrames, (long long)pl.droppedFrames);
  }
  haptics::stop();  // antes de tudo: o controle não pode ficar vibrando com o app fechado
  recordHistory();
  if(localUI.submitted!=localUI.library.revision)localUI.writer.submit(localUI.library);
  phone.stop();
  captionLoader.stop();
  extras.close();
  pl.halt();
  sponsorWorker.close();
  noticeSound.close(); uiSound.close();  // antes do SDL_Quit
  downloads.close(); prefetch.close();
  diskcache::thumbs.close(); diskcache::media.close();
  phoneSearch.close();
  reportUI.close();
  searchUI.worker.close();
  pl.directSpeaker.shutdown();
  SDL_LockMutex(worker.mu); worker.quit = true; SDL_SignalCondition(worker.cv); SDL_UnlockMutex(worker.mu);
  remote.quit = true;
  SDL_LockMutex(sleepWorker.mu); sleepWorker.quit = true; SDL_SignalCondition(sleepWorker.cv); SDL_UnlockMutex(sleepWorker.mu);
  SDL_LockMutex(navWorker.mu); navWorker.quit = true; SDL_SignalCondition(navWorker.cv); SDL_UnlockMutex(navWorker.mu);
  SDL_WaitThread(nt, nullptr);
  SDL_WaitThread(st, nullptr);
  SDL_LockMutex(control.mu); control.quit = true; SDL_SignalCondition(control.cv); SDL_UnlockMutex(control.mu);
  SDL_LockMutex(thumbsWorker.mu); thumbsWorker.quit = true; SDL_BroadcastCondition(thumbsWorker.cv); SDL_UnlockMutex(thumbsWorker.mu);
  SDL_WaitThread(wt, nullptr);
  SDL_WaitThread(ct, nullptr);
  for (auto* th : tw) SDL_WaitThread(th, nullptr);
  SDL_WaitThread(rt, nullptr);
  vkDeviceWaitIdle(g.dev);
  introPl.close(); if (introTex.set) gfx::videoDestroy(g,introTex);
  gfx::videoDestroy(g,videoTex);
  LOG("miniaturas: %u bytes GPU, pico de RGBA aguardando upload %u bytes", (unsigned)(thumbs.slots.size() * thumbs.slotBytes + thumbs.bannerBytes), (unsigned)thumbs.peakPending);
  progress.tick(SDL_GetTicks(), true);
  musicArtists.save(); musicStats.save(); syncLyrics.close();
  rankNet.shutdown();
  yearRec.flush();
  LOG("%s saindo", brandName.c_str());
  if (restartAfterExit) gfx::closeForEmergency();  // devolve a GPU ao XAM antes do relançamento
  boot_event("end","app.exit","normal shutdown frames=%llu run_ms=%llu simulated_frame_delay_ms=%u",(unsigned long long)frame,(unsigned long long)(SDL_GetTicks()-runStart),g.simFrameDelay);
  boot_close();
  localUI.shutdown();  // o gravador da Biblioteca termina antes de SDL_Quit e da destruição de mutex/condição
  SDL_Quit();
  return 0;
}

int main(int argc,char** argv) {
#ifdef __XSDK__
  boot_open("","app");
  xsdk_on_terminate(boot_session_terminated);
  boot_event("info","session.terminate","system termination callback registered; raw kernel marker");
#else
  boot_open(std::getenv("XT_ASSETS")?std::getenv("XT_ASSETS"):"assets/","app");
#endif
  boot_session_version(unsigned(updates::buildId),updates::appVersion);
  boot_event("info","main","C runtime reached main; build=%u version=%s",unsigned(updates::buildId),updates::appVersion);
  boot_environment();
  try {
    int result=run(argc,argv);
    if(result==0)boot_session_clean();
#ifdef __XSDK__
    if(result==0 && restartAfterExit){
      // O launcher (default.xex) aplica a atualização baixada e abre a versão nova.
      boot_event("begin","app.restart","launch game:\\default.xex");
      int launched=xsdk_launch("game:\\default.xex",nullptr,0);
      boot_event("error","app.restart","returned=%d errno=%d",launched,errno);
    }
#else
    if(result==0 && restartAfterExit) LOG("update: reinicio pedido (no PC o app só fecha)");
#endif
    return result;
  }
  catch(const std::exception& error){return startup::fail(K::StartupVideo,error.what());}
}
