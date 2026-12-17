#pragma once
// Salvapantallas: depois de alguns minutos sem tocar no controle, a tela vira um quadro tranquilo (relógio, nível de
// Progreso e um fundo animado). Os estilos são objetos de Progreso → Objetos e vão sendo liberados com o nível.
// Com um vídeo em pausa o quadro é outro: a imagem escurece e ficam o título, o progresso e a hora.
// Tudo se move devagar e muda de lugar para não marcar a TV. Incluído depois de progress_ui.hpp.
#include <cmath>
#include <ctime>
#include <algorithm>
#include <functional>
#include <vector>
#include <string>
#include "progress_ui.hpp"

namespace saver {

enum Style { ST_AMBIENT, ST_CLOCK, ST_STARS, ST_AURORA, ST_RETRO, ST_GALAXY, ST_FIREWORKS, ST_ULTRA, ST_COUNT };
static_assert(ST_COUNT == prog::SAVER_STYLES, "estilos do salvapantallas e objetos de Progreso");

// 8.1.4: os objetos depois do 8 são os mesmos quadros com a matiz girada (prog::SaverInfo::hue). As cores fixas dos
// desenhos passam por este rgb(); cinzas e brancos ficam iguais, e a cor do app (ui::A1/A2) não muda.
inline int hueDeg = 0;
inline Color rgb(unsigned hex, float a = 1) {
    Color c = ::rgb(hex, a);
    if (!hueDeg) return c;
    const float mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b)), d = mx - mn;
    if (d < 0.02f) return c;
    float h = mx == c.r ? std::fmod((c.g - c.b) / d, 6.f) : mx == c.g ? (c.b - c.r) / d + 2 : (c.r - c.g) / d + 4;
    h = std::fmod(h * 60.f + float(hueDeg) + 720.f, 360.f) / 60.f;
    const float x = d * (1 - std::abs(std::fmod(h, 2.f) - 1));
    float r = 0, g = 0, b = 0;
    switch (int(h) % 6) { case 0: r = d; g = x; break; case 1: r = x; g = d; break; case 2: g = d; b = x; break;
                          case 3: g = x; b = d; break; case 4: r = x; b = d; break; default: r = d; b = x; }
    return {r + mn, g + mn, b + mn, a};
}

// Minutos sem tocar no controle (Configurações → Salvapantallas): 0 = desligado.
inline constexpr int DELAYS[] = {0, 2, 5, 10, 15};
inline constexpr int DELAY_COUNT = 5;

struct Info {
    int style = ST_AMBIENT;
    bool h12 = false;  // reloj de 12 horas (AM/PM)
    i18n::Lang lang = i18n::Lang::EN;
    int level = 1; std::string rank; uint32_t rankC1 = 0xff0f3c, rankC2 = 0xff5a52;
    int xpIn = 0, xpNeed = 1, streak = 0;
    // Vídeo em pausa (paused = true): título, canal e tempos.
    bool paused = false; std::string title, channel; double pos = 0, dur = 0;
    // "Seguir viendo" no estilo Ambiente (vazio = não mostra).
    std::string lastTitle, lastChannel; const gfx::Tex* lastThumb = nullptr;
    int thumbCount = 0;
    std::function<const gfx::Tex*(int)> thumb;  // miniatura i da Home (pode ser nula enquanto carrega)
    std::function<float(float, float, float)> brand;  // logotipo em (x, y) com alfa; devolve a largura
    std::string hintA, hintRest;  // "Pulsa" / "o cualquier botón para volver"
    std::string hintPlay, hintShort;  // Cosmos Ultra: "Mueve con el stick · LT/RT: fuegos" / "para volver"
};

using progui::circle;
using progui::hash01;

// Animação que cresce com o nível do jogador: 0 (níveis 1-9) a 5 (80+). Cada degrau soma movimento e brilho a
// todos os estilos (mais estrelas, faíscas subindo, relógio que respira, explosão a cada minuto...).
inline constexpr int TIER_COUNT = 6;
inline constexpr int TIER_LEVEL[TIER_COUNT] = {1, 10, 25, 40, 60, 80};
inline int tierOf(int level) { int t = 0; while (t + 1 < TIER_COUNT && level >= TIER_LEVEL[t + 1]) ++t; return t; }
inline int tier = 0;  // do quadro atual (draw)

