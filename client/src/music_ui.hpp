// Música: pantalla "Reproduciendo ahora" (portada o vídeo, barra, botones, cola, letra y relacionadas). Portado de upstream 0.4.1.
#pragma once
#include "music_navigation.hpp"

// ---- Tocando agora -------------------------------------------------------------------------------------------------
// Esquerda: seletor Música/Vídeo, capa (ou o vídeo), título, barra de tempo e os botões. Direita: abas "A seguir" e
// "Letra" e a lista da fila. O foco anda entre cinco zonas (MusicNavigation::Zone).
struct NowLayout {
  float areaX, leftX, leftW, cover, rightX, rightW, coverY, titleY, artistY, barY, timeY, btnY, tabsY, tabsH, autoY, queueTitleY, listY, rowH, hintY;
  int rows;
  bool stacked;  // 4:3 e texto grande: a chave de reprodução automática desce para uma linha própria
};
// Com o trilho lateral (96) à esquerda. rtl: capa e controles à direita, fila à esquerda (o trilho continua à esquerda).
static NowLayout nowLayout(bool rtl = false) {
  NowLayout L{};
  const float padArea = ui::narrow ? 24 : 40, padEdge = ui::narrow ? 30 : 48, gap = ui::narrow ? 28 : 40;
  L.areaX = ui::RAIL; L.leftW = ui::narrow ? 280 : 360;
  L.rightW = ui::W - L.areaX - padArea - L.leftW - gap - padEdge;
  L.leftX = rtl ? ui::W - padEdge - L.leftW : L.areaX + padArea;
  L.rightX = rtl ? L.areaX + padArea : L.leftX + L.leftW + gap;
  L.cover = ui::large && !ui::narrow ? 250 : L.leftW;  // texto grande em 16:9: capa menor para as duas fileiras de botões caberem
  L.coverY = 74; L.titleY = L.coverY + L.cover + 12; L.artistY = L.titleY + 44;
  L.barY = L.artistY + (ui::large ? 40 : 34) + 12; L.timeY = L.barY + 12; L.btnY = L.timeY + (ui::large ? 36 : 28) + 28;
  L.stacked = ui::narrow || ui::large;
  L.tabsY = 72; L.tabsH = ui::large ? 48 : 40;
  L.autoY = L.tabsY + L.tabsH + 6;
  L.queueTitleY = L.stacked ? L.autoY + 34 : L.tabsY + L.tabsH + 6;
  L.listY = L.queueTitleY + (ui::large ? 36 : 28);
  L.hintY = 677; L.rowH = ui::large ? 72 : 62;
  L.rows = std::max(3, (int)((L.hintY - 12 - L.listY) / L.rowH));
  return L;
}

// 6.0.1: posición de cada botón en las disposiciones A y B (solo 16:9 sin texto grande; si no, la clásica).
// on=false: el botón no se muestra en esa disposición. El dibujo y el mando usan la misma cuenta.
struct BtnSpot { float x = 0, y = 0, w = 0; bool on = false; };
static bool nowSpots(const NowLayout& L, int style, bool rtl, BtnSpot out[]) {
  enum { Prev, Back10, Play, Fwd30, Next, Like, Dislike, Repeat, Shuffle, Sound, Count };
  for (int i = 0; i < Count; ++i) out[i] = BtnSpot{};
  if (L.stacked || style < 1 || style > 2) return false;
  auto put = [&](int i, float x, float y, float w) { out[i] = BtnSpot{rtl ? 2 * L.leftX + L.leftW - x : x, y, w, true}; };
  const float mid = L.leftX + L.leftW / 2;
  if (style == 1) {
    const float y1 = L.btnY - 4, s = 42, p = 60, gp = 26;
    put(Play, mid, y1, p);
    put(Prev, mid - p / 2 - gp - s / 2, y1, s); put(Next, mid + p / 2 + gp + s / 2, y1, s);
    put(Shuffle, mid - p / 2 - 2 * gp - 1.5f * s, y1, s); put(Repeat, mid + p / 2 + 2 * gp + 1.5f * s, y1, s);
    const float y2 = L.btnY + 46, q = 46;
    put(Back10, mid - q - 14, y2, q); put(Fwd30, mid, y2, q); put(Sound, mid + q + 14, y2, 34);
    const float ty = L.titleY + 20;
    put(Like, L.leftX + L.leftW - 62, ty, 38); put(Dislike, L.leftX + L.leftW - 18, ty, 38);
  } else {
    const float y = L.btnY, s = 38, p = 56;
    put(Like, L.leftX + s / 2, y, s); put(Dislike, L.leftX + s * 1.5f + 6, y, s);
    put(Play, mid, y, p); put(Prev, mid - p / 2 - 14 - s / 2, y, s); put(Next, mid + p / 2 + 14 + s / 2, y, s);
    put(Shuffle, L.leftX + L.leftW - s / 2, y, s); put(Repeat, L.leftX + L.leftW - s * 1.5f - 6, y, s);
  }
  return true;
}

