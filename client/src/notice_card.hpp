#pragma once
// Aviso animado: una medalla entra rodando y, al rodar, desenrolla la cápsula con el texto; al irse se enrolla y cae.
// Se incluye desde progress_ui.hpp (usa sus formas). Todo sale del tiempo transcurrido: no guarda partículas ni estado.
// Con Animaciones reducidas aparece sin rodar ni partículas; desactivadas, sin movimiento.
namespace progui {
inline constexpr float LAND_MS = 360;  // igual que nsound::ROLL
enum Glyph { GL_STAR, GL_CHECK, GL_STAIRS, GL_SHIELD, GL_FLAME, GL_ASHES, GL_CHEST, GL_HEART, GL_FRIEND, GL_PLAY, GL_CUP, GL_DOWN, GL_SWAP, GL_DUEL, GL_SNOW, GL_PHONE, GL_WARN, GL_UP, GL_GG, GL_ACH, GL_FRAME, GL_PUMPKIN, GL_BALLOON, GL_INFO };
enum Burst { BU_NONE, BU_SPARK, BU_GOLD, BU_STAR, BU_CONFETTI, BU_RING, BU_SMOKE, BU_HEART, BU_FIRE, BU_CLASH, BU_SNOW };
struct Card {
    int glyph = GL_STAR, arg = 0, burst = BU_NONE; Color c = rgb(0xffb800), d = rgb(0xa15c00);
    string title, sub; int xp = 0, shownXp = 0;   // xp > 0: la primera línea es la cifra, que va contando
    int times = 0; float timesAge = 1e6f, burstAge = -1;  // premios seguidos: "x3"
    bool small = false, top = false;              // texto corto; arriba en el centro (reproductor y Configuración)
    uint32_t seed = 1;
    void (*ach)(gfx::Gfx&, int, float, float, float, Color, Color, double) = nullptr;
};
inline float backOut(float k, float o = 1.7f) { k = clamp01(k) - 1; return 1 + k * k * ((o + 1) * k + o); }
inline float span01(float v, float from, float len) { return clamp01((v - from) / len); }

// s: medio lado del dibujo; el: ms desde que la medalla llegó (grande = quieto).
inline void glyph(gfx::Gfx& g, const Card& k, float cx, float cy, float s, float el, float a, double t) {
    const Color w = ui::alpha(rgb(0xffffff), a), c = ui::alpha(k.c, a), d = ui::alpha(k.d, a);
    const float beat = 1 + .28f * std::max(0.f, std::sin(span01(el, 60, 620) * 12.566f)), rise = 1 - easeOut(span01(el, 0, 340)), th = s * .26f;
    auto line = [&](float x0, float y0, float x1, float y1, float th2, Color col) { gfx::strokeSegment(g, cx + x0 * s, cy + y0 * s, cx + x1 * s, cy + y1 * s, th2, col); };
    auto tick = [&](float x, float y, float q, float weight, Color col) {  // visto que se va dibujando
        const float u = span01(el, 20, 300), a1 = clamp01(u / .35f), b1 = clamp01((u - .35f) / .65f);
        if (a1 > 0) line(x - .62f * q, y + .04f * q, x - .62f * q + .42f * q * a1, y + .04f * q + .4f * q * a1, weight, col);
        if (b1 > 0) line(x - .2f * q, y + .44f * q, x - .2f * q + .84f * q * b1, y + .44f * q - .9f * q * b1, weight, col);
    };
    switch (k.glyph) {
    case GL_CHECK: tick(0, 0, 1, th, w); break;
    case GL_STAIRS: {
        for (int i = 0; i < 3; ++i) gfx::rect(g, cx + (-.9f + .6f * i) * s, cy + (.5f - .42f * i) * s, .62f * s, (.4f + .42f * i) * s, w, s * .08f);
        const float u = span01(el, 0, 420) * 3, f = u - std::floor(u), st = std::min(2.f, std::floor(u)), hop = u >= 3 ? 0.f : std::sin(f * 3.1416f) * .4f, x = u >= 3 ? 2.f : st - 1 + f;
        circle(g, cx + (-.59f + .6f * std::max(-.4f, x)) * s, cy + (.22f - .42f * x - hop) * s, s * .24f, ui::alpha(rgb(0xffd23f), a)); break;
    }
    case GL_SHIELD: shieldIcon(g, cx, cy, s * .95f, w, w); tick(0, -.12f, .62f, th * .7f, d); break;
    case GL_FLAME: flame(g, cx, cy, s * (1 + .12f * std::sin(span01(el, 0, 700) * 12.6f)), w, c, ui::reduced() ? 0 : t); break;
    case GL_ASHES: flame(g, cx, cy + s * .3f * span01(el, 120, 600), s * (1.1f - .5f * easeOut(span01(el, 120, 600))), ui::alpha(w, 1 - .45f * span01(el, 120, 600)), c, 0); break;
    case GL_CHEST: { const float sh = el < 390 ? std::sin(el / 390 * 18.85f) * s * .14f : 0, up = backOut(span01(el, 390, 260)); chestIcon(g, cx + sh, cy + s * .1f, s * .82f, rgb(0x7a3b06), rgb(0xffe08a), el < 390 ? 0 : up, a); break; }
    case GL_HEART: heart(g, cx, cy, s * .86f * beat, w); break;
    case GL_FRIEND: circle(g, cx, cy - s * .42f, s * .42f, w); gfx::rect(g, cx - s * .78f, cy + s * .12f, s * 1.56f, s * .74f, w, s * .36f); gfx::rect(g, cx - s * .78f, cy + s * .5f, s * 1.56f, s * .36f, w, s * .06f); break;
    case GL_PLAY: gfx::rect(g, cx - s, cy - s * .7f, 2 * s, 1.4f * s, w, s * .38f); gfx::triangle(g, cx - s * .26f * beat, cy - s * .36f * beat, cx - s * .26f * beat, cy + s * .36f * beat, cx + s * .42f * beat, cy, d); break;
    case GL_CUP: trophy(g, cx, cy + s * .1f, s * 1.05f * (1 + .1f * (beat - 1)), w, c); break;
    case GL_DOWN: line(0, -.8f - rise, 0, .6f - rise, th, w); line(-.55f, .12f - rise, 0, .7f - rise, th, w); line(.55f, .12f - rise, 0, .7f - rise, th, w); break;
    case GL_UP: line(0, .8f + rise, 0, -.6f + rise, th, w); line(-.55f, -.12f + rise, 0, -.7f + rise, th, w); line(.55f, -.12f + rise, 0, -.7f + rise, th, w); break;
    case GL_SWAP: {
        const Color w2 = ui::alpha(w, .65f);
        line(-.42f, .75f + rise, -.42f, -.6f + rise, th * .85f, w); line(-.8f, -.25f + rise, -.42f, -.65f + rise, th * .85f, w); line(-.04f, -.25f + rise, -.42f, -.65f + rise, th * .85f, w);
        line(.45f, -.75f - rise, .45f, .6f - rise, th * .85f, w2); line(.07f, .25f - rise, .45f, .65f - rise, th * .85f, w2); line(.83f, .25f - rise, .45f, .65f - rise, th * .85f, w2); break;
    }
    case GL_DUEL: {
        const float o = (1 - span01(el, 0, 200)) * 1.6f;  // chocan a los 200 ms, con el golpe
        for (int q = -1; q <= 1; q += 2) { const float x = q * o, y = -o; line(x + q * .75f, y - .75f, x - q * .55f, y + .55f, th * .85f, w); line(x - q * .72f, y + .18f, x - q * .18f, y + .72f, th * .85f, w); line(x - q * .55f, y + .55f, x - q * .78f, y + .78f, th * .85f, w); }
        break;
    }
    case GL_SNOW: { const float an = easeOut(span01(el, 0, 900)) * 3.1416f;
        for (int i = 0; i < 3; ++i) { const float q = an + i * 1.0472f, x = std::cos(q), y = std::sin(q); line(-x, -y, x, y, th * .62f, w);
            for (int e = -1; e <= 1; e += 2) for (int f = -1; f <= 1; f += 2) line(e * x * .62f, e * y * .62f, e * (x * .9f) - f * y * .26f, e * (y * .9f) + f * x * .26f, th * .5f, w); } break; }
    case GL_PHONE: gfx::rect(g, cx - s * .56f, cy - s, s * 1.12f, s * 2, w, s * .26f); tick(0, 0, .55f, th * .62f, d); break;
    case GL_WARN: { const float o = el < 300 ? std::sin(el / 300 * 18.85f) * .12f : 0; line(o, -.78f, o, .2f, th * 1.2f, w); circle(g, cx + o * s, cy + s * .74f, s * .19f, w); break; }
    case GL_INFO: circle(g, cx, cy - s * .68f, s * .19f, w); line(0, -.14f, 0, .78f, th * 1.1f, w); break;
    case GL_GG: gfx::text(g, ui::F_SMALL, "GG", cx, cy - g.fonts[ui::F_SMALL].lineH / 2, w, 1); break;
    case GL_ACH: if (k.ach) k.ach(g, k.arg, cx, cy, s * .92f, w, c, ui::reduced() ? 0 : t); else star(g, cx, cy, s, w); break;
    case GL_FRAME: frameRing(g, k.arg, cx, cy, s * .9f, t, a); circle(g, cx, cy, s * .9f, ui::alpha(ui::SURFACE2, a)); break;
    case GL_PUMPKIN: pumpkin(g, cx, cy + s * .1f, s, a); break;
    case GL_BALLOON: balloon(g, cx, cy - s * .3f, s * .7f, w); break;
    default: star(g, cx, cy, s * 1.1f, w); break;
    }
}

// Partículas: la posición de cada una sale de la semilla y de los ms transcurridos. Como mucho 50 rectángulos.
inline void burst(gfx::Gfx& g, int kind, float x, float y, Color c, uint32_t seed, float ms, float a = 1) {
    if (kind == BU_NONE || ms < 0 || ui::reduced()) return;
    const float s = ms / 1000; auto h = [&](int i, int n) { return hash01(seed * 31u + uint32_t(i) * 7919u + uint32_t(n) * 104729u); };
    auto fade = [&](float life) { const float u = s / life; return u >= 1 ? 0.f : a * (u > .6f ? (1 - u) / .4f : 1.f); };
    auto coast = [&](float drag) { return (1 - std::exp(-drag * s)) / drag; };  // avance con freno
    auto ring = [&](float r0, float life, float delay, Color col) { const float u = (s - delay) / life; if (u > 0 && u < 1) gfx::arc(g, x, y, r0 + 90 * (1 - (1 - u) * (1 - u)), 5 * (1 - u) + .5f, 1, ui::alpha(col, a * (1 - u)), ui::alpha(col, a * (1 - u))); };
    switch (kind) {
    case BU_SPARK: case BU_GOLD: {
        const bool gold = kind == BU_GOLD; const float life = gold ? 1.f : .6f, f = fade(life), m = coast(gold ? 1.4f : 3.f); if (f <= 0) break;
        for (int i = 0; i < (gold ? 24 : 16); ++i) { const float an = h(i, 1) * 6.2832f, sp = (gold ? 420 : 340) * (.4f + .6f * h(i, 2)), px = x + std::cos(an) * sp * m, py = y + std::sin(an) * sp * m + (gold ? 190 * s * s : 0);
            const Color col = !gold ? c : i % 3 == 0 ? rgb(0xfff3b8) : i % 3 == 1 ? rgb(0xffd23f) : rgb(0xffb800); if (gold) star(g, px, py, (5 + 7 * h(i, 3)) * (1 - .4f * s), ui::alpha(col, f)); else circle(g, px, py, 2 + 2.5f * h(i, 3), ui::alpha(col, f)); }
        break;
    }
    case BU_STAR: { const float f = fade(.9f), m = coast(3); for (int i = 0; i < 12 && f > 0; ++i) { const float an = i * .5236f + s * .5f; star(g, x + std::cos(an) * 290 * m, y + std::sin(an) * 290 * m, 11 * (1 - s * .5f), ui::alpha(i % 2 ? rgb(0xffffff) : c, f)); } ring(34, .5f, 0, c); break; }
    case BU_CONFETTI: {
        static const unsigned cc[5] = {0xc084fc, 0xffd23f, 0x22d3ee, 0x34d399, 0xff5a8a}; const float f = fade(1.5f), m = coast(1.2f);
        for (int i = 0; i < 44 && f > 0; ++i) { const float px = x + (h(i, 1) - .6f) * 640 * m, py = y - (60 + 620 * h(i, 2)) * m + 380 * s * s, sz = 5 + 4 * h(i, 3), flip = std::fabs(std::sin(s * (6 + 8 * h(i, 4)) + i)); gfx::rect(g, px - sz, py, sz * 2 * flip + 1, sz, ui::alpha(rgb(cc[i % 5]), f), 1.5f); }
        break;
    }
    case BU_RING: for (int i = 0; i < 3; ++i) ring(32, .9f, i * .16f, c); break;
    case BU_SMOKE: for (int i = 0; i < 9; ++i) { const float u = s - i * .07f; if (u > 0 && u < 1.5f) circle(g, x + (h(i, 1) - .5f) * 16 + (h(i, 2) - .5f) * 26 * u, y - 14 - (60 + 50 * h(i, 3)) * u, 8 + 9 * h(i, 4) + 16 * u, ui::alpha(rgb(0x9a9aa6), a * .3f * (1 - u / 1.5f)), 5); } break;
    case BU_HEART: case BU_FIRE: { const bool fire = kind == BU_FIRE; static const unsigned fc[3] = {0xff7a1a, 0xffd23f, 0xff4d2e};
        for (int i = 0; i < (fire ? 16 : 9); ++i) { const float life = 1.3f + .5f * h(i, 1), u = s - i * .05f; if (u <= 0 || u >= life) continue;
            const float px = x + (h(i, 2) - .5f) * (fire ? 260 : 90) + std::sin(u * 3 + i) * (20 + 18 * h(i, 3)), py = y - 24 - ((fire ? 260 : 130) + 150 * h(i, 4)) * u, r = 7 + 8 * h(i, 5), q = a * std::min(1.f, (1 - u / life) / .4f);
            if (fire) flame(g, px, py, r, ui::alpha(rgb(fc[i % 3]), q), ui::alpha(rgb(0xffe9a8), q * .7f), u); else heart(g, px, py, r * .9f, ui::alpha(c, q)); } break; }
    case BU_CLASH: { const float f = fade(.45f), m = coast(3); for (int i = 0; i < 26 && f > 0; ++i) { const float an = h(i, 1) * 6.2832f, sp = 620 * (.4f + .6f * h(i, 2)), ca = std::cos(an), sa = std::sin(an), r0 = sp * m, r1 = r0 + 26 * (1 - s / .45f); segment(g, x + ca * r0, y + sa * r0, x + ca * r1, y + sa * r1, 2 + 2 * h(i, 3), ui::alpha(i % 2 ? rgb(0xffffff) : rgb(0xffd23f), f)); } ring(28, .35f, 0, rgb(0xffffff)); break; }
    case BU_SNOW: for (int i = 0; i < 48; ++i) { const float py = -20 - 300 * h(i, 1) + (170 + 130 * h(i, 2)) * s; if (py > -10 && py < ui::H + 10) circle(g, h(i, 3) * ui::W + std::sin(s * 2 + i) * 16, py, 2 + 3.5f * h(i, 4), ui::alpha(rgb(0xffffff), a * .85f * clamp01((4.2f - s) / .6f)), 1.5f); } break;
    default: break;
    }
}

inline float cardHeight(gfx::Gfx& g, const Card& k) { return k.small ? g.fonts[ui::F_BODY].lineH + 30 : g.fonts[ui::F_BODY].lineH + g.fonts[ui::F_SMALL].lineH + 34; }
// bottom: borde de abajo de la cápsula (o el de arriba si card.top). el: ms desde que salió; hold: cuánto dura.
inline void drawCard(gfx::Gfx& g, const Card& k, float el, float hold, float edge, double t) {
    const bool off = ui::fxOff(), calm = ui::reduced(), rolls = !calm && !k.small; if (el < 0 || el > hold) return;
    const int F = ui::F_BODY, f = ui::F_SMALL; const float left = hold - el, h = cardHeight(g, k), r = h / 2 - 7;
    const string head = k.xp > 0 ? "+" + std::to_string(k.shownXp) + " " + k.title : k.title, widest = k.xp > 0 ? "+" + std::to_string(k.xp) + " " + k.title : k.title;
    const float tw = std::max(gfx::textWidth(g, F, widest), k.sub.empty() ? 0.f : gfx::textWidth(g, f, k.sub)), w = std::min(ui::W - 88, h + 10 + tw + (k.small ? 26 : 34));
    const float right = k.top ? (ui::W + w) / 2 : ui::W - 44, y0 = k.top ? edge : edge - h;
    float a = 1, open = 1, shift = 0, drop = 0, land = el;  // open: cápsula desenrollada; shift: la medalla viene de fuera
    if (rolls) {
        land = el - LAND_MS; open = easeOut(span01(el, 110, 250)); shift = (1 - span01(el, 0, 120)) * (h + 90);
        open *= 1 - easeOut(span01(260 - left, 0, 170)) ; const float q = span01(140 - left, 0, 140); drop = q * q * 190; a = std::min(1.f, left / 40);
    } else if (!off) { land = el - 120; a = std::min(easeOut(el / 240), clamp01(left / 220)); drop = (1 - a) * (k.top ? -34 : 34); }
    if (a <= .01f) return;
    const float cw = h + (w - h) * open, x = right - cw + shift, y = y0 + drop, mx = x + h / 2, my = y + h / 2;
    const float bAge = k.burstAge >= 0 ? k.burstAge : land; if (!off) burst(g, k.burst, right - w + h / 2, y0 + h / 2, k.c, k.seed, bAge);
    gfx::shadow(g, x, y + 7, cw, h, h / 2, 24, .5f * a);
    gfx::rect(g, x - 1.5f, y - 1.5f, cw + 3, h + 3, ui::alpha(ui::mix(ui::SURFACE, k.c, .42f), a), h / 2 + 1.5f);
    gfx::hgrad(g, x, y, cw, h, ui::alpha(ui::mix(ui::SURFACE, k.c, .26f), a), ui::alpha(ui::SURFACE, a), h / 2);
    // Medalla: canto con muescas que giran al rodar, cara de color y aro con el tiempo que queda.
    const float hit = rolls && land > 0 && land < 300 ? std::sin(land / 300 * 9.42f) * (1 - land / 300) * .12f : 0, pop = k.timesAge < 260 ? std::sin(k.timesAge / 260 * 3.1416f) * .16f : 0, R = r * (1 + hit + pop);
    if (!calm) { const float gl = rolls ? (land < 0 ? 0.f : .34f + .5f * (1 - clamp01(land / 900))) : .2f; circle(g, mx, my, R + 16, ui::alpha(k.c, gl * .45f * a), 20); }
    circle(g, mx, my, R, ui::alpha(k.d, a));
    if (rolls && (land < 60 || left < 270)) { const float an = (x - (right - w)) / r; for (int i = 0; i < 10; ++i) circle(g, mx + std::cos(an + i * .6283f) * R * .92f, my + std::sin(an + i * .6283f) * R * .92f, 2.2f, ui::alpha(ui::mix(k.d, rgb(0xffffff), .5f), a)); }
    gfx::vgrad(g, mx - R * .84f, my - R * .84f, R * 1.68f, R * 1.68f, ui::alpha(ui::mix(k.c, rgb(0xffffff), .16f), a), ui::alpha(ui::mix(k.c, k.d, .22f), a), R * .84f);
    if (!k.small) gfx::arc(g, mx, my, R + 3.5f, 2.5f, std::max(.004f, left / hold), ui::alpha(k.c, a), ui::alpha(k.c, a));
    { const float gs = r * .5f * (rolls ? std::max(.0f, backOut(span01(land, -110, 260))) : 1.f) * (1 + pop); if (gs > 1) glyph(g, k, mx, my, gs, off || calm ? 1e5f : std::max(0.f, land), a, t); }
    const float ta = rolls ? clamp01(std::min(span01(el, 300, 220), span01(left, 250, 110))) : 1.f; if (ta <= .01f) return;
    const float dx = rolls ? -(1 - easeOut(span01(el, 290, 320))) * 24 : 0, tx = x + h + 10 + dx, room = w - h - (k.small ? 24 : 30), bH = g.fonts[F].lineH;
    if (k.sub.empty()) { gfx::text(g, F, gfx::ellipsize(g, F, head, room), tx, my - bH / 2, ui::alpha(ui::TEXT, ta * a)); return; }
    gfx::text(g, F, gfx::ellipsize(g, F, head, room), tx, y + 15, ui::alpha(k.xp > 0 ? rgb(0xffd23f) : ui::TEXT, ta * a));
    gfx::text(g, f, gfx::ellipsize(g, f, k.sub, room), tx, y + 19 + bH, ui::alpha(ui::mix(k.c, rgb(0xffffff), .5f), ta * a));
    if (k.times > 1) {  // premios seguidos
        const string m = "\xC3\x97" + std::to_string(k.times); const float u = calm ? 1 : backOut(k.timesAge / 280, 2.6f), mw = gfx::textWidth(g, f, m) + 24, mh = g.fonts[f].lineH + 8, cx = right - 30 - mw / 2, cy = y - 2;
        gfx::rect(g, cx - mw / 2 * u, cy - mh / 2 * u, mw * u, mh * u, ui::alpha(rgb(0xffd23f), ta * a), mh / 2 * u);
        if (u > .7f) gfx::text(g, f, m, cx, cy - g.fonts[f].lineH / 2, ui::alpha(rgb(0x241700), ta * a), 1);
    }
}

// Subida de nivel: banda a todo lo ancho. El aro se llena, el número cambia con el golpe (BOOM) y saltan los rayos.
inline void drawLevelScene(gfx::Gfx& g, int from, int to, const string& title, const string& sub, Color c, Color d, float el, float hold, uint32_t seed, double t) {
    const bool calm = ui::reduced(), off = ui::fxOff(); const float hitAt = calm ? 0 : 780, left = hold - el; if (el < 0 || left <= 0) return; (void)t;
    const float a = off ? 1 : std::min(clamp01(el / 200), clamp01(left / 260)), open = calm ? 1 : easeOut(el / 420), age = el - hitAt;
    const int big = gfx::textWidth(g, ui::F_HERO, title) < ui::W - 420 ? ui::F_HERO : gfx::textWidth(g, ui::F_BIG, title) < ui::W - 380 ? ui::F_BIG : ui::F_H2;
    const float bH = g.fonts[big].lineH, sH = g.fonts[ui::F_BODY].lineH, R = 84, cy = ui::H * .5f, band = 280 * open;
    const float tw = std::min(ui::W - 2 * R - 130, std::max(gfx::textWidth(g, big, title), gfx::textWidth(g, ui::F_BODY, sub))), x0 = (ui::W - (2 * R + 44 + tw)) / 2, mx = x0 + R, tx = x0 + 2 * R + 44;
    gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, .5f * a});
    gfx::rect(g, -4, cy - band / 2, ui::W + 8, band, ui::alpha(rgb(0x0d0d12), .94f * a));
    for (int q = -1; q <= 1; q += 2) { const float sl = calm ? 0 : (1 - easeOut(el / 640)) * ui::W * q, yy = cy + q * band / 2 - 1.5f; gfx::hgrad(g, sl, yy, ui::W / 2, 3, ui::alpha(d, 0), ui::alpha(c, a)); gfx::hgrad(g, sl + ui::W / 2, yy, ui::W / 2, 3, ui::alpha(c, a), ui::alpha(d, 0)); }
    float sc = 1; if (!calm) sc = el < 420 ? .9f * easeOut(el / 420) : age < 0 ? .9f - .08f * span01(el, 420, 360) : 1 + .24f * std::exp(-age / 110) * std::cos(age / 60);
    const float r = R * sc;
    if (!calm && age > 0) {  // rayos
        const float out = easeOut(age / 420), ra = a * .3f * (1 - .55f * clamp01(age / 2600)), an0 = age * .0005f;
        for (int i = 0; i < 12; ++i) { const float an = an0 + i * .5236f, q = .07f, l = R + 92 * out; gfx::triangle(g, mx, cy, mx + std::cos(an - q) * l, cy + std::sin(an - q) * l, mx + std::cos(an + q) * l, cy + std::sin(an + q) * l, ui::alpha(i % 2 ? c : d, ra)); }
        if (age < 260) gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, ui::alpha(rgb(0xffffff), .16f * (1 - age / 260)));
        circle(g, mx, cy, r + 26, ui::alpha(c, .3f * a * std::max(.35f, 1 - age / 1400)), 30);
    }
    circle(g, mx, cy, r, ui::alpha(d, a)); circle(g, mx, cy, r * .84f, ui::alpha(rgb(0x101018), a));
    gfx::arc(g, mx, cy, r * .92f, r * .15f, calm ? 1 : std::max(.004f, clamp01(el / hitAt) * clamp01(el / hitAt)), ui::alpha(c, a), ui::alpha(c, a));
    const float nH = g.fonts[ui::F_BIG].lineH, n = calm ? 1 : span01(el, hitAt - 80, 220);
    if (sc > .5f) { if (n < 1) gfx::text(g, ui::F_BIG, std::to_string(from), mx, cy - nH / 2 - 46 * n, ui::alpha(ui::TEXT, a * (1 - n)), 1); if (n > 0) gfx::text(g, ui::F_BIG, std::to_string(to), mx, cy - nH / 2 + 46 * (1 - backOut(n)), ui::alpha(ui::TEXT, a * n), 1); }
    for (int i = 0; i < 2; ++i) { const float u = calm ? 1 : easeOut(span01(age, -80 + i * 130, 460)); if (u <= 0) continue; const float y = i ? cy + 8 : cy - bH, xx = tx - (1 - u) * 40;
        if (i) gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, sub, tw), xx, y, ui::alpha(c, a * u)); else gfx::text(g, big, gfx::ellipsize(g, big, title, tw), xx, y, ui::alpha(ui::TEXT, a * u)); }
    (void)sH;
    if (age > 0) { burst(g, BU_CONFETTI, mx + 60, cy, c, seed, age, a); burst(g, BU_STAR, mx, cy, c, seed + 1, age, a); burst(g, BU_CONFETTI, ui::W - 160, cy + 40, c, seed + 2, age, a); }
}
}  // namespace progui