// ---------- Textos de data ----------
inline std::string dateLine(i18n::Lang l, const std::tm& tm) {
    static const char* wdEn[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* wdPt[] = {"Domingo", "Segunda-feira", "Terça-feira", "Quarta-feira", "Quinta-feira", "Sexta-feira", "Sábado"};
    static const char* wdEs[] = {"Domingo", "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado"};
    static const char* wdAr[] = {"الأحد", "الاثنين", "الثلاثاء", "الأربعاء", "الخميس", "الجمعة", "السبت"};
    static const char* moEn[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    static const char* moPt[] = {"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"};
    static const char* moEs[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
    static const char* moAr[] = {"يناير", "فبراير", "مارس", "أبريل", "مايو", "يونيو", "يوليو", "أغسطس", "سبتمبر", "أكتوبر", "نوفمبر", "ديسمبر"};
    const int wd = std::clamp(tm.tm_wday, 0, 6), mo = std::clamp(tm.tm_mon, 0, 11), d = tm.tm_mday;
    const std::string day = std::to_string(d);
    if (l == i18n::Lang::PT) return std::string(wdPt[wd]) + ", " + day + " de " + moPt[mo];
    if (l == i18n::Lang::ES) return std::string(wdEs[wd]) + ", " + day + " de " + moEs[mo];
    if (l == i18n::Lang::AR) return std::string(wdAr[wd]) + "، " + day + " " + moAr[mo];
    return std::string(wdEn[wd]) + ", " + moEn[mo] + " " + day;
}
inline std::tm localNow() {
    std::time_t t = std::time(nullptr);
    std::tm out{};
    if (std::tm* lt = std::localtime(&t)) out = *lt;
    return out;
}
// Formato da hora (Configurações → Formato de hora): 24 h "14:05" ou 12 h "2:05" com AM/PM ao lado.
inline bool clock12 = false;
inline std::string hhmm(const std::tm& tm) {
    char b[8];
    if (clock12) std::snprintf(b, sizeof b, "%d:%02d", tm.tm_hour % 12 == 0 ? 12 : tm.tm_hour % 12, tm.tm_min);
    else std::snprintf(b, sizeof b, "%02d:%02d", tm.tm_hour, tm.tm_min);
    return b;
}
inline std::string ampm(const std::tm& tm) { return clock12 ? (tm.tm_hour < 12 ? "AM" : "PM") : ""; }
inline std::string clockText(double s) {
    if (s < 0) s = 0;
    const int t = int(s), h = t / 3600, m = (t / 60) % 60, sec = t % 60; char b[24];
    if (h) std::snprintf(b, sizeof b, "%d:%02d:%02d", h, m, sec); else std::snprintf(b, sizeof b, "%d:%02d", m, sec);
    return b;
}

// ---------- Relógio grande em segmentos (nítido em qualquer tamanho, sem fonte gigante no atlas) ----------
inline float charWidth(char c, float h) { return c == ':' ? h * 0.22f : c == '1' ? std::max(3.f, h * 0.085f) + h * 0.12f : h * 0.52f; }
inline float digitsWidth(const std::string& s, float h) {
    float w = 0; const float gap = h * 0.16f;
    for (char c : s) w += charWidth(c, h) + gap;
    return s.empty() ? 0 : w - gap;
}
// Desenha "21:47" com topo em y. blink: os dois pontos (0..1). Devolve a largura.
inline float digits(gfx::Gfx& g, const std::string& s, float x, float y, float h, Color c, float blink = 1, Color glow = {0, 0, 0, 0}) {
    static const unsigned char seg[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};  // a b c d e f g
    const float dw = h * 0.52f, gap = h * 0.16f, th = std::max(3.f, h * 0.085f), hh = h / 2;
    float pen = x;
    auto bar = [&](float bx, float by, float bw, float bh) {
        if (glow.a > 0) gfx::rect(g, bx - th, by - th, bw + 2 * th, bh + 2 * th, glow, th * 1.5f, th * 1.6f);
        gfx::rect(g, bx, by, bw, bh, c, th / 2);
    };
    for (char ch : s) {
        if (ch == ':') {
            const float cw = h * 0.22f, r = th * 0.62f;
            const Color cc = ui::alpha(c, 0.25f + 0.75f * blink);
            circle(g, pen + cw / 2, y + h * 0.32f, r, cc); circle(g, pen + cw / 2, y + h * 0.70f, r, cc);
            pen += cw + gap; continue;
        }
        if (ch < '0' || ch > '9') { pen += dw + gap; continue; }
        if (ch == '1') {
            const float w1 = charWidth('1', h), in = th * 0.55f;
            bar(pen + w1 - th, y + in, th, hh - 2 * in + th / 2);
            bar(pen + w1 - th, y + hh + in - th / 2, th, hh - 2 * in + th / 2);
            pen += w1 + gap; continue;
        }
        const unsigned m = seg[ch - '0'];
        const float in = th * 0.55f;  // folga nas juntas: cada barra é uma peça separada
        if (m & 0x01) bar(pen + in, y, dw - 2 * in, th);                       // a
        if (m & 0x02) bar(pen + dw - th, y + in, th, hh - 2 * in + th / 2);     // b
        if (m & 0x04) bar(pen + dw - th, y + hh + in - th / 2, th, hh - 2 * in + th / 2);  // c
        if (m & 0x08) bar(pen + in, y + h - th, dw - 2 * in, th);              // d
        if (m & 0x10) bar(pen, y + hh + in - th / 2, th, hh - 2 * in + th / 2);  // e
        if (m & 0x20) bar(pen, y + in, th, hh - 2 * in + th / 2);              // f
        if (m & 0x40) bar(pen + in, y + hh - th / 2, dw - 2 * in, th);         // g
        pen += dw + gap;
    }
    return pen - x - gap;
}

// Deriva lenta para nada ficar parado no mesmo pixel (uma volta a cada poucos minutos).
inline void drift(double t, float rx, float ry, float& dx, float& dy) {
    dx = rx * float(std::sin(t * 0.021) * 0.6 + std::sin(t * 0.0137 + 1.3) * 0.4);
    dy = ry * float(std::sin(t * 0.017 + 0.7) * 0.6 + std::sin(t * 0.0093 + 2.1) * 0.4);
}

// ---------- Cartões ----------
inline void levelCard(gfx::Gfx& g, const Info& in, float x, float y, float a) {
    if (in.level <= 0) return;  // sem sessão: sem nível
    const float bH = g.fonts[ui::F_BODY].lineH, sH = g.fonts[ui::F_SMALL].lineH;
    const std::string lv = std::to_string(in.level), next = std::to_string(in.xpIn) + " / " + std::to_string(in.xpNeed) + " EXP";
    const float textW = std::max({gfx::textWidth(g, ui::F_BODY, in.rank) + 90, gfx::textWidth(g, ui::F_SMALL, next), 240.f});
    const float streakW = in.streak > 0 ? 70 : 0, w = 28 + 64 + 18 + textW + streakW + 24, h = 96;
    gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x14141a), 0.82f * a), 20);
    gfx::rect(g, x, y, w, 1.5f, ui::alpha(rgb(0xffffff), 0.06f * a), 1);
    const float cx = x + 28 + 32, cy = y + h / 2, frac = std::clamp(float(in.xpIn) / float(std::max(1, in.xpNeed)), 0.f, 1.f);
    gfx::arc(g, cx, cy, 28, 6, 1, ui::alpha(rgb(0x2a2a31), a), ui::alpha(rgb(0x2a2a31), a));
    gfx::arc(g, cx, cy, 28, 6, std::max(0.02f, frac), ui::alpha(rgb(in.rankC2), a), ui::alpha(rgb(in.rankC1), a));
    gfx::text(g, ui::F_BIG, lv, cx, cy - g.fonts[ui::F_BIG].lineH / 2, ui::alpha(ui::TEXT, a), 1);
    const float tx = x + 28 + 64 + 18, ty = y + (h - bH - 12 - 6 - sH - 4) / 2;
    const float lw = gfx::text(g, ui::F_BODY, std::string(i18n::get(in.lang, K::ProgLevel)) + " " + lv, tx, ty, ui::alpha(ui::TEXT, a));
    gfx::text(g, ui::F_BODY, in.rank, tx + lw + 12, ty, ui::alpha(rgb(in.rankC2), a));
    const float by = ty + bH + 8;
    gfx::rect(g, tx, by, textW, 6, ui::alpha(rgb(0x2a2a31), a), 3);
    gfx::hgrad(g, tx, by, std::max(6.f, textW * frac), 6, ui::alpha(rgb(in.rankC1), a), ui::alpha(rgb(in.rankC2), a), 3);
    const float nw = gfx::text(g, ui::F_SMALL, next, tx, by + 12, ui::alpha(ui::MUTED, a));
    // ★★★☆☆: quanto da animação o nível já liberou
    for (int k = 0; k < TIER_COUNT - 1; ++k)
        progui::star(g, tx + nw + 22 + k * 17, by + 12 + sH / 2, 6.5f, ui::alpha(k < tier ? rgb(0xffd23f) : rgb(0x3a3a42), a));
    if (in.streak > 0) {
        const float sx = x + w - 24 - streakW;
        gfx::rect(g, sx, y + 22, 1, h - 44, ui::alpha(rgb(0x3a3a42), a));
        progui::flame(g, sx + 26, cy, 9, ui::alpha(rgb(0xff7a00), a), ui::alpha(rgb(0xffd23f), a), 0);
        gfx::text(g, ui::F_BODY, std::to_string(in.streak), sx + 40, cy - bH / 2, ui::alpha(ui::TEXT, a));
    }
}