// Altura e quantidade de linhas da lista (fila ou relacionados): com música só para membros na lista, cada linha ganha uma
// terceira linha para "Só para membros" (ela nunca some, nem em 4:3 nem com artista longo). Desenho e controle usam esta conta.
struct NowRows { float rowH; int rows; };
static NowRows nowRows(const NowLayout& L, gfx::Gfx& g, const std::vector<NavItem>& list) {
  bool members = false;
  for (const auto& item : list) if (item.members != yt::Membership::None) { members = true; break; }
  NowRows r; r.rowH = L.rowH + (members ? g.fonts[ui::F_TINY].lineH + 2 : 0);
  r.rows = std::max(3, (int)((L.hintY - 12 - L.listY) / r.rowH));
  return r;
}

inline void MusicNavigation::prepareNow(gfx::Gfx& g, Video& playing, i18n::Lang lang) {
  auto L = nowLayout(g.rtlText);
  bool layoutChanged = builtWidth != ui::W || builtLarge != ui::large || builtStyle != ctrlStyle;
  if (nowId == playing.id && !layoutChanged) return;
  if (nowId != playing.id) {
    lyrics.clear(); lyricsId.clear(); lyricLines.clear(); lyricScroll = 0; seekPending = false; lyricsFailed = false;
    if (localQueue && nowZone != ZoneQueue) queueSel  /* quem está navegando na fila não perde o lugar a cada troca de faixa */ = (int)std::min(queueIndex, queue.size() ? queue.size() - 1 : 0);
  }
  builtWidth = ui::W; builtLarge = ui::large; builtStyle = ctrlStyle;
  if (!nowId.empty() && nowId != playing.id) {  // canción nueva: la portada anterior sale y la nueva entra por el lado del salto
    prevImage = nowImage; trackAt = ui::cardNow; trackDir = queueIndex >= lastQueueIndex ? 1 : -1;
  }
  lastQueueIndex = queueIndex;
  nowId = playing.id; const NavItem* current = nullptr;
  for (size_t i = 0; i < queue.size(); i++) if (queue[i].id == playing.id) { current = &queue[i]; break; }
  if (current) { playing.title = current->title; playing.channel = current->channel; }
  nowImage = current && !current->image.empty() ? current->image : playing.id;
  nowTitle = gfx::ellipsize(g, ui::F_BIG, playing.title, L.leftW - (ctrlStyle == 1 && !L.stacked ? 100 : 0));  // en la A los pulgares van al lado del título
  nowArtist = gfx::ellipsize(g, ui::F_CHAN, playing.channel, L.leftW);
  noLyrics = i18n::get(lang, K::NoLyrics); nowError.clear(); nowErrorKey = K::None;
  rowsFor = -1; ++queueRev;
}