inline void hint(gfx::Gfx& g, const Info& in, double t, float a) {
    if (in.hintA.empty()) return;
    const float k = a * (0.45f + 0.25f * float(std::sin(t * 1.4)));
    const float sH = g.fonts[ui::F_SMALL].lineH, y = ui::H - 46;
    const std::string pre = in.hintA, post = in.hintRest;
    const float w1 = gfx::textWidth(g, ui::F_SMALL, pre), w2 = gfx::textWidth(g, ui::F_SMALL, post), w = w1 + 10 + 26 + 10 + w2;
    float x = ui::W / 2 - w / 2;
    gfx::text(g, ui::F_SMALL, pre, x, y, ui::alpha(ui::TEXT, k)); x += w1 + 10;
    circle(g, x + 13, y + sH / 2, 13, ui::alpha(rgb(0x2fa84f), k));
    gfx::text(g, ui::F_TINY, "A", x + 13, y + sH / 2 - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(rgb(0xffffff), k), 1); x += 26 + 10;
    gfx::text(g, ui::F_SMALL, post, x, y, ui::alpha(ui::TEXT, k));
}

// Relógio + data num lugar; devolve a altura usada.
inline float clockBlock(gfx::Gfx& g, const Info& in, double t, float x, float y, float h, Color c, float a, int align = 0, Color glow = {0, 0, 0, 0}) {
    const std::tm tm = localNow();
    const std::string s = hhmm(tm), d = dateLine(in.lang, tm);
    const std::string ap = ampm(tm);
    const float apW = ap.empty() ? 0 : gfx::textWidth(g, ui::F_BIG, ap) + h * 0.14f;
    const float w = digitsWidth(s, h), blink = 0.5f + 0.5f * float(std::cos(t * 3.14159));
    const float dx = align == 1 ? x - (w + apW) / 2 : x;
    float gk = 1;
    if (tier >= 3) gk *= 0.75f + 0.5f * float(0.5 + 0.5 * std::sin(t * 1.3));
    if (tier >= 4 && tm.tm_sec < 2) {  // virada do minuto
        const float k = 1 - (tm.tm_sec + float(std::fmod(t, 1.0))) / 2.f;
        gk += 2.5f * std::max(0.f, k);
        for (int i = 0; i < 16; ++i) {
            const float ang = i * 0.3927f, r = 40 + (1 - k) * 260;
            circle(g, dx + w / 2 + std::cos(ang) * r, y + h / 2 + std::sin(ang) * r * 0.6f, 3, progui::hue(i / 16.f, a * std::max(0.f, k)));
        }
    }
    Color gl = glow;
    if (tier >= 5) { gl = progui::hue(float(t) * 0.05f, glow.a * 1.4f); if (gl.a <= 0) gl.a = 0.2f; }
    digits(g, s, dx, y, h, ui::alpha(c, a), blink, ui::alpha(gl, std::min(1.f, gl.a * gk) * a));
    if (!ap.empty()) gfx::text(g, ui::F_BIG, ap, dx + w + h * 0.14f, y + h - g.fonts[ui::F_BIG].lineH + 4, ui::alpha(c, 0.85f * a));
    gfx::text(g, ui::F_H2, d, align == 1 ? x : x + 2, y + h + 20, ui::alpha(rgb(0xd4d4dc), a), align);
    return h + 20 + g.fonts[ui::F_H2].lineH;
}

// ---------- Fundos ----------
inline void bgAmbient(gfx::Gfx& g, const Info& in, double t, float a) {
    gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x050508), a));
    const float tw = 300, th = 169, gap = 22, sx = tw + gap, sy = th + gap;
    const float ox = std::fmod(float(t) * 7.f, sx * 64), oy = std::fmod(float(t) * 4.f, sy * 64);  // ~7 px/s
    const int c0 = int(std::floor(ox / sx)), r0 = int(std::floor(oy / sy));
    for (int r = -1; r * sy - std::fmod(oy, sy) < ui::H + sy; ++r)
        for (int c = -1; c * sx - std::fmod(ox, sx) < ui::W + sx; ++c) {
            const float x = c * sx - std::fmod(ox, sx) + (((r + r0) & 1) ? sx / 2 : 0), y = r * sy - std::fmod(oy, sy);
            const int idx = std::abs((r + r0) * 7 + (c + c0) * 3);
            const float pulse = 0.5f + 0.5f * float(std::sin(t * 0.5 + idx * 1.7));
            const float k = a * (0.30f + 0.22f * pulse);
            const gfx::Tex* tex = in.thumbCount > 0 && in.thumb ? in.thumb(idx % in.thumbCount) : nullptr;
            if (tex) gfx::image(g, *tex, x, y, tw, th, 14, {1, 1, 1, k});
            else gfx::hgrad(g, x, y, tw, th, progui::hue(0.02f * idx + 0.9f, k * 0.6f), progui::hue(0.02f * idx + 0.05f, k * 0.6f), 14);
        }
    if (tier >= 2) {
        const float sx = float(std::fmod(t * (90 + 20 * tier), double(ui::W + 900))) - 450;
        gfx::hgrad(g, sx - 200, 0, 200, ui::H, ui::alpha(rgb(0xffffff), 0), ui::alpha(rgb(0xffffff), 0.05f * a));
        gfx::hgrad(g, sx, 0, 200, ui::H, ui::alpha(rgb(0xffffff), 0.05f * a), ui::alpha(rgb(0xffffff), 0));
    }
    // véu: mais escuro à esquerda, onde ficam o relógio e o nível
    gfx::hgrad(g, 0, 0, ui::W * 0.7f, ui::H, ui::alpha(rgb(0x050508), 0.92f * a), ui::alpha(rgb(0x050508), 0.55f * a));
    gfx::hgrad(g, ui::W * 0.7f, 0, ui::W * 0.3f + 2, ui::H, ui::alpha(rgb(0x050508), 0.55f * a), ui::alpha(rgb(0x050508), 0.35f * a));
}

inline void starField(gfx::Gfx& g, double t, float a, int n, float maxY) {
    n = n * (4 + tier) / 4;
    for (int i = 0; i < n; ++i) {
        const float x = hash01(i * 3 + 1) * ui::W, y = hash01(i * 3 + 2) * maxY, s = 0.8f + hash01(i * 3 + 3) * 1.8f;
        const float tw = 0.35f + 0.65f * (0.5f + 0.5f * float(std::sin(t * (0.6 + hash01(i + 77) * 1.6) + i)));
        circle(g, x, y, s, ui::alpha(rgb(0xf4f4ff), a * tw));
    }
}

inline void bgStars(gfx::Gfx& g, double t, float a) {
    gfx::vgrad(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x05060f), a), ui::alpha(rgb(0x121a3a), a));
    starField(g, t, a, 170, ui::H);
    // estrela cadente: a cada ~7 s no começo, a cada ~2,5 s no nível máximo; duas ao mesmo tempo no 3+
    for (int lane = 0; lane < (tier >= 3 ? 2 : 1); ++lane) {
    const double per = 7.0 - tier * 0.9;
    const double cyc = t / per + lane * 0.47; const int n = int(std::floor(cyc)) * 2 + lane; const float ph = float(cyc - std::floor(cyc)) * float(per / 7.0);
    if (ph < 0.14f) {
        const float k = ph / 0.14f, sx = 200 + hash01(n * 11 + 5) * (ui::W - 400), sy = 40 + hash01(n * 13 + 3) * 200;
        const float ex = sx + 320 * k, ey = sy + 140 * k, fade = a * (1 - k);
        progui::segment(g, ex - 120, ey - 52, ex, ey, 2.2f, ui::alpha(rgb(0xffffff), 0.15f * fade));
        progui::segment(g, ex - 50, ey - 22, ex, ey, 2.4f, ui::alpha(rgb(0xffffff), 0.7f * fade));
        circle(g, ex, ey, 2.6f, ui::alpha(rgb(0xffffff), fade));
    }
    }
    // lua
    float dx, dy; drift(t, 30, 16, dx, dy);
    circle(g, ui::W - 190 + dx, 150 + dy, 44, ui::alpha(rgb(0xfef3c7), 0.9f * a));
    circle(g, ui::W - 172 + dx, 139 + dy, 40, ui::alpha(rgb(0x080a19), a));
    circle(g, ui::W - 190 + dx, 150 + dy, 80, ui::alpha(rgb(0xfef3c7), 0.05f * a), 60);
}

inline void bgAurora(gfx::Gfx& g, double t, float a) {
    gfx::vgrad(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x020617), a), ui::alpha(rgb(0x0b2a3a), a));
    starField(g, t, a * 0.8f, 110, ui::H * 0.75f);
    const uint32_t col[4] = {0x22c55e, 0x2dd4bf, 0xa855f7, 0xf472b6};
    const int n = 16, bands = tier >= 3 ? 4 : tier >= 1 ? 3 : 2;
    const float vivid = 0.85f + 0.12f * tier;
    for (int b = 0; b < bands; ++b)
        for (int i = 0; i <= n; ++i) {
            const float u = float(i) / n, x = u * ui::W;
            const float wave = float(std::sin(u * 6.0 + t * (0.25 + b * 0.07) + b * 1.9) * 0.5 + std::sin(u * 11.0 - t * 0.31 + b) * 0.25);
            const float cy = 190 + b * 70 + wave * 80, hgt = 120 + 70 * float(std::sin(u * 4 + t * 0.2 + b * 2.4) * 0.5 + 0.5);
            const float k = a * vivid * (0.10f + 0.06f * float(std::sin(t * (0.4 + tier * 0.08) + u * 9 + b)));
            gfx::rect(g, x - 110, cy - hgt / 2, 220, hgt, ui::alpha(rgb(col[b]), k), 90, 80);
            gfx::rect(g, x - 70, cy - hgt * 0.25f, 140, hgt * 0.5f, ui::alpha(rgb(col[b]), k * 0.8f), 50, 40);
        }
    // montanhas
    for (int i = 0; i < 9; ++i) {
        const float cx = i * 170.f - 40, w = 320 + hash01(i + 40) * 160, h = 110 + hash01(i + 60) * 90;
        gfx::triangle(g, cx - w / 2, ui::H, cx + w / 2, ui::H, cx, ui::H - h, ui::alpha(rgb(0x030712), a));
    }
    gfx::rect(g, 0, ui::H - 30, ui::W, 30, ui::alpha(rgb(0x030712), a));
}