static void strokeLine(gfx::Gfx& g, float x0, float y0, float x1, float y1, float w, Color c) {
  float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
  if (len <= 0) return;
  float nx = -dy / len * w / 2, ny = dx / len * w / 2;
  gfx::triangle(g, x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
  gfx::triangle(g, x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}
// Ícones do atlas do Phosphor (peso regular ou cheio) centrados em (cx, cy).
static void atlasIcon(gfx::Gfx& g, icons::PlayerIcon id, float cx, float cy, bool fill, Color c) {
  int level = g.scale > 1 ? 1 : 0;
  const auto& sprite = icons::PLAYER[level][id];
  float size = sprite.size / std::max(1.f, g.scale), y = fill ? icons::FILL_Y[level] : icons::REGULAR_Y[level];
  gfx::imagePart(g, iconTex, cx - size / 2, cy - size / 2, size, size, float(sprite.x) / icons::W, y / icons::H,
      float(sprite.x + sprite.size) / icons::W, (y + sprite.size) / icons::H, c);
}
// Anterior, próxima e aleatório desenhados com formas (o atlas não tem esses três).
static void transportGlyph(gfx::Gfx& g, int which, float cx, float cy, Color c) {
  const float s = 8.5f;
  if (which == MusicNavigation::BtnPrev) {
    gfx::rect(g, cx - s, cy - s, 3, 2 * s, c, 1);
    gfx::triangle(g, cx + s, cy - s, cx + s, cy + s, cx - s + 5, cy, c);
  } else if (which == MusicNavigation::BtnNext) {
    gfx::rect(g, cx + s - 3, cy - s, 3, 2 * s, c, 1);
    gfx::triangle(g, cx - s, cy - s, cx - s, cy + s, cx + s - 5, cy, c);
  } else {  // aleatório: duas setas que se cruzam
    const float w = 2.2f, a = s * 0.62f;
    strokeLine(g, cx - s, cy - a, cx - 1, cy - a, w, c); strokeLine(g, cx - 1, cy - a, cx + s - 5, cy + a, w, c); strokeLine(g, cx + s - 5, cy + a, cx + s - 3, cy + a, w, c);
    strokeLine(g, cx - s, cy + a, cx - 1, cy + a, w, c); strokeLine(g, cx - 1, cy + a, cx + s - 5, cy - a, w, c); strokeLine(g, cx + s - 5, cy - a, cx + s - 3, cy - a, w, c);
    gfx::triangle(g, cx + s + 1, cy - a, cx + s - 5, cy - a - 4.5f, cx + s - 5, cy - a + 4.5f, c);
    gfx::triangle(g, cx + s + 1, cy + a, cx + s - 5, cy + a - 4.5f, cx + s - 5, cy + a + 4.5f, c);
  }
}

inline void MusicNavigation::drawNow(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, const Video& playing, double pos, double duration, bool paused, bool waiting, K error, uint64_t frame, i18n::Lang lang) {
  auto tr = [&](K k) { return i18n::get(lang, k); };
  const bool rtl = g.rtlText;
  const NowLayout L = nowLayout(rtl);
  auto focus = [&](int zone) { return nowZone == zone && !railHasFocus; };
  // Transiciones: todo es deslocamento e opacidade (uma soma por vértice), barato também no Xenos.
  const uint64_t nowMs = ui::cardNow;
  if (!lastDrawMs || nowMs - lastDrawMs > 300) { enterAt = nowMs; tabPX = -1; selPY = -1; focSeen = false; }
  lastDrawMs = nowMs;
  auto prog = [&](uint64_t at, float delay, float len) { return ui::fxOff() || !at ? 1.f : musicfun::ease((float(nowMs - at) - delay) / len); };
  const float travel = ui::reduced() ? .4f : 1.f, side = rtl ? -1.f : 1.f;
  const float eL = prog(enterAt, 0, 380), eR = prog(enterAt, 80, 420), eT = prog(trackAt, 0, 440);
  if (tab != lastTab) { tabAt = nowMs; tabDir = tab > lastTab ? 1 : -1; lastTab = tab; }
  const float eTab = prog(tabAt, 0, 320);
  if (rtl) gfx::hgrad(g, L.leftX - 24, 0, ui::W - L.leftX + 24, 720, ui::BG, rgb(0x37151f));
  else gfx::hgrad(g, 0, 0, L.rightX - 24, 720, rgb(0x37151f), ui::BG);
  if (vis && visBars && !videoMode) {  // barras que bailan bajo la columna de la portada
    const float bx = rtl ? L.leftX - 24 : ui::RAIL, bw = rtl ? ui::W - L.leftX + 24 : L.rightX - 24 - ui::RAIL;
    musicfun::drawBars(g, *vis, bx, 720 - 130, bw, 120, .16f, false, false);
  }

  { gfx::Shift leftIn(g, -side * (1 - eL) * 44 * travel, 0, eL);  // a coluna da capa entra pela esquerda
  // Seletor Música | Vídeo
  {
    float sw = ui::large ? 150 : 120, sh = ui::large ? 48 : 40, x = L.leftX, y = 18;
    gfx::rect(g, x - (focus(ZoneMode) ? 4 : 0), y - (focus(ZoneMode) ? 4 : 0), 2 * sw + (focus(ZoneMode) ? 8 : 0), sh + (focus(ZoneMode) ? 8 : 0), focus(ZoneMode) ? ui::TEXT : ui::SURFACE2, sh / 2 + 4);
    gfx::rect(g, x, y, 2 * sw, sh, ui::SURFACE2, sh / 2);
    gfx::rect(g, x + (videoMode ? sw : 0) + 3, y + 3, sw - 6, sh - 6, ui::TEXT, sh / 2 - 3);
    gfx::text(g, ui::F_KEY, tr(K::MusicSongTab), x + sw / 2, y + (sh - g.fonts[ui::F_KEY].size) / 2 - 2, videoMode ? ui::TEXT : ui::INK, 1);
    gfx::text(g, ui::F_KEY, tr(K::MusicVideoTab), x + sw * 1.5f, y + (sh - g.fonts[ui::F_KEY].size) / 2 - 2, videoMode ? ui::INK : ui::TEXT, 1);
  }

  // Capa ou vídeo
  float cx = L.leftX, cy = L.coverY, cs = L.cover;
  if (videoMode) {
    float vh = cs * 9 / 16;
    gfx::rect(g, cx, cy, cs, cs, ui::SURFACE, 14);
    gfx::videoQuad(g, cx, cy + (cs - vh) / 2, cs, vh);
    if (waiting) gfx::text(g, ui::F_KEY, tr(K::MusicVideoLoading), cx + cs / 2, cy + cs / 2 - 10, ui::MUTED, 1);
  } else {
    if (eT < 1 && !prevImage.empty()) {  // a capa anterior sai para o lado contrário
      gfx::Shift out(g, -side * trackDir * eT * 90 * travel, 0, 1 - eT);
      artwork(g, thumbs, worker, prevImage, frame, cx, cy, cs, cs, true);
    }
    gfx::Shift in(g, side * trackDir * (1 - eT) * 90 * travel, 0, eT);
    if (vis && visAura) musicfun::drawAura(g, *vis, cx, cy, cs, cs, 1);
    const float pulse = vis && visPulse ? cs * .022f * vis->beat : 0;  // la portada late con el ritmo
    gfx::shadow(g, cx - pulse, cy + 10 - pulse, cs + 2 * pulse, cs + 2 * pulse, 14, 32, 0.55f);
    artwork(g, thumbs, worker, nowImage, frame, cx - pulse, cy - pulse, cs + 2 * pulse, cs + 2 * pulse, true);
  }
  {
    const float eA = prog(trackAt, 60, 420);
    gfx::Shift titleIn(g, side * trackDir * (1 - eT) * 40 * travel, 0, eT);
    gfx::text(g, ui::F_BIG, nowTitle, cx, L.titleY, ui::TEXT);
    if (error != nowErrorKey) { nowErrorKey = error; nowError = error == K::None ? "" : gfx::ellipsize(g, ui::F_CHAN, tr(error), L.leftW); }
    gfx::Shift artistIn(g, side * trackDir * (eT - eA) * 30 * travel, 0, eT > 0 ? eA / eT : 0);
    gfx::text(g, ui::F_CHAN, error != K::None ? nowError : nowArtist, cx, L.artistY, error != K::None ? ui::A2 : ui::MUTED);
  }

  // Barra de tempo: com foco fica mais grossa e ganha o ponto; a busca pendente mostra o destino.
  double shown = seekPending ? seekTarget : pos;
  float fraction = duration > 0 ? (float)std::clamp(shown / duration, 0.0, 1.0) : 0;
  bool barFocus = focus(ZoneSeek);
  float bh = barFocus ? 10 : 6, by = L.barY - (bh - 6) / 2;
  gfx::rect(g, cx, by, L.leftW, bh, ui::SURFACE2, bh / 2);
  if (fraction > 0) gfx::hgrad(g, cx, by, std::max(bh, fraction * L.leftW), bh, ui::A1, ui::A2, bh / 2);
  if (barFocus) gfx::rect(g, cx + fraction * L.leftW - 9, L.barY + 3 - 9, 18, 18, ui::TEXT, 9);
  gfx::text(g, ui::F_DETAIL, fmtTime(shown), cx, L.timeY, ui::MUTED);
  gfx::text(g, ui::F_DETAIL, fmtTime(duration), cx + L.leftW, L.timeY, ui::MUTED, 2);
  if (error == K::None && waiting) gfx::text(g, ui::F_DETAIL, tr(K::Loading), cx + L.leftW / 2, L.timeY, ui::A2, 1);

  // Botões: anterior, -10, tocar/pausar, +30, próxima, joinhas, repetir, aleatório. Em 4:3 e texto grande vão em duas fileiras
  // (mídia em cima, avaliação e modos embaixo), porque numa só os ícones se encostam.
  {
    float big = ui::large ? 64 : 54, small = ui::large ? 44 : 36;
    const float signW = 7, signGap = 3, seekW = std::max(gfx::textWidth(g, ui::F_SMALL, "10"), gfx::textWidth(g, ui::F_SMALL, "30")) + signW + signGap + 6;
    const int firstRow = L.stacked ? BtnLike : BtnCount;  // índices abaixo disto ficam na 1ª fileira
    auto drawButton = [&](int i, float mx, float my, float w) {
      bool sel = focus(ZoneButtons) && nowSel == i;
      const bool dim = !localQueue && (i == BtnRepeat || i == BtnShuffle);  // fila sem dono local: sem repetir nem aleatório
      bool lit = (i == BtnLike && rating == "LIKE") || (i == BtnDislike && rating == "DISLIKE") || (i == BtnRepeat && repeat != musicqueue::OFF) || (i == BtnShuffle && shuffled);
      if (sel) { focTX = mx; focTY = my; focTW = w; }  // o disco de foco desliza até aqui (desenhado antes dos botões)
      const bool arrived = sel && std::abs(focX - mx) + std::abs(focY - my) < w * .45f;
      if (i == BtnPlay) {
        if (sel) gfx::rect(g, mx - w / 2 - 5, my - w / 2 - 5, w + 10, w + 10, ui::alpha(ui::A1, arrived ? 1.f : .5f), w / 2 + 5);
        gfx::rect(g, mx - w / 2, my - w / 2, w, w, ui::TEXT, w / 2);
      }
      Color c = i == BtnPlay ? ui::INK : arrived ? ui::INK : lit ? ui::A2 : dim ? ui::alpha(rgb(0xe4e4e7), .35f) : rgb(0xe4e4e7);
      if (i == BtnPrev || i == BtnNext || i == BtnShuffle) transportGlyph(g, i, mx, my, c);
      else if (i == BtnBack10 || i == BtnForward30) {  // sinal desenhado e número em texto: no árabe "-10" viraria "10-"
        const char* digits = i == BtnBack10 ? "10" : "30";
        float tw = gfx::textWidth(g, ui::F_SMALL, digits), left = mx - (signW + signGap + tw) / 2;
        gfx::rect(g, left, my - 1, signW, 2, c, 1);
        if (i == BtnForward30) gfx::rect(g, left + signW / 2 - 1, my - signW / 2, 2, signW, c, 1);
        gfx::text(g, ui::F_SMALL, digits, left + signW + signGap, my - g.fonts[ui::F_SMALL].size / 2 - 2, c);
      }
      else if (i == BtnPlay) atlasIcon(g, paused ? icons::PLAY : icons::PAUSE, mx, my, true, ui::INK);
      else if (i == BtnSound) atlasIcon(g, icons::SPEAKER_HIGH, mx, my, false, c);
      else if (i == BtnLike) glyph(g, rating == "LIKE" ? icons::THUMB_UP_FILL : icons::THUMB_UP, false, std::round(mx - 12), std::round(my - 12), c);
      else if (i == BtnDislike) glyph(g, rating == "DISLIKE" ? icons::THUMB_DOWN_FILL : icons::THUMB_DOWN, false, std::round(mx - 12), std::round(my - 12), c);
      else if (i == BtnRepeat) {
        atlasIcon(g, icons::REPEAT, mx, my, lit, c);
        if (repeat == musicqueue::ONE) { gfx::rect(g, mx + 4, my - 14, 14, 14, ui::A1, 7); gfx::text(g, ui::F_BADGE, "1", mx + 11, my - 14 + (14 - g.fonts[ui::F_BADGE].size) / 2 - 1, ui::TEXT, 1); }
      }
    };
    if (focus(ZoneButtons)) {  // disco branco que corre de botão em botão (o Play tem o próprio anel)
      if (!focSeen || focX < 0) { focX = focTX; focY = focTY; focW = focTW; }
      const float k = ui::ease(.32f);
      focX += (focTX - focX) * k; focY += (focTY - focY) * k; focW += (focTW - focW) * k;
      if (focSeen && nowSel != BtnPlay) gfx::rect(g, focX - focW / 2, focY - focW / 2, focW, focW, ui::TEXT, focW / 2);
      focSeen = true;
    } else focSeen = false;
    BtnSpot spots[BtnCount];
    if (nowSpots(L, ctrlStyle, rtl, spots)) {
      if (ctrlStyle == 1) {  // A: pastilla suave detrás de la segunda fila (saltos y volumen)
        const float y2 = spots[BtnBack10].y, x0 = std::min(spots[BtnBack10].x, spots[BtnSound].x) - 34, x1 = std::max(spots[BtnBack10].x, spots[BtnSound].x) + 34;
        gfx::rect(g, x0, y2 - 19, x1 - x0, 38, ui::alpha(ui::SURFACE2, .8f), 19);
      }
      for (int i = 0; i < BtnCount; i++) if (spots[i].on) drawButton(i, spots[i].x, spots[i].y, spots[i].w);
    } else
    for (int rowIndex = 0; rowIndex < (L.stacked ? 2 : 1); rowIndex++) {
      const int from = rowIndex ? firstRow : 0, to = rowIndex ? BtnCount : firstRow, n = to - from;
      float widths[BtnCount], total = 0, bigR = big, smallR = small;
      for (int tries = 0; tries < 12; tries++) {  // encolhe o play e os ícones até caber com folga
        total = 0;
        for (int i = from; i < to; i++) { widths[i] = i == BtnPlay ? bigR : (i == BtnBack10 || i == BtnForward30) ? seekW : smallR; total += widths[i]; }
        if (total + (n - 1) * 10 <= L.leftW) break;
        bigR *= 0.92f; smallR *= 0.92f;
      }
      float gap = n > 1 ? (L.leftW - total) / (n - 1) : 0, x = L.leftX, my = L.btnY + rowIndex * (big + 10);
      if (rowIndex && n > 1) { gap = std::min(gap, 36.f); x = L.leftX + (L.leftW - total - gap * (n - 1)) / 2; }  // a 2ª fileira fica centrada
      for (int i = from; i < to; i++) { drawButton(i, x + widths[i] / 2, my, widths[i]); x += widths[i] + gap; }
    }
  }

  }  // fim da coluna da capa

  // Direita: abas (A seguir, Letra, Relacionados), chave de reprodução automática, de onde veio a fila e o conteúdo
  {
    gfx::Shift rightIn(g, side * (1 - eR) * 60 * travel, 0, eR);  // a coluna da fila entra pela direita
    const float h = L.tabsH, edge = L.rightX + L.rightW;
    const K names[] = {K::Queue, K::Lyrics, K::MusicRelated};
    // as três abas têm de caber na coluna: se a fonte normal não couber (4:3, texto grande) usa a menor
    int tabFont = ui::F_KEY; float pad = 36, total = 0;
    for (int pass = 0; pass < 2; pass++) {
      total = 0; for (int i = 0; i < 3; i++) total += gfx::textWidth(g, tabFont, tr(names[i])) + pad + 8;
      if (total <= L.rightW || tabFont != ui::F_KEY) break;
      tabFont = ui::F_SMALL; pad = 24;
    }
    float x = rtl ? edge : L.rightX, tabXs[3], tabWs[3];
    for (int i = 0; i < 3; i++) {
      tabWs[i] = gfx::textWidth(g, tabFont, tr(names[i])) + pad; tabXs[i] = rtl ? x - tabWs[i] : x;
      x += rtl ? -(tabWs[i] + 8) : tabWs[i] + 8;
    }
    {  // a pílula corre até a aba escolhida e estica no caminho
      if (tabPX < 0) { tabPX = tabXs[tab]; tabPW = tabWs[tab]; }
      const float k = ui::ease(.28f); tabPX += (tabXs[tab] - tabPX) * k; tabPW += (tabWs[tab] - tabPW) * k;
      const float stretch = std::min(std::abs(tabXs[tab] - tabPX) * .25f, 24.f);
      const bool f = focus(ZoneTabs) && !autoFocus;
      gfx::rect(g, tabPX - (tabXs[tab] < tabPX ? stretch : 0), L.tabsY, tabPW + stretch, h, f ? ui::TEXT : ui::SURFACE2, h / 2);
    }
    for (int i = 0; i < 3; i++) {
      bool on = tab == i, f = focus(ZoneTabs) && !autoFocus && on && std::abs(tabPX - tabXs[i]) < 6;
      gfx::text(g, tabFont, tr(names[i]), tabXs[i] + tabWs[i] / 2, L.tabsY + (h - g.fonts[tabFont].size) / 2 - 2, f ? ui::INK : on ? ui::TEXT : ui::MUTED, 1);
    }
    // reprodução automática: chave com foco próprio (na fileira das abas ou, em 4:3 e texto grande, logo abaixo)
    {
      const char* label = tr(K::MusicAutoplay);
      float sw = 44, sh = 24, tw = gfx::textWidth(g, ui::F_DETAIL, label), width = tw + 12 + sw, ay = L.stacked ? L.autoY : L.tabsY;
      float bx = rtl ? L.rightX : edge - width, ah = L.stacked ? 30 : h;
      bool f = focus(ZoneTabs) && autoFocus, usable = localQueue;
      if (f) gfx::rect(g, bx - 10, ay, width + 20, ah, ui::TEXT, ah / 2);
      gfx::text(g, ui::F_DETAIL, label, bx, ay + (ah - g.fonts[ui::F_DETAIL].size) / 2 - 1, f ? ui::INK : ui::alpha(ui::MUTED, usable ? 1.f : .45f));
      float kx = bx + tw + 12, ky = ay + (ah - sh) / 2;
      gfx::rect(g, kx, ky, sw, sh, autoplay && usable ? ui::A1 : (f ? ui::alpha(ui::INK, 0.3f) : ui::SURFACE2), sh / 2);
      gfx::rect(g, autoplay && usable ? kx + sw - sh + 3 : kx + 3, ky + 3, sh - 6, sh - 6, ui::TEXT, (sh - 6) / 2);
    }
    gfx::Shift tabIn(g, side * tabDir * (1 - eTab) * 50 * travel, 0, eTab);  // o conteúdo novo entra do lado da aba
    if (moving) gfx::text(g, ui::F_DETAIL, gfx::ellipsize(g, ui::F_DETAIL, tr(K::MusicMovingTrack), L.rightW), rtl ? edge : L.rightX, L.queueTitleY, ui::A2, rtl ? 2 : 0);
    else if (tab == 0 && !queueTitle.empty())
      gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, queueTitle, L.rightW), rtl ? edge : L.rightX, L.queueTitleY, ui::MUTED, rtl ? 2 : 0);
    if (tab != 1) {
      const std::vector<NavItem>& list = tab == 2 ? related : queue;
      const NowRows R = nowRows(L, g, list);
      int& sel = tab == 2 ? relatedSel : queueSel; int& top = tab == 2 ? relatedTop : queueTop;
      if (list.empty()) gfx::text(g, ui::F_KEY, tr(tab == 2 ? (relatedLoaded ? K::MusicRelatedEmpty : K::Loading) : K::MusicQueueEmpty), rtl ? edge : L.rightX, L.listY + 8, ui::MUTED, rtl ? 2 : 0);
      if (rowsFor != (int)list.size() || rowsWidth != L.rightW || rowsRev != queueRev || rowsTab != tab) {
        rowTitle.assign(list.size(), ""); rowArtist.assign(list.size(), ""); rowsFor = (int)list.size(); rowsWidth = L.rightW; rowsRev = queueRev; rowsTab = tab;
      }
      top = musicqueue::windowTop(sel, top, R.rows, (int)list.size());
      float thumb = R.rowH - 14, textW = L.rightW - thumb - 28 - 70;
      if (focus(ZoneQueue) && sel >= top && sel < top + R.rows) {  // o realce da fila desliza entre as linhas
        const float target = L.listY + (sel - top) * R.rowH;
        if (selPY < 0) selPY = target;
        selPY += (target - selPY) * ui::ease(.35f);
        gfx::rect(g, L.rightX - 4, selPY - 3, L.rightW + 8, R.rowH - 2, moving ? ui::A1 : ui::TEXT, 14);
        gfx::rect(g, L.rightX, selPY, L.rightW, R.rowH - 8, ui::SURFACE2, 12);
      } else selPY = -1;
      const uint64_t rowsAt = std::max(enterAt, tabAt);
      for (int r = 0; r < R.rows && top + r < (int)list.size(); r++) {
        int i = top + r; const auto& item = list[(size_t)i];
        float ry = L.listY + r * R.rowH;
        const float er = prog(rowsAt, 90 + r * 35.f, 300);  // as linhas chegam uma a uma
        gfx::Shift rowIn(g, side * (1 - er) * 36 * travel, 0, er);
        bool current = tab == 0 && item.id == playing.id, on = focus(ZoneQueue) && i == sel;
        if (rowTitle[(size_t)i].empty()) {
          rowTitle[(size_t)i] = gfx::ellipsize(g, ui::F_KEY, item.title, textW);
          rowArtist[(size_t)i] = gfx::ellipsize(g, ui::F_CHAN, item.channel, textW);
        }
        if (current && !on) gfx::rect(g, L.rightX, ry, L.rightW, R.rowH - 8, ui::SURFACE, 12);
        const float tx = rtl ? edge - 7 - (thumb - 6) : L.rightX + 7;
        artwork(g, thumbs, worker, item.image.empty() ? item.id : item.image, frame, tx, ry + 3, thumb - 6, thumb - 6, true);
        if (current && vis && visEq) {  // la que suena: miniatura oscurecida con el ecualizador encima
          gfx::rect(g, tx, ry + 3, thumb - 6, thumb - 6, ui::alpha(rgb(0x000000), .55f), 6);
          musicfun::drawEq(g, *vis, tx + (thumb - 6) / 2 - 8, ry + 3 + (thumb - 6) / 2 - 9, 18, ui::A2, clock);
        }
        const float textX = rtl ? tx - 14 : L.rightX + thumb + 14, dy = ry + 4 + (ui::large ? 32 : 27);
        Color tc = current ? ui::A2 : ui::TEXT;
        gfx::text(g, ui::F_KEY, rowTitle[(size_t)i], textX, ry + 4, tc, rtl ? 2 : 0);
        gfx::text(g, ui::F_CHAN, rowArtist[(size_t)i], textX, dy, ui::MUTED, rtl ? 2 : 0);
        if (item.members != yt::Membership::None) memberLine(g, item.members, lang, rtl ? textX - textW : textX, dy + g.fonts[ui::F_CHAN].lineH, textW);
        if (item.duration > 0) gfx::text(g, ui::F_DETAIL, fmtTime(item.duration), rtl ? L.rightX + 12 : edge - 12, ry + (R.rowH - 8 - g.fonts[ui::F_DETAIL].size) / 2, ui::MUTED, rtl ? 0 : 2);
        if (requested && tab == 0) {  // modo fiesta: pastilla dorada con el nombre de quien la pidió
          auto who = requested->find(item.id);
          if (who != requested->end()) {
            const std::string name = gfx::ellipsize(g, ui::F_TINY, who->second, 90);
            const float pw = gfx::textWidth(g, ui::F_TINY, name) + 20, px = rtl ? L.rightX + 62 : edge - 62 - pw, py = ry + (R.rowH - 8) / 2 - 11;
            gfx::rect(g, px, py, pw, 22, rgb(0xffd23f), 11);
            gfx::text(g, ui::F_TINY, name, px + pw / 2, py + 4, rgb(0x18181b), 1);
          }
        }
      }
    } else {
      float ly = L.listY + 4, lh = ui::large ? 40 : 33;
      std::string sig = std::to_string(lyrics.size()) + "/" + std::to_string((int)L.rightW);
      if (lyricWrapSig != sig) { lyricWrapSig = sig; lyricWrap = lyrics.empty() ? std::vector<std::string>{} : gfx::wrap(g, ui::F_KEY, lyrics, L.rightW - 24, 400); }
      int visible = std::max(3, (int)((L.hintY - 12 - ly) / lh));
      if (focus(ZoneQueue)) {  // foco da letra: moldura no painel (rola com cima e baixo)
        gfx::rect(g, L.rightX - 6, L.listY - 6, L.rightW + 12, L.hintY - 8 - L.listY + 6, ui::TEXT, 14);
        gfx::rect(g, L.rightX - 3, L.listY - 3, L.rightW + 6, L.hintY - 8 - L.listY, ui::BG, 12);
      }
      const float tx = rtl ? edge - 12 : L.rightX + 12;
      if (lyricsFailed) gfx::text(g, ui::F_KEY, tr(K::MusicLyricsFailed), tx, ly, ui::A2, rtl ? 2 : 0);
      else if (lyricWrap.empty()) gfx::text(g, ui::F_KEY, noLyrics, tx, ly, ui::MUTED, rtl ? 2 : 0);
      for (size_t i = (size_t)lyricScroll; i < std::min(lyricWrap.size(), (size_t)lyricScroll + (size_t)visible); i++) { gfx::text(g, ui::F_KEY, lyricWrap[i], tx, ly, ui::TEXT, rtl ? 2 : 0); ly += lh; }
    }
  }
}