inline void bgRetro(gfx::Gfx& g, double t, float a) {
    const float hz = 430;
    gfx::vgrad(g, 0, 0, ui::W, hz, ui::alpha(rgb(0x12002a), a), ui::alpha(rgb(0x5b0f5e), a));
    starField(g, t, a * 0.6f, 70, hz - 120);
    // sol listrado
    const float sx = ui::W * 0.66f, sy = hz - 20, sr = 150;
    circle(g, sx, sy, sr + 40 + (tier >= 4 ? 18 * float(std::sin(t * 1.5)) : 0), ui::alpha(rgb(0xff2d95), (0.12f + 0.03f * tier) * a), 40);
    gfx::vgrad(g, sx - sr, sy - sr, 2 * sr, 2 * sr, ui::alpha(rgb(0xffd23f), a), ui::alpha(rgb(0xff2d95), a), sr);
    for (int i = 0; i < 7; ++i) {
        const float y = sy - sr * 0.62f + i * 18 + std::fmod(float(t) * 5, 18.f), hh = 2 + i * 1.5f;
        gfx::rect(g, sx - sr - 2, y, 2 * sr + 4, hh, ui::alpha(rgb(0x5b0f5e), a), 0);
    }
    gfx::rect(g, 0, hz, ui::W, ui::H - hz, ui::alpha(rgb(0x0a0014), a));
    gfx::rect(g, 0, hz - 1, ui::W, 2, ui::alpha(rgb(0xff4fd8), a));
    // grade em perspectiva: linhas que vêm na direção da tela
    const float vx = ui::W / 2;
    for (int i = -14; i <= 14; ++i) progui::segment(g, vx + i * 22.f, hz, vx + i * 190.f, ui::H + 40, 1.6f, ui::alpha(rgb(0xff4fd8), 0.55f * a));
    const float ph = float(std::fmod(t * (0.25 + 0.08 * tier), 1.0));
    if (tier >= 2)
        for (int i = 0; i < 10 * tier; ++i) {
            const float sp = 20 + hash01(i * 5 + 1) * 40, x = hash01(i * 5 + 2) * ui::W;
            const float y = hz - std::fmod(float(t) * sp + hash01(i * 5 + 3) * hz, hz);
            circle(g, x, y, 1.6f, ui::alpha(i % 2 ? rgb(0x22d3ee) : rgb(0xff4fd8), 0.7f * a));
        }
    for (int i = 0; i < 12; ++i) {
        const float z = (i + 1 - ph) / 12.f, y = hz + (ui::H - hz) * z * z;
        gfx::rect(g, 0, y, ui::W, 1.6f + z * 1.6f, ui::alpha(rgb(0x22d3ee), (0.25f + 0.5f * z) * a), 0);
    }
}

inline void bgGalaxy(gfx::Gfx& g, double t, float a) {
    gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x05010d), a));
    starField(g, t, a * 0.5f, 90, ui::H);
    float dx, dy; drift(t, 60, 30, dx, dy);
    const float cx = ui::W * 0.62f + dx, cy = ui::H * 0.5f + dy;
    circle(g, cx, cy, 160, ui::alpha(rgb(0x7c3aed), 0.10f * a), 140);
    circle(g, cx, cy, 60, ui::alpha(rgb(0xf0abfc), 0.18f * a), 50);
    const int n = 260 + 60 * tier;
    const float spin = 1 + 0.25f * tier;
    for (int i = 0; i < n; ++i) {
        const float r = 16 + std::pow(hash01(i * 7 + 1), 0.8f) * 330, arm = float(i % 3) * 2.0944f;
        const float ang = arm + r * 0.016f + float(t) * spin * (12.f / (r + 40)) + (hash01(i * 7 + 2) - 0.5f) * 0.55f;
        const float x = cx + std::cos(ang) * r, y = cy + std::sin(ang) * r * 0.55f;
        const float k = a * std::min(1.f, (0.55f + 0.6f * hash01(i * 7 + 3)) * (1.15f - r / 420));
        const Color c = r < 90 ? rgb(0xfdf4ff) : i % 4 == 0 ? rgb(0x60a5fa) : i % 3 == 0 ? rgb(0xf472b6) : rgb(0xc084fc);
        circle(g, x, y, 1.5f + hash01(i * 7 + 4) * 2.1f, ui::alpha(c, k));
        if (i % 9 == 0) circle(g, x, y, 7, ui::alpha(c, 0.12f * k), 6);
    }
    if (tier >= 3)
        for (int i = 0; i < 90; ++i) {
            const float ang = i * 0.0698f - float(t) * 0.08f, r = 380 + 14 * float(std::sin(i * 1.7 + t));
            circle(g, cx + std::cos(ang) * r, cy + std::sin(ang) * r * 0.3f, 1.4f, ui::alpha(rgb(0xfbcfe8), 0.45f * a));
        }
}

inline void bgFireworks(gfx::Gfx& g, double t, float a) {
    gfx::vgrad(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x02030a), a), ui::alpha(rgb(0x0f0a24), a));
    starField(g, t, a * 0.5f, 60, ui::H * 0.7f);
    progui::particles(g, prog::FX_FIREWORKS, rgb(0xff4d6d), rgb(0xffd23f), t, a, 24, 0, 0, ui::W, ui::H * 0.85f);
    progui::particles(g, prog::FX_FIREWORKS, rgb(0x22d3ee), rgb(0xa855f7), t + 2.7, a, 24, 0, 0, ui::W, ui::H * 0.85f);
    if (tier >= 2) progui::particles(g, prog::FX_FIREWORKS, rgb(0x4ade80), rgb(0xfde047), t + 1.3, a, 24, 0, 0, ui::W, ui::H * 0.85f);
    if (tier >= 4) progui::particles(g, prog::FX_FIREWORKS, rgb(0xf472b6), rgb(0xffffff), t + 4.1, a, 24, 0, 0, ui::W, ui::H * 0.85f);
    // cidade
    for (int i = 0; i < 26; ++i) {
        const float w = 40 + hash01(i + 9) * 50, h = 50 + hash01(i + 19) * 120, x = i * 52.f - 20;
        gfx::rect(g, x, ui::H - h, w, h, ui::alpha(rgb(0x05050c), a), 0);
        for (int k = 0; k < 4; ++k) if (hash01(i * 13 + k) > 0.55f)
            gfx::rect(g, x + 8 + (k % 2) * 16, ui::H - h + 14 + (k / 2) * 22, 7, 9, ui::alpha(rgb(0xfde68a), 0.5f * a), 1);
    }
}

// Cosmos Ultra (nível 60): espaço animado e interativo. A alavanca (ou o direcional) move um cometa que empurra as
// estrelas e deixa rastro; LT/RT soltam fogos onde ele está. Sem ninguém mexendo, o cometa passeia sozinho e solta
// fogos de vez em quando. Só A, B, X, Y, Start, Back e os botões de cima acordam (main.cpp: saver::interactive).
inline bool interactive(int style) { return prog::saverBase(style) == ST_ULTRA; }
struct Play {
    struct P { float x, y, vx, vy, life, size; Color c; };
    float x = 900, y = 330, vx = 0, vy = 0, inX = 0, inY = 0, idle = 99;
    int bursts = 0;
    double lastT = -1, nextAuto = 5;
    std::vector<P> parts;
    float tx[28] = {}, ty[28] = {}; int tn = 0; double trailAt = 0;
    void burst(float bx, float by, double t) {
        const float base = hash01(uint32_t(t * 1000));
        const int n = 46 + tier * 6;
        for (int i = 0; i < n && parts.size() < 400; ++i) {
            const float ang = hash01(uint32_t(t * 977) + i * 13) * 6.2832f, sp = 60 + hash01(uint32_t(t * 331) + i * 7) * 230;
            parts.push_back({bx, by, std::cos(ang) * sp, std::sin(ang) * sp - 40, 1.f, 1.6f + hash01(i * 3 + 9) * 1.8f, progui::hue(base + (i % 3) * 0.08f)});
        }
    }
    void step(double t) {
        if (lastT < 0 || t < lastT) { *this = Play{}; lastT = t; for (int i = 0; i < 28; ++i) { tx[i] = x; ty[i] = y; } return; }
        const float dt = float(std::clamp(t - lastT, 0.0, 0.1)); lastT = t;
        const float mag = std::sqrt(inX * inX + inY * inY);
        if (mag > 0.15f) { idle = 0; vx += inX * 1700 * dt; vy += inY * 1700 * dt; }
        else {
            idle += dt;
            if (idle > 2.5f) {  // passeio sozinho
                const float gx = ui::W * 0.55f + std::cos(float(t) * 0.23f) * ui::W * 0.33f, gy = ui::H * 0.48f + std::sin(float(t) * 0.37f) * ui::H * 0.3f;
                vx += (gx - x) * 1.4f * dt; vy += (gy - y) * 1.4f * dt;
                if (t > nextAuto) { ++bursts; nextAuto = t + 4.5 - tier * 0.4; }
            }
        }
        const float damp = std::pow(0.08f, dt);
        vx *= damp; vy *= damp; x += vx * dt; y += vy * dt;
        if (x < 30) { x = 30; vx = std::abs(vx) * 0.6f; } if (x > ui::W - 30) { x = ui::W - 30; vx = -std::abs(vx) * 0.6f; }
        if (y < 30) { y = 30; vy = std::abs(vy) * 0.6f; } if (y > ui::H - 30) { y = ui::H - 30; vy = -std::abs(vy) * 0.6f; }
        while (bursts > 0) { --bursts; burst(x, y, t + bursts * 0.37); }
        for (auto& p : parts) { p.vy += 140 * dt; p.vx *= std::pow(0.5f, dt); p.x += p.vx * dt; p.y += p.vy * dt; p.life -= dt * 0.75f; }
        parts.erase(std::remove_if(parts.begin(), parts.end(), [](const P& p) { return p.life <= 0; }), parts.end());
        if (t - trailAt > 1.0 / 60) { trailAt = t; for (int i = 27; i > 0; --i) { tx[i] = tx[i - 1]; ty[i] = ty[i - 1]; } tx[0] = x; ty[0] = y; tn = std::min(28, tn + 1); }
    }
};
inline Play play;

inline void bgCosmos(gfx::Gfx& g, const Info& in, double t, float a) {
    play.step(t);
    const float px = (play.x - ui::W / 2) / (ui::W / 2), py = (play.y - ui::H / 2) / (ui::H / 2);  // paralaxe
    // céu que muda de tom bem devagar
    const float hb = 0.72f + 0.06f * float(std::sin(t * 0.05));
    const Color hc = progui::hue(hb, a), top{0.04f + hc.r * 0.10f, 0.03f + hc.g * 0.08f, 0.08f + hc.b * 0.14f, a};
    gfx::vgrad(g, 0, 0, ui::W, ui::H, top, ui::alpha(rgb(0x05030c), a));
    // nebulosas
    for (int i = 0; i < 7; ++i) {
        const float cx = hash01(i * 5 + 1) * ui::W + 60 * float(std::sin(t * 0.03 + i)) - px * 30, cy = hash01(i * 5 + 2) * ui::H + 40 * float(std::cos(t * 0.04 + i * 2)) - py * 20;
        const float r = 160 + hash01(i * 5 + 3) * 180;
        circle(g, cx, cy, r, progui::hue(0.75f + hash01(i * 5 + 4) * 0.35f + float(t) * 0.004f, (0.07f + 0.02f * tier) * a), r * 0.95f);
    }
    // três camadas de estrelas; a da frente foge do cometa
    const int counts[3] = {70, 55, 40};
    const float par[3] = {8, 22, 46};
    for (int L = 0; L < 3; ++L)
        for (int i = 0; i < counts[L] * (4 + tier) / 4; ++i) {
            const uint32_t h = uint32_t(L * 1000 + i * 3);
            float x = std::fmod(hash01(h + 1) * (ui::W + 100) - px * par[L] + float(t) * (2 + L * 3) + ui::W + 100, ui::W + 100) - 50;
            float y = hash01(h + 2) * ui::H - py * par[L] * 0.6f;
            if (L == 2) {
                const float dx = x - play.x, dy = y - play.y, d = std::sqrt(dx * dx + dy * dy) + 0.01f;
                if (d < 150) { const float push = (150 - d) * 0.55f; x += dx / d * push; y += dy / d * push; }
            }
            const float tw = 0.4f + 0.6f * float(0.5 + 0.5 * std::sin(t * (0.7 + hash01(h + 3) * 1.7) + i));
            circle(g, x, y, 0.8f + L * 0.7f, ui::alpha(L == 2 && i % 5 == 0 ? rgb(0xbae6fd) : rgb(0xf4f4ff), (0.35f + L * 0.25f) * tw * a));
        }
    // planeta com anel e lua
    const float plx = ui::W * 0.80f - px * 60, ply = ui::H * 0.30f - py * 40, pr = 74;
    const float ringTilt = 0.28f, ringR = pr * 1.9f;
    auto ring = [&](bool front) {
        for (int i = 0; i < 90; ++i) {
            const float ang = i * 0.0698f + float(t) * 0.12f, sy = std::sin(ang);
            if ((sy > 0) != front) continue;
            const float rr = ringR + (i % 3) * 7;
            circle(g, plx + std::cos(ang) * rr, ply + sy * rr * ringTilt, 1.8f, ui::alpha(i % 2 ? rgb(0xfcd34d) : rgb(0xf9a8d4), 0.75f * a));
        }
    };
    // lua: passa atrás do planeta na metade de cima da órbita
    const float ma = float(t) * 0.35f;
    const float mx = plx + std::cos(ma) * 150, my = ply + std::sin(ma) * 46;
    const bool moonFront = std::sin(ma) > 0;
    auto moon = [&]() {
        circle(g, mx, my, 13, ui::alpha(rgb(0xe5e7eb), a));
        circle(g, mx + 4, my - 3, 11, ui::alpha(rgb(0x9ca3af), 0.35f * a));
    };
    if (!moonFront) moon();
    ring(false);
    circle(g, plx, ply, pr + 26, ui::alpha(rgb(0xa855f7), 0.10f * a), 26);
    gfx::rectGrad(g, plx - pr, ply - pr, 2 * pr, 2 * pr, ui::alpha(rgb(0xf472b6), a), ui::alpha(rgb(0x7c3aed), a), ui::alpha(rgb(0x1e1b4b), a), ui::alpha(rgb(0x6d28d9), a), pr);
    for (int b = 0; b < 3; ++b) gfx::rect(g, plx - pr * 0.86f, ply - 30 + b * 24 + 4 * float(std::sin(t * 0.4 + b)), pr * 1.72f, 6, ui::alpha(rgb(0xffffff), 0.07f * a), 3);
    ring(true);
    if (moonFront) moon();
    // chuva de meteoros a cada ~9 s
    const double cyc = t / 9.0; const float ph = float(cyc - std::floor(cyc)); const int n = int(cyc);
    if (ph < 0.2f)
        for (int m = 0; m < 3 + tier; ++m) {
            const float k = (ph - m * 0.012f) / 0.15f; if (k < 0 || k > 1) continue;
            const float sx = hash01(n * 31 + m * 7) * ui::W * 0.8f + 100, sy = hash01(n * 17 + m * 5) * 160 - 40;
            const float ex = sx - 360 * k, ey = sy + 220 * k;
            progui::segment(g, ex + 90, ey - 55, ex, ey, 2.2f, ui::alpha(rgb(0xffffff), 0.35f * (1 - k) * a));
            circle(g, ex, ey, 2.4f, ui::alpha(rgb(0xffffff), (1 - k) * a));
        }
    // fogos
    for (const auto& p : play.parts) {
        circle(g, p.x, p.y, p.size * 3, ui::alpha(p.c, 0.12f * p.life * a), p.size * 2.5f);
        circle(g, p.x, p.y, p.size, ui::alpha(p.c, std::min(1.f, p.life * 1.4f) * a));
    }
    // cometa: rastro, halo e núcleo
    for (int i = play.tn - 1; i >= 1; --i) {
        const float k = 1 - float(i) / 28;
        circle(g, play.tx[i], play.ty[i], 3 + 9 * k, progui::hue(float(t) * 0.1f + i * 0.02f, 0.22f * k * a), 4);
    }
    circle(g, play.x, play.y, 46, ui::alpha(rgb(0x93c5fd), 0.12f * a), 40);
    circle(g, play.x, play.y, 16, ui::alpha(rgb(0xe0f2fe), 0.9f * a), 6);
    circle(g, play.x, play.y, 7, ui::alpha(rgb(0xffffff), a));
}

// Dica do estilo interativo: "Mueve con el stick · LT/RT: fuegos · Pulsa (A) para volver".
inline void hintPlay(gfx::Gfx& g, const Info& in, double t, float a) {
    const float k = a * (0.5f + 0.2f * float(std::sin(t * 1.4)));
    const float sH = g.fonts[ui::F_SMALL].lineH, y = ui::H - 46;
    const std::string pre = in.hintPlay + "   ·   " + in.hintA, post = in.hintShort;
    const float w1 = gfx::textWidth(g, ui::F_SMALL, pre), w2 = gfx::textWidth(g, ui::F_SMALL, post), w = w1 + 10 + 26 + 10 + w2;
    float x = ui::W / 2 - w / 2;
    gfx::text(g, ui::F_SMALL, pre, x, y, ui::alpha(ui::TEXT, k)); x += w1 + 10;
    circle(g, x + 13, y + sH / 2, 13, ui::alpha(rgb(0x2fa84f), k));
    gfx::text(g, ui::F_TINY, "A", x + 13, y + sH / 2 - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(rgb(0xffffff), k), 1); x += 26 + 10;
    gfx::text(g, ui::F_SMALL, post, x, y, ui::alpha(ui::TEXT, k));
}

// ---------- Vídeo em pausa ----------
inline void drawPaused(gfx::Gfx& g, const Info& in, double t, float a) {
    gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x000000), 0.72f * a));
    gfx::vgrad(g, 0, ui::H * 0.45f, ui::W, ui::H * 0.55f, ui::alpha(rgb(0x000000), 0), ui::alpha(rgb(0x000000), 0.7f * a));
    float dx, dy; drift(t, 24, 14, dx, dy);
    if (in.brand) in.brand(80 + dx, 60 + dy, 0.9f * a);
    const std::tm tm = localNow();
    const std::string s = hhmm(tm), d = dateLine(in.lang, tm);
    const std::string ap = ampm(tm);
    const float ch = 58, apW = ap.empty() ? 0 : gfx::textWidth(g, ui::F_H2, ap) + 10, cw = digitsWidth(s, ch) + apW;
    digits(g, s, ui::W - 80 - cw + dx, 56 + dy, ch, ui::alpha(ui::TEXT, a), 0.5f + 0.5f * float(std::cos(t * 3.14159)));
    if (!ap.empty()) gfx::text(g, ui::F_H2, ap, ui::W - 80 - apW + 10 + dx, 56 + ch - g.fonts[ui::F_H2].lineH + 3 + dy, ui::alpha(ui::TEXT, 0.85f * a));
    gfx::text(g, ui::F_SMALL, d, ui::W - 80 + dx, 56 + ch + 12 + dy, ui::alpha(ui::MUTED, a), 2);
    const float bH = g.fonts[ui::F_BIG].lineH, sH = g.fonts[ui::F_SMALL].lineH;
    const float x = 80 + dx, tw = std::min(ui::W - 200.f, 900.f);
    float y = ui::H - 120 - 6 - sH - 22 - sH - 10 - bH * 2 + dy;
    const std::string pill = i18n::get(in.lang, K::SaverPaused);
    const float pw = gfx::textWidth(g, ui::F_TINY, pill) + 44;
    gfx::rect(g, x, y, pw, 30, ui::alpha(rgb(0xffffff), 0.14f * a), 15);
    gfx::rect(g, x + 14, y + 9, 4, 12, ui::alpha(ui::TEXT, a), 1); gfx::rect(g, x + 21, y + 9, 4, 12, ui::alpha(ui::TEXT, a), 1);
    gfx::text(g, ui::F_TINY, pill, x + 32, y + 15 - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(ui::TEXT, a));
    y += 44;
    const auto lines = gfx::wrap(g, ui::F_BIG, in.title, tw, 2);
    for (const auto& l : lines) { gfx::text(g, ui::F_BIG, l, x, y, ui::alpha(ui::TEXT, a)); y += bH + 2; }
    if (!in.channel.empty()) { gfx::text(g, ui::F_SMALL, in.channel, x, y + 4, ui::alpha(ui::MUTED, a)); y += sH + 4; }
    y += 18;
    if (in.dur > 0) {
        const float pw2 = std::min(560.f, tw), frac = std::clamp(float(in.pos / in.dur), 0.f, 1.f);
        gfx::rect(g, x, y, pw2, 6, ui::alpha(rgb(0xffffff), 0.18f * a), 3);
        gfx::rect(g, x, y, std::max(6.f, pw2 * frac), 6, ui::alpha(ui::A1, a), 3);
        gfx::text(g, ui::F_SMALL, clockText(in.pos) + " / " + clockText(in.dur), x, y + 14, ui::alpha(ui::MUTED, a));
    }
    hint(g, in, t, a);
}

// ---------- Quadro inteiro ----------
// t: segundos desde que o salvapantallas começou; a: entrada/saída (0..1).
inline void sparkles(gfx::Gfx& g, double t, float a) {
    if (tier < 2) return;
    const int n = 10 * tier;
    for (int i = 0; i < n; ++i) {
        const float sp = 14 + hash01(i * 11 + 1) * 26, x0 = hash01(i * 11 + 2) * ui::W;
        const float y = ui::H + 20 - std::fmod(float(t) * sp + hash01(i * 11 + 3) * (ui::H + 40), ui::H + 40);
        const float x = x0 + 18 * float(std::sin(t * 0.6 + i));
        const float tw = 0.4f + 0.6f * float(0.5 + 0.5 * std::sin(t * 2.2 + i * 1.3));
        circle(g, x, y, 6, ui::alpha(ui::A2, 0.10f * tw * a), 5);
        circle(g, x, y, 1.6f, ui::alpha(rgb(0xffffff), 0.75f * tw * a));
    }
}

inline void draw(gfx::Gfx& g, const Info& in, double t, float a) {
    if (a <= 0.01f) return;
    tier = in.level > 0 ? tierOf(in.level) : 0;
    clock12 = in.h12;
    if (in.paused) { drawPaused(g, in, t, a); return; }
    float dx, dy; drift(t, 40, 26, dx, dy);
    hueDeg = prog::saverInfo(in.style).hue;
    struct HueReset { ~HueReset() { hueDeg = 0; } } hueReset;
    switch (prog::saverBase(in.style)) {
    case ST_AMBIENT: {
        bgAmbient(g, in, t, a);
        if (in.brand) in.brand(90 + dx, 64 + dy, 0.9f * a);
        clockBlock(g, in, t, 92 + dx, 170 + dy, 130, ui::TEXT, a);
        levelCard(g, in, 90 + dx, 410 + dy, a);
        if (!in.lastTitle.empty()) {
            const float w = 420, h = 100, x = ui::W - w - 70 - dx * 0.5f, y = ui::H - h - 90 - dy * 0.5f;
            gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x121218), 0.88f * a), 18);
            if (in.lastThumb) gfx::image(g, *in.lastThumb, x + 14, y + 14, 128, 72, 10, {1, 1, 1, a});
            else gfx::hgrad(g, x + 14, y + 14, 128, 72, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 10);
            const float tx = x + 158, tw = w - 172, tH = g.fonts[ui::F_TINY].lineH, sH = g.fonts[ui::F_SMALL].lineH;
            gfx::text(g, ui::F_TINY, i18n::get(in.lang, K::SaverContinue), tx, y + 18, ui::alpha(ui::A2, a), 0, 1.2f);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, in.lastTitle, tw), tx, y + 22 + tH, ui::alpha(ui::TEXT, a));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, in.lastChannel, tw), tx, y + 28 + tH + sH, ui::alpha(ui::MUTED, a));
        }
        break;
    }
    case ST_CLOCK:
        gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x000000), a));
        drift(t, 260, 150, dx, dy);
        clockBlock(g, in, t, ui::W / 2 + dx, 250 + dy, 150, ui::alpha(ui::A2, 0.95f), a, 1, ui::alpha(ui::A1, 0.18f));
        break;
    case ST_STARS:
        bgStars(g, t, a);
        clockBlock(g, in, t, ui::W / 2 + dx, 220 + dy, 120, rgb(0xe0e7ff), a, 1, rgb(0x818cf8, 0.18f));
        levelCard(g, in, ui::W / 2 - 230 + dx, 470 + dy, 0.9f * a);
        break;
    case ST_AURORA:
        bgAurora(g, t, a);
        clockBlock(g, in, t, 100 + dx, 200 + dy, 120, rgb(0xecfeff), a, 0, rgb(0x2dd4bf, 0.16f));
        levelCard(g, in, 100 + dx, 430 + dy, 0.9f * a);
        break;
    case ST_RETRO:
        bgRetro(g, t, a);
        clockBlock(g, in, t, 110 + dx * 0.6f, 130 + dy * 0.6f, 120, rgb(0x67e8f9), a, 0, rgb(0xff4fd8, 0.35f));
        break;
    case ST_GALAXY:
        bgGalaxy(g, t, a);
        clockBlock(g, in, t, 100 + dx, 200 + dy, 120, rgb(0xf5d0fe), a, 0, rgb(0xa855f7, 0.22f));
        levelCard(g, in, 100 + dx, 430 + dy, 0.9f * a);
        break;
    case ST_FIREWORKS:
        bgFireworks(g, t, a);
        clockBlock(g, in, t, ui::W / 2 + dx, 160 + dy, 110, rgb(0xfef3c7), a, 1, rgb(0xf59e0b, 0.2f));
        break;
    default: {
        bgCosmos(g, in, t, a);
        if (in.brand) in.brand(80 + dx * 0.5f, 56 + dy * 0.5f, 0.9f * a);
        clockBlock(g, in, t, 84 + dx * 0.5f, 140 + dy * 0.5f, 104, rgb(0xf5f3ff), a, 0, rgb(0xa855f7, 0.25f));
        levelCard(g, in, 82 + dx * 0.5f, 430 + dy * 0.5f, 0.85f * a);
        break;
    }
    }
    sparkles(g, t, a);
    if (interactive(in.style)) hintPlay(g, in, t, a); else hint(g, in, t, a);
}

}  // namespace saver
