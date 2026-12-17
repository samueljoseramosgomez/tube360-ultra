#pragma once
// Telas do progresso (incluído em main.cpp depois de notices.hpp; usa gfx, ui, Input, buttonGlyph, spinner e K):
//  - ProgressUI: tela "Progreso" do menu lateral com abas Perfil / Semana / Top global / Objetos (LB/RB).
//  - Boas-vindas: explica EXP, racha e rangos e começa a guia (+25 EXP).
//  - Cartão da guia: canto inferior direito, mostra o passo atual e quanto vale.
//  - Avisos "+20 EXP" e "¡Subiste de nivel!" (no player ficam na fila até sair do vídeo).
//  - Partículas da tela inicial: efeito escolhido ou o da data comemorativa (neve, corações, morcegos...).
// Pensado para o Xenon: só retângulos e triângulos, no máximo ~24 partículas, nada com animações desligadas.
#include <cctype>
#include <functional>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include "progress.hpp"
#include "rank.hpp"
#include "qr.hpp"
#include "haptics.hpp"
#include "notice_sound.hpp"

namespace progui {
using std::string;

inline void circle(gfx::Gfx& g, float cx, float cy, float r, Color c, float feather = 1) { gfx::rect(g, cx - r, cy - r, 2 * r, 2 * r, c, r, feather); }
inline float hash01(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return float(x & 0xffffffu) / float(0x1000000); }
inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float easeOut(float k) { k = clamp01(k); return 1 - (1 - k) * (1 - k) * (1 - k); }

// ---------- Formas ----------
inline void heart(gfx::Gfx& g, float cx, float cy, float s, Color c) {
    circle(g, cx - s * 0.5f, cy - s * 0.2f, s * 0.56f, c);
    circle(g, cx + s * 0.5f, cy - s * 0.2f, s * 0.56f, c);
    gfx::triangle(g, cx - s * 1.04f, cy + s * 0.02f, cx + s * 1.04f, cy + s * 0.02f, cx, cy + s * 1.1f, c);
}
inline void star(gfx::Gfx& g, float cx, float cy, float r, Color c) {
    const float k = r * 0.3f;
    gfx::triangle(g, cx, cy - r, cx - k, cy, cx + k, cy, c);
    gfx::triangle(g, cx, cy + r, cx + k, cy, cx - k, cy, c);
    gfx::triangle(g, cx - r, cy, cx, cy + k, cx, cy - k, c);
    gfx::triangle(g, cx + r, cy, cx, cy - k, cx, cy + k, c);
}
inline void bat(gfx::Gfx& g, float cx, float cy, float s, float flap, Color c) {
    const float tipY = cy - s * (0.15f + 0.55f * flap);
    for (int side = -1; side <= 1; side += 2) {
        gfx::triangle(g, cx, cy - s * 0.2f, cx, cy + s * 0.25f, cx + side * s * 1.6f, tipY, c);
        gfx::triangle(g, cx + side * s * 0.3f, cy + s * 0.15f, cx + side * s * 1.6f, tipY, cx + side * s * 0.95f, cy + s * 0.4f, c);
        gfx::triangle(g, cx + side * s * 0.12f, cy - s * 0.3f, cx + side * s * 0.34f, cy - s * 0.3f, cx + side * s * 0.25f, cy - s * 0.62f, c);
    }
    circle(g, cx, cy, s * 0.36f, c);
}
inline void pumpkin(gfx::Gfx& g, float cx, float cy, float s, float a) {
    circle(g, cx - s * 0.42f, cy, s * 0.6f, ui::alpha(rgb(0xd95f00), a));
    circle(g, cx + s * 0.42f, cy, s * 0.6f, ui::alpha(rgb(0xd95f00), a));
    circle(g, cx, cy, s * 0.66f, ui::alpha(rgb(0xff8a1f), a));
    gfx::rect(g, cx - s * 0.1f, cy - s * 0.95f, s * 0.2f, s * 0.4f, ui::alpha(rgb(0x3f7d20), a), s * 0.08f);
}
inline void balloon(gfx::Gfx& g, float cx, float cy, float s, Color c) {
    gfx::rect(g, cx - 0.5f, cy + s * 0.9f, 1.2f, s * 1.5f, ui::alpha(rgb(0xffffff), c.a * 0.5f), 0);
    gfx::triangle(g, cx, cy + s * 0.78f, cx - s * 0.16f, cy + s * 1.0f, cx + s * 0.16f, cy + s * 1.0f, c);
    gfx::rect(g, cx - s * 0.7f, cy - s * 0.9f, s * 1.4f, s * 1.8f, c, s * 0.7f);
    circle(g, cx - s * 0.28f, cy - s * 0.42f, s * 0.16f, ui::alpha(rgb(0xffffff), c.a * 0.5f));
}
// Chama da racha: externa c1, interna c2; t faz a ponta tremular.
inline void flame(gfx::Gfx& g, float cx, float cy, float s, Color c1, Color c2, double t) {
    const float fl = float(std::sin(t * 9.0)) * s * 0.08f;
    circle(g, cx, cy + s * 0.3f, s * 0.62f, c1);
    gfx::triangle(g, cx - s * 0.6f, cy + s * 0.22f, cx + s * 0.6f, cy + s * 0.22f, cx + fl, cy - s * 1.0f, c1);
    circle(g, cx, cy + s * 0.45f, s * 0.36f, c2);
    gfx::triangle(g, cx - s * 0.34f, cy + s * 0.4f, cx + s * 0.34f, cy + s * 0.4f, cx - fl * 0.6f, cy - s * 0.3f, c2);
}
inline void trophy(gfx::Gfx& g, float cx, float cy, float s, Color c, Color bg) {
    for (int side = -1; side <= 1; side += 2) {
        circle(g, cx + side * s * 0.62f, cy - s * 0.42f, s * 0.3f, c);
        circle(g, cx + side * s * 0.62f, cy - s * 0.42f, s * 0.16f, bg);
    }
    gfx::rect(g, cx - s * 0.62f, cy - s * 0.8f, s * 1.24f, s * 0.95f, c, s * 0.5f);
    gfx::rect(g, cx - s * 0.66f, cy - s * 0.82f, s * 1.32f, s * 0.24f, c, s * 0.06f);
    gfx::rect(g, cx - s * 0.11f, cy + s * 0.05f, s * 0.22f, s * 0.42f, c, 0);
    gfx::rect(g, cx - s * 0.42f, cy + s * 0.42f, s * 0.84f, s * 0.2f, c, s * 0.06f);
}
// Caixa de presente com laço (aba Convidar).
inline void giftBox(gfx::Gfx& g, float cx, float cy, float s, Color box, Color ribbon) {
    gfx::rect(g, cx - s, cy - s * 0.35f, 2 * s, s * 1.25f, box, s * 0.12f);
    gfx::rect(g, cx - s * 1.12f, cy - s * 0.7f, 2.24f * s, s * 0.45f, box, s * 0.1f);
    gfx::rect(g, cx - s * 0.16f, cy - s * 0.7f, s * 0.32f, s * 1.6f, ribbon, 0);
    circle(g, cx - s * 0.36f, cy - s * 0.88f, s * 0.3f, ribbon);
    circle(g, cx + s * 0.36f, cy - s * 0.88f, s * 0.3f, ribbon);
}
inline void lock(gfx::Gfx& g, float cx, float cy, float s, Color c, Color bg) {
    gfx::rect(g, cx - s * 0.42f, cy - s * 0.85f, s * 0.84f, s * 0.9f, c, s * 0.42f);
    gfx::rect(g, cx - s * 0.24f, cy - s * 0.66f, s * 0.48f, s * 0.75f, bg, s * 0.24f);
    gfx::rect(g, cx - s * 0.6f, cy - s * 0.25f, s * 1.2f, s * 0.95f, c, s * 0.16f);
    gfx::rect(g, cx - s * 0.07f, cy + s * 0.05f, s * 0.14f, s * 0.34f, bg, s * 0.07f);
}
inline void check(gfx::Gfx& g, float cx, float cy, float s, Color c) {
    // Visto feito com dois retângulos inclinados aproximados por triângulos.
    gfx::triangle(g, cx - s * 0.55f, cy - s * 0.05f, cx - s * 0.35f, cy - s * 0.25f, cx - s * 0.1f, cy + s * 0.25f, c);
    gfx::triangle(g, cx - s * 0.55f, cy - s * 0.05f, cx - s * 0.1f, cy + s * 0.25f, cx - s * 0.1f, cy + s * 0.5f, c);
    gfx::triangle(g, cx - s * 0.1f, cy + s * 0.5f, cx - s * 0.1f, cy + s * 0.1f, cx + s * 0.55f, cy - s * 0.45f, c);
    gfx::triangle(g, cx - s * 0.1f, cy + s * 0.5f, cx + s * 0.55f, cy - s * 0.45f, cx + s * 0.6f, cy - s * 0.2f, c);
}
// Escudo (protetor de racha e emblema da liga).
inline void shieldIcon(gfx::Gfx& g, float cx, float cy, float s, Color c, Color inner) {
    gfx::rect(g, cx - s * 0.78f, cy - s, s * 1.56f, s * 1.05f, c, s * 0.22f);
    gfx::triangle(g, cx - s * 0.78f, cy - s * 0.1f, cx + s * 0.78f, cy - s * 0.1f, cx, cy + s, c);
    gfx::rect(g, cx - s * 0.5f, cy - s * 0.74f, s, s * 0.7f, inner, s * 0.14f);
    gfx::triangle(g, cx - s * 0.5f, cy - s * 0.1f, cx + s * 0.5f, cy - s * 0.1f, cx, cy + s * 0.62f, inner);
}
// Baú: corpo, faixas e tampa; open 0..1 levanta a tampa.
inline void chestIcon(gfx::Gfx& g, float cx, float cy, float s, Color body, Color trim, float open, float a) {
    const Color dark = ui::alpha(Color{body.r * 0.6f, body.g * 0.6f, body.b * 0.6f, 1}, a), tr = ui::alpha(trim, a);
    gfx::vgrad(g, cx - s, cy - s * 0.15f, 2 * s, s * 1.05f, ui::alpha(body, a), dark, s * 0.14f);
    gfx::rect(g, cx - s * 0.62f, cy - s * 0.15f, s * 0.18f, s * 1.05f, tr, 0);
    gfx::rect(g, cx + s * 0.44f, cy - s * 0.15f, s * 0.18f, s * 1.05f, tr, 0);
    gfx::rect(g, cx - s, cy - s * 0.15f, 2 * s, s * 0.12f, tr, s * 0.04f);
    const float ly = cy - s * 0.72f - open * s * 0.6f;
    gfx::vgrad(g, cx - s * 1.05f, ly, 2.1f * s, s * 0.6f, ui::alpha(Color{std::min(1.f, body.r * 1.2f + 0.08f), std::min(1.f, body.g * 1.2f + 0.08f), std::min(1.f, body.b * 1.2f + 0.08f), 1}, a), ui::alpha(body, a), s * 0.26f);
    gfx::rect(g, cx - s * 0.62f, ly, s * 0.18f, s * 0.6f, tr, 0);
    gfx::rect(g, cx + s * 0.44f, ly, s * 0.18f, s * 0.6f, tr, 0);
    if (open < 0.15f) {
        gfx::rect(g, cx - s * 0.17f, cy - s * 0.32f, s * 0.34f, s * 0.36f, tr, s * 0.07f);
        gfx::rect(g, cx - s * 0.04f, cy - s * 0.24f, s * 0.08f, s * 0.16f, dark, s * 0.04f);
    }
}
// Anel de progresso feito de pontos (o gfx não tem arcos).
inline void ring(gfx::Gfx& g, float cx, float cy, float r, float frac, Color on, Color off, float dot, int n = 36) {
    for (int i = 0; i < n; ++i) {
        float a = -1.5707963f + i * 6.2831853f / n;
        circle(g, cx + std::cos(a) * r, cy + std::sin(a) * r, dot, (i + 0.5f) / n <= frac ? on : off);
    }
}
// Linha grossa entre dois pontos (dois triângulos).
inline void segment(gfx::Gfx& g, float x1, float y1, float x2, float y2, float w, Color c) {
    const float dx = x2 - x1, dy = y2 - y1, l = std::sqrt(dx * dx + dy * dy);
    if (l < 0.01f) return;
    const float nx = -dy / l * w * 0.5f, ny = dx / l * w * 0.5f;
    gfx::triangle(g, x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, c);
    gfx::triangle(g, x1 + nx, y1 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny, c);
}
inline Color hue(float h, float a = 1) {
    h -= std::floor(h);
    return {clamp01(std::abs(h * 6 - 3) - 1), clamp01(2 - std::abs(h * 6 - 2)), clamp01(2 - std::abs(h * 6 - 4)), a};
}
inline void note(gfx::Gfx& g, float cx, float cy, float s, Color c) {
    circle(g, cx, cy, s * 0.42f, c);
    gfx::rect(g, cx + s * 0.28f, cy - s * 1.3f, s * 0.16f, s * 1.3f, c, 0);
    gfx::triangle(g, cx + s * 0.44f, cy - s * 1.3f, cx + s * 0.44f, cy - s * 0.86f, cx + s * 0.95f, cy - s * 0.98f, c);
}
inline void bolt(gfx::Gfx& g, float x, float y, float s, Color c) {
    gfx::triangle(g, x + s * 0.15f, y - s, x - s * 0.45f, y + s * 0.15f, x + s * 0.05f, y + s * 0.15f, c);
    gfx::triangle(g, x - s * 0.15f, y + s, x + s * 0.45f, y - s * 0.15f, x - s * 0.05f, y - s * 0.15f, c);
}
// Moldura (objeto "Marco") em volta de um círculo de raio r: desenhar antes do emblema/avatar.
inline void frameRing(gfx::Gfx& g, int idx, float cx, float cy, float r, double t, float a) {
    const auto& f = prog::frameInfo(idx);
    const float w = std::max(3.f, r * 0.16f), R = r + w;
    const Color c1 = ui::alpha(rgb(f.c1), a), c2 = ui::alpha(rgb(f.c2), a);
    const bool still = ui::reduced();
    switch (f.style) {
    case 1:  // chamas: língua de fogo tremulando em volta
        for (int i = 0; i < 14; ++i) {
            const float ang = i * 0.4487989f, fl = still ? 0.6f : 0.5f + 0.5f * float(std::sin(t * 9 + i * 1.7));
            const float ca = std::cos(ang), sa = std::sin(ang), tip = R + 3 + fl * w * 1.4f;
            gfx::triangle(g, cx + std::cos(ang - 0.2f) * (R - 1), cy + std::sin(ang - 0.2f) * (R - 1), cx + std::cos(ang + 0.2f) * (R - 1),
                          cy + std::sin(ang + 0.2f) * (R - 1), cx + ca * tip, cy + sa * tip, i % 2 ? c2 : c1);
        }
        gfx::vgrad(g, cx - R, cy - R, 2 * R, 2 * R, c2, c1, R);
        break;
    case 2: {  // neon: brilho que pulsa
        const float pulse = still ? 0.6f : 0.5f + 0.5f * float(std::sin(t * 3));
        circle(g, cx, cy, R + 6, ui::alpha(c2, 0.28f * pulse), 10);
        gfx::rectGrad(g, cx - R, cy - R, 2 * R, 2 * R, c1, c2, c2, c1, R);
        break;
    }
    case 5:  // arco-íris girando
        for (int i = 0; i < 28; ++i) {
            const float ang = i * 0.2243995f;
            circle(g, cx + std::cos(ang) * (r + w * 0.5f), cy + std::sin(ang) * (r + w * 0.5f), w * 0.78f, hue(i / 28.f + (still ? 0 : float(t) * 0.15f), a));
        }
        break;
    default: gfx::vgrad(g, cx - R, cy - R, 2 * R, 2 * R, c2, c1, R);
    }
    if (f.style == 3) for (int i = 0; i < 4; ++i) {  // diamante: brilhos girando
        const float ang = (still ? 0.f : float(t) * 0.9f) + i * 1.5707963f;
        star(g, cx + std::cos(ang) * (R - w * 0.5f), cy + std::sin(ang) * (R - w * 0.5f), w * 1.3f, ui::alpha(rgb(0xffffff), a));
    }
    if (f.style == 4) {  // coroa em cima
        const float by = cy - R + 1, cw = r * 0.9f, ch = r * 0.55f;
        gfx::rect(g, cx - cw / 2, by - ch * 0.35f, cw, ch * 0.35f, c2, 1.5f);
        for (int i = 0; i < 3; ++i) {
            const float px = cx - cw / 2 + cw * (i + 0.5f) / 3;
            gfx::triangle(g, px - cw / 6, by - ch * 0.3f, px + cw / 6, by - ch * 0.3f, px, by - ch * (i == 1 ? 1.15f : 0.9f), c2);
        }
    }
}

// ---------- Foto de perfil por nível ----------
// Níveis 1-4: aro parado; a cada 5 níveis (5, 10 ... 95) e no 99, um marco animado novo (20 ao todo). O efeito sai
// do nível, então os outros jogadores também se veem com o seu marco sem nada a mais no servidor.
enum : uint32_t { AV_SPIN = 1u, AV_PULSE = 2u, AV_RIPPLE = 4u, AV_GLOW = 8u, AV_AURA = 16u, AV_RISE = 32u, AV_SHARDS = 64u,
    AV_DASH = 128u, AV_DASH2 = 256u, AV_HUE = 512u, AV_ORBIT3 = 1024u, AV_ORBIT4 = 2048u, AV_PLANETS = 4096u, AV_STARS = 8192u,
    AV_CROWN = 16384u, AV_SCAN = 32768u, AV_GLITCH = 65536u, AV_SHINE = 131072u, AV_CORONA = 262144u, AV_BOLT = 524288u };
struct AvatarTier { int level; uint32_t c1, c2, c3, fx; prog::Name name; };
inline constexpr int AVATAR_TIERS = 20;
inline int avatarTier(int level) { return level >= 99 ? AVATAR_TIERS : std::clamp(level, 1, 98) / 5; }
inline const AvatarTier& avatarInfo(int tier) {
    static const AvatarTier T[AVATAR_TIERS + 1] = {
        {1, 0xa1a1aa, 0x52525b, 0, 0, {{"Rookie", "Novato", "Novato", "مبتدئ"}}},
        {5, 0xff1744, 0xff6a3d, 0, AV_PULSE, {{"Heartbeat", "Batida", "Latido", "نبضة"}}},
        {10, 0xff1744, 0xffb74d, 0, AV_SPIN, {{"Spin", "Giro", "Giro", "دوران"}}},
        {15, 0xfacc15, 0xf97316, 0, AV_SPIN | AV_ORBIT3, {{"Sparks", "Faíscas", "Chispas", "شرارات"}}},
        {20, 0x38bdf8, 0x2563eb, 0, AV_SPIN | AV_RIPPLE, {{"Waves", "Ondas", "Ondas", "موجات"}}},
        {25, 0x34d399, 0x22d3ee, 0xa78bfa, AV_SPIN | AV_AURA, {{"Aurora", "Aurora", "Aurora", "شفق"}}},
        {30, 0xf97316, 0xdc2626, 0, AV_SPIN | AV_GLOW | AV_RISE, {{"Flames", "Chamas", "Llamas", "لهب"}}},
        {35, 0xa5f3fc, 0x0ea5e9, 0, AV_SPIN | AV_SHARDS | AV_SHINE, {{"Crystal", "Cristal", "Cristal", "كريستال"}}},
        {40, 0xf472b6, 0x22d3ee, 0, AV_GLOW | AV_DASH | AV_DASH2, {{"Neon", "Neon", "Neón", "نيون"}}},
        {45, 0xff1744, 0x22c55e, 0, AV_HUE | AV_ORBIT4 | AV_GLOW, {{"Rainbow", "Arco-íris", "Arcoíris", "قوس قزح"}}},
        {50, 0xfde047, 0x6366f1, 0, AV_SPIN | AV_GLOW | AV_BOLT, {{"Storm", "Tempestade", "Tormenta", "عاصفة"}}},
        {55, 0x818cf8, 0x1e1b4b, 0xfbbf24, AV_SPIN | AV_PLANETS, {{"Orbits", "Órbitas", "Órbitas", "مدارات"}}},
        {60, 0xa855f7, 0x1e1b4b, 0xec4899, AV_SPIN | AV_AURA | AV_STARS, {{"Galaxy", "Galáxia", "Galaxia", "مجرة"}}},
        {65, 0xffd23f, 0xb45309, 0, AV_SPIN | AV_GLOW | AV_CROWN | AV_SHINE, {{"Royalty", "Realeza", "Realeza", "ملكي"}}},
        {70, 0x22d3ee, 0x0e7490, 0, AV_SPIN | AV_SCAN | AV_GLITCH | AV_DASH, {{"Hologram", "Holograma", "Holograma", "هولوغرام"}}},
        {75, 0xfb923c, 0xe11d48, 0xfde047, AV_SPIN | AV_AURA | AV_RISE | AV_ORBIT3, {{"Phoenix", "Fênix", "Fénix", "عنقاء"}}},
        {80, 0xfde68a, 0x3f3f46, 0xfb923c, AV_SPIN | AV_CORONA | AV_STARS, {{"Eclipse", "Eclipse", "Eclipse", "كسوف"}}},
        {85, 0xe0f2fe, 0x38bdf8, 0, AV_SPIN | AV_GLOW | AV_SHARDS | AV_SHINE | AV_STARS, {{"Diamond", "Diamante", "Diamante", "ماس"}}},
        {90, 0xf0abfc, 0x312e81, 0x22d3ee, AV_SPIN | AV_AURA | AV_STARS | AV_PLANETS | AV_ORBIT3, {{"Cosmic", "Cósmico", "Cósmico", "كوني"}}},
        {95, 0xffd23f, 0xff1744, 0xff6a3d, AV_SPIN | AV_AURA | AV_DASH | AV_ORBIT4 | AV_CROWN | AV_SHINE, {{"Legend", "Lenda", "Leyenda", "أسطورة"}}},
        {99, 0xff1744, 0xffd23f, 0x22d3ee, AV_HUE | AV_AURA | AV_DASH | AV_DASH2 | AV_ORBIT4 | AV_PLANETS | AV_STARS | AV_CROWN | AV_SHINE | AV_RIPPLE,
             {{"Ultra Max", "Ultra Máximo", "Ultra Máximo", "ألترا الأقصى"}}},
    };
    return T[std::clamp(tier, 0, AVATAR_TIERS)];
}
inline void avatarColors(int level, Color& c1, Color& c2, Color& c3) {
    const int tier = avatarTier(level);
    const auto& T = avatarInfo(tier);
    c1 = rgb(T.c1); c2 = rgb(T.c2); c3 = T.c3 ? rgb(T.c3) : c1;
    if (tier == 0) {  // níveis 1-4: o aro muda um pouco de cor a cada nível
        static const uint32_t st[4][2] = {{0xa1a1aa, 0x52525b}, {0xcbd5e1, 0x64748b}, {0x93c5fd, 0x475569}, {0xc4b5fd, 0x4c1d95}};
        const int i = std::clamp(level, 1, 4) - 1; c1 = rgb(st[i][0]); c2 = rgb(st[i][1]); c3 = c1;
    }
}
// Atrás da foto: aurora, brilho, ondas, chamas e o aro (ringOn = false quando o jogador usa um objeto "Marco").
inline void avatarBack(gfx::Gfx& g, int level, float cx, float cy, float r, double t, float a, bool ringOn = true) {
    const auto& T = avatarInfo(avatarTier(level));
    const bool still = ui::reduced();
    if (still) t = 0;
    const float w = std::max(3.f, r * 0.14f), R = r + w, tf = float(t);
    Color c1, c2, c3; avatarColors(level, c1, c2, c3);
    const uint32_t fx = T.fx;
    if (fx & AV_AURA) for (int k = 0; k < 3; ++k) {
        const float ang = tf * 0.9f + k * 2.0943951f;
        circle(g, cx + std::cos(ang) * r * 0.22f, cy + std::sin(ang) * r * 0.22f, R + r * 0.22f, ui::alpha(k == 0 ? c1 : k == 1 ? c2 : c3, 0.34f * a), r * 0.45f);
    }
    if (fx & AV_CORONA) for (int k = 0; k < 6; ++k) {
        const float ang = tf * 0.5f + k * 1.0471976f;
        circle(g, cx + std::cos(ang) * r * 0.3f, cy + std::sin(ang) * r * 0.3f, R + r * 0.12f, ui::alpha(k % 2 ? c3 : c1, 0.24f * a), r * 0.35f);
    }
    if (fx & AV_GLOW) {
        const float k = 0.5f + 0.5f * std::sin(tf * 2.6f);
        circle(g, cx, cy, R + r * (0.18f + 0.08f * k), ui::alpha(c1, (0.22f + 0.16f * k) * a), r * 0.4f);
    }
    if (!still && (fx & (AV_PULSE | AV_RIPPLE))) {
        const bool rip = fx & AV_RIPPLE;
        const float period = rip ? 2.4f : 1.8f, grow = rip ? 0.5f : 0.32f;
        for (int k = 0; k < 2; ++k) {
            const float ph = float(std::fmod(t / period + k * 0.5, 1.0));
            ring(g, cx, cy, R + r * grow * ph, 1, ui::alpha(c1, (1 - ph) * 0.8f * a), Color{}, std::max(1.2f, w * 0.32f), std::clamp(int(r * 0.8f), 18, 44));
        }
    }
    if (!still && (fx & AV_RISE)) for (int i = 0; i < 5; ++i) {
        const float ph = float(std::fmod(t * (0.7 + 0.12 * (i % 3)) + i * 0.21, 1.0));
        const float px = cx + (i - 2) * r * 0.36f + std::sin(tf * 5 + i) * r * 0.05f, py = cy - r * 0.2f - ph * r * 1.25f;
        circle(g, px, py, r * 0.24f * (1 - 0.6f * ph), ui::alpha(ui::mix(c1, rgb(0xfde047), 0.3f * (1 - ph)), (1 - ph) * 0.75f * a), r * 0.12f);
    }
    if (!ringOn) return;
    if (fx & (AV_SPIN | AV_HUE)) {
        const int n = std::clamp(int(r * 1.3f), 16, 110);
        for (int i = 0; i < n; ++i) {
            const float ang = i * 6.2831853f / n;
            const Color c = (fx & AV_HUE) ? hue(i / float(n) + tf * 0.15f, a) : ui::alpha(ui::mix(c1, c2, 0.5f + 0.5f * std::cos(ang - tf * 2.2f)), a);
            circle(g, cx + std::cos(ang) * (r + w * 0.5f), cy + std::sin(ang) * (r + w * 0.5f), w * 0.72f, c);
        }
    } else gfx::vgrad(g, cx - R, cy - R, 2 * R, 2 * R, ui::alpha(c2, a), ui::alpha(c1, a), R);
}
// Na frente da foto: partículas em órbita, estrelas, cristais, raios, holograma, coroa e o brilho que percorre o aro.
inline void avatarFront(gfx::Gfx& g, int level, float cx, float cy, float r, double t, float a) {
    const int tier = avatarTier(level);
    if (!tier) return;
    const auto& T = avatarInfo(tier);
    const bool still = ui::reduced(), small = r < 26;
    if (still) t = 0;
    const float w = std::max(3.f, r * 0.14f), R = r + w, tf = float(t);
    Color c1, c2, c3; avatarColors(level, c1, c2, c3);
    const Color white = rgb(0xffffff);
    const uint32_t fx = T.fx;
    if (!still && (fx & AV_SCAN)) {  // faixa de escaneamento descendo pela foto
        const float yb = cy - r + float(std::fmod(t / 2.0, 1.0)) * 2 * r;
        for (int k = -1; k <= 1; ++k) {
            const float yy = yb + k * std::max(2.f, r * 0.06f), dy = yy - cy;
            if (std::fabs(dy) >= r) continue;
            const float hw = std::sqrt(r * r - dy * dy);
            gfx::rect(g, cx - hw, yy, 2 * hw, std::max(1.5f, r * 0.03f), ui::alpha(rgb(0x67e8f9), (k ? 0.3f : 0.65f) * a), 0);
        }
    }
    if (!still && (fx & AV_GLITCH)) {
        const int step = int(t * 4);
        if (hash01(uint32_t(step) * 13u + 5u) > 0.78f) {
            const float off = (hash01(uint32_t(step) * 7u + 1u) - 0.5f) * r * 0.25f;
            circle(g, cx + off, cy, r * 0.96f, ui::alpha(rgb(0xff00ff), 0.22f * a));
            circle(g, cx - off, cy + off * 0.5f, r * 0.96f, ui::alpha(rgb(0x22d3ee), 0.22f * a));
        }
    }
    auto dashes = [&](float rr, float sp, Color c, int n) {
        for (int i = 0; i < n; i += 2) {
            const float a0 = tf * sp + i * 6.2831853f / n, a1 = a0 + 6.2831853f / n * 0.8f;
            segment(g, cx + std::cos(a0) * rr, cy + std::sin(a0) * rr, cx + std::cos(a1) * rr, cy + std::sin(a1) * rr, std::max(1.5f, r * 0.045f), ui::alpha(c, a));
        }
    };
    if (fx & AV_DASH) dashes(R + r * 0.14f, 0.7f, c1, std::clamp(int(r * 0.5f), 12, 32) * 2);
    if (fx & AV_DASH2) dashes(R + r * 0.3f, -0.9f, c2, std::clamp(int(r * 0.6f), 14, 36) * 2);
    if (fx & AV_SHARDS) for (int i = 0; i < 6; ++i) {  // cristais apontando para fora
        const float ang = tf * 0.9f + i * 1.0471976f, ca = std::cos(ang), sa = std::sin(ang);
        const float d = R + r * 0.2f, l = r * 0.14f, hw = l * 0.45f, mx = cx + ca * d, my = cy + sa * d;
        const Color c = ui::alpha(ui::mix(white, c1, 0.45f), 0.95f * a);
        gfx::triangle(g, mx + ca * l, my + sa * l, mx - sa * hw, my + ca * hw, mx + sa * hw, my - ca * hw, c);
        gfx::triangle(g, mx - ca * l, my - sa * l, mx + sa * hw, my - ca * hw, mx - sa * hw, my + ca * hw, c);
    }
    if (fx & (AV_ORBIT3 | AV_ORBIT4)) {
        const int n = (fx & AV_ORBIT4) ? (small ? 2 : 4) : (small ? 2 : 3);
        const Color cols[4] = {c1, white, c2, c3};
        for (int i = 0; i < n; ++i) {
            const float ang = tf * (1.6f + 0.5f * i) + i * 6.2831853f / n, d = R + r * 0.2f, pr = std::max(1.5f, r * 0.07f);
            const float px = cx + std::cos(ang) * d, py = cy + std::sin(ang) * d;
            circle(g, px, py, pr * 2.6f, ui::alpha(cols[i], 0.3f * a), pr * 1.6f);
            circle(g, px, py, pr, ui::alpha(cols[i], a));
        }
    }
    if (fx & AV_PLANETS) {
        const float a1 = tf * 0.6f, d1 = R + r * 0.38f, pr1 = std::max(2.f, r * 0.13f);
        const float px = cx + std::cos(a1) * d1, py = cy + std::sin(a1) * d1;
        circle(g, px, py, pr1, ui::alpha(c3, a));
        gfx::rect(g, px - pr1 * 1.6f, py - pr1 * 0.15f, pr1 * 3.2f, pr1 * 0.3f, ui::alpha(ui::mix(c3, white, 0.5f), 0.8f * a), pr1 * 0.15f);
        if (!small) {
            const float a2 = -tf * 1.3f + 2, d2 = R + r * 0.22f;
            circle(g, cx + std::cos(a2) * d2, cy + std::sin(a2) * d2, std::max(1.5f, r * 0.08f), ui::alpha(c1, a));
        }
    }
    if ((fx & AV_STARS) && !small) for (int i = 0; i < 8; ++i) {
        const float ang = i * 0.785398f + 0.4f, d = R + r * (0.16f + 0.22f * hash01(uint32_t(i) * 7u + 3u));
        const float tw = 0.5f + 0.5f * std::sin(tf * 3 + i * 1.7f);
        star(g, cx + std::cos(ang) * d, cy + std::sin(ang) * d, r * 0.07f * (0.5f + tw), ui::alpha(white, (0.3f + 0.7f * tw) * a));
    }
    if (!still && (fx & AV_BOLT)) {  // raios: piscam de vez em quando
        const double cyc = t / 2.2;
        const float ph = float(cyc - std::floor(cyc));
        if (ph < 0.06f || (ph > 0.09f && ph < 0.14f)) {
            const uint32_t sd = uint32_t(std::floor(cyc)) * 2654435761u;
            for (int b = 0; b < 2; ++b) {
                const float ang = hash01(sd + b * 31u) * 6.2831853f, ca = std::cos(ang), sa = std::sin(ang);
                float px = cx + ca * (R + 2), py = cy + sa * (R + 2);
                for (int k = 0; k < 3; ++k) {
                    const float side = (k % 2 ? 1 : -1) * r * 0.1f, step = r * 0.17f;
                    const float nx = px + ca * step - sa * side, ny = py + sa * step + ca * side;
                    segment(g, px, py, nx, ny, std::max(1.5f, r * 0.05f), ui::alpha(ui::mix(c1, white, 0.4f), a));
                    px = nx; py = ny;
                }
            }
        }
    }
    if (fx & AV_SHINE) {  // brilho que dá a volta no aro
        const float ang = tf * 1.6f, px = cx + std::cos(ang) * (r + w * 0.5f), py = cy + std::sin(ang) * (r + w * 0.5f);
        circle(g, px, py, w * 2.2f, ui::alpha(white, 0.35f * a), w * 1.4f);
        star(g, px, py, w * 1.6f, ui::alpha(white, a));
    }
    if (fx & AV_CROWN) {  // coroa flutuando em cima
        const float bob = still ? 0 : std::sin(tf * 2) * r * 0.04f, by = cy - R - r * 0.04f + bob, cw = r * 0.95f, ch = r * 0.6f;
        const Color gold = ui::alpha(rgb(0xffd23f), a), dark = ui::alpha(rgb(0xf59e0b), a);
        circle(g, cx, by - ch * 0.4f, cw * 0.7f, ui::alpha(rgb(0xffd23f), 0.18f * a), cw * 0.4f);
        gfx::rect(g, cx - cw / 2, by - ch * 0.32f, cw, ch * 0.32f, dark, 1.5f);
        for (int i = 0; i < 3; ++i) {
            const float px = cx - cw / 2 + cw * (i + 0.5f) / 3;
            gfx::triangle(g, px - cw / 6, by - ch * 0.28f, px + cw / 6, by - ch * 0.28f, px, by - ch * (i == 1 ? 1.15f : 0.88f), gold);
        }
        circle(g, cx, by - ch * 1.15f, std::max(1.5f, r * 0.06f), ui::alpha(rgb(0xff1744), a));
        circle(g, cx - cw / 3, by - ch * 0.88f, std::max(1.2f, r * 0.045f), ui::alpha(rgb(0x38bdf8), a));
        circle(g, cx + cw / 3, by - ch * 0.88f, std::max(1.2f, r * 0.045f), ui::alpha(rgb(0x38bdf8), a));
    }
}

// ---------- Partículas ----------
// Sem estado: a posição sai do índice e do tempo, então não há nada a alocar nem atualizar.
inline void particles(gfx::Gfx& g, prog::Fx fx, Color c1, Color c2, double t, float alpha, int count, float x0, float y0, float w, float h) {
    using namespace prog;
    if (fx == FX_NONE || alpha <= 0.01f) return;
    if (fx == FX_AURORA) {
        for (int k = 0; k < 3; ++k) {
            float x = x0 + std::fmod(float(k) * w / 3 + float(t) * (14 + 9 * k), w + 500) - 250;
            float a = alpha * (0.10f + 0.05f * float(std::sin(t * 0.7 + k * 2.0)));
            gfx::rect(g, x, y0 + 30 + k * 26, 460, 150, ui::alpha(k == 1 ? c2 : c1, a), 75, 70);
        }
        return;
    }
    if (fx == FX_LIGHTNING) {  // de vez em quando um raio cai e some (cada um ~0,4 s)
        for (int b = 0; b < 2; ++b) {
            const double cyc = t / 5.3 + b * 0.5;
            const int n = int(std::floor(cyc));
            const float ph = float(cyc - n);
            if (ph > 0.075f) continue;
            const float k = 1 - ph / 0.075f;
            const uint32_t sd = uint32_t(n) * 2654435761u + uint32_t(b) * 97u;
            float bx = x0 + 120 + hash01(sd) * (w - 240), by = y0;
            for (int sg = 0; sg < 7; ++sg) {
                const float nx = bx + (hash01(sd + sg + 1) - 0.5f) * 70, ny = by + h * 0.1f;
                segment(g, bx, by, nx, ny, 9, ui::alpha(c2, alpha * 0.22f * k));
                segment(g, bx, by, nx, ny, 2.6f, ui::alpha(rgb(0xf0f9ff), alpha * k));
                bx = nx; by = ny;
            }
        }
        return;
    }
    if (fx == FX_FIREWORKS) {  // foguete sobe e estoura num anel de faíscas
        const int shells = count >= 20 ? 3 : 1;
        const Color pal[4] = {c1, c2, rgb(0xfde047), rgb(0x60a5fa)};
        for (int sh = 0; sh < shells; ++sh) {
            const double cyc = t / 3.4 + sh / 3.0;
            const int n = int(std::floor(cyc));
            const float ph = float(cyc - n);
            const uint32_t sd = uint32_t(n) * 2246822519u + uint32_t(sh) * 131u;
            const float bx = x0 + 100 + hash01(sd) * (w - 200), top = y0 + 50 + hash01(sd + 1) * h * 0.35f, ground = y0 + h;
            const Color c = pal[(n + sh) & 3];
            if (ph < 0.28f) {
                const float k = ph / 0.28f, ry = ground + (top - ground) * easeOut(k);
                circle(g, bx, ry, 2.4f, ui::alpha(rgb(0xfff7ed), alpha));
                gfx::rect(g, bx - 1, ry + 3, 2, 16 * (1 - k) + 4, ui::alpha(c, alpha * 0.5f), 1);
            } else {
                const float k = (ph - 0.28f) / 0.72f, rad = 90 * easeOut(k), fa = alpha * (1 - k);
                for (int d = 0; d < 12; ++d) {
                    const float ang = d * 0.5235988f + hash01(sd + 2) * 0.5f;
                    circle(g, bx + std::cos(ang) * rad, top + std::sin(ang) * rad + k * k * 40, 2.6f * (1 - k * 0.5f), ui::alpha(c, fa));
                }
                if (k < 0.15f) circle(g, bx, top, 18 * (1 - k / 0.15f) + 4, ui::alpha(rgb(0xffffff), alpha * 0.3f * (1 - k / 0.15f)), 10);
            }
        }
        return;
    }
    const Color confetti[5] = {c1, c2, rgb(0x4ade80), rgb(0x60a5fa), rgb(0xffffff)};
    for (int i = 0; i < count; ++i) {
        const uint32_t seed = uint32_t(i) * 7919u + uint32_t(fx) * 104729u;
        const float r1 = hash01(seed + 1), r2 = hash01(seed + 2), r3 = hash01(seed + 3), r4 = hash01(seed + 4);
        const float s = 5 + r2 * 7, ph = r1 * 6.2831853f;
        const Color c = ui::alpha(i % 2 ? c2 : c1, alpha);
        const float fall = std::fmod(r1 * (h + 60) + float(t) * (16 + r3 * 26), h + 60) - 30;
        const float sway = float(std::sin(t * 0.8 + ph)) * 16;
        float x = x0 + r4 * w + sway, y = y0 + fall;
        switch (fx) {
        case FX_SNOW: circle(g, x, y, s * 0.42f, ui::alpha(rgb(0xffffff), alpha * (0.55f + 0.4f * r3)), 2.5f); break;
        case FX_PETALS: gfx::rect(g, x, y, s * 1.5f * (0.55f + 0.45f * std::abs(float(std::sin(t * 1.6 + ph)))), s * 0.9f, c, s * 0.45f); break;
        case FX_CONFETTI: {
            const float spin = std::abs(float(std::cos(t * 3.0 + ph)));
            gfx::rect(g, x, y, s * 1.1f * spin + 1, s * 0.6f, ui::alpha(confetti[i % 5], alpha), 1.5f);
            break;
        }
        case FX_HEARTS: heart(g, x, y, s * 0.75f, ui::alpha(c, 0.8f)); break;
        case FX_BUBBLES: {
            float by = y0 + h - fall;
            circle(g, x, by, s * 0.9f, ui::alpha(c, 0.22f));
            circle(g, x - s * 0.3f, by - s * 0.3f, s * 0.22f, ui::alpha(rgb(0xffffff), alpha * 0.6f));
            break;
        }
        case FX_BALLOONS: balloon(g, x, y0 + h - fall, s * 1.4f, ui::alpha(confetti[i % 4], alpha * 0.85f)); break;
        case FX_STARS: {
            float tw = 0.25f + 0.75f * (0.5f + 0.5f * float(std::sin(t * 2.2 + ph)));
            star(g, x0 + r4 * w, y0 + r1 * h, s * 0.8f, ui::alpha(i % 3 ? rgb(0xffffff) : c1, alpha * tw));
            break;
        }
        case FX_FIREFLIES: {
            float fx2 = x0 + r4 * w + float(std::sin(t * 0.5 + ph)) * 34, fy = y0 + r1 * h + float(std::cos(t * 0.4 + r2 * 6)) * 22;
            float blink = 0.3f + 0.7f * (0.5f + 0.5f * float(std::sin(t * 2.6 + ph * 2)));
            circle(g, fx2, fy, 9, ui::alpha(rgb(0xfde047), alpha * 0.22f * blink), 9);
            circle(g, fx2, fy, 2.6f, ui::alpha(rgb(0xfef9c3), alpha * blink));
            break;
        }
        case FX_BATS:
            if (i % 4 == 0) pumpkin(g, x, y, s * 1.1f, alpha * 0.9f);
            else {
                float bx = x0 + std::fmod(r4 * (w + 80) + float(t) * (36 + r3 * 40), w + 80) - 40;
                float byy = y0 + r1 * h * 0.7f + float(std::sin(t * 2 + ph)) * 12;
                bat(g, bx, byy, s * 1.3f, 0.5f + 0.5f * float(std::sin(t * 13 + ph)), ui::alpha(c2, alpha));
            }
            break;
        case FX_NOTES: note(g, x, y0 + h - fall, s * 0.95f, ui::alpha(c, 0.85f)); break;
        case FX_LEAVES: {
            const float spin = std::abs(float(std::sin(t * 1.8 + ph)));
            const uint32_t tone[3] = {0xd97706, 0xb45309, 0xef4444};
            gfx::rect(g, x, y, s * 1.5f * (0.4f + 0.6f * spin), s * 0.85f, ui::alpha(rgb(tone[i % 3]), alpha * 0.85f), s * 0.42f);
            break;
        }
        case FX_RAIN: {
            const float ry = y0 + std::fmod(r1 * (h + 60) + float(t) * (260 + r3 * 140), h + 60) - 30;
            gfx::rect(g, x0 + r4 * w - (ry - y0) * 0.08f, ry, 1.6f, 10 + s * 1.3f, ui::alpha(rgb(0xbfdbfe), alpha * 0.45f), 0.8f);
            break;
        }
        case FX_PIXELS: {
            const float life = std::fmod(float(t) * 0.3f + r1, 1.f);
            const float pa = alpha * (life < 0.15f ? life / 0.15f : 1 - (life - 0.15f) / 0.85f);
            const float sz = std::floor(4 + r2 * 7);
            gfx::rect(g, std::floor(x0 + r4 * w), std::floor(y0 + h - life * h * 0.9f - r3 * 40), sz, sz, ui::alpha(i % 2 ? c2 : c1, pa), 0);
            break;
        }
        default: break;
        }
    }
}

}  // namespace progui
#include "notice_card.hpp"
namespace progui {
// ---------- Tela ----------
struct ProgressUI {
    prog::Progress* p = nullptr;
    rank::Client* net = nullptr;
    uisound::Player* sound = nullptr;
    nsound::Player* notes = nullptr;  // sonidos de los avisos
    string version;
    bool open = false;
    int tab = 0;
    uint64_t openAt = 0, tabAt = 0;
    float tabX = -1, tabW = 0;
    bool accentDirty = false;  // main aplica a cor em ui::A1/A2
    // Boas-vindas
    bool welcomeOpen = false, welcomePending = false;
    uint64_t welcomeAt = 0;
    // Avisos
    struct Toast { int xp = 0; prog::Reason why = prog::R_DAILY; int level = 0, oldLevel = 0; int season = 0; int item = -1; uint64_t at = 0;
                   int extra = 0; string who;  // avisos (R_NOTE): número e nome
                   uint64_t until = 0;
                   bool plain() const { return !season && level <= oldLevel && !special() && xp > 0; }
                   bool notice() const { return why == prog::R_SHIELD || why == prog::R_LOST || why == prog::R_NOTE || why == prog::R_COMBO || why == prog::R_HAPPY || why == prog::R_RISK || why == prog::R_SAVED || ((why == prog::R_PASS || why == prog::R_SPIN) && xp == 0); }
                   bool special() const { return why == prog::R_MUSIC || why == prog::R_FIRST || why == prog::R_MISSION || why == prog::R_ACHIEVE || why == prog::R_UPDATE || why == prog::R_PASS || why == prog::R_DAYVIDEO || why == prog::R_GUEST || why == prog::R_WELCOME || why == prog::R_HEARTS || notice(); } };
    enum NoteKind { N_LEAGUE_UP = 1, N_LEAGUE_DOWN, N_PASSED, N_NEAR, N_CHEST, N_FR_REQ, N_FR_OK, N_DUEL, N_DUEL_END, N_SHARE, N_REACT, N_FR_PASSED };
    void noteUI(int kind, int extra = 0, const string& who = string()) { Toast t; t.why = prog::R_NOTE; t.item = kind; t.extra = extra; t.who = who; queue.push_back(t); }
    // Cofre diário (janela por cima de tudo): 0 fechado esperando A, 1 abrindo, 2 mostrando o prêmio.
    bool chestOpen = false, chestAsked = false, nearDone = false, leagueOn = false;
    int chestPhase = 0, chestHits = 0; uint64_t chestAt = 0, chestHitAt = 0, leagueReadAt = 0; prog::ChestResult chestRes;
    static constexpr int CHEST_HITS = 3;  // golpes com A para abrir
    std::vector<Toast> queue;
    Toast cur; bool showing = false;
    int combo = 0, xpFrom = 0; uint64_t comboAt = 0, xpGainAt = 0, xpBurstAt = 0; bool flySound = false;  // premios seguidos (menos de 6 s entre uno y otro)
    float noticeLift = 0, noticeTop = 0; uint64_t noticeDrawnAt = 0;  // borde de arriba del aviso a la vista: los demás se ponen encima
    float above(float bottom) const { return SDL_GetTicks() - noticeDrawnAt < 120 ? std::min(bottom, noticeTop - 14) : bottom; }
    // Suena y vibra a la vez que la medalla llega a su sitio.
    void announce(nsound::Id id, haptics::Kind feel, int n = 0, bool rolls = true) {
        const bool roll = rolls && !ui::reduced();
        if (notes) notes->play(id, n, roll ? nsound::ROLL : .01f);
        haptics::play(feel, 1 + .08f * std::min(n, 8), roll ? int(LAND_MS) : 0);
    }
    int nextCombo() { const uint64_t now = SDL_GetTicks(); combo = comboAt && now - comboAt < 6000 ? combo + 1 : 0; comboAt = now; return combo; }
    int greetSeason = 0;
    // Guia
    int lastStep = -1; uint64_t stepAt = 0;
    uint64_t submitAt = 0, submitSoonAt = 0; int submitted = -1;
    bool loginRequested = false;
    const prog::Guest* guest = nullptr;  // EXP de convidado (sem sessão)
    int welcomeGuest = 0;                // EXP de convidado que esta conta recebeu ao entrar (mostra nas boas-vindas)
    int guestToastXp = 0; uint64_t guestToastAt = 0;
    bool off = false;  // 8.0.1: progresso desligado nas Configurações: nem chip, nem avisos, nem página
    int guestXp() const { return !off && guest && !guest->claimed ? guest->xp : 0; }
    // Ganhou EXP sem sessão: aviso "+N EXP sin guardar" no máximo a cada 10 minutos.
    void guestGain(int n) {
        const uint64_t now = SDL_GetTicks();
        if (off || n <= 0 || (guestToastAt && now - guestToastAt < 600000)) return;
        guestToastXp = n; guestToastAt = std::max<uint64_t>(1, now); announce(nsound::XP, haptics::N_XP, 0, false);
    }
    void drawGuestToast(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (off || !guestToastAt) return;
        const uint64_t now = SDL_GetTicks(), age = now - guestToastAt;
        if (age > 7000) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float k = ui::fxOff() ? 1 : std::min(easeOut(age / 450.f), easeOut((7000.f - age) / 450.f));
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const float w = std::min(460.f, ui::W - 80), h = 30 + sH + tH + 18, x = ui::W - 48 - w, y = 22 - (1 - k) * (h + 30);
        const Color gold = rgb(0xffd23f);
        gfx::shadow(g, x, y + 8, w, h, 18, 24, 0.6f * k);
        gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x18181c), 0.96f * k), 18);
        gfx::rect(g, x, y, w, 3, ui::alpha(gold, 0.7f * k), 2);
        const float cx = x + 38, cy = y + h / 2, pulse = ui::reduced() ? 0 : 2 * float(std::sin(t * 4));
        if (!ui::reduced()) circle(g, cx, cy, 27 + pulse, ui::alpha(gold, 0.15f * k), 8);
        circle(g, cx, cy, 22, ui::alpha(rgb(0xf59e0b), k));
        circle(g, cx, cy, 17, ui::alpha(gold, k));
        gfx::text(g, ui::F_SMALL, "+" + std::to_string(guestToastXp), cx, cy - sH / 2, ui::alpha(rgb(0x422006), k), 1);
        const float tx = x + 74, tw = w - 90;
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, fmtN(tr(K::ProgGuestToast), guestToastXp), tw), tx, y + 15, ui::alpha(gold, k));
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, fmtN(tr(K::ProgGuestToastBody), guestXp()), tw), tx, y + 19 + sH, ui::alpha(ui::MUTED, k));
        const float fr = float(guestXp()) / prog::Guest::MAX;
        gfx::rect(g, tx, y + h - 14, tw, 5, ui::alpha(rgb(0x2a2a30), k), 3);
        gfx::rect(g, tx, y + h - 14, std::max(5.f, tw * fr), 5, ui::alpha(gold, k), 3);
    }  // "Iniciar sesión" na tela bloqueada: main abre o painel de login
    // Chip do cabeçalho
    float chipXp = -1, chipFrom = 0; int chipTarget = -1; uint64_t chipTweenAt = 0, chipDrawnAt = 0;
    int floatAmount = 0; uint64_t floatAt = 0;
    // 6.7: a EXP ganha sai voando do cartão focado no Início até o emblema do chip (a Home informa de onde, a cada quadro).
    float flyFromX = -1, flyFromY = 0, flyX0 = 0, flyY0 = 0; uint64_t flyAt = 0; static constexpr uint64_t FLY_MS = 650;
    int lvFrom = 0, lvTo = 0; uint64_t lvAt = 0; bool lvPending = false;
    uint64_t weekAskAt = 0, weekReadAt = 0; int weekPos = 0;
    float chipX = 0, chipY = 0, chipW = 0, chipH = 0;
    // Aba Convidar: código do amigo sendo digitado (índices em CODE_ABC) num teclado só com os 32 caracteres válidos
    // (8 colunas x 4 linhas). Também chega pelo celular (mesma página do QR da Busca).
    static constexpr int KEY_COLS = 8, KEY_ROWS = 4;
    int codeIn[prog::CODE_LEN] = {}; int codeLen = 0, keySel = 0; uint64_t codeErrAt = 0, codeOkAt = 0, codeTypedAt = 0;
    rank::State referLast = rank::IDLE;
    string phoneUrl; qr::Code phoneQr; string phoneQrFor;  // main informa a URL da página do celular

    // Troca de conta: esquece avisos, animações e envios da conta anterior.
    void reset() {
        codeLen = 0; keySel = 0; codeErrAt = codeOkAt = 0; referLast = rank::IDLE; frAheadAt = 0; shareOpen = false;
        profOpen = false; shownRows.clear(); boardSel = 0;
        linkFocus = 0; linkLast = joinLast = rank::IDLE; linkCode.clear(); linkUntil = linkErrAt = joinOkAt = syncedAt = syncCheckAt = 0; syncClean = true;
        open = welcomeOpen = welcomePending = showing = lvPending = false; group = 0; for (int& v : gsub) v = 0; itemCat = 0;
        chestOpen = chestAsked = nearDone = leagueOn = false; chestPhase = 0;
        queue.clear(); greetSeason = 0; lastStep = -1; freshItems = 0; chestWas = -1;
        submitAt = submitSoonAt = 0; submitted = -1; chipXp = -1; chipTarget = -1; floatAmount = 0; lvAt = 0; weekAskAt = 0; weekPos = 0;
    }
    bool chipVisible() const { return SDL_GetTicks() - chipDrawnAt < 250; }

    void play(uisound::Kind k, float pitch = 1) { if (sound) sound->play(k, pitch); }
    // Vistas (tab): 0 Meu caminho, 1 Liga/Semana, 2 Top global, 3 Objetos (uma categoria), 4 Convidar, 5 Conquistas, 7 Hoje.
    static constexpr int TAB_INVITE = 4, TAB_ACH = 5, TAB_TODAY = 7, TAB_LINK = 8, TAB_AVATARS = 9;
    // 4 abas (LB/RB); cada uma com suas vistas (Y, LT/RT): Hoje {Hoje, Meu caminho}, Competir {Liga, Global},
    // Coleção {6 categorias, Conquistas}, Amigos {Meus amigos, Convidar, Outra Xbox}.
    static constexpr int GROUPS = 4;
    int group = 0, gsub[GROUPS] = {}, itemCat = 0;
    int freshItems = 0;  // objetos e conquistas novos desde a última visita: número na aba Coleção até entrar nela
    int chestWas = -1;   // o baú já estava pronto? (-1: ainda não olhou) para avisar quando a contagem chega a zero
    static int subCount(int gr) { static const int n[GROUPS] = {2, 3, prog::CAT_COUNT + 2, 3}; return n[gr]; }
    static int viewOf(int gr, int s) {
        if (gr == 0) return s == 0 ? TAB_TODAY : 0;
        if (gr == 1) return s == 0 ? 1 : s == 1 ? 2 : TAB_FBOARD;
        if (gr == 2) return s < prog::CAT_COUNT ? 3 : s == prog::CAT_COUNT ? TAB_AVATARS : TAB_ACH;
        return s == 0 ? TAB_FRIENDS : s == 1 ? TAB_INVITE : TAB_LINK;
    }
    static int flatCount() { int n = 0; for (int i = 0; i < GROUPS; ++i) n += subCount(i); return n; }
    int flatPos() const { int n = 0; for (int i = 0; i < group; ++i) n += subCount(i); return n + gsub[group]; }
    void setView(int gr, int s, bool sound = true) {
        gr = (gr % GROUPS + GROUPS) % GROUPS; s = std::clamp(s, 0, subCount(gr) - 1);
        const int v = viewOf(gr, s);
        const bool same = gr == group && s == gsub[gr] && v == tab;
        group = gr; gsub[gr] = s;
        if (same) return;
        tab = v; tabAt = SDL_GetTicks(); tbRing[0] = -1; tbSayAt = 0; tdHits = 0; tdLane = wyLane = frLane = frShLane = -1;
        if (sound) play(uisound::MOVE);
        if (net) { if (tab == 1 || tab == TAB_TODAY) { net->request(rank::WEEK); net->request(rank::LEAGUE); } if (tab == 2) net->request(rank::GLOBAL); if (tab == TAB_FBOARD) net->request(rank::FRIENDS, true); }
        if (gr == 2) { coEnter(s); freshItems = 0; }
        if (gr == 0 && s == 1) { wySel = wayNext(); wyItem = 0; wyAt = tabAt; }
        if (tab == TAB_INVITE || tab == TAB_LINK) { sync(true); codeLen = 0; codeErrAt = 0; linkFocus = 0; }
        if (tab == 1 || tab == 2 || tab == TAB_FBOARD) loadFriends();
        frReactOpen = false;
        if (tab == TAB_FRIENDS) { loadFriends(true); frFocus = 0; frCard = 0; frRemoveArm = false; frSel = frKey = 0; frPanelAt = tabAt; if (net) net->request(rank::FRIENDS); }
    }
    void setFlat(int f) {
        const int n = flatCount(); f = (f % n + n) % n;
        for (int gr = 0; gr < GROUPS; ++gr) { if (f < subCount(gr)) { setView(gr, f); return; } f -= subCount(gr); }
    }
    // Foto da conta do YouTube (main.cpp): há foto? e desenhá-la num círculo.
    std::function<bool()> hasPhoto;
    std::function<void(gfx::Gfx&, float, float, float, float)> drawPhoto;

    void show() {
        if (off) return;
        open = true; group = 0; gsub[0] = 0; tab = TAB_TODAY; openAt = tabAt = SDL_GetTicks();
        tdRow = 1; tdCol = tdMis = tdHits = 0; tdLane = -1; tbRing[0] = -1; tbSayAt = 0; coRow = 1; for (int i = 0; i < 3; ++i) tdOpen[i] = i == 0;
        if (net) net->request(rank::LEAGUE);
        loadFriends();
        if (p) { p->step(prog::STEP_OPEN_PROGRESS);
            if (p->active && p->welcomed) freshItems = (p->seenAch >= 0 ? std::max(0, p->achCount() - p->seenAch) : 0) + (p->seenItems >= 0 ? std::max(0, p->itemsUnlocked() - p->seenItems) : 0);
            p->markSeen(); }
        if (p && p->active && p->welcomed) submitAt = 0;  // ao abrir, envia já
        sync(true);
        play(uisound::SELECT);
    }
    void close() { open = false; play(uisound::BACK); }
    // Envia a EXP ao ranking: ao abrir a tela, a cada 10 min se mudou, e 30 s depois de abrir o app.
    // Troca de marco, título ou nome: o servidor aceita um envio a cada 30 s, então manda daqui a 35 s.
    void syncSoon() { submitted = -1; submitSoonAt = SDL_GetTicks() + 35000; }
    // Convites: soma a EXP de presente que o servidor deu e acompanha o pedido com o código de um amigo.
    void pollInvites() {
        if (!p || !net || !p->active) return;
        int total = 0, friends = 0; bool referred = false;
        if (net->takeBonus(total, friends, referred)) p->applyBonus(total, friends, referred);
        { int hearts = 0, hxp = 0; if (net->takeHearts(hearts, hxp)) p->applyHearts(hearts, hxp); }
        pollLink();
        string err, who; int bonus = 0;
        const rank::State st = net->referStatus(&err, &who, &bonus);
        if (st != referLast) {
            referLast = st;
            if (st == rank::READY && !p->referred) {
                p->referred = true; p->referrer = who; p->dirty = true;
                p->applyBonus(bonus, p->invited, true);
                codeOkAt = SDL_GetTicks(); play(uisound::UPD_READY);
            } else if (st == rank::OFFLINE || st == rank::NO_SERVER) { codeErrAt = SDL_GetTicks(); play(uisound::BUMP); }
        }
    }
    // ----- Xbox vinculadas -----
    int linkFocus = 0;  // 0 = botão "Mostrar código", 1 = teclado do código da outra Xbox
    rank::State linkLast = rank::IDLE, joinLast = rank::IDLE;
    string linkCode, linkErr, joinErr, joinName; uint64_t linkUntil = 0, linkErrAt = 0, joinOkAt = 0, syncedAt = 0, syncCheckAt = 0; bool syncClean = true;
    void startLink() {
        if (!p || !net || !p->active || linkLast == rank::LOADING) return;
        sync(true);  // o servidor precisa da fila do jogador (vai no mesmo ciclo, antes)
        net->linkNew(p->uid, p->key, p->text(true)); linkLast = rank::LOADING; linkCode.clear(); linkErrAt = 0;
        play(uisound::SELECT);
    }
    void pollLink() {
        const uint64_t now = SDL_GetTicks();
        {   // sincronização na resposta do envio
            int ver = 0; string blob, sent;
            if (net->takeSync(ver, blob, sent) && p->linked) {
                if (blob.empty()) {
                    if (!sent.empty()) p->baseText = sent;
                    if (ver != p->syncVer || !sent.empty()) { p->syncVer = ver; p->dirty = true; p->saveBase(); }
                } else {
                    prog::Progress B, Sv; Sv.parse(blob); B.parse(p->baseText.empty() ? blob : p->baseText);  // sem base (arquivo perdido): fica o maior, nunca o dobro
                    p->mergeFrom(B, Sv); p->baseText = blob; p->syncVer = ver; p->saveBase();
                    syncedAt = now; accentDirty = true; syncCheckAt = 0;
                    if (p->text(true) != blob) submitSoonAt = now + 35000;  // manda o progresso já junto
                    LOG("progresso: sincronizado com a outra Xbox (versao %d)", ver);
                }
            }
        }
        string code, err, sent; int ver = 0, secs = 0;
        const rank::State ls = net->linkStatus(code, ver, secs, sent, err);
        if (ls != linkLast) {
            linkLast = ls;
            if (ls == rank::READY) {
                p->linked = true; p->syncVer = ver; p->baseText = sent; p->dirty = true; p->saveBase();
                linkCode = code; linkUntil = now + uint64_t(std::max(60, secs)) * 1000; play(uisound::UPD_READY);
            } else if (ls == rank::OFFLINE || ls == rank::NO_SERVER) { linkErrAt = now; linkErr = err; play(uisound::BUMP); }
        }
        rank::Joined j;
        const rank::State js = net->joinStatus(j, err);
        if (js != joinLast) {
            joinLast = js;
            if (js == rank::READY) {
                p->adopt(j.uid, j.key, j.ver, j.prog);
                joinName = j.name; joinOkAt = now; codeLen = 0; accentDirty = true; syncCheckAt = 0;
                net->setUid(p->uid);
                submitted = -1; submitAt = 0;
                play(uisound::UPD_READY);
                LOG("progresso: vinculado a outra Xbox (versao %d)", j.ver);
            } else if (js == rank::OFFLINE || js == rank::NO_SERVER) { codeErrAt = now; joinErr = err; play(uisound::BUMP); }
        }
    }
    // Esperando um código? (aba Convidar aberta, ainda sem convite, sem pedido em andamento)
    bool wantsCode() const {
        if (!open || !p || !p->active || !net) return false;
        if (tab == TAB_LINK) return linkFocus == 1 && joinLast != rank::LOADING && !joinOkAt;
        return !p->referred && tab == TAB_INVITE && net->referStatus() != rank::LOADING;
    }
    void typeChar(int idx) {
        if (codeLen >= prog::CODE_LEN) return;
        codeIn[codeLen++] = idx; codeTypedAt = SDL_GetTicks(); codeErrAt = 0;
        play(uisound::MOVE, 1.15f);
        if (codeLen == prog::CODE_LEN) sendCode();  // completou: envia sozinho
    }
    // Texto vindo do celular: maiúsculas, só os caracteres válidos (espaços e traços somem), até 8.
    void typeCode(const string& text) {
        codeLen = 0;
        for (char ch : text) {
            const char up = char(std::toupper(static_cast<unsigned char>(ch)));
            const char* at = std::strchr(prog::CODE_ABC, up);
            if (up && at && codeLen < prog::CODE_LEN) codeIn[codeLen++] = int(at - prog::CODE_ABC);
        }
        codeTypedAt = SDL_GetTicks(); codeErrAt = 0;
        if (codeLen == prog::CODE_LEN) sendCode(); else { codeErrAt = SDL_GetTicks(); play(uisound::BUMP); }
    }
    void sendCode() {
        if (!p || !net || codeLen < prog::CODE_LEN) return;
        string code;
        for (int i = 0; i < prog::CODE_LEN; ++i) code += prog::CODE_ABC[codeIn[i]];
        if (tab == TAB_LINK) {  // código de outra Xbox
            if (joinLast == rank::LOADING) return;
            net->join(code, p->uid, p->key); joinLast = rank::LOADING; play(uisound::SELECT);
            return;
        }
        if (p->referred) return;
        if (net->referStatus() == rank::LOADING) return;
        sync(true);  // o servidor precisa da fila do jogador antes do convite (vai no mesmo ciclo, antes)
        net->refer(p->uid, p->key, code);
        referLast = rank::LOADING; play(uisound::SELECT);
    }
    void sync(bool now = false) {
        pollInvites();
        if (!p || !net || !p->active || !p->welcomed) return;
        uint64_t t = SDL_GetTicks();
        const bool soon = submitSoonAt && t >= submitSoonAt;
        if (!now && !soon && (t - submitAt < 600000 || (!p->linked && submitted == p->xp && net->accepted() == p->xp)) && !(submitAt == 0 && t > 30000)) return;  // falhou: tenta de novo em 10 min; vinculada: confere a outra Xbox
        submitAt = t; submitted = p->xp; submitSoonAt = 0;
        rank::Snapshot s; s.uid = p->uid; s.key = p->key; s.name = p->displayName(); s.xp = p->xp; s.level = p->level();
        s.streak = p->streak; s.week = p->week; s.weekXp = p->weekXp; s.frame = p->frame; s.title = p->title; s.version = version;
        s.videos = p->videos; s.minutes = p->minutes; s.best = p->best; s.ach = p->ach; s.act = p->activeWeek();
        s.linked = p->linked; s.pver = p->syncVer;
        if (p->linked) { string tx = p->text(true); if (tx != p->baseText) s.prog = std::move(tx); }
        net->submit(s);
        if (now) { net->request(rank::WEEK, true); net->request(rank::GLOBAL, true); net->request(rank::LEAGUE, true); }
    }

    gfx::Gfx* lastG = nullptr;  // para a navegação usar o mesmo layout do último desenho
    float contentX() const { return ui::X0; }
    float contentW() const { return ui::W - ui::X0 - 48; }
    float contentTop(gfx::Gfx& g) const { return 104 + std::max(40.f, g.fonts[ui::F_SMALL].lineH + 16) + 20; }

    // 0: não está aberta; 1: tratou; 2: pediu o menu lateral (← na primeira aba).
    int input(Input& in, i18n::Lang lang) {
        if (!open || !p) return 0;
        if (!p->active) {  // sem sessão: só o botão de entrar
            if (in.hit(Input::A)) { loginRequested = true; play(uisound::SELECT); }
            if (in.hit(Input::B)) { close(); in.clear(); return 2; }
            if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); in.clear(); return 2; }
            in.clear();
            return 1;
        }
        if (profOpen) { profileInput(in); in.clear(); return 1; }
        auto prevTab = [&]() { setFlat(flatPos() - 1); };
        auto nextTab = [&]() { setFlat(flatPos() + 1); };
        if (in.hit(Input::LB)) { const int gr = (group + GROUPS - 1) % GROUPS; setView(gr, gsub[gr]); }
        if (in.hit(Input::RB)) { const int gr = (group + 1) % GROUPS; setView(gr, gsub[gr]); }
        {   // Vistas da aba: Y avança; LT/RT voltam e avançam.
            const int n = subCount(group);
            if (in.hit(Input::LT)) { if (n > 1) setView(group, (gsub[group] + n - 1) % n); else play(uisound::BUMP); }
            if (in.hit(Input::RT)) { if (n > 1) setView(group, (gsub[group] + 1) % n); else play(uisound::BUMP); }
            if (n > 1 && !(codeLen > 0 && (tab == TAB_INVITE || tab == TAB_LINK)) && in.hit(Input::Y)) setView(group, (gsub[group] + 1) % n);
        }
        if (tab == TAB_FRIENDS && frReactOpen && in.hit(Input::B)) { frReactOpen = false; play(uisound::BACK); return 0; }
        if (in.hit(Input::B)) {  // um passo para trás antes de fechar
            if (tab == TAB_FRIENDS && frFocus) { frFocus = 0; frRemoveArm = false; play(uisound::BACK); in.clear(); return 1; }
            if (group == 2 && coRow == 1) { coRow = 0; play(uisound::BACK); in.clear(); return 1; }
            if (group == 0 && tab == 0) { setView(0, 0, false); play(uisound::BACK); in.clear(); return 1; }
            close(); in.clear(); return 2;
        }
        if (group == 0 || group == 2 || tab == TAB_FRIENDS) {
            const bool menu = group == 2 ? collectionInput(in, lang) : tab == TAB_FRIENDS ? friendsInput(in) : tab == TAB_TODAY ? todayInput(in, lang) : wayInput(in);
            in.clear(); return menu ? 2 : 1;
        }
        if (tab == TAB_INVITE) {
            const bool typing = wantsCode();
            const int col = keySel % KEY_COLS, row = keySel / KEY_COLS;
            if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (typing && col > 0) { --keySel; play(uisound::MOVE); } else prevTab(); }
            if (in.hit(Input::RIGHT) && typing) { if (col < KEY_COLS - 1) { ++keySel; play(uisound::MOVE); } else play(uisound::BUMP); }
            if (in.hit(Input::UP) && typing) { if (row > 0) { keySel -= KEY_COLS; play(uisound::MOVE); } else play(uisound::BUMP); }
            if (in.hit(Input::DOWN) && typing) { if (row < KEY_ROWS - 1) { keySel += KEY_COLS; play(uisound::MOVE); } else play(uisound::BUMP); }
            if (typing && in.hit(Input::A)) { if (codeLen < prog::CODE_LEN) typeChar(keySel); else sendCode(); }
            if (typing && in.hit(Input::X) && codeLen > 0) { --codeLen; codeErrAt = 0; play(uisound::BACK); }
            if (typing && in.hit(Input::Y) && codeLen > 0) { codeLen = 0; codeErrAt = 0; play(uisound::BACK); }
        } else if (tab == TAB_LINK) {
            if (linkFocus == 0) {
                if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); prevTab(); }
                if (in.hit(Input::RIGHT)) { linkFocus = 1; play(uisound::MOVE); }
                if (in.hit(Input::A)) { if (!linkCode.empty() && SDL_GetTicks() < linkUntil) play(uisound::BUMP); else startLink(); }
            } else {
                const bool typing = wantsCode();
                const int col = keySel % KEY_COLS, row = keySel / KEY_COLS;
                if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (typing && col > 0) { --keySel; play(uisound::MOVE); } else { linkFocus = 0; play(uisound::MOVE); } }
                if (in.hit(Input::RIGHT) && typing) { if (col < KEY_COLS - 1) { ++keySel; play(uisound::MOVE); } else play(uisound::BUMP); }
                if (in.hit(Input::UP) && typing) { if (row > 0) { keySel -= KEY_COLS; play(uisound::MOVE); } else play(uisound::BUMP); }
                if (in.hit(Input::DOWN) && typing) { if (row < KEY_ROWS - 1) { keySel += KEY_COLS; play(uisound::MOVE); } else play(uisound::BUMP); }
                if (typing && in.hit(Input::A)) { if (codeLen < prog::CODE_LEN) typeChar(keySel); else sendCode(); }
                if (typing && in.hit(Input::X) && codeLen > 0) { --codeLen; codeErrAt = 0; play(uisound::BACK); }
                if (typing && in.hit(Input::Y) && codeLen > 0) { codeLen = 0; codeErrAt = 0; play(uisound::BACK); }
            }
        } else if (tab == 1 || tab == 2 || tab == TAB_FBOARD) boardInput(in, prevTab, nextTab);
        in.clear();
        return 1;
    }

    // ----- Início: fileira "Para ti hoy" (baú, meta ou missão mais perto, liga) -----
    static constexpr int STRIP_N = 3;
    bool stripAsked = false;
    float stripH(gfx::Gfx& g) const {
        if (p && !p->active) return std::max(78.f, g.fonts[ui::F_KEY].lineH + g.fonts[ui::F_TINY].lineH + 34);
        return std::max(64.f, g.fonts[ui::F_SMALL].lineH + g.fonts[ui::F_TINY].lineH + 30);
    }
    int stripCount() const { return p && !p->active ? 1 : STRIP_N; }
    void stripAction(int i) {
        if (p && !p->active) { loginRequested = true; return; }
        if (!p || !p->active) return;
        if (i == 0) { if (p->chestAvailable()) showChest(); else show(); }
        else if (i == 1) show();
        else { show(); setView(1, 0, false); }
    }
    // Sem sessão: faixa com o presente de boas-vindas (A abre o login).
    void drawGuestBand(gfx::Gfx& g, i18n::Lang lang, double t, float x, float y, float w, bool focus) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float h = stripH(g), kH = g.fonts[ui::F_KEY].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f);
        if (focus) {
            if (!ui::reduced()) gfx::rect(g, x - 6, y - 6, w + 12, h + 12, ui::alpha(ui::A1, 0.22f), 24, 12);
            gfx::rect(g, x - 3, y - 3, w + 6, h + 6, rgb(0xffffff), 21);
        }
        gfx::hgrad(g, x, y, w, h, rgb(0x3b0a17), rgb(0x0d1b2e), 18);
        if (!ui::reduced()) {  // brilho que atravessa
            const float k = float(std::fmod(t, 3.2) / 1.9);
            if (k < 1) gfx::hgrad(g, x + (w - 120) * k, y, 120, h, ui::alpha(rgb(0xffffff), 0), ui::alpha(rgb(0xffffff), 0.07f * (1 - std::abs(k - 0.5f) * 2)), 0);
        }
        const float ph = float(std::fmod(t, 3.0)), wig = !ui::reduced() && ph < 0.45f ? float(std::sin(t * 40)) * 4 * (1 - ph / 0.45f) : 0;
        const float ix = x + 50, iy = y + h / 2;
        if (!ui::reduced()) circle(g, ix, iy, 34, ui::alpha(rgb(0xf59e0b), 0.16f + 0.06f * float(std::sin(t * 2))), 16);
        chestIcon(g, ix + wig, iy + 3, 21, rgb(0x9a3412), rgb(0xfbbf24), 0, 1);
        // botão à direita, vantagens no meio (só se couber)
        const char* btn = tr(K::ProgSignInBtn);
        const float bw = gfx::textWidth(g, ui::F_SMALL, btn) + 92, bx = x + w - 20 - bw;
        notices::bigButton(g, bx, y + (h - 52) / 2, "A", XA, btn, true, 1);
        const K perks[3] = {K::ProgPerkLeague, K::ProgPerkStreak, K::ProgPerkChest};
        float pw[3], pwSum = 0; for (int i = 0; i < 3; ++i) { pw[i] = gfx::textWidth(g, ui::F_TINY, tr(perks[i])) + 46; pwSum += pw[i] + 8; }
        const float tx = x + 96;
        const string body = guestXp() > 0 ? fmtN(tr(K::ProgBandBody), guestXp()) : string(tr(K::ProgBandBody0));
        const float textW = std::max(gfx::textWidth(g, ui::F_KEY, tr(K::ProgBandTitle)), gfx::textWidth(g, ui::F_TINY, body));
        const bool showPerks = bx - 16 - pwSum > tx + std::min(textW, 420.f) + 16;
        const float tEnd = showPerks ? bx - 16 - pwSum : bx - 16;
        const float ty = y + (h - kH - 6 - tH) / 2;
        gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, tr(K::ProgBandTitle), tEnd - tx), tx, ty, ui::TEXT);
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, body, tEnd - tx), tx, ty + kH + 6, gold);
        if (showPerks) {
            float px = bx - 16 - pwSum + 8; const float pH = tH + 22, py = y + (h - pH) / 2;
            for (int i = 0; i < 3; ++i) {
                gfx::rect(g, px, py, pw[i], pH, Color{0, 0, 0, 0.45f}, 12);
                const float icx = px + 18, icy = py + pH / 2;
                if (i == 0) shieldIcon(g, icx, icy, 9, rgb(0xfbbf24), rgb(0x3b2a0a));
                else if (i == 1) flame(g, icx, icy, 10, rgb(0xff7a00), gold, t);
                else chestIcon(g, icx, icy + 1, 8, rgb(0x9a3412), rgb(0xfbbf24), 0, 1);
                gfx::text(g, ui::F_TINY, tr(perks[i]), px + 34, py + (pH - tH) / 2, ui::TEXT);
                px += pw[i] + 8;
            }
        }
    }
    void drawHomeStrip(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y, float w, int focus) {
        if (p && !p->active) { drawGuestBand(g, lang, t, x0, y, w, focus >= 0); return; }
        if (!p || !p->active) return;
        if (net && !stripAsked) { stripAsked = true; net->request(rank::LEAGUE); net->request(rank::WEEK); }  // liga para a 3ª tarjeta
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float gap = 16, cw = (w - 2 * gap) / STRIP_N, h = stripH(g);
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f), green = rgb(0x4ade80);
        for (int i = 0; i < STRIP_N; ++i) {
            const float x = x0 + i * (cw + gap), ix = x + 34, iy = y + h / 2;
            const bool f = i == focus;
            if (f) {
                if (!ui::reduced()) gfx::rect(g, x - 6, y - 6, cw + 12, h + 12, ui::alpha(ui::A1, 0.22f), 20, 12);
                gfx::rect(g, x - 3, y - 3, cw + 6, h + 6, rgb(0xffffff), 19);
            }
            gfx::rect(g, x, y, cw, h, f ? ui::SURFACE2 : ui::SURFACE, 16);
            string title, line, rew, shortT; Color rewC = gold, lineC = ui::MUTED; float bar = -1; Color barC = ui::A1;
            const bool compact = cw < 330;  // telas 4:3 / TV SD: textos curtos, sem coluna de prêmio
            if (i == 0) {  // Baú
                const bool any = p->chestAvailable();
                if (any) {
                    gfx::hgrad(g, x, y, cw * 0.75f, h, ui::alpha(gold, 0.16f), ui::alpha(gold, 0), 16);
                    if (!ui::reduced()) {  // brilho que passa
                        const float k = float(std::fmod(t, 3.0) / 1.2);
                        if (k < 1) gfx::hgrad(g, x + (cw - 60) * k, y, 60, h, ui::alpha(gold, 0), ui::alpha(gold, 0.14f * (1 - std::abs(k - 0.5f) * 2)), 0);
                    }
                }
                const float wig = any && !ui::reduced() && std::fmod(t, 3.0) < 0.45 ? float(std::sin(t * 40)) * 3 * float(1 - std::fmod(t, 3.0) / 0.45) : 0;
                if (any && !ui::reduced()) circle(g, ix, iy, 22, ui::alpha(gold, 0.12f), 10);
                chestIcon(g, ix + wig, iy + 2, 15, any ? rgb(0x9a3412) : rgb(0x57534e), any ? rgb(0xfbbf24) : rgb(0xa8a29e), any ? 0 : 0.5f, 1);
                if (any) {
                    title = tr(K::ProgChestHome);
                    line = p->chestReady() ? fmtN(tr(K::ProgChestDay), p->chestNextRun()) : fmtN(tr(K::ProgChestExtra), p->chestKeys);
                    if (p->chestReady() && p->chestNextRun() == prog::CHEST_DAYS) lineC = gold;
                    rew = tr(K::ProgOpen); shortT = line;
                } else { title = tr(K::ProgChestDone); line = p->date.valid ? fmtS(tr(K::ProgChestIn), prog::countdown(prog::secsToMidnight())) : string(tr(K::ProgChestBack)); }
            } else if (i == 1) {  // Meta de hoje ou a missão mais perto
                if (!p->goalDone) {
                    const float fr = clamp01(float(p->todayXp) / prog::DAILY_GOAL);
                    ring(g, ix, iy, 17, fr, ui::A1, ui::SURFACE2, 4);
                    gfx::text(g, ui::F_TINY, std::to_string(int(fr * 100)) + "%", ix, iy - tH / 2, ui::TEXT, 1);
                    title = string(tr(K::ProgDailyGoal)) + "  " + std::to_string(std::min(p->todayXp, prog::DAILY_GOAL)) + " / " + std::to_string(prog::DAILY_GOAL);
                    bar = fr; barC = ui::A1; shortT = std::to_string(std::min(p->todayXp, prog::DAILY_GOAL)) + " / " + std::to_string(prog::DAILY_GOAL) + " " + tr(K::ProgXp);
                } else {
                    int best = -1; float bf = -1;
                    for (int m = 0; m < prog::MISSION_COUNT; ++m) {
                        if (p->missionDone(m)) continue;
                        const prog::Mission mi = p->mission(m);
                        const float fr = float(std::min(p->missionValue(mi.kind), mi.target)) / float(std::max(1, mi.target));
                        if (fr > bf) { bf = fr; best = m; }
                    }
                    if (best >= 0) {
                        const prog::Mission mi = p->mission(best);
                        missionIcon(g, mi.kind, ix, iy, 17, t, 1);
                        title = missionText(mi, lang); bar = bf; barC = rgb(missionColor(mi.kind));
                        rew = "+" + std::to_string(mi.xp) + " " + tr(K::ProgXp); shortT = rew;
                    } else {
                        circle(g, ix, iy, 17, green); check(g, ix, iy, 12, ui::INK);
                        title = tr(K::ProgWhyMissionAll); line = tr(K::ProgMissionsReset);
                    }
                }
            } else {  // Liga
                string lt; bool done = false;
                if (net) {
                    const rank::Board lb = net->board(rank::LEAGUE);
                    if (lb.state == rank::READY && lb.league >= 0 && lb.myRank > 0) {
                        const auto& lg = prog::leagueInfo(lb.league);
                        shieldIcon(g, ix, iy, 15, rgb(lg.c1), rgb(lg.c2));
                        title = string(tr(K::ProgLeague)) + " " + lg.name.get(lang) + "  ·  #" + std::to_string(lb.myRank);
                        shortT = string(lg.name.get(lang)) + "  ·  #" + std::to_string(lb.myRank);
                        if (lb.promote > 0 && lb.myRank <= lb.promote) { line = tr(K::ProgInPromo); lineC = green; rew = "\xE2\x96\xB2"; rewC = green; }
                        else for (const auto& r : lb.rows) if (r.rank == lb.myRank - 1) { line = fmtN(tr(K::ProgToPass), std::max(1, r.score - lb.myScore + 1)) + " " + r.name; break; }
                        done = true;
                    } else {
                        const rank::Board wb = net->board(rank::WEEK);
                        if (wb.state == rank::READY && wb.myRank > 0) { trophy(g, ix, iy + 2, 14, gold, ui::SURFACE); title = string(tr(K::ProgWeekly)) + "  ·  #" + std::to_string(wb.myRank); done = true; }
                    }
                }
                if (!done) { trophy(g, ix, iy + 2, 14, gold, ui::SURFACE); title = tr(K::ProgJoinLeague); }
                if (line.empty()) line = tr(K::ProgWeekReset);
            }
            if (compact) {
                if (!shortT.empty()) title = shortT;
                if (i == 0 && !rew.empty()) { line = rew; lineC = gold; }
                rew.clear();
            }
            const float rewW = rew.empty() ? 0 : gfx::textWidth(g, ui::F_SMALL, rew) + 12;
            const float tx = x + (compact ? 58 : 64), tw = cw - (compact ? 58 : 64) - (compact ? 10 : 16) - rewW;
            const float ty = y + (h - sH - 6 - (bar >= 0 ? 6 : tH)) / 2;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, title, tw), tx, ty, ui::TEXT);
            if (bar >= 0) {
                gfx::rect(g, tx, ty + sH + 6, tw, 6, ui::BG, 3);
                if (bar > 0) gfx::rect(g, tx, ty + sH + 6, std::max(6.f, tw * bar), 6, barC, 3);
            } else if (!line.empty()) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, line, tw), tx, ty + sH + 6, lineC);
            if (!rew.empty()) gfx::text(g, ui::F_SMALL, rew, x + cw - 16, y + (h - sH) / 2, rewC, 2);
        }
    }

    // ----- Boas-vindas -----
    bool welcomeInput(Input& in) {
        if (!welcomeOpen) return false;
        if (in.hit(Input::A) || in.hit(Input::START) || in.hit(Input::B)) {
            welcomeOpen = false; if (p) p->welcome(); play(uisound::UPD_READY);
        }
        in.clear();
        return true;
    }
    void showWelcome() { welcomePending = false; welcomeOpen = true; welcomeAt = SDL_GetTicks(); play(uisound::UPD_FOUND); }

    // ----- Avisos -----
    // Junta os eventos da sessão: vários "+2 EXP" seguidos viram um só.
    // chipVisible: na Home o chip do cabeçalho mostra a EXP e a subida de nível; os avisos pequenos não aparecem.
    void pump(bool canShow, bool chipShown = false) {
        if (!p) return;
        for (auto& e : p->events) {
            if (e.why == prog::R_CHEST && e.level <= e.oldLevel) continue;  // a janela do baú já mostra
            bool levelUp = e.level > e.oldLevel;
            const bool special = e.why == prog::R_MISSION || e.why == prog::R_ACHIEVE || e.why == prog::R_UPDATE || e.why == prog::R_PASS || e.why == prog::R_SHIELD || e.why == prog::R_LOST
                || e.why == prog::R_COMBO || e.why == prog::R_HAPPY || e.why == prog::R_RISK || e.why == prog::R_SAVED || e.why == prog::R_SPIN;
            if (!levelUp && !special && !chipShown && showing && queue.empty() && cur.plain()) {
                const uint64_t at = SDL_GetTicks(); xpFrom = shownXp(at); cur.xp += e.xp; cur.why = e.why; ++cur.extra; xpGainAt = xpBurstAt = at; cur.at = std::min(cur.at, at - uint64_t(LAND_MS) - 100); cur.until = at + holdMs(cur);
                announce(nsound::XP, haptics::N_XP, nextCombo(), false); continue;
            }
            if (!levelUp && !special && !queue.empty() && queue.back().level <= queue.back().oldLevel && !queue.back().season && !queue.back().special()) { queue.back().xp += e.xp; continue; }  // um aviso só com a soma
            Toast t; t.xp = e.xp; t.why = e.why; t.level = e.level; t.oldLevel = e.oldLevel; t.item = e.item; queue.push_back(t);
        }
        p->events.clear();
        if (canShow && p->canSpin() && spinToldDay != p->date.day && !spinOpen && !open && p->todayXp > 0) {  // 8.1.5: después de la primera EXP del día
            spinToldDay = p->date.day; Toast t; t.why = prog::R_SPIN; t.item = -1; t.level = t.oldLevel = p->level(); queue.push_back(t);
        }
        watchLeague();
        watchFriends();
        if (p && p->active && p->welcomed && p->date.valid) {  // a contagem chegou a zero com o app aberto: avisa uma vez
            const int ready = p->chestReady() ? 1 : 0;
            if (ready && chestWas == 0 && chestAsked && !chestOpen && !(open && tab == TAB_TODAY)) noteUI(N_CHEST);
            chestWas = ready;
        }
        if (canShow && !nearDone && p->active && p->welcomed && !chestOpen) {  // uma vez por sessão: falta pouco para o próximo nível
            nearDone = true;
            const int L = p->level(), need = prog::xpAt(L + 1) - prog::xpAt(L), left = prog::xpAt(L + 1) - p->xp;
            if (L < prog::MAX_LEVEL && left > 0 && left <= std::max(15, need / 5)) noteUI(N_NEAR, left);
        }
        if (greetSeason) { Toast t; t.season = greetSeason; queue.insert(queue.begin(), t); greetSeason = 0; }
        const uint64_t now = SDL_GetTicks();
        if (chipShown) {
            queue.erase(std::remove_if(queue.begin(), queue.end(), [](const Toast& q) { return !q.season && !q.special() && q.level <= q.oldLevel; }), queue.end());
            if (showing && !cur.season && !cur.special() && cur.level <= cur.oldLevel) showing = false;
        }
        if (showing && now >= cur.until) showing = false;
        // Con el chip a la vista, la subida de nivel espera a que la barra se llene.
        const bool filling = chipShown && !queue.empty() && queue.front().level > queue.front().oldLevel && (lvPending || (chipTarget >= 0 && p->xp > chipTarget));
        if (!showing && canShow && !queue.empty() && !filling) {
            cur = queue.front(); queue.erase(queue.begin()); cur.at = xpGainAt = now; cur.until = now + holdMs(cur); showing = true; xpFrom = 0; xpBurstAt = 0;
            if (cur.plain()) { cur.extra = 1; announce(nsound::XP, haptics::N_XP, nextCombo()); }
            else if (!cur.season && cur.level > cur.oldLevel) { if (notes) notes->play(nsound::LEVEL, 0, .01f); haptics::play(haptics::N_LEVEL); }
            else { const Look k = look(cur, i18n::Lang::EN); announce(k.sound, k.feel); }
        }
        if (!canShow && showing && now - cur.at > 600) showing = false;  // abriu um vídeo: o resto espera
    }
    static uint64_t holdMs(const Toast& t) { return t.season || t.level > t.oldLevel || t.notice() ? 4400 : t.special() ? 4000 : 2800; }
    int shownXp(uint64_t now) const { const float start = float(now - xpGainAt) - (xpFrom || ui::reduced() ? 0.f : LAND_MS); return xpFrom + int((cur.xp - xpFrom) * easeOut(ui::fxOff() ? 1.f : start / 420.f) + .5f); }
    // Liga: resultado da semana passada (uma vez por semana) e "fulano passou você" (comparando com a última posição vista).
    void watchLeague() {
        if (!p || !net || !p->active || !p->welcomed) return;
        const uint64_t now = SDL_GetTicks();
        if (now - leagueReadAt < 2000) return;
        leagueReadAt = now;
        const rank::Board b = net->board(rank::LEAGUE);
        leagueOn = b.state == rank::READY && b.league >= 0;
        if (!leagueOn || b.players <= 0 || b.myRank <= 0) return;
        if (b.result != 0 && p->lgSeen != p->week) { p->lgSeen = p->week; p->dirty = true; noteUI(b.result > 0 ? N_LEAGUE_UP : N_LEAGUE_DOWN, b.league); }
        if (p->lgWeek == p->week && p->lgRank > 0 && b.myRank > p->lgRank && b.myRank >= 2) {
            string who; for (auto& r : b.rows) if (r.rank == b.myRank - 1) who = r.name;
            if (!who.empty()) noteUI(N_PASSED, 0, who);
        }
        if (p->lgWeek != p->week || p->lgRank != b.myRank) { p->lgWeek = p->week; p->lgRank = b.myRank; p->dirty = true; }
    }

    static K reasonKey(prog::Reason r) {
        switch (r) {
        case prog::R_DAILY: return K::ProgWhyDaily;
        case prog::R_STREAK: return K::ProgWhyStreak;
        case prog::R_WATCH: return K::ProgWhyWatch;
        case prog::R_VIDEO: return K::ProgWhyVideo;
        case prog::R_GOAL: return K::ProgWhyGoal;
        case prog::R_WELCOME: return K::ProgWhyWelcome;
        case prog::R_GUIDE: return K::ProgWhyGuide;
        case prog::R_GUIDE_DONE: return K::ProgGuideDone;
        case prog::R_INVITE: return K::ProgWhyInvite;
        case prog::R_MISSION: return K::ProgWhyMission;
        case prog::R_ACHIEVE: return K::ProgWhyAchieve;
        case prog::R_UPDATE: return K::ProgWhyUpdate;
        case prog::R_CHEST: return K::ProgWhyChest;
        case prog::R_PASS: return K::ProgPass;
        case prog::R_DAYVIDEO: return K::ProgDayVideo;
        case prog::R_GUEST: return K::ProgGuestSaved;
        case prog::R_HEARTS: return K::ProgHeartsXp;
        case prog::R_SETTINGS: return K::ProgWhySettings;
        case prog::R_MUSIC: return K::MusicChallenge;
        case prog::R_FIRST: return K::ProgWhyFirstTry;
        case prog::R_SPIN: return K::SpinTitle;
        default: return K::ProgWhyGift;
        }
    }
    static K stepKey(int s) {
        const K keys[] = {K::ProgStep0, K::ProgStep1, K::ProgStep2, K::ProgStep3, K::ProgStep4};
        return keys[std::clamp(s, 0, 4)];
    }

    // Foto de perfil: efeitos do nível atrás, aro do nível (ou o objeto "Marco" equipado), a foto do YouTube (só a da
    // própria conta, com o nível numa pastilha) ou o emblema de sempre (center), e os efeitos da frente.
    template <class Center>
    void avatar(gfx::Gfx& g, float cx, float cy, float r, int level, int frame, bool me, double t, float a, Center&& center) {
        level = std::clamp(level, 1, prog::MAX_LEVEL);
        const bool frameOn = frame > 0 && frame < prog::FRAME_COUNT;
        const bool photo = me && hasPhoto && drawPhoto && hasPhoto();
        avatarBack(g, level, cx, cy, r, t, a, !frameOn && (avatarTier(level) > 0 || photo));
        if (frameOn) frameRing(g, frame, cx, cy, r, t, a);
        if (photo) {
            circle(g, cx, cy, r, ui::alpha(ui::SURFACE2, a));
            drawPhoto(g, cx, cy, r, a);
        } else center();
        avatarFront(g, level, cx, cy, r, t, a);
        if (photo) {  // nível numa pastilha embaixo à direita
            Color c1, c2, c3; avatarColors(level, c1, c2, c3);
            const string n = std::to_string(level);
            const int f = r > 34 ? ui::F_SMALL : ui::F_TINY;
            const float th = g.fonts[f].lineH, bh = th + 4, bw = std::max(bh, gfx::textWidth(g, f, n) + 12);
            const float bx = cx + r * 0.74f - bw / 2, by = cy + r * 0.74f - bh / 2;
            gfx::rect(g, bx - 2, by - 2, bw + 4, bh + 4, ui::alpha(ui::BG, a), bh / 2 + 2);
            gfx::rect(g, bx, by, bw, bh, ui::alpha(ui::SURFACE2, a), bh / 2);
            gfx::text(g, f, n, bx + bw / 2, by + 2, ui::alpha(ui::mix(c1, rgb(0xffffff), 0.25f), a), 1);
        }
    }

    // Emblema do rango: anel com as cores do rango e o número do nível.
    void emblem(gfx::Gfx& g, float cx, float cy, float r, int level, double t, float a, bool spin) {
        const auto& rk = prog::rankInfo(prog::rankOf(level));
        if (!ui::reduced()) circle(g, cx, cy, r + 10, ui::alpha(rgb(rk.c2), 0.18f * a), 14);
        gfx::vgrad(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(rk.c2), a), ui::alpha(rgb(rk.c1), a), r);
        circle(g, cx, cy, r * 0.8f, ui::alpha(ui::SURFACE, a));
        if (spin && !ui::reduced()) for (int i = 0; i < 6; ++i) {
            float ang = float(t) * 0.8f + i * 1.0471976f;
            circle(g, cx + std::cos(ang) * r * 0.9f, cy + std::sin(ang) * r * 0.9f, r * 0.05f, ui::alpha(rgb(0xffffff), 0.7f * a));
        }
        string n = std::to_string(level);
        const int f = r > 40 ? ui::F_BIG : ui::F_H2;
        gfx::text(g, f, n, cx, cy - g.fonts[f].lineH / 2 - 1, ui::alpha(ui::TEXT, a), 1);
    }

    // Primeiro objeto liberado entre os níveis (from, to], para o aviso de subida de nível.
    static string unlockedBetween(int from, int to, i18n::Lang lang) {
        if (avatarTier(to) > avatarTier(from))
            return string(i18n::get(lang, K::ProgAvatarFx)) + " \u00ab" + avatarInfo(avatarTier(to)).name.get(lang) + "\u00bb";
        for (int lv = from + 1; lv <= to; ++lv)
            for (int c = 0; c < prog::CAT_COUNT; ++c)
                for (int i = 0; i < prog::catCount(c); ++i)
                    if (prog::itemLevel(c, i) == lv) return prog::itemName(c, i, lang);
        return {};
    }
    static string groupDigits(int v) {
        string s = std::to_string(v), out;
        for (size_t i = 0; i < s.size(); ++i) { if (i && (s.size() - i) % 3 == 0) out += ' '; out += s[i]; }
        return out;
    }

    // ----- Chip do cabeçalho da Home (ao lado do logo) -----
    // Nível no anel, rango, barra e contador de EXP, racha e posição da semana. A EXP mostrada corre até a real:
    // ao ganhar, "+N EXP" sobe do chip, a barra brilha e soltam faíscas; ao subir de nível o anel pula, saem ondas
    // e raios dourados e um aviso desce embaixo do chip. Devolve a largura usada (0 = não coube).
    float drawChip(gfx::Gfx& g, i18n::Lang lang, double t, float x, float y, float maxW) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const float h = std::max(48.f, sH + tH + 22);
        if (!p || off) return 0;
        if (!p->active && guestXp() > 0) {  // convidado: anel dourado, barra listrada andando e a EXP esperando
            const string top = tr(K::ProgGuestChip), bottom = fmtN(tr(K::ProgGuestWaiting), guestXp());
            const float tw = std::max(gfx::textWidth(g, ui::F_TINY, top), gfx::textWidth(g, ui::F_TINY, bottom));
            const float w = std::min(maxW, h + 12 + std::max(tw, 150.f) + 18);
            if (w < h + 110) return 0;
            const Color gold = rgb(0xffd23f);
            gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.85f), h / 2);
            const float fr = float(guestXp()) / prog::Guest::MAX;
            ring(g, x + h / 2, y + h / 2, h / 2 - 6, fr, gold, ui::SURFACE2, 4);
            gfx::text(g, ui::F_SMALL, "?", x + h / 2, y + (h - sH) / 2, ui::TEXT, 1);
            const float tx = x + h + 8, bw = w - h - 26, by = y + (h - (2 * tH + 13)) / 2 + tH + 4;
            gfx::text(g, ui::F_TINY, top, tx, by - tH - 3, gold);
            gfx::rect(g, tx, by, bw, 5, ui::SURFACE2, 3);
            const float fw = std::max(5.f, bw * fr);
            gfx::rect(g, tx, by, fw, 5, rgb(0xb8860b), 3);
            const float off = ui::reduced() ? 0 : float(std::fmod(t * 24, 12.0));
            for (float sx = tx - 12 + off; sx < tx + fw - 3; sx += 12) gfx::rect(g, std::max(tx, sx), by, std::min(6.f, tx + fw - std::max(tx, sx)), 5, gold, 1);
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, bottom, bw), tx, by + 9, ui::MUTED);
            chipXp = -1; chipTarget = -1; chipDrawnAt = 0;
            return w;
        }
        if (!p->active) {
            const string msg = tr(K::ProgChipSignIn);
            const float w = std::min(maxW, gfx::textWidth(g, ui::F_SMALL, msg) + h + 26);
            if (w < h + 90) return 0;
            gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.85f), h / 2);
            circle(g, x + h / 2, y + h / 2, h / 2 - 7, ui::SURFACE2);
            lock(g, x + h / 2, y + h / 2 + 3, 8, ui::MUTED, ui::SURFACE2);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, msg, w - h - 22), x + h + 2, y + (h - sH) / 2, ui::MUTED);
            chipXp = -1; chipTarget = -1; chipDrawnAt = 0;
            return w;
        }
        // EXP mostrada: corre até a real em 0,7 s.
        if (chipTarget < 0 || p->xp < chipTarget) { chipXp = chipFrom = float(p->xp); chipTarget = p->xp; chipTweenAt = 0; }
        else if (p->xp > chipTarget) {
            const int gain = p->xp - chipTarget;
            floatAmount = (now - floatAt < 900 ? floatAmount : 0) + gain; floatAt = now;
            if (prog::levelOf(p->xp) > prog::levelOf(chipTarget)) { if (!lvPending) lvFrom = prog::levelOf(chipTarget); lvTo = prog::levelOf(p->xp); lvPending = true; }
            chipFrom = chipXp; chipTarget = p->xp; chipTweenAt = now;
            if (flyFromX >= 0 && !ui::reduced()) { flyAt = now; flyX0 = flyFromX; flyY0 = flyFromY; chipTweenAt = now + FLY_MS; floatAt = now + FLY_MS; flySound = true; }  // a barra enche quando a EXP chega
            else gainSound(now);
        }
        if (flySound && now >= chipTweenAt) { flySound = false; gainSound(now); }
        const float k = ui::fxOff() || !chipTweenAt ? 1.f : now < chipTweenAt ? 0.f : easeOut(float(now - chipTweenAt) / 700.f);
        chipXp = k >= 1 ? float(chipTarget) : chipFrom + (float(chipTarget) - chipFrom) * k;
        if (lvPending && k >= 1) { lvPending = false; lvAt = now; }  // el sonido y la escena los pone el aviso
        const int shown = int(chipXp + 0.5f), L = prog::levelOf(shown);
        const int a0 = prog::xpAt(L), a1 = prog::xpAt(L + 1);
        const float frac = L >= prog::MAX_LEVEL ? 1.f : clamp01(float(shown - a0) / float(std::max(1, a1 - a0)));
        // Posição da semana: pede a cada 10 min e lê a cada 2 s (a cópia da tabela tem trava).
        if (net && now - weekAskAt > 600000) { weekAskAt = now; net->request(rank::WEEK); net->request(rank::LEAGUE); }
        if (net && now - weekReadAt > 2000) { weekReadAt = now; auto b = net->board(rank::WEEK); weekPos = b.state == rank::READY ? b.myRank : weekPos; }
        // Medidas: sem espaço, some a posição e depois a racha.
        const auto& rk = prog::rankInfo(prog::rankOf(L));
        const string lvText = string(tr(K::ProgLevel)) + " " + std::to_string(L), rkText = string("  ·  ") + rk.name.get(lang);
        const string have = groupDigits(shown), need = " / " + groupDigits(a1) + " " + tr(K::ProgXp);
        const float infoW = std::max({140.f, gfx::textWidth(g, ui::F_SMALL, lvText + rkText), gfx::textWidth(g, ui::F_TINY, have + need)});
        const string streak = std::to_string(p->streak), wk = "#" + std::to_string(weekPos);
        const float streakW = 46 + gfx::textWidth(g, ui::F_SMALL, streak);
        const float wkW = weekPos > 0 ? 50 + gfx::textWidth(g, ui::F_SMALL, wk) + gfx::textWidth(g, ui::F_TINY, tr(K::ProgWeekShort)) : 0;
        const float er = h / 2 - 4;
        float w = 4 + 2 * er + 12 + infoW + 16;
        if (w > maxW) { chipDrawnAt = 0; return 0; }
        const bool showStreak = w + streakW <= maxW, showWeek = weekPos > 0 && w + streakW + wkW <= maxW;
        w += (showStreak ? streakW : 0) + (showWeek ? wkW : 0);
        chipX = x; chipY = y; chipW = w; chipH = h; chipDrawnAt = now;
        gfx::shadow(g, x, y + 4, w, h, h / 2, 16, 0.35f);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.94f), h / 2);
        // Emblema: anel de EXP (pontos) com o nível; moldura do jogador por fora.
        const float ecx = x + 4 + er, ecy = y + h / 2, le = lvAt ? float(now - lvAt) / 1000.f : 99.f;
        const float pop = ui::fxOff() || le >= 0.7f ? 1.f : 1 + 0.26f * std::sin(le / 0.7f * 3.14159f);
        const float R = er * pop;
        if (p->frame > 0) frameRing(g, p->frame, ecx, ecy, R - 2, t, 1);
        else circle(g, ecx, ecy, R, ui::SURFACE2);
        circle(g, ecx, ecy, R - 2, ui::BG);
        ring(g, ecx, ecy, R - 5.5f, frac, ui::A1, ui::alpha(ui::SURFACE2, 1), 2.4f, 44);
        gfx::text(g, ui::F_SMALL, std::to_string(L), ecx, ecy - sH / 2, ui::TEXT, 1);
        if (!ui::reduced() && le < 1.1f) {
            for (int wv = 0; wv < 2; ++wv) {  // duas ondas de pontos dourados
                const float kk = clamp01((le - wv * 0.18f) / 0.85f);
                if (kk <= 0 || kk >= 1) continue;
                const float rr = er + 4 + kk * er * 1.9f;
                for (int d = 0; d < 24; ++d) { const float ang = d * 0.2617994f; circle(g, ecx + std::cos(ang) * rr, ecy + std::sin(ang) * rr, 2.2f, ui::alpha(rgb(0xffd23f), 0.9f * (1 - kk))); }
            }
            if (le < 0.8f) {  // raios
                const float kk = le / 0.8f, r1 = er + 6 + kk * 16, r2 = r1 + 4 + 12 * (1 - kk);
                for (int d = 0; d < 12; ++d) {
                    const float ang = d * 0.5235988f, ca = std::cos(ang), sa = std::sin(ang);
                    gfx::triangle(g, ecx + ca * r1 - sa * 2, ecy + sa * r1 + ca * 2, ecx + ca * r1 + sa * 2, ecy + sa * r1 - ca * 2, ecx + ca * r2, ecy + sa * r2,
                                  ui::alpha(rgb(0xffd23f), 1 - kk));
                }
            }
        }
        // Texto, barra e contador
        const float ix = x + 4 + 2 * er + 12, ty = y + (h - sH - tH - 12) / 2;
        float lw = gfx::text(g, ui::F_SMALL, lvText, ix, ty, ui::TEXT);
        gfx::text(g, ui::F_SMALL, rkText, ix + lw, ty, rgb(rk.c2));
        const float by = ty + sH + 3, bw = infoW;
        gfx::rect(g, ix, by, bw, 6, ui::SURFACE2, 3);
        if (frac > 0) gfx::hgrad(g, ix, by, std::max(6.f, bw * frac), 6, ui::A1, ui::A2, 3);
        const float sinceGain = chipTweenAt && now >= chipTweenAt ? float(now - chipTweenAt) / 1000.f : 99.f;
        if (!ui::reduced() && sinceGain < 0.8f) {  // brilho que corre pela barra
            const float sx = ix + (bw * frac) * (sinceGain / 0.8f);
            gfx::hgrad(g, std::max(ix, sx - 30), by, 30, 6, ui::alpha(rgb(0xffffff), 0), ui::alpha(rgb(0xffffff), 0.6f * (1 - sinceGain / 0.8f)), 3);
        }
        if (!ui::reduced() && sinceGain < 0.6f) {  // faíscas na ponta da barra
            const float kk = sinceGain / 0.6f, ex = ix + bw * frac, ey = by + 3;
            for (int d = 0; d < 8; ++d) {
                const float ang = hash01(uint32_t(chipTweenAt) + d) * 6.2831853f, dist = 6 + kk * (14 + 10 * hash01(uint32_t(chipTweenAt) + 50 + d));
                circle(g, ex + std::cos(ang) * dist, ey + std::sin(ang) * dist, 2.2f * (1 - kk) + 0.5f, ui::alpha(rgb(0xfde68a), 1 - kk));
            }
        }
        const float hw = gfx::text(g, ui::F_TINY, have, ix, by + 9, ui::TEXT);
        gfx::text(g, ui::F_TINY, need, ix + hw, by + 9, ui::MUTED);
        float sx = ix + infoW + 16;
        if (showStreak) {
            gfx::rect(g, sx - 8, y + 12, 1, h - 24, ui::SURFACE2, 0);
            const bool lit = p->lastDay == p->date.day && p->streak > 0;
            flame(g, sx + 10, ecy, 9, lit ? rgb(0xff7a00) : ui::FAINT, lit ? rgb(0xffd23f) : ui::SURFACE2, ui::reduced() ? 0 : t);
            gfx::text(g, ui::F_SMALL, streak, sx + 24, ecy - sH / 2, ui::TEXT);
            sx += streakW;
        }
        if (showWeek) {
            gfx::rect(g, sx - 8, y + 12, 1, h - 24, ui::SURFACE2, 0);
            trophy(g, sx + 10, ecy + 1, 9, rgb(0xffd23f), ui::SURFACE);
            const float ww = gfx::text(g, ui::F_SMALL, wk, sx + 26, ecy - sH / 2, ui::TEXT);
            gfx::text(g, ui::F_TINY, tr(K::ProgWeekShort), sx + 32 + ww, ecy - tH / 2 + 1, ui::MUTED);
        }
        // "+N EXP" subindo ao lado do chip (sem tapar o texto do nível)
        if (flyAt && !ui::reduced()) {  // 6.7: esferas douradas em arco do cartão até o emblema
          const float el = float(now - flyAt);
          if (el > FLY_MS + 200) flyAt = 0;
          else for (int d = 0; d < 7; ++d) {
            const float kk = clamp01((el - d * 35.f) / float(FLY_MS - 6 * 35));
            if (kk <= 0 || kk >= 1) continue;
            const float e = kk * kk * (3 - 2 * kk), mx = (flyX0 + ecx) / 2 + (hash01(uint32_t(flyAt) + d) - .5f) * 120, my = std::min(flyY0, ecy) - 90 - d * 6;
            const float bx = (1 - e) * (1 - e) * flyX0 + 2 * (1 - e) * e * mx + e * e * ecx, by = (1 - e) * (1 - e) * flyY0 + 2 * (1 - e) * e * my + e * e * ecy;
            circle(g, bx, by, 11 - 4 * e, ui::alpha(rgb(0xffd23f), .25f), 6);
            circle(g, bx, by, 6 - 2 * e, rgb(0xfde68a));
          }
        }
        if (!ui::reduced() && floatAmount > 0 && now >= floatAt && now - floatAt < 1400) {
            const float kk = float(now - floatAt) / 1400.f, fa = kk < 0.15f ? kk / 0.15f : 1 - std::max(0.f, kk - 0.6f) / 0.4f;
            const string s = "+" + std::to_string(floatAmount) + " " + tr(K::ProgXp);
            const float fw = gfx::textWidth(g, ui::F_SMALL, s) + 18, fh = sH + 8;
            const float fx = x + w + 10 - (1 - easeOut(std::min(1.f, kk * 4))) * 14, fy = y + (h - fh) / 2 - kk * 14;
            gfx::rect(g, fx, fy, fw, fh, ui::alpha(rgb(0x3a2a05), 0.92f * fa), fh / 2);
            gfx::text(g, ui::F_SMALL, s, fx + 9, fy + 4, ui::alpha(rgb(0xffd23f), fa));
        }
        return w;
    }
    // Aviso de subida de nível embaixo do chip (3,4 s). Desenhar depois do conteúdo da Home.
    // La EXP que llega al chip del Inicio suena aquí, salvo que un aviso ya esté contando lo mismo.
    void gainSound(uint64_t now) { if (!queue.empty() || lvPending || (showing && now - cur.at < 1800)) return; announce(nsound::XP, haptics::N_XP, nextCombo(), false); }

    // Icono, colores, textos, sonido y vibración de cada aviso.
    struct Look { Card card; nsound::Id sound = nsound::XP; haptics::Kind feel = haptics::N_XP; };
    Look look(const Toast& q, i18n::Lang lang) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        Look o; Card& k = o.card; k.seed = uint32_t(q.at) | 1u; k.ach = achIcon;
        auto set = [&](int glyph, unsigned c, unsigned d, int bu, nsound::Id snd, haptics::Kind feel) { k.glyph = glyph; k.c = rgb(c); k.d = rgb(d); k.burst = bu; o.sound = snd; o.feel = feel; };
        auto gold = [&](int glyph, int bu, nsound::Id snd, haptics::Kind feel) { set(glyph, 0xf5a800, 0x9a5600, bu, snd, feel); };
        if (q.season) {
            const auto& s = prog::seasonInfo(q.season); int gl = GL_STAR;
            if (s.fx == prog::FX_BATS) gl = GL_PUMPKIN; else if (s.fx == prog::FX_HEARTS) gl = GL_HEART; else if (s.fx == prog::FX_SNOW) gl = GL_SNOW; else if (s.fx == prog::FX_BALLOONS) gl = GL_BALLOON;
            set(gl, s.c1, s.c2, s.fx == prog::FX_SNOW ? BU_SNOW : s.fx == prog::FX_HEARTS ? BU_HEART : BU_CONFETTI, nsound::SEASON, haptics::N_SEASON);
            k.title = s.greeting.get(lang); k.sub = tr(K::ProgDoubleXp); return o;
        }
        if (!q.notice()) {  // EXP: la cifra y de dónde sale
            k.xp = q.xp; k.title = tr(K::ProgXp); k.sub = tr(reasonKey(q.why));
            if (q.why == prog::R_MUSIC && q.item >= 10) {  // 7.1: juegos y combo de la Música
                static const K mk[7] = {K::MusicXpCombo, K::MusicDiscover, K::MusicQuiz, K::MusicRadio, K::MusicAlbum, K::MusicWeekly, K::MusicWeekly};  // 15 reto, 16 cofre
                k.sub = tr(mk[std::min(q.item - 10, 6)]);
            }
            if (q.why == prog::R_PASS) { set(GL_STAIRS, 0x8b4df2, 0x4a1c9c, BU_SPARK, nsound::PASS, haptics::N_PASS); k.sub = fmtN(tr(K::ProgPassReward), q.item); }
            else if (q.why == prog::R_MISSION) { set(GL_CHECK, 0x1fb57f, 0x0b5c3f, BU_CONFETTI, nsound::MISSION, haptics::N_MISSION); if (q.item == 3) k.sub = tr(K::ProgWhyMissionAll); }
            else if (q.why == prog::R_ACHIEVE && q.item >= 0) {
                const auto& in = prog::achInfo(q.item); set(GL_ACH, in.color, 0, BU_STAR, nsound::ACHIEVE, haptics::N_ACHIEVE); k.arg = q.item; k.d = ui::mix(rgb(in.color), rgb(0x000000), .48f); k.sub += string(": ") + in.name.get(lang);
            } else if (q.special()) gold(GL_STAR, BU_STAR, nsound::ACHIEVE, haptics::N_ACHIEVE);
            else gold(GL_STAR, BU_SPARK, nsound::XP, haptics::N_XP);
            return o;
        }
        string &head = k.title, &sub = k.sub;
        switch (q.why) {
        case prog::R_SHIELD:
            set(GL_SHIELD, 0x2f9df0, 0x0b4f85, BU_RING, nsound::SHIELD, haptics::N_SHIELD);
            head = tr(q.item > 0 ? K::ProgNoteShieldUsed : K::ProgNoteShieldGot);
            sub = string(tr(K::ProgShields)) + ": " + std::to_string(p ? p->shields : 0) + " / " + std::to_string(prog::MAX_SHIELDS);
            break;
        case prog::R_LOST: set(GL_ASHES, 0x6b6b78, 0x33333c, BU_SMOKE, nsound::LOST, haptics::N_LOST); head = fmtN(tr(K::ProgNoteLost), q.item); sub = tr(K::ProgNoteLostSub); break;
        // 8.1.5: combo, hora feliz, racha en peligro y ruleta
        case prog::R_COMBO: {
            set(GL_FLAME, 0xff7a1a, 0x9c3200, q.item >= prog::COMBO_MAX ? BU_FIRE : BU_SPARK, nsound::NEAR, haptics::N_NEAR);
            head = fmtS(tr(K::ComboNote), comboText(q.item, lang)); sub = tr(q.item >= prog::COMBO_MAX ? K::ComboMax : K::ComboSub); break;
        }
        case prog::R_HAPPY: {
            gold(GL_STAR, BU_GOLD, nsound::SEASON, haptics::N_SEASON);
            char hh[8]; std::snprintf(hh, sizeof hh, "%02d:00", (q.item + 1) % 24);
            head = tr(K::HappyNow); sub = fmtS(tr(K::HappySub), hh); break;
        }
        case prog::R_RISK: set(GL_WARN, 0xff7a00, 0x8a3300, BU_NONE, nsound::NEAR, haptics::N_NEAR); head = fmtN(tr(K::RiskNote), q.item); sub = tr(K::RiskSub); break;
        case prog::R_SAVED: set(GL_FLAME, 0xff7a1a, 0x9c3200, BU_FIRE, nsound::WIN, haptics::N_WIN); head = fmtN(tr(K::SavedNote), q.item); sub = tr(K::SavedSub); break;
        case prog::R_SPIN:
            gold(q.item == prog::SP_CHEST ? GL_CHEST : GL_STAR, BU_GOLD, nsound::CHEST, haptics::N_CHEST);
            if (q.item < 0) { head = tr(K::SpinReady); sub = tr(K::SpinReadySub); }
            else { head = tr(K::SpinWon); sub = spinName(q.item, lang); }
            break;
        case prog::R_PASS: {
            const int rw = prog::passReward(q.item);
            set(GL_STAIRS, 0x8b4df2, 0x4a1c9c, BU_STAR, nsound::PASS, haptics::N_PASS); head = fmtN(tr(K::ProgPassReward), q.item);
            if (rw == prog::PR_FRAME) { const int m = p ? p->date.m : 1; k.glyph = GL_FRAME; k.arg = prog::monthFrame(m); sub = string(tr(K::ProgUnlocked)) + ": " + prog::frameInfo(prog::monthFrame(m)).name.get(lang); }
            else if (rw == prog::PR_SHIELD) { k.glyph = GL_SHIELD; sub = tr(K::ProgNoteShieldGot); }
            else { k.glyph = GL_CHEST; sub = fmtN(tr(K::ProgChestExtra), p ? p->chestKeys : 0); }
            break;
        }
        default:
            switch (q.item) {
            case N_LEAGUE_UP: case N_LEAGUE_DOWN: {
                const auto& lg = prog::leagueInfo(q.extra); const bool up = q.item == N_LEAGUE_UP;
                if (up) { set(GL_CUP, lg.c2, 0, BU_STAR, nsound::WIN, haptics::N_WIN); k.d = ui::mix(rgb(lg.c2), rgb(0x000000), .5f); k.c = ui::mix(rgb(lg.c2), rgb(0x000000), .12f); }
                else set(GL_DOWN, 0x8a7a6d, 0x453a32, BU_NONE, nsound::LOST, haptics::N_LOST);
                head = fmtS(tr(up ? K::ProgNoteUp : K::ProgNoteDown), lg.name.get(lang)); sub = tr(K::ProgNoteLeagueSub);
                break;
            }
            case N_PASSED: set(GL_SWAP, 0xe84f45, 0x7d1a13, BU_NONE, nsound::PASSED, haptics::N_PASSED); head = fmtS(tr(K::ProgNotePassed), q.who); sub = tr(K::ProgNotePassedSub); break;
            case N_FR_PASSED: set(GL_SWAP, 0xe84f45, 0x7d1a13, BU_NONE, nsound::PASSED, haptics::N_PASSED); head = fmtS(tr(K::NoteFrPassed), q.who); sub = tr(K::NoteFrPassedSub); break;
            case N_NEAR: gold(GL_UP, BU_SPARK, nsound::NEAR, haptics::N_NEAR); head = fmtN(tr(K::ProgNoteNear), q.extra); sub = string(tr(K::ProgLevel)) + " " + std::to_string((p ? p->level() : 1) + 1); break;
            case N_FR_REQ: set(GL_FRIEND, 0xf0458a, 0x8c1848, BU_HEART, nsound::FRIEND, haptics::N_FRIEND); head = fmtS(tr(K::NoteFrReq), q.who); sub = tr(K::NoteFrReqSub); break;
            case N_FR_OK: set(GL_CHECK, 0x2fb350, 0x14692b, BU_HEART, nsound::FRIEND_OK, haptics::N_FRIEND_OK); head = fmtS(tr(K::NoteFrOk), q.who); sub = tr(K::NoteFrOkSub); break;
            case N_DUEL: set(GL_DUEL, 0xe5423a, 0x7d120b, BU_CLASH, nsound::DUEL, haptics::N_DUEL); head = fmtS(tr(K::NoteDuel), q.who); sub = tr(q.extra == 1 ? K::DuelStreakRule : K::DuelXpRule); break;
            case N_DUEL_END: {
                const int res = q.extra % 10;  // 0 perdi, 1 empate, 2 ganhei
                if (res == 2) gold(GL_CUP, BU_CONFETTI, nsound::WIN, haptics::N_WIN); else if (res == 1) set(GL_DUEL, 0x7c7c8a, 0x3a3a46, BU_SPARK, nsound::FRIEND, haptics::N_FRIEND); else set(GL_DOWN, 0x8a7a6d, 0x453a32, BU_NONE, nsound::LOST, haptics::N_LOST);
                head = fmtS(tr(res == 2 ? K::NoteDuelWon : res == 1 ? K::NoteDuelTie : K::NoteDuelLost), q.who);
                sub = res == 2 ? fmtN(tr(K::NoteDuelInvite), prog::INVITER_XP) : string(tr(K::NoteDuelAgain));
                break;
            }
            case N_SHARE: {  // who = nome + "\n" + título do vídeo
                const size_t nl = q.who.find('\n');
                set(GL_PLAY, 0xff2f4f, 0x8f0820, BU_SPARK, nsound::FRIEND, haptics::N_FRIEND); head = fmtS(tr(K::NoteShare), q.who.substr(0, nl));
                sub = nl == string::npos ? string(tr(K::NoteShareSub)) : q.who.substr(nl + 1); break;
            }
            case N_REACT: {
                static const K subs[4] = {K::ReactFire, K::ReactHeart, K::ReactStar, K::ReactGG}; const int e = std::clamp(q.extra, 0, 3);
                if (e == 0) set(GL_FLAME, 0xff7a1a, 0x9c3200, BU_FIRE, nsound::REACT, haptics::N_REACT); else if (e == 1) set(GL_HEART, 0xf0458a, 0x8c1848, BU_HEART, nsound::REACT, haptics::N_REACT);
                else if (e == 2) gold(GL_STAR, BU_GOLD, nsound::REACT, haptics::N_REACT); else set(GL_GG, 0x2fb350, 0x14692b, BU_CONFETTI, nsound::REACT, haptics::N_REACT);
                head = fmtS(tr(K::NoteReact), q.who); sub = tr(subs[e]); break;
            }
            default: set(GL_CHEST, 0xe09a1a, 0x7a3b06, BU_GOLD, nsound::CHEST, haptics::N_CHEST); head = tr(K::ProgNoteChest); sub = tr(K::ProgChest); break;
            }
        }
        return o;
    }
    void drawToast(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!showing || !p) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks(); if (now >= cur.until) return;
        const float el = float(now - cur.at), hold = float(cur.until - cur.at);
        if (!cur.season && cur.level > cur.oldLevel) {
            const int r0 = prog::rankOf(cur.oldLevel), r1 = prog::rankOf(cur.level); string sub;
            if (r1 != r0) sub = string(tr(K::ProgNewRank)) + ": " + prog::rankInfo(r1).name.get(lang);
            if (sub.empty()) { string un = unlockedBetween(cur.oldLevel, cur.level, lang); if (!un.empty()) sub = string(tr(K::ProgUnlocked)) + ": " + un; }
            if (sub.empty()) sub = "+" + std::to_string(cur.xp) + " " + tr(K::ProgXp);
            const auto& rk = prog::rankInfo(r1);
            drawLevelScene(g, cur.oldLevel, cur.level, tr(K::ProgLevelUp), sub, rgb(rk.c1), ui::mix(rgb(rk.c2), rgb(0x000000), .25f), el, hold, uint32_t(cur.at) | 1u, t);
            return;
        }
        Look k = look(cur, lang);
        if (k.card.xp > 0) k.card.shownXp = shownXp(now);
        if (cur.plain() && cur.extra > 1) { k.card.times = cur.extra; k.card.timesAge = float(now - xpGainAt); k.card.burstAge = float(now - xpBurstAt); k.card.seed = uint32_t(xpBurstAt) | 1u; if (cur.extra > 4) k.card.burst = BU_GOLD; }
        else if (k.card.glyph == GL_CHEST) k.card.burstAge = el - (ui::reduced() ? 0 : LAND_MS) - 400; else if (k.card.burst == BU_CLASH) k.card.burstAge = el - LAND_MS - 200;
        if (k.card.burstAge < 0 && (k.card.glyph == GL_CHEST || k.card.burst == BU_CLASH)) k.card.burst = BU_NONE;
        const float bottom = ui::H - 40 - noticeLift; drawCard(g, k.card, el, hold, bottom, t);
        noticeTop = bottom - cardHeight(g, k.card); noticeDrawnAt = now;
    }
#ifndef __XSDK__
    // Pruebas en la PC (XT_NOTICE=n): pone en la cola un aviso de muestra de cada tipo.
    void demo(int n) {
        if (n < 21) { queue.clear(); showing = false; }
        auto xp = [&](prog::Reason w, int v, int item = -1) { Toast t; t.xp = v; t.why = w; t.item = item; queue.push_back(t); };
        auto why = [&](prog::Reason w, int item) { Toast t; t.why = w; t.item = item; queue.push_back(t); };
        switch (n) {
        case 0: xp(prog::R_VIDEO, 10); break; case 1: xp(prog::R_MISSION, 60, 0); break; case 2: xp(prog::R_ACHIEVE, 25, 3); break; case 3: xp(prog::R_PASS, 10, 4); break;
        case 4: noteUI(N_CHEST); break; case 5: { Toast t; t.xp = 60; t.oldLevel = 29; t.level = 30; queue.push_back(t); break; }
        case 6: noteUI(N_NEAR, 40); break; case 7: why(prog::R_SHIELD, 0); break; case 8: why(prog::R_LOST, 12); break; case 9: noteUI(N_FR_REQ, 0, "Leo"); break; case 10: noteUI(N_FR_OK, 0, "Valeria"); break;
        case 11: noteUI(N_REACT, 0, "Nico"); break; case 12: noteUI(N_DUEL, 0, "Diego"); break; case 13: noteUI(N_DUEL_END, 2, "Diego"); break; case 14: noteUI(N_PASSED, 0, "Valeria"); break;
        case 15: { Toast t; t.season = prog::S_CHRISTMAS; queue.push_back(t); break; } case 16: noteUI(N_LEAGUE_UP, 2); break; case 17: noteUI(N_LEAGUE_DOWN, 1); break; case 18: noteUI(N_SHARE, 0, "Sofia\nLo mejor de la semana"); break;
        case 19: noteUI(N_REACT, 1, "Nico"); break; case 20: noteUI(N_REACT, 3, "Nico"); break;
        case 21: if (!p->events.empty()) break; { prog::Event e{}; e.xp = 10; e.why = prog::R_VIDEO; p->events.push_back(e); } break;  // premios seguidos
        default: break;
        }
    }
#endif

    // -1 play (vídeo recomendado), 0 fogo, 1 coração, 2 estrela, 3 "GG".
    static void reactIcon(gfx::Gfx& g, int r, float cx, float cy, float s, Color c, float a, double t) {
        switch (r) {
        case -1: gfx::triangle(g, cx - s * 0.55f, cy - s * 0.75f, cx - s * 0.55f, cy + s * 0.75f, cx + s * 0.8f, cy, ui::alpha(c, a)); break;
        case 0: flame(g, cx, cy + s * 0.1f, s * 0.95f, ui::alpha(rgb(0xff7a00), a), ui::alpha(rgb(0xffd23f), a), ui::reduced() ? 0 : t); break;
        case 1: heart(g, cx, cy, s * 0.9f, ui::alpha(rgb(0xff4d8d), a)); break;
        case 2: star(g, cx, cy, s * 1.05f, ui::alpha(rgb(0xffd23f), a)); break;
        default: gfx::text(g, s > 20 ? ui::F_H2 : ui::F_SMALL, "GG", cx, cy - g.fonts[s > 20 ? ui::F_H2 : ui::F_SMALL].lineH / 2, ui::alpha(rgb(0x34c759), a), 1); break;
        }
    }
    static string fmtS(const char* f, const string& v) { char b[200]; std::snprintf(b, sizeof(b), f, v.c_str()); return b; }
    // ----- 8.1.5: ruleta del día -----
    static string comboText(int n, i18n::Lang lang) {  // 3 -> "1.3" (o "1,3")
        const int v = 10 + std::clamp(n, 0, prog::COMBO_MAX);
        return std::to_string(v / 10) + (lang == i18n::Lang::EN ? "." : ",") + std::to_string(v % 10);
    }
    static string spinName(int k, i18n::Lang lang) {
        auto tr = [&](K x) { return i18n::get(lang, x); };
        if (k == prog::SP_SHIELD) return tr(K::ProgShield);
        if (k == prog::SP_CHEST) return tr(K::SpinChest);
        if (k == prog::SP_BOOST) return tr(K::SpinBoost);
        return "+" + std::to_string(prog::spinXp(k)) + " " + tr(K::ProgXp);
    }
    bool recapRequested = false;  // main.cpp abre "Tu año" (Start en Hoy, de diciembre al 15 de enero)
    bool recapSeason() const { return p && p->date.valid && (p->date.m == 12 || (p->date.m == 1 && p->date.d <= 15)); }
    // Ruleta animada (igual que prototipos/ruleta.html): mantener A carga la fuerza (más vueltas), soltar gira;
    // la flecha golpea cada clavija, frena con un rebote y al ganar salen confeti y la tarjeta del premio.
    // El premio no depende de la fuerza: sale del id y del día (Progress::spinRoll).
    enum { SPIN_IDLE, SPIN_CHARGE, SPIN_ROLL, SPIN_DONE, SPIN_LOCKED };
    bool spinOpen = false; int spinState = SPIN_IDLE, spinWin = -1, spinTick = -1, spinTurns = 0, spinToldDay = 0; bool spinPaid = false;
    uint64_t spinAt = 0, spinGoAt = 0, spinChargeAt = 0, spinDoneAt = 0, spinLastAt = 0;
    float spinAng = 0, spinFrom = 0, spinTo = 0, spinDur = 4000, spinCharge = 0, spinFlap = 0;
    struct Confetti { float x, y, vx, vy, r, rot, vr, life; uint32_t c; };
    std::vector<Confetti> spinBits; float spinRing = -1;
    static constexpr float SPIN_STEP = 6.2831853f / prog::SPIN_N;
    static uint32_t spinColor(int i) { static const uint32_t c[prog::SPIN_N] = {0x8b5cf6, 0x06b6d4, 0xf43f5e, 0xf59e0b, 0x38bdf8, 0xea580c, 0x22c55e, 0xffd23f}; return c[std::clamp(i, 0, prog::SPIN_N - 1)]; }
    static uint32_t spinColor2(int i) { static const uint32_t c[prog::SPIN_N] = {0x6d3ee0, 0x0891b2, 0xd61f45, 0xd97706, 0x0ea5e9, 0xc2410c, 0x16a34a, 0xf5b800}; return c[std::clamp(i, 0, prog::SPIN_N - 1)]; }
    static int spinWeight(int i) { static const int w[prog::SPIN_N] = {24, 22, 16, 9, 10, 7, 9, 3}; return w[std::clamp(i, 0, prog::SPIN_N - 1)]; }
    static int spinUnder(float ang) { const float x = std::fmod(std::fmod(-ang, 6.2831853f) + 6.2831853f, 6.2831853f); return std::clamp(int(x / SPIN_STEP), 0, prog::SPIN_N - 1); }
    void showSpin() {
        if (!p) return;
        spinOpen = true; spinAt = spinLastAt = SDL_GetTicks(); spinGoAt = spinDoneAt = 0; spinPaid = false; spinTick = -1; spinCharge = 0; spinFlap = 0; spinBits.clear(); spinRing = -1;
        if (p->canSpin()) { spinState = SPIN_IDLE; spinWin = -1; }
        else { spinState = SPIN_LOCKED; spinWin = std::clamp(p->spinPrize, 0, prog::SPIN_N - 1); spinAng = -(spinWin + 0.5f) * SPIN_STEP; }
        play(uisound::SELECT);
    }
    void spinStart() {  // suelta A: decide vueltas por la fuerza y dónde para dentro del premio
        if (!p) return;
        spinWin = p->spinRoll(); spinTurns = 2 + int(std::lround(spinCharge * 5));
        const float off = 0.25f + 0.5f * hash01(uint32_t(p->date.day) * 2654435761u + 7u);
        const float want = -(spinWin + off) * SPIN_STEP, cur = std::fmod(spinAng, 6.2831853f);
        float d = std::fmod(want - cur, 6.2831853f); if (d > 0) d -= 6.2831853f;
        spinFrom = spinAng; spinTo = spinAng + d - spinTurns * 6.2831853f; spinDur = 3400 + spinCharge * 2600;
        spinState = SPIN_ROLL; spinGoAt = SDL_GetTicks(); play(uisound::UPD_OPEN, 1.2f);
        if (ui::fxOff()) spinFinish();
    }
    void spinFinish() {
        if (!p) return;
        spinAng = spinTo; spinState = SPIN_DONE; spinDoneAt = SDL_GetTicks();
        if (!spinPaid) { spinPaid = true; p->spin(); }
        const bool big = spinWin == prog::SP_XP100 || spinWin == prog::SP_XP50;
        play(uisound::UPD_READY, big ? 1.25f : 1.1f); if (big) play(uisound::ON, 1.6f);
        haptics::play(haptics::N_CHEST);
        spinBits.clear(); spinRing = ui::fxOff() || ui::reduced() ? -1.f : 0.f;
        if (!ui::fxOff() && !ui::reduced()) {
            static const uint32_t cols[6] = {0xffd23f, 0x8b5cf6, 0xf43f5e, 0x22c55e, 0x38bdf8, 0xffffff};
            const int n = big ? 160 : 90;
            for (int i = 0; i < n; ++i) {
                const float a = hash01(uint32_t(i) * 7919u + spinDoneAt) * 6.2831853f, s = 180 + hash01(uint32_t(i) * 104729u) * (big ? 620 : 440);
                spinBits.push_back({0, 0, std::cos(a) * s, std::sin(a) * s - 240, 3 + hash01(uint32_t(i) * 31u) * 4, a, (hash01(uint32_t(i) * 17u) - 0.5f) * 14, 1, cols[i % 6]});
            }
        }
    }
    bool spinInput(Input& in) {
        if (!spinOpen) return false;
        const uint64_t now = SDL_GetTicks();
        const bool a = in.hit(Input::A), b = in.hit(Input::B) || in.hit(Input::BACK);
        switch (spinState) {
        case SPIN_IDLE:
            if (a) { spinState = SPIN_CHARGE; spinChargeAt = now; spinCharge = 0; play(uisound::UPD_TICK, 0.7f); }
            else if (b) { spinOpen = false; play(uisound::BACK); }
            break;
        case SPIN_CHARGE:
            spinCharge = clamp01(float(now - spinChargeAt) / 1600.f);
            if (!in.held[Input::A] || spinCharge >= 1) spinStart();
            break;
        case SPIN_ROLL: if (a || b) spinFinish(); break;  // A o B: para ya y muestra el premio
        default: if ((a || b) && now - std::max(spinAt, spinDoneAt) > 450) { spinOpen = false; play(uisound::BACK); }
        }
        in.clear();
        return true;
    }
    void drawSpin(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!spinOpen || !p) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks(); const float dt = std::min(0.05f, float(now - spinLastAt) / 1000.f); spinLastAt = now;
        const bool fx = !ui::fxOff(), calm = !fx || ui::reduced();
        // ----- movimiento -----
        if (spinState == SPIN_IDLE && !calm) spinAng += dt * 0.25f;
        if (spinState == SPIN_CHARGE) { spinCharge = clamp01(float(now - spinChargeAt) / 1600.f); if (!calm) spinAng -= dt * (1.2f + spinCharge * 3.f); }
        if (spinState == SPIN_ROLL) {
            const float k = clamp01(float(now - spinGoAt) / spinDur), e = 1 - std::pow(1 - k, 4.f);
            const float settle = k > 0.92f ? std::sin((k - 0.92f) / 0.08f * 3.1415926f) * 0.012f * (1 - k) * 12 : 0;
            spinAng = spinFrom + (spinTo - spinFrom) * e + settle;
            if (k >= 1) spinFinish();
        }
        const int under = spinUnder(spinAng);
        if (under != spinTick) {
            if (spinTick >= 0 && (spinState == SPIN_ROLL || spinState == SPIN_CHARGE)) { spinFlap = 1; play(uisound::UPD_TICK, 1.1f + 0.5f * (spinState == SPIN_ROLL ? 1 - clamp01(float(now - spinGoAt) / spinDur) : 0)); }
            spinTick = under;
        }
        spinFlap *= std::pow(0.82f, dt * 60);
        const bool done = spinState == SPIN_DONE || spinState == SPIN_LOCKED;
        // ----- panel -----
        const float k = calm ? 1 : easeOut(float(now - spinAt) / 400.f);
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.8f * k}, 0);
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH, bH = g.fonts[ui::F_BODY].lineH, h2 = g.fonts[ui::F_H2].lineH;
        const float P = std::min(1080.f, ui::W - 50), PH = std::min(ui::H - 40, 640.f), L = (ui::W - P) / 2, T = (ui::H - PH) / 2 + (1 - k) * 30;
        const bool wide = P >= 880 && P / PH > 1.45f;
        gfx::shadow(g, L, T + 12, P, PH, 28, 40, 0.7f * k);
        gfx::vgrad(g, L, T, P, PH, ui::alpha(rgb(0x1d1828), k), ui::alpha(rgb(0x121019), k), 26);
        gfx::hgrad(g, L + 40, T, P - 80, 4, ui::alpha(rgb(0x8b5cf6), k), ui::alpha(rgb(0xffd23f), k), 2);
        // zonas: rueda a la izquierda (o arriba si es estrecho) y textos al lado (o abajo)
        const float block = std::max(2 * (sH + 18), bH + tH + 26), sideH = wide ? 0 : h2 + 4 + sH + 14 + tH + 5 + 28 + block + 10 + 52;
        const float wx = L, wy = T, ww = wide ? P * 0.54f : P, wh = wide ? PH : PH - sideH;
        const float sx = wide ? L + ww : L + 30, sy = wide ? T + 44 : T + wh, sw = wide ? P - ww - 40 : P - 60;
        const float R = std::max(70.f, std::min(ww, wh) / 2 - 46), cx = wx + ww / 2, cy = wy + wh / 2 + 10;
        // halo y aro con luces
        circle(g, cx, cy, R * 1.35f, ui::alpha(rgb(0x8b5cf6), (0.10f + (done ? 0.08f * pulse01(t, 2) : 0)) * k), R * 0.5f);
        circle(g, cx, cy, R + 28, ui::alpha(rgb(0x24193c), k));
        gfx::arc(g, cx, cy, R + 23, 6, 1, ui::alpha(rgb(0x8b5cf6), k), ui::alpha(rgb(0xffd23f), k));
        const int LIGHTS = 28; const float chase = float(spinState == SPIN_ROLL ? t * 22 : done ? t * 8 : t * 2.5);
        for (int i = 0; i < LIGHTS; ++i) {
            const float a = i * 6.2831853f / LIGHTS, lx = cx + std::cos(a) * (R + 13), ly = cy + std::sin(a) * (R + 13);
            const bool on = calm ? i % 2 == 0 : done ? (int(chase) % 2 == i % 2) : ((i + int(chase)) % 4 == 0);
            if (on) circle(g, lx, ly, 8, ui::alpha(rgb(0xffd23f), 0.3f * k), 4);
            circle(g, lx, ly, on ? 4.5f : 3.2f, ui::alpha(rgb(on ? 0xfff7d6 : 0x5b4a80), k));
        }
        // porciones
        const int SUB = 8;
        for (int i = 0; i < prog::SPIN_N; ++i) {
            const bool win = done && i == spinWin, dim = done && !win;
            const float a0 = -1.5707963f + spinAng + i * SPIN_STEP, al = (dim ? 0.38f : 1.f) * k;
            const Color c1 = ui::alpha(rgb(spinColor(i)), al), c2 = ui::alpha(rgb(spinColor2(i)), al);
            for (int s = 0; s < SUB; ++s) {
                const float b0 = a0 + SPIN_STEP * s / SUB, b1 = a0 + SPIN_STEP * (s + 1) / SUB;
                gfx::triangle(g, cx, cy, cx + std::cos(b0) * R, cy + std::sin(b0) * R, cx + std::cos(b1) * R, cy + std::sin(b1) * R, c1);
                gfx::triangle(g, cx, cy, cx + std::cos(b0) * R * 0.56f, cy + std::sin(b0) * R * 0.56f, cx + std::cos(b1) * R * 0.56f, cy + std::sin(b1) * R * 0.56f, c2);
            }
            if (win && fx) for (int s = 0; s < SUB; ++s) {
                const float b0 = a0 + SPIN_STEP * s / SUB, b1 = a0 + SPIN_STEP * (s + 1) / SUB, fl = (0.18f + 0.14f * float(std::sin(t * 8))) * k;
                gfx::triangle(g, cx, cy, cx + std::cos(b0) * R, cy + std::sin(b0) * R, cx + std::cos(b1) * R, cy + std::sin(b1) * R, ui::alpha(rgb(0xffffff), fl));
            }
            // separador y clavija
            const float ex = cx + std::cos(a0) * R, ey = cy + std::sin(a0) * R;
            segment(g, cx, cy, ex, ey, 2, ui::alpha(rgb(0x000000), 0.3f * k));
            circle(g, cx + std::cos(a0) * (R - 7), cy + std::sin(a0) * (R - 7), 4, ui::alpha(rgb(0xffffff), k));
            // premio (derecho, en el centro de la porción)
            const float am = a0 + SPIN_STEP / 2, px = cx + std::cos(am) * R * 0.72f, py = cy + std::sin(am) * R * 0.72f, ia = (dim ? 0.5f : 1.f) * k;
            const Color ink = ui::alpha(rgb(i == prog::SP_XP100 || i == prog::SP_XP50 ? 0x2a1606 : 0xffffff), ia);
            const float isz = std::min(R * 0.11f, 22.f);
            if (i == prog::SP_SHIELD) shieldIcon(g, px, py, isz, ui::alpha(rgb(0xffffff), ia), ui::alpha(rgb(0x0b4f85), ia));
            else if (i == prog::SP_CHEST) chestIcon(g, px, py + 2, isz, rgb(0x7a2a0c), rgb(0xfde68a), 0, ia);
            else if (i == prog::SP_BOOST) { bolt(g, px - isz * 0.9f, py - isz * 0.6f, isz * 0.8f, ink); gfx::text(g, ui::F_SMALL, "x2", px + isz * 0.35f, py - sH / 2, ink, 1); }
            else gfx::text(g, R > 150 ? ui::F_BODY : ui::F_SMALL, "+" + std::to_string(prog::spinXp(i)), px, py - (R > 150 ? bH : sH) / 2, ink, 1);
        }
        // centro: estrella que late; al cargar, anillo de fuerza
        circle(g, cx, cy, R * 0.22f, ui::alpha(rgb(0x2a1c48), k));
        gfx::arc(g, cx, cy, R * 0.22f, 3, 1, ui::alpha(rgb(0xffd23f), k), ui::alpha(rgb(0xffd23f), k));
        star(g, cx, cy, R * 0.1f * (1 + (calm ? 0 : 0.08f * float(std::sin(t * 3.3))) + 0.4f * spinCharge * (spinState == SPIN_CHARGE)), ui::alpha(rgb(0xffd23f), k));
        if (spinState == SPIN_CHARGE) {
            const Color cc = ui::mix(rgb(0x22c55e), rgb(0xff5a1f), spinCharge);
            gfx::arc(g, cx, cy, R * 0.32f, 8, std::max(0.02f, spinCharge), ui::alpha(cc, k), ui::alpha(cc, k));
        }
        {   // flecha que golpea las clavijas (gira un poco hacia atrás en cada tic)
            const float pxv = cx, pyv = cy - R - 22, rot = -spinFlap * 0.55f, cs = std::cos(rot), sn = std::sin(rot);
            auto P2 = [&](float x, float y, float& ox, float& oy) { ox = pxv + x * cs - y * sn; oy = pyv + x * sn + y * cs; };
            float x0, y0, x1, y1, x2, y2; P2(-18, -16, x0, y0); P2(18, -16, x1, y1); P2(0, 24, x2, y2);
            gfx::triangle(g, x0, y0 + 3, x1, y1 + 3, x2, y2 + 3, ui::alpha(rgb(0x000000), 0.4f * k));
            gfx::triangle(g, x0, y0, x1, y1, x2, y2, ui::alpha(rgb(0xffffff), k));
            float hx, hy; P2(0, -9, hx, hy); circle(g, hx, hy, 6, ui::alpha(rgb(0xff5a1f), k));
        }
        // ----- textos -----
        float y = sy;
        gfx::text(g, ui::F_H2, tr(K::SpinTitle), sx, y, ui::alpha(ui::TEXT, k)); y += h2 + 4;
        const string st = done ? string(tr(K::SpinDone)) : spinState == SPIN_ROLL ? string(tr(K::SpinLuck)) : string(tr(K::SpinFree));
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, st, sw), sx, y, ui::alpha(ui::MUTED, k)); y += sH + 14;
        {   // barra de fuerza
            const string pw = spinState == SPIN_CHARGE ? std::to_string(int(spinCharge * 100)) + "%" : spinTurns && spinState != SPIN_IDLE && spinState != SPIN_LOCKED ? fmtN(tr(K::SpinTurns), spinTurns) : string(tr(K::SpinHold));
            gfx::text(g, ui::F_TINY, tr(K::SpinPower), sx, y, ui::alpha(ui::MUTED, k));
            gfx::text(g, ui::F_TINY, pw, sx + sw, y, ui::alpha(ui::MUTED, k), 2); y += tH + 5;
            gfx::rect(g, sx, y, sw, 12, ui::alpha(rgb(0x000000), 0.4f * k), 6);
            const float fw = spinState == SPIN_CHARGE ? spinCharge : 0;
            if (fw > 0) gfx::hgrad(g, sx, y, std::max(12.f, sw * fw), 12, ui::alpha(rgb(0x22c55e), k), ui::alpha(ui::mix(rgb(0xffd23f), rgb(0xff5a1f), fw), k), 6);
            y += 12 + 16;
        }
        const float listY = y;
        if (wide || !done) {   // premios: dos columnas (cuatro si es estrecho; ahí la tarjeta del premio ocupa su lugar), el que está bajo la flecha se ilumina
            const int cols = wide ? 2 : 4, rows = (prog::SPIN_N + cols - 1) / cols; const float gap = 8, cw2 = (sw - gap * (cols - 1)) / cols, rh = sH + 12;
            const int lit = spinState == SPIN_ROLL ? under : done ? spinWin : -1;
            for (int i = 0; i < prog::SPIN_N; ++i) {
                const float bx = sx + (i % cols) * (cw2 + gap), by = y + (i / cols) * (rh + 6); const bool on = i == lit;
                gfx::rect(g, bx, by, cw2, rh, ui::alpha(on ? ui::mix(ui::SURFACE, rgb(0xffd23f), 0.22f) : rgb(0x221d2e), k), 12);
                if (on) { gfx::rect(g, bx, by, 3, rh, ui::alpha(rgb(0xffd23f), k), 2); }
                circle(g, bx + 14, by + rh / 2, 6, ui::alpha(rgb(spinColor(i)), k));
                const string pct = std::to_string(spinWeight(i)) + "%"; const float pw2 = wide ? gfx::textWidth(g, ui::F_TINY, pct) + 8 : 0;
                gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, spinName(i, lang), cw2 - 30 - pw2), bx + 26, by + (rh - tH) / 2, ui::alpha(on ? ui::TEXT : rgb(0xddd6f3), k));
                if (wide) gfx::text(g, ui::F_TINY, pct, bx + cw2 - 8, by + (rh - tH) / 2, ui::alpha(ui::MUTED, k), 2);
            }
            y += rows * (rh + 6) + 10;
        }
        if (done && spinWin >= 0) {  // tarjeta del premio
            const float ck = calm || spinState == SPIN_LOCKED ? 1 : easeOut(float(now - spinDoneAt) / 450.f), ch = bH + tH + 26;
            const float yy = (wide ? std::min(y, T + PH - 66 - ch) : listY) + (1 - ck) * 12;
            gfx::hgrad(g, sx, yy, sw, ch, ui::alpha(ui::mix(ui::SURFACE, rgb(0xffd23f), 0.18f), k * ck), ui::alpha(ui::mix(ui::SURFACE, rgb(0x8b5cf6), 0.16f), k * ck), 16);
            gfx::rect(g, sx, yy, 4, ch, ui::alpha(rgb(0xffd23f), k * ck), 2);
            const string head = string(tr(spinState == SPIN_LOCKED ? K::SpinToday : K::SpinWon)) + ": " + spinName(spinWin, lang);
            const K subK = spinWin == prog::SP_SHIELD ? K::SpinWhyShield : spinWin == prog::SP_CHEST ? K::SpinWhyChest : spinWin == prog::SP_BOOST ? K::SpinWhyBoost : spinWin == prog::SP_XP100 ? K::SpinWhyTop : K::SpinWhyXp;
            fitText(g, ui::F_BODY, ui::F_SMALL, head, sx + 18, yy + 10, sw - 30, ui::alpha(rgb(0xffd23f), k * ck));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(subK), sw - 30), sx + 18, yy + 14 + bH, ui::alpha(ui::MUTED, k * ck));
        }
        std::vector<Hint> hs;
        if (spinState == SPIN_IDLE) hs.push_back({"A", XA, tr(K::SpinHold)});
        else if (spinState == SPIN_ROLL) hs.push_back({"A", XA, tr(K::SpinStop)});
        if (done) hs.push_back({"A", XA, tr(K::Close)});
        else if (spinState != SPIN_CHARGE) hs.push_back({"B", XB, tr(K::Close)});
        float hx = wide ? sx : L + 30; for (auto& h : hs) hx = hintRow(g, hx, T + PH - 24 - 18, h.btn, h.c, h.label, k);
        // confeti y anillo (encima de todo)
        if (spinRing >= 0) { spinRing += dt * 900; const float ra = std::max(0.f, 1 - spinRing / (R * 2.2f)); if (ra <= 0) spinRing = -1; else gfx::arc(g, cx, cy, R * 0.3f + spinRing, 4, 1, ui::alpha(rgb(0xffd23f), ra * k), ui::alpha(rgb(0xffd23f), ra * k)); }
        for (auto& c : spinBits) {
            if (c.life <= 0) continue;
            c.vy += 760 * dt; c.vx *= std::pow(0.99f, dt * 60); c.x += c.vx * dt; c.y += c.vy * dt; c.rot += c.vr * dt; c.life -= dt * 0.38f;
            const float bx = cx + c.x, by = cy - R - 10 + c.y; if (by > ui::H + 40) { c.life = 0; continue; }
            const float wv = c.r * (0.4f + 0.6f * std::fabs(std::cos(c.rot)));
            gfx::rect(g, bx - wv, by - c.r * 0.5f, 2 * wv, c.r, ui::alpha(rgb(c.c), clamp01(c.life) * k), 1);
        }
    }

    // ----- Baú diário -----
    bool chestDue() const { return p && p->chestReady() && !chestAsked && !chestOpen && !welcomeOpen && !welcomePending; }
    void showChest() { chestOpen = true; chestAsked = true; chestPhase = 0; chestHits = 0; chestHitAt = 0; chestAt = SDL_GetTicks(); play(uisound::UPD_FOUND); }
    void breakChest() {
        chestRes = p ? p->openChest() : prog::ChestResult{};
        if (!chestRes.ok) { chestOpen = false; play(uisound::BUMP); return; }
        chestPhase = 1; chestAt = SDL_GetTicks(); play(uisound::SELECT, 1.5f); haptics::play(haptics::CHEST);
        if (chestRes.cat == prog::CAT_FRAME || chestRes.cat == prog::CAT_TITLE) syncSoon();
    }
    bool chestInput(Input& in) {
        if (!chestOpen) return false;
        const uint64_t now = SDL_GetTicks();
        if (chestPhase == 0) {
            if (in.hit(Input::A)) {
                // Cada golpe sacode o baú e soa mais agudo; no terceiro ele abre (sem animações, abre no primeiro).
                ++chestHits; chestHitAt = now;
                if (chestHits < CHEST_HITS && !ui::fxOff()) { play(uisound::UPD_TICK, 0.9f + 0.25f * chestHits); haptics::play(haptics::HIT, 0.5f + 0.25f * chestHits); }
                else breakChest();
            } else if (in.hit(Input::B)) { chestOpen = false; play(uisound::BACK); if (p && p->chestReady()) noteUI(N_CHEST); }
        } else if (chestPhase == 2 && now - chestAt > 500 && (in.hit(Input::A) || in.hit(Input::B))) {
            chestOpen = false; play(uisound::BACK);
            if (p) p->dirty = true;
        }
        in.clear();
        return true;
    }
    // Calendário de 7 baús (janela e aba Recompensas). done = dias já abertos; next = o próximo (aceso se dá para abrir hoje).
    void chestCalendar(gfx::Gfx& g, i18n::Lang lang, double t, float x, float y, float w, float a) {
        (void)lang;
        const int done = p->chestShownRun(), next = p->chestReady() ? p->chestNextRun() : 0;
        const float span = w / prog::CHEST_DAYS, tH = g.fonts[ui::F_TINY].lineH;
        for (int d = 1; d <= prog::CHEST_DAYS; ++d) {
            const float hop = d == next && !ui::reduced() ? -std::abs(float(std::sin(t * 4))) * 6 : 0;
            const float cx = x + span * (d - 0.5f), cy = y + 18 + hop;
            const bool big = d == prog::CHEST_DAYS, opened = d <= done, now = d == next;
            const float s = big ? 15.f : 11.f;
            if (now && !ui::reduced()) circle(g, cx, cy, s + 12 + 3 * float(std::sin(t * 4)), ui::alpha(rgb(0xffd23f), 0.22f * a), 8);
            const Color body = opened ? rgb(0x57534e) : big ? rgb(0xb45309) : rgb(0x7c2d12), trim = opened ? rgb(0xa8a29e) : rgb(0xfbbf24);
            chestIcon(g, cx, cy, s, body, trim, opened ? 0.6f : 0, (opened ? 0.55f : now ? 1.f : 0.8f) * a);
            if (opened) { circle(g, cx + s, cy - s, 8, ui::alpha(rgb(0x4ade80), a)); check(g, cx + s, cy - s, 6, ui::alpha(ui::INK, a)); }
            gfx::text(g, ui::F_TINY, std::to_string(d), cx, cy + s + 12, ui::alpha(now ? ui::TEXT : ui::MUTED, a), 1);
        }
        (void)tH;
    }
    void drawChest(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!chestOpen || !p) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        if (chestPhase == 1 && (now - chestAt > 700 || ui::fxOff())) {
            chestPhase = 2; chestAt = now;
            if (chestRes.rarity >= prog::RAR_LEGEND) { play(uisound::UPD_READY, 1.25f); play(uisound::ON, 1.6f); }
            else if (chestRes.rarity == prog::RAR_EPIC) play(uisound::UPD_READY, 1.1f);
            else if (chestRes.rarity == prog::RAR_RARE) play(uisound::UPD_READY);
            else play(uisound::ON, 1.3f);
        }
        const float el = float(now - chestAt) / 1000.f;
        const float k = chestPhase == 0 ? (ui::fxOff() ? 1 : easeOut(el / 0.4f)) : 1;
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.78f * k}, 0);
        const float P = std::min(660.f, ui::W - 80), PH = 500, L = (ui::W - P) / 2, T = (ui::H - PH) / 2 + (1 - k) * 30;
        const Color rc = rgb(prog::rarityInfo(chestRes.rarity).color);
        gfx::shadow(g, L, T + 12, P, PH, 28, 40, 0.7f * k);
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, k), 24);
        gfx::hgrad(g, L + 32, T, P - 64, 4, ui::alpha(rgb(0xf59e0b), k), ui::alpha(rgb(0xffd23f), k), 2);
        const float cx = ui::W / 2;
        const bool big = chestPhase == 0 ? p->chestReady() && p->chestNextRun() == prog::CHEST_DAYS : chestRes.big;
        const int day = chestPhase == 0 ? (p->chestReady() ? p->chestNextRun() : 0) : chestRes.run;
        string title = big ? tr(K::ProgChestBig) : tr(K::ProgChest);
        gfx::text(g, ui::F_H2, title, cx, T + 26, ui::alpha(ui::TEXT, k), 1);
        if (day > 0) gfx::text(g, ui::F_SMALL, fmtN(tr(K::ProgChestDay), day), cx, T + 30 + g.fonts[ui::F_H2].lineH, ui::alpha(rgb(0xffd23f), k), 1);
        else gfx::text(g, ui::F_SMALL, fmtN(tr(K::ProgChestExtra), p->chestKeys + (chestPhase ? 1 : 0)), cx, T + 30 + g.fonts[ui::F_H2].lineH, ui::alpha(rgb(0xffd23f), k), 1);
        chestCalendar(g, lang, t, L + 60, T + 90, P - 120, k);
        const float ccy = T + 260, s = big ? 64.f : 54.f;
        const Color body = big ? rgb(0xb45309) : rgb(0x9a3412), trim = rgb(0xfbbf24);
        if (chestPhase == 0) {
            const float he = chestHitAt ? float(now - chestHitAt) / 1000.f : 9.f, still = ui::reduced() ? 1.f : 0.f;
            const float bob = (1 - still) * float(std::sin(t * 2.4)) * 5;
            const float shake = (1 - still) * (he < 0.45f ? float(std::sin(he * 70)) * 12 * (1 - he / 0.45f) : 0);
            const float squash = (1 - still) * (he < 0.25f ? 0.12f * (1 - he / 0.25f) : 0);
            const float glow = chestHits / float(CHEST_HITS);
            if (!ui::reduced()) circle(g, cx, ccy, s * (1.6f + 0.4f * glow), ui::alpha(rgb(0xffd23f), (0.1f + 0.15f * glow) * k), 40);
            // luz escapando pela fresta da tampa, mais forte a cada golpe
            if (chestHits > 0) gfx::rect(g, cx - s * 0.9f + shake, ccy + bob - s * 0.2f, s * 1.8f, 6, ui::alpha(rgb(0xfff3b0), (0.4f + 0.5f * glow) * k), 3, 6);
            chestIcon(g, cx + shake, ccy + bob + s * squash, s * (1 + squash * 0.5f), body, trim, chestHits * 0.05f, k);
            // faíscas do golpe
            if (!ui::reduced() && he < 0.6f) for (int i = 0; i < 14; ++i) {
                const float ang = hash01(uint32_t(chestHitAt) + i * 7) * 6.2831853f, d = s * (0.6f + he * (1.6f + hash01(uint32_t(chestHitAt) + i) * 1.2f));
                circle(g, cx + std::cos(ang) * d, ccy - s * 0.3f + std::sin(ang) * d * 0.7f + he * he * 120, 3.2f * (1 - he / 0.6f) + 0.6f,
                       ui::alpha(i % 3 ? rgb(0xffd23f) : rgb(0xffffff), (1 - he / 0.6f) * k));
            }
            // dica e golpes que faltam
            gfx::text(g, ui::F_SMALL, tr(K::ProgChestTap), cx, ccy + s + 26, ui::alpha(ui::MUTED, k), 1);
            for (int i = 0; i < CHEST_HITS; ++i) {
                const bool on = i < chestHits;
                circle(g, cx + (i - 1) * 22.f, ccy + s + 30 + g.fonts[ui::F_SMALL].lineH + 8, on ? 7.f : 5.f, ui::alpha(on ? rgb(0xffd23f) : ui::SURFACE2, k));
            }
            const char* lb = tr(K::ProgChestOpen), *lb2 = tr(K::ProgChestLater);
            const float w1 = gfx::textWidth(g, ui::F_SMALL, lb) + 92, w2 = gfx::textWidth(g, ui::F_SMALL, lb2) + 92, by = T + PH - 30 - 52;
            const float bx = cx - (w1 + 14 + w2) / 2;
            notices::bigButton(g, bx, by, "A", XA, lb, true, k);
            notices::bigButton(g, bx + w1 + 14, by, "B", XB, lb2, false, k);
            return;
        }
        if (chestPhase == 1) {
            const float sh = ui::reduced() ? 0 : float(std::sin(t * 50)) * 7 * (1 - clamp01(el / 0.5f));
            const float lift = easeOut(clamp01((el - 0.35f) / 0.35f));
            gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, ui::alpha(rgb(0xffffff), 0.35f * clamp01((el - 0.5f) / 0.2f)), 0);  // clarão
            if (!ui::reduced()) circle(g, cx, ccy, s * (1.4f + el), ui::alpha(rc, 0.18f * std::min(1.f, el)), 50);
            chestIcon(g, cx + sh, ccy, s, body, trim, lift, 1);
            return;
        }
        // Prêmio: raios na cor da raridade, baú aberto e o que saiu
        const float pop = ui::fxOff() ? 1 : easeOut(el / 0.5f);
        const float boing = ui::reduced() ? 1 : 1 + 0.25f * std::sin(std::min(el, 0.6f) / 0.6f * 3.14159f) * (1 - clamp01(el / 0.6f));
        if (!ui::reduced()) for (int i = 0; i < 12; ++i) {
            const float ang = float(t) * 0.4f + i * 0.5235988f, r1 = s * 0.6f, r2 = s * (1.6f + 0.6f * pop);
            gfx::triangle(g, cx + std::cos(ang - 0.08f) * r1, ccy - 20 + std::sin(ang - 0.08f) * r1, cx + std::cos(ang + 0.08f) * r1, ccy - 20 + std::sin(ang + 0.08f) * r1,
                          cx + std::cos(ang) * r2, ccy - 20 + std::sin(ang) * r2, ui::alpha(rc, 0.16f));
        }
        chestIcon(g, cx, ccy + 40, s * 0.8f, body, trim, 1, 1);
        // confete na cor da raridade (lendário: mais e com estrelas)
        if (!ui::reduced()) {
            const int n = chestRes.rarity >= prog::RAR_LEGEND ? 60 : chestRes.rarity == prog::RAR_EPIC ? 44 : 28;
            const float ce = std::min(el, 3.f);
            for (int i = 0; i < n; ++i) {
                const float h1 = hash01(uint32_t(chestAt) + i * 13), h2 = hash01(uint32_t(chestAt) + i * 29 + 5);
                const float ang = -3.14159f * (0.1f + 0.8f * h1), sp = 150 + 230 * h2;
                const float px = cx + std::cos(ang) * sp * ce, py = ccy + 20 + std::sin(ang) * sp * ce + 240 * ce * ce;
                if (py > T + PH + 40) continue;
                const float fa = clamp01(1.4f - ce * 0.6f);
                const Color cc = i % 4 == 0 ? rgb(0xffffff) : i % 4 == 1 ? rgb(0xffd23f) : rc;
                if (chestRes.rarity >= prog::RAR_LEGEND && i % 5 == 0) star(g, px, py, 7, ui::alpha(cc, fa));
                else gfx::rect(g, px - 4, py - 2.5f, 8, 5 + 3 * float(std::sin(t * 9 + i)), ui::alpha(cc, fa), 1);
            }
        }
        // Raridade
        const string rn = prog::rarityInfo(chestRes.rarity).name.get(lang);
        const float pw = gfx::textWidth(g, ui::F_SMALL, rn) + 28, ph = g.fonts[ui::F_SMALL].lineH + 10;
        gfx::rect(g, cx - pw / 2, T + 160, pw, ph, ui::alpha(rc, 0.9f * pop), ph / 2);
        gfx::text(g, ui::F_SMALL, rn, cx, T + 165, ui::alpha(ui::INK, pop), 1);
        const float ry = ccy - 26 - (1 - pop) * 20;
        string line1, line2;
        if (chestRes.cat >= 0) {
            if (!ui::reduced()) circle(g, cx, ry, 46 + 4 * float(std::sin(t * 3)), ui::alpha(rc, 0.25f * pop), 14);
            circle(g, cx, ry, 34 * boing, ui::alpha(ui::SURFACE2, pop));
            itemIcon(g, chestRes.cat, chestRes.idx, cx, ry, true, t, pop);
            line1 = prog::itemName(chestRes.cat, chestRes.idx, lang); line2 = tr(K::ProgChestNew);
        } else if (chestRes.shield) {
            shieldIcon(g, cx, ry, 30 * pop * boing, ui::alpha(rgb(0x38bdf8), pop), ui::alpha(rgb(0xbae6fd), pop));
            line1 = tr(K::ProgShield); line2 = "+" + std::to_string(chestRes.xp) + " " + tr(K::ProgXp);
        } else {
            star(g, cx, ry, 30 * pop * boing, ui::alpha(rgb(0xffd23f), pop));
            const int shown = ui::fxOff() ? chestRes.xp : int(chestRes.xp * clamp01(el / 0.8f) + 0.5f);  // a EXP conta até o total
            line1 = "+" + std::to_string(shown) + " " + tr(K::ProgXp);
        }
        if (chestRes.cat >= 0 && chestRes.xp > 0) line2 += "  ·  +" + std::to_string(chestRes.xp) + " " + tr(K::ProgXp);
        const float ty = ccy + 40 + s * 0.8f + 18;
        gfx::text(g, ui::F_H2, line1, cx, ty, ui::alpha(ui::TEXT, pop), 1);
        if (!line2.empty()) gfx::text(g, ui::F_SMALL, line2, cx, ty + g.fonts[ui::F_H2].lineH + 2, ui::alpha(rc, pop), 1);
        const char* lb = tr(K::ProgChestContinue);
        const float bw = gfx::textWidth(g, ui::F_SMALL, lb) + 92;
        notices::bigButton(g, cx - bw / 2, T + PH - 30 - 52, "A", XA, lb, true, pop);
    }

    // Cartão da guia (canto inferior direito).
    void drawGuide(gfx::Gfx& g, i18n::Lang lang, bool visible) {
        if (!p || !p->guideActive() || !visible) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const int step = p->guideStep();
        if (step != lastStep) { lastStep = step; stepAt = now; }
        const float pop = ui::fxOff() ? 1 : easeOut(float(now - stepAt) / 400.f);
        const float w = std::min(460.f, ui::W * 0.4f), pad = 16;
        auto lines = gfx::wrap(g, ui::F_SMALL, tr(stepKey(step)), w - 2 * pad, 2);
        const float pillH = g.fonts[ui::F_TINY].lineH + 8, lh = g.fonts[ui::F_SMALL].lineH + 2;
        const float h = pad + pillH + 8 + lines.size() * lh + 12 + 6 + pad;
        const float x = ui::W - w - 28, y = ui::H - h - 64 + (1 - pop) * 16;
        gfx::shadow(g, x, y + 8, w, h, 18, 28, 0.55f);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.96f), 18);
        gfx::hgrad(g, x + 18, y, w - 36, 3, ui::A1, ui::A2, 1.5f);
        const string pill = string(tr(K::ProgGuide)) + "  " + std::to_string(p->guideCount() + 1) + "/" + std::to_string(prog::STEP_COUNT);
        const float pw = gfx::textWidth(g, ui::F_TINY, pill) + 20;
        gfx::hgrad(g, x + pad, y + pad, pw, pillH, ui::A1, ui::A2, pillH / 2);
        gfx::text(g, ui::F_TINY, pill, x + pad + pw / 2, y + pad + 4, ui::TEXT, 1);
        gfx::text(g, ui::F_SMALL, "+20 " + string(tr(K::ProgXp)), x + w - pad, y + pad + (pillH - g.fonts[ui::F_SMALL].lineH) / 2, rgb(0xffd23f), 2);
        float ty = y + pad + pillH + 8;
        for (auto& l : lines) { gfx::text(g, ui::F_SMALL, l, x + pad, ty, ui::TEXT); ty += lh; }
        const float sw = (w - 2 * pad - 4 * 6) / float(int(prog::STEP_COUNT));
        for (int i = 0; i < prog::STEP_COUNT; ++i) {
            bool done = p->guide & (1u << i);
            Color c = done ? ui::A1 : i == step ? ui::alpha(ui::A2, 0.45f + 0.35f * float(std::sin(now / 220.0))) : ui::SURFACE2;
            gfx::rect(g, x + pad + i * (sw + 6), ty + 8, sw, 6, c, 3);
        }
    }

    void drawWelcome(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!welcomeOpen) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float st = ui::fxOff() ? 10.f : float(now - welcomeAt) / 1000.f, k = easeOut(st / 0.45f);
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.8f * k}, 0);
        const float P = std::min(940.f, ui::W - 80), L = (ui::W - P) / 2;
        auto title = gfx::wrap(g, ui::F_H2, tr(K::ProgWelcomeTitle), P - 80, 2);
        const K bullets[4] = {K::ProgWelcome1, K::ProgWelcome2, K::ProgWelcome3, K::ProgWelcome4};
        const float bodyH = g.fonts[ui::F_BODY].lineH, rowH = std::max(46.f, bodyH + 14);
        const float titleH = title.size() * (g.fonts[ui::F_H2].lineH + 2);
        const float pillH = g.fonts[ui::F_SMALL].lineH + 18;
        const float artH = 150, PH = std::min(720.f - 32, 30 + artH + titleH + 12 + pillH + 14 + 4 * rowH + 24 + 52 + 30);
        const float T = std::max(16.f, (720 - PH) / 2) + (1 - k) * 40;
        gfx::shadow(g, L, T + 12, P, PH, 28, 40, 0.7f * k);
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, k), 24);
        gfx::hgrad(g, L + 32, T, P - 64, 4, ui::alpha(ui::A1, k), ui::alpha(ui::A2, k), 2);
        // Arte: troféu no centro, chama e estrela orbitando, "+EXP" subindo.
        const float cx = ui::W / 2, cy = T + 30 + artH / 2;
        if (!ui::reduced()) circle(g, cx, cy, 70, ui::alpha(rgb(0xffd23f), 0.12f * k), 30);
        const float bob = ui::reduced() ? 0 : float(std::sin(t * 2.2)) * 4;
        trophy(g, cx, cy + bob, 46, ui::alpha(rgb(0xffd23f), k), ui::alpha(ui::SURFACE, k));
        const float orbit = ui::fxOff() ? 0.6f : float(t) * 1.3f;
        flame(g, cx + std::cos(orbit) * 110, cy + std::sin(orbit) * 30, 18, ui::alpha(rgb(0xff7a00), k), ui::alpha(rgb(0xffd23f), k), t);
        star(g, cx + std::cos(orbit + 3.14159f) * 110, cy + std::sin(orbit + 3.14159f) * 30, 16, ui::alpha(ui::A2, k));
        if (!ui::reduced()) for (int i = 0; i < 3; ++i) {
            float ph = std::fmod(float(t) * 0.6f + i / 3.f, 1.f);
            gfx::text(g, ui::F_SMALL, "+" + string(tr(K::ProgXp)), cx - 160 + i * 160, cy + 40 - ph * 90, ui::alpha(rgb(0xffd23f), k * (1 - ph)), 1);
        }
        float y = T + 30 + artH;
        for (auto& l : title) { gfx::text(g, ui::F_H2, l, cx, y, ui::alpha(ui::TEXT, k), 1); y += g.fonts[ui::F_H2].lineH + 2; }
        y += 12;
        {  // prêmios de boas-vindas: +300 EXP, protetor e a EXP de convidado
            string pills[3]; int n = 0;
            pills[n++] = "+" + std::to_string(prog::Progress::WELCOME_XP) + " " + tr(K::ProgXp) + "  \xC2\xB7  " + tr(K::ProgWelcomeGift);
            pills[n++] = tr(K::ProgShieldGift);
            if (welcomeGuest > 0) pills[n++] = "+" + std::to_string(welcomeGuest) + " " + tr(K::ProgXp) + "  \xC2\xB7  " + tr(K::ProgGuestSaved);
            float tot = 0, pw[3]; for (int i = 0; i < n; ++i) { pw[i] = gfx::textWidth(g, ui::F_SMALL, pills[i]) + 32; tot += pw[i] + (i ? 10 : 0); }
            float px = cx - std::min(tot, P - 60) / 2;
            for (int i = 0; i < n; ++i) {
                const float appear = ui::fxOff() ? 1 : easeOut((st - 0.5f - i * 0.15f) / 0.4f), a = k * appear;
                const float w2 = std::min(pw[i], P - 60);
                gfx::rect(g, px, y + (1 - appear) * 10, w2, pillH, ui::alpha(rgb(0x3b2a0a), a), pillH / 2);
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, pills[i], w2 - 24), px + w2 / 2, y + (1 - appear) * 10 + 9, ui::alpha(rgb(0xffd23f), a), 1);
                px += w2 + 10;
            }
            y += pillH + 14;
        }
        const float bx = L + 60, bw = P - 120;
        for (int i = 0; i < 4; ++i) {
            const float ry = y + i * rowH, ic = ry + rowH / 2 - 2;
            const float appear = ui::fxOff() ? 1 : easeOut((st - 0.3f - i * 0.12f) / 0.4f);
            const float a = k * appear, sx = bx + 22 + (1 - appear) * 20;
            if (i == 0) { circle(g, sx, ic, 16, ui::alpha(rgb(0xffd23f), a)); star(g, sx, ic, 10, ui::alpha(ui::SURFACE, a)); }
            else if (i == 1) flame(g, sx, ic, 14, ui::alpha(rgb(0xff7a00), a), ui::alpha(rgb(0xffd23f), a), t);
            else if (i == 2) trophy(g, sx, ic + 2, 15, ui::alpha(ui::A1, a), ui::alpha(ui::SURFACE, a));
            else for (int b = 0; b < 3; ++b) gfx::rect(g, sx - 12 + b * 9, ic + 10 - (b == 1 ? 22 : b == 0 ? 15 : 10), 7, b == 1 ? 22 : b == 0 ? 15 : 10, ui::alpha(b == 1 ? rgb(0xffd23f) : ui::MUTED, a), 1.5f);
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, tr(bullets[i]), bw - 60), sx + 32, ry + (rowH - bodyH) / 2, ui::alpha(ui::TEXT, a));
        }
        const char* label = tr(K::ProgStart);
        const float bw2 = gfx::textWidth(g, ui::F_SMALL, label) + 92, by = T + PH - 30 - 52;
        notices::bigButton(g, cx - bw2 / 2, by, "A", XA, label, true, k);
    }

    // ----- Tela principal -----
    void draw(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!open || !p) return;
        lastG = &g;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float k = ui::fxOff() ? 1 : easeOut(float(now - openAt) / 320.f);
        const float kt = ui::fxOff() ? 1 : easeOut(float(now - tabAt) / 260.f);
        gfx::rect(g, 0, 0, ui::W, ui::H, ui::BG, 0);
        const float x0 = contentX(), cw = contentW(), top = contentTop(g);
        const float slide = (1 - kt) * 18;

        if (!p->active) { drawGate(g, lang, t, k); return; }
        pullFriends(); pollFriend();
        if (tab == 0) drawWay(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == 1 || tab == 2 || tab == TAB_FBOARD) drawBoard(g, lang, t, x0, top + slide, cw, kt, tab == 1 ? rank::WEEK : tab == 2 ? rank::GLOBAL : rank::FRIENDS);
        else if (tab == TAB_INVITE) drawInvite(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_LINK) drawLink(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_FRIENDS) drawFriends(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_TODAY) drawToday(g, lang, t, x0, top + slide, cw, kt);
        else drawCollection(g, lang, t, x0, top + slide, cw, kt);

        // Cabeçalho por cima do conteúdo rolado.
        gfx::rect(g, 0, 0, ui::W, top - 12, ui::BG, 0);
        gfx::vgrad(g, 0, top - 12, ui::W, 16, ui::BG, ui::alpha(ui::BG, 0));
        trophy(g, x0 + 18, 50, 18, ui::A1, ui::BG);
        gfx::text(g, ui::F_H2, tr(K::Progress), x0 + 46, 50 - g.fonts[ui::F_H2].lineH / 2, ui::alpha(ui::TEXT, k));
        // Data comemorativa: selo à direita.
        if (p->season && p->seasonal) {
            const auto& s = prog::seasonInfo(p->season);
            const string label = string(s.name.get(lang)) + "  ·  " + tr(K::ProgDoubleXp);
            const float ph = g.fonts[ui::F_SMALL].lineH + 14, pw = gfx::textWidth(g, ui::F_SMALL, label) + 28;
            gfx::hgrad(g, x0 + cw - pw, 50 - ph / 2, pw, ph, ui::alpha(rgb(s.c1), 0.9f), ui::alpha(rgb(s.c2), 0.9f), ph / 2);
            gfx::text(g, ui::F_SMALL, label, x0 + cw - pw / 2, 50 - g.fonts[ui::F_SMALL].lineH / 2, ui::INK, 1);
        }
        // Abas (LB/RB)
        const K gnames[GROUPS] = {K::ProgTabToday, K::ProgTabCompete, K::ProgTabCollection, K::ProgTabFriends};
        const float th = std::max(40.f, g.fonts[ui::F_SMALL].lineH + 16), ty = 104;
        float tx = x0 + buttonGlyph(g, x0, ty + (th - 24) / 2, "LB", XG) + 12;
        float xs[GROUPS], ws[GROUPS];
        for (int i = 0; i < GROUPS; ++i) { ws[i] = gfx::textWidth(g, ui::F_SMALL, tr(gnames[i])) + 48; xs[i] = tx; tx += ws[i] + 8; }
        if (tabX < 0) { tabX = xs[group]; tabW = ws[group]; }
        tabX += (xs[group] - tabX) * ui::ease(0.3f); tabW += (ws[group] - tabW) * ui::ease(0.3f);
        for (int i = 0; i < GROUPS; ++i) gfx::rect(g, xs[i], ty, ws[i], th, ui::SURFACE, th / 2);
        gfx::hgrad(g, tabX, ty, tabW, th, ui::A1, ui::A2, th / 2);
        for (int i = 0; i < GROUPS; ++i) gfx::text(g, ui::F_SMALL, tr(gnames[i]), xs[i] + ws[i] / 2, ty + (th - g.fonts[ui::F_SMALL].lineH) / 2, i == group ? ui::TEXT : ui::MUTED, 1);
        auto count = [&](int i, int n) {  // quantos avisos há nessa aba (mesmo globo do menu lateral)
            const string s = n > 99 ? string("+99") : std::to_string(n); const float h = g.fonts[ui::F_BADGE].lineH + 5, w = std::max(h, gfx::textWidth(g, ui::F_BADGE, s) + 10), cx = xs[i] + ws[i] - 12, cy = ty + 4;
            if (!ui::reduced()) { const float ph = float(std::fmod(t * 0.8, 1.0)); gfx::rect(g, cx - w / 2 - 7 * ph, cy - h / 2 - 7 * ph, w + 14 * ph, h + 14 * ph, ui::alpha(rgb(0xff0f3c), 0.35f * (1 - ph)), h / 2 + 7 * ph); }
            gfx::rect(g, cx - w / 2 - 2, cy - h / 2 - 2, w + 4, h + 4, ui::BG, h / 2 + 2);
            gfx::rect(g, cx - w / 2, cy - h / 2, w, h, rgb(0xff0f3c), h / 2);
            gfx::text(g, ui::F_BADGE, s, cx, cy - g.fonts[ui::F_BADGE].lineH / 2, rgb(0xffffff), 1);
        };
        auto dot = [&](int i) {
            const float pulse = ui::reduced() ? 0 : 0.5f + 0.5f * std::sin(float(t) * 4);
            circle(g, xs[i] + ws[i] - 10, ty + 8, 7 + 3 * pulse, ui::alpha(rgb(0xffd23f), 0.25f * pulse), 4);
            circle(g, xs[i] + ws[i] - 10, ty + 8, 5, rgb(0xffd23f));
        };
        if (tab != TAB_FRIENDS && !fr.reqs.empty()) count(3, (int)fr.reqs.size());  // Amigos: solicitações por responder
        else if (group != 3 && !p->referred && p->invited == 0) dot(3);              // Amigos: ainda sem convite (dica, não é aviso)
        if (tab != TAB_TODAY && p->chestAvailable()) count(0, (p->chestReady() ? 1 : 0) + p->chestKeys);  // Hoje: baús esperando
        if (group != 2 && freshItems > 0) count(2, freshItems);                      // Coleção: novidades
        const float rbEnd = tx + 4 + buttonGlyph(g, tx + 4, ty + (th - 24) / 2, "RB", XG);
        // Vistas da aba, à direita (Y troca). Se não couberem, só a atual com pontinhos.
        const int n = subCount(group);
        if (n > 1 && group != 2) {  // a Coleção tem a sua própria fileira de categorias
            std::vector<string> vn;
            if (group == 0) vn = {tr(K::ProgTabToday), tr(K::TdWay)};
            else if (group == 1) vn = {tr(leagueOn ? K::ProgLeague : K::ProgWeekly), tr(K::ProgGlobal), tr(K::FrBoardTab)};
            else vn = {tr(K::FrTab), tr(K::ProgInvite), tr(K::ProgLinkTab)};
            const float avail = x0 + cw - rbEnd - 28;
            int font = ui::F_SMALL; float pad = 28, gp = 6;
            auto total = [&]() { float w = 34; for (auto& v : vn) w += gfx::textWidth(g, font, v) + pad + gp; return w; };
            if (total() > avail) { font = ui::F_TINY; pad = 20; gp = 4; }
            const float ph = g.fonts[font].lineH + 14, py = ty + (th - ph) / 2;
            if (total() <= avail) {
                float px = x0 + cw - total() + gp;
                buttonGlyph(g, px, ty + (th - 24) / 2, "Y", XY); px += 34;
                for (int i = 0; i < n; ++i) {
                    const float w = gfx::textWidth(g, font, vn[i]) + pad; const bool on = i == gsub[group];
                    gfx::rect(g, px, py, w, ph, on ? ui::TEXT : ui::SURFACE, ph / 2);
                    gfx::text(g, font, vn[i], px + w / 2, py + 7, on ? ui::INK : ui::MUTED, 1);
                    px += w + gp;
                }
            } else {
                const string& v = vn[gsub[group]];
                const int vf = gfx::textWidth(g, ui::F_SMALL, v) + 28 + 34 + 10 > x0 + cw - rbEnd ? ui::F_TINY : ui::F_SMALL; const float vh = g.fonts[vf].lineH + 14;
                const float w = gfx::textWidth(g, vf, v) + (vf == ui::F_TINY ? 20 : 28); const bool dots = x0 + cw - w - n * 12.f - 12 - 34 > rbEnd + 6;  // sem lugar para os pontinhos, o Y não cobre o RB
                const float px = x0 + cw - w - (dots ? n * 12.f + 12 : 0);
                buttonGlyph(g, px - 34, ty + (th - 24) / 2, "Y", XY);
                gfx::rect(g, px, ty + (th - vh) / 2, w, vh, ui::TEXT, vh / 2);
                gfx::text(g, vf, v, px + w / 2, ty + (th - vh) / 2 + 7, ui::INK, 1);
                if (dots) for (int i = 0; i < n; ++i) circle(g, px + w + 16 + i * 12, ty + th / 2, 3.5f, i == gsub[group] ? ui::TEXT : ui::FAINT);
            }
        }
        {   // contador do salvamento no servidor, à direita do título (antes do selo da data comemorativa)
            float right = x0 + cw;
            if (p->season && p->seasonal) {
                const auto& s2 = prog::seasonInfo(p->season);
                right -= gfx::textWidth(g, ui::F_SMALL, string(s2.name.get(lang)) + "  ·  " + tr(K::ProgDoubleXp)) + 28 + 20;
            }
            drawSaveStatus(g, lang, t, right, 50, k);
        }
        drawProfile(g, lang, t);
    }

    void card(gfx::Gfx& g, float x, float y, float w, float h, float a) { gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, a), 20); }

    // Sem sessão: Progresso bloqueado, com o botão para entrar.
    void drawGate(gfx::Gfx& g, i18n::Lang lang, double t, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        trophy(g, contentX() + 18, 50, 18, ui::A1, ui::BG);
        gfx::text(g, ui::F_H2, tr(K::Progress), contentX() + 46, 50 - g.fonts[ui::F_H2].lineH / 2, ui::alpha(ui::TEXT, a));
        const float w = std::min(560.f, ui::W - 200), bH = g.fonts[ui::F_BODY].lineH;
        auto body = gfx::wrap(g, ui::F_BODY, tr(K::ProgGateBody), w - 80, 4);
        const float h = 40 + 70 + g.fonts[ui::F_H2].lineH + 14 + body.size() * (bH + 4) + 24 + 52 + 34;
        const float x = contentX() + (contentW() - w) / 2, y = std::max(110.f, (ui::H - h) / 2) + (1 - a) * 20;
        gfx::shadow(g, x, y + 10, w, h, 24, 30, 0.5f * a);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, a), 24);
        const float cx = x + w / 2;
        float yy = y + 40 + 35;
        if (!ui::reduced()) circle(g, cx, yy, 46, ui::alpha(ui::A1, 0.12f * a), 20);
        circle(g, cx, yy, 35, ui::alpha(ui::SURFACE2, a));
        lock(g, cx, yy + 6, 20, ui::alpha(ui::TEXT, a), ui::alpha(ui::SURFACE2, a));
        yy += 35 + 18;
        gfx::text(g, ui::F_H2, tr(K::ProgGateTitle), cx, yy, ui::alpha(ui::TEXT, a), 1); yy += g.fonts[ui::F_H2].lineH + 14;
        for (auto& l : body) { gfx::text(g, ui::F_BODY, l, cx, yy, ui::alpha(ui::MUTED, a), 1); yy += bH + 4; }
        yy += 24;
        const char* label = tr(K::ProgGateAction);
        const float bw = gfx::textWidth(g, ui::F_SMALL, label) + 92;
        notices::bigButton(g, cx - bw / 2, yy, "A", XA, label, true, a);
        (void)t;
    }

    static K referErrKey(const string& e) {
        if (e == "bad_code") return K::ProgErrBadCode;
        if (e == "not_found") return K::ProgErrNotFound;
        if (e == "self") return K::ProgErrSelf;
        if (e == "already") return K::ProgErrAlready;
        if (e == "too_old") return K::ProgErrTooOld;
        if (e == "loop") return K::ProgErrLoop;
        if (e == "limit") return K::ProgErrLimit;
        return K::ProgErrRetry;
    }
    // Uma letra do código numa peça (meu código e o do amigo).
    void codeTile(gfx::Gfx& g, float x, float y, float w, float h, char c, Color top, Color bottom, Color ink, float a) {
        gfx::vgrad(g, x, y, w, h, ui::alpha(top, a), ui::alpha(bottom, a), 10);
        if (c) gfx::text(g, ui::F_CODE, string(1, c), x + w / 2, y + (h - g.fonts[ui::F_CODE].lineH) / 2, ui::alpha(ink, a), 1);
    }
    // Aba Convidar: à esquerda o meu código e o que eu ganho; à direita, o código de quem me convidou.
    // Casas do código e teclado de 32 caracteres (com o QR do celular ao lado). Devolve o y logo abaixo.
    float drawCodeKeys(gfx::Gfx& g, i18n::Lang lang, double t, float x, float yy, float w, bool busy, const string& errText, bool active, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float sH = g.fonts[ui::F_SMALL].lineH, rx = x + w / 2;
        const float tileW = std::min(54.f, (w - 48 - 7 * 8 - 14) / 8), tileH = std::max(tileW * 1.2f, g.fonts[ui::F_CODE].lineH + 16);
        // Casas do código: enchem da esquerda para a direita; o cursor pisca na próxima.
        const float cH = std::min(tileH, 52.f), cW = std::min(tileW, cH * 0.85f);
        auto slotX = [&](int i) { const float total = 8 * cW + 7 * 6 + 12; return rx - total / 2 + i * (cW + 6) + (i >= 4 ? 12 : 0); };
        const bool shake = codeErrAt && now - codeErrAt < 400 && !ui::reduced();
        const float sx = shake ? std::sin(float(now - codeErrAt) * 0.08f) * 6 * (1 - float(now - codeErrAt) / 400.f) : 0;
        for (int i = 0; i < prog::CODE_LEN; ++i) {
            const float tx = slotX(i) + sx;
            const bool filled = i < codeLen, cursor = i == codeLen && !busy && active;
            const float pop = filled && i == codeLen - 1 && !ui::reduced() ? 1 - clamp01(float(now - codeTypedAt) / 180.f) : 0;
            if (cursor) gfx::rect(g, tx - 3, yy - 3, cW + 6, cH + 6, ui::alpha(ui::A1, 0.8f * a), 11);
            gfx::rect(g, tx - pop * 3, yy - pop * 3, cW + pop * 6, cH + pop * 6, ui::alpha(filled ? ui::mix(ui::SURFACE2, ui::A1, 0.18f) : ui::SURFACE2, a), 9);
            if (filled) gfx::text(g, ui::F_CODE, string(1, prog::CODE_ABC[codeIn[i]]), tx + cW / 2, yy + (cH - g.fonts[ui::F_CODE].lineH) / 2, ui::alpha(ui::TEXT, a), 1);
            else if (cursor && (ui::reduced() || int(t * 2) % 2 == 0)) gfx::rect(g, tx + cW * 0.3f, yy + cH - 12, cW * 0.4f, 3, ui::alpha(ui::TEXT, a), 1.5f);
        }
        yy += cH + 10;
        // Estado: verificando ou erro (uma linha)
        if (busy) {
            const string s = tr(K::ProgChecking);
            for (int i = 0; i < 3; ++i) circle(g, rx - gfx::textWidth(g, ui::F_SMALL, s) / 2 - 34 + i * 9, yy + sH / 2, 3, ui::alpha(ui::A1, (0.3f + 0.7f * (int(t * 3) % 3 == i)) * a));
            gfx::text(g, ui::F_SMALL, s, rx, yy, ui::alpha(ui::TEXT, a), 1);
        } else if (!errText.empty() && codeLen == prog::CODE_LEN) {
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, errText, w - 40), rx, yy, ui::alpha(rgb(0xff6b6b), a), 1);
        }
        yy += sH + 10;
        // Teclado: só os 32 caracteres do código, 8 x 4. Ao lado, o QR da página do celular.
        if (phoneUrl != phoneQrFor) { phoneQrFor = phoneUrl; phoneQr = phoneUrl.empty() ? qr::Code{} : qr::encode(phoneUrl); }
        const int quiet = 2; const float mod = 2.5f, qrBox = phoneQr.size ? (phoneQr.size + 2 * quiet) * mod : 0;
        const float gridW = w - 48 - (qrBox ? qrBox + 18 : 0), kGap = 6;
        const float kw = std::min(46.f, (gridW - (KEY_COLS - 1) * kGap) / KEY_COLS), kh = std::min(40.f, std::max(34.f, g.fonts[ui::F_BODY].lineH + 12));
        const float gx = x + 24 + (gridW - (KEY_COLS * kw + (KEY_COLS - 1) * kGap)) / 2, gy = yy;
        const bool typing = !busy && active;
        for (int i = 0; i < KEY_COLS * KEY_ROWS; ++i) {
            const float kx = gx + (i % KEY_COLS) * (kw + kGap), ky = gy + (i / KEY_COLS) * (kh + kGap);
            const bool on = i == keySel && typing;
            if (on) {
                gfx::rect(g, kx - 3, ky - 3, kw + 6, kh + 6, ui::alpha(ui::A1, 0.35f * a), 10, 6);
                gfx::hgrad(g, kx, ky, kw, kh, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 8);
            } else gfx::rect(g, kx, ky, kw, kh, ui::alpha(ui::SURFACE2, a), 8);
            gfx::text(g, ui::F_BODY, string(1, prog::CODE_ABC[i]), kx + kw / 2, ky + (kh - g.fonts[ui::F_BODY].lineH) / 2, ui::alpha(on ? ui::INK : ui::TEXT, typing ? a : 0.4f * a), 1);
        }
        const float gridH = KEY_ROWS * kh + (KEY_ROWS - 1) * kGap;
        if (qrBox) {
            const float qx = x + w - 24 - qrBox, qy = gy + (gridH - qrBox) / 2;
            gfx::rect(g, qx, qy, qrBox, qrBox, ui::alpha(rgb(0xffffff), a), 6);
            for (int qy2 = 0; qy2 < phoneQr.size; ++qy2)
                for (int qx2 = 0; qx2 < phoneQr.size;) {
                    if (!phoneQr.at(qx2, qy2)) { ++qx2; continue; }
                    int run = qx2; while (run < phoneQr.size && phoneQr.at(run, qy2)) ++run;
                    gfx::rect(g, qx + (quiet + qx2) * mod, qy + (quiet + qy2) * mod, (run - qx2) * mod, mod, ui::alpha(rgb(0x0b0b0e), a));
                    qx2 = run;
                }
        }
        yy = gy + gridH + 10;
        if (qrBox) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(K::ProgCodePhone), w - 48), x + w - 24, yy, ui::alpha(ui::MUTED, a), 2);
        return yy;
    }
    void drawInvite(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float bottom = ui::H - 36, H = bottom - y0, gap = 20, w = (cw - gap) / 2;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f);
        const float tileW = std::min(54.f, (w - 48 - 7 * 8 - 14) / 8), tileH = std::max(tileW * 1.2f, g.fonts[ui::F_CODE].lineH + 16);
        auto tilesX = [&](float cx, int i) { const float total = 8 * tileW + 7 * 8 + 14; return cx - total / 2 + i * (tileW + 8) + (i >= 4 ? 14 : 0); };

        // ---- Meu código ----
        float x = x0, y = y0;
        gfx::shadow(g, x, y + 8, w, H, 20, 26, 0.35f * a);
        card(g, x, y, w, H, a);
        gfx::hgrad(g, x + 20, y, w - 40, 3, ui::alpha(gold, a), ui::alpha(ui::A1, a), 1.5f);
        const float cx = x + w / 2;
        float yy = y + 28;
        const float bob = ui::reduced() ? 0 : std::sin(float(t) * 2.4f) * 3;
        if (!ui::reduced()) circle(g, cx, yy + 30 + bob, 44, ui::alpha(gold, 0.10f * a), 18);
        giftBox(g, cx, yy + 34 + bob, 22, ui::alpha(ui::A1, a), ui::alpha(gold, a));
        if (!ui::reduced()) for (int i = 0; i < 4; ++i) {  // brilhos em volta do presente
            const float ang = float(t) * 0.9f + i * 1.5708f, tw = 0.5f + 0.5f * std::sin(float(t) * 3 + i * 1.7f);
            star(g, cx + std::cos(ang) * 52, yy + 30 + std::sin(ang) * 30, 4 + 3 * tw, ui::alpha(gold, (0.35f + 0.5f * tw) * a));
        }
        yy += 84;
        gfx::text(g, ui::F_H2, tr(K::ProgYourCode), cx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 14;
        const string mine = p->code();
        for (int i = 0; i < prog::CODE_LEN && i < int(mine.size()); ++i) {
            const float shine = ui::reduced() ? 0 : std::max(0.f, std::sin(float(t) * 2.2f - i * 0.45f)) * 0.25f;
            codeTile(g, tilesX(cx, i), yy, tileW, tileH, mine[i], ui::mix(ui::SURFACE2, gold, 0.18f + shine), ui::SURFACE2, ui::TEXT, a);
        }
        yy += tileH + 16;
        for (auto& l : gfx::wrap(g, ui::F_SMALL, tr(K::ProgInviteBody), w - 60, 3)) { gfx::text(g, ui::F_SMALL, l, cx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 3; }
        yy += 14;
        // Recompensas
        const float rw = (w - 48 - 12) / 2, rh = hH + sH + 22;
        const struct { int xp; K who; Color c; } rewards[2] = {{prog::INVITER_XP, K::ProgForYou, gold}, {prog::INVITEE_XP, K::ProgForFriend, ui::A2}};
        for (int i = 0; i < 2; ++i) {
            const float rx = x + 24 + i * (rw + 12);
            gfx::rect(g, rx, yy, rw, rh, ui::alpha(ui::SURFACE2, a), 14);
            gfx::text(g, ui::F_H2, "+" + std::to_string(rewards[i].xp) + " " + tr(K::ProgXp), rx + rw / 2, yy + 10, ui::alpha(rewards[i].c, a), 1);
            gfx::text(g, ui::F_SMALL, tr(rewards[i].who), rx + rw / 2, yy + 12 + hH, ui::alpha(ui::MUTED, a), 1);
        }
        yy += rh + 18;
        // Amigos convidados: N / 20 em pontos
        if (yy + sH + 30 < bottom) {
            gfx::text(g, ui::F_SMALL, tr(K::ProgFriendsInvited), x + 24, yy, ui::alpha(ui::TEXT, a));
            gfx::text(g, ui::F_SMALL, std::to_string(p->invited) + " / " + std::to_string(prog::MAX_INVITES), x + w - 24, yy, ui::alpha(gold, a), 2);
            yy += sH + 10;
            const float dw = (w - 48) / prog::MAX_INVITES;
            for (int i = 0; i < prog::MAX_INVITES; ++i)
                gfx::rect(g, x + 24 + i * dw + 1, yy, dw - 3, 8, ui::alpha(i < p->invited ? gold : ui::SURFACE2, a), 4);
        }

        // ---- Código do amigo ----
        x = x0 + w + gap; y = y0;
        gfx::shadow(g, x, y + 8, w, H, 20, 26, 0.35f * a);
        card(g, x, y, w, H, a);
        const float rx = x + w / 2;
        yy = y + 30;
        string err, who; int bonus = 0;
        const rank::State st = net ? net->referStatus(&err, &who, &bonus) : rank::IDLE;
        if (p->referred) {
            const float pop = ui::fxOff() || !codeOkAt ? 1 : easeOut(std::min(1.f, float(now - codeOkAt) / 500.f));
            yy += 24;
            if (!ui::reduced() && codeOkAt && now - codeOkAt < 1600) {
                const float k = float(now - codeOkAt) / 1600.f;
                circle(g, rx, yy + 40, 40 + 70 * k, ui::alpha(rgb(0x34c759), 0.3f * (1 - k) * a), 6);
            }
            circle(g, rx, yy + 40, 40 * pop, ui::alpha(rgb(0x34c759), a));
            check(g, rx, yy + 40, 22 * pop, ui::alpha(rgb(0xffffff), a));
            yy += 100;
            gfx::text(g, ui::F_SMALL, tr(K::ProgInvitedBy), rx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 4;
            const string name = p->referrer.empty() ? string("—") : p->referrer;
            gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, name, w - 60), rx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 18;
            const string got = "+" + std::to_string(prog::INVITEE_XP) + " " + tr(K::ProgXp) + " " + tr(K::ProgGiftReceived);
            const float gw = gfx::textWidth(g, ui::F_SMALL, got) + 32, gh = sH + 14;
            gfx::rect(g, rx - gw / 2, yy, gw, gh, ui::alpha(ui::mix(ui::SURFACE2, gold, 0.25f), a), gh / 2);
            gfx::text(g, ui::F_SMALL, got, rx, yy + 7, ui::alpha(gold, a), 1);
            return;
        }
        gfx::text(g, ui::F_H2, tr(K::ProgEnterCode), rx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 4;
        gfx::text(g, ui::F_SMALL, tr(K::ProgEnterHint), rx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 16;
        yy = drawCodeKeys(g, lang, t, x, yy, w, st == rank::LOADING, (st == rank::OFFLINE || st == rank::NO_SERVER) ? string(tr(referErrKey(err))) : string(), true, a);
        // Botões
        const float hy = bottom - 30 - tH - 24 - 8;
        float hx = x + 24;
        auto hint = [&](const char* b, Color c, K k) {
            hx += buttonGlyph(g, hx, hy, b, c) + 8; gfx::text(g, ui::F_SMALL, tr(k), hx, hy + (24 - sH) / 2, ui::alpha(ui::TEXT, a)); hx += gfx::textWidth(g, ui::F_SMALL, tr(k)) + 20;
        };
        hint("A", XA, K::ProgCodeType); hint("X", XX, K::ProgCodeBack); hint("Y", XY, K::ProgCodeClear);
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(K::ProgInviteWindow), w - 48), x + 24, bottom - 22 - tH, ui::alpha(ui::FAINT, a));
    }

    // Outra Xbox: à esquerda, mostrar um código para a outra consola; à direita, escrever o código que a outra mostra.
    void drawLink(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float bottom = ui::H - 36, H = bottom - y0, gap = 20, w = (cw - gap) / 2;
        const float sH = g.fonts[ui::F_SMALL].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color green = rgb(0x4ade80), blue = rgb(0x38bdf8), amber = rgb(0xfbbf24);
        // ---- Esta Xbox ----
        float x = x0, y = y0;
        gfx::shadow(g, x, y + 8, w, H, 20, 26, 0.35f * a);
        card(g, x, y, w, H, a);
        gfx::hgrad(g, x + 20, y, w - 40, 3, ui::alpha(blue, a), ui::alpha(ui::A1, a), 1.5f);
        const float cx = x + w / 2;
        float yy = y + 26;
        {   // duas consolas com pontinhos entre elas
            const float bob = ui::reduced() ? 0 : std::sin(float(t) * 2.2f) * 2;
            for (int i = 0; i < 2; ++i) {
                const float bx = cx + (i ? 46 : -46), by = yy + 26 + (i ? -bob : bob);
                gfx::rect(g, bx - 26, by - 16, 52, 32, ui::alpha(ui::SURFACE2, a), 9);
                gfx::rect(g, bx - 26, by - 16, 52, 32, ui::alpha(i ? ui::A1 : blue, 0.5f * a), 9, 2);
                circle(g, bx + 14, by, 5, ui::alpha(green, a));
                gfx::rect(g, bx - 18, by - 2, 20, 4, ui::alpha(ui::FAINT, a), 2);
            }
            const float sp = ui::reduced() ? 0.5f : float(std::fmod(t * 0.8, 1.0));
            for (int k = 0; k < 3; ++k) circle(g, cx - 12 + k * 12, yy + 26, 3, ui::alpha(ui::TEXT, (0.25f + 0.75f * (std::fabs(sp * 3 - k - 0.5f) < 0.6f)) * a));
        }
        yy += 66;
        gfx::text(g, ui::F_H2, tr(K::ProgLinkTitle), cx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 8;
        for (auto& l : gfx::wrap(g, ui::F_SMALL, tr(K::ProgLinkBody), w - 60, 3)) { gfx::text(g, ui::F_SMALL, l, cx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 3; }
        yy += 18;
        const bool showing = !linkCode.empty() && now < linkUntil;
        if (showing) {
            const float tileW = std::min(50.f, (w - 48 - 7 * 8 - 14) / 8), tileH = std::max(tileW * 1.2f, g.fonts[ui::F_CODE].lineH + 16);
            const float total = 8 * tileW + 7 * 8 + 14;
            for (int i = 0; i < 8 && i < int(linkCode.size()); ++i) {
                const float shine = ui::reduced() ? 0 : std::max(0.f, std::sin(float(t) * 2.2f - i * 0.45f)) * 0.25f;
                codeTile(g, cx - total / 2 + i * (tileW + 8) + (i >= 4 ? 14 : 0), yy, tileW, tileH, linkCode[size_t(i)], ui::mix(ui::SURFACE2, blue, 0.18f + shine), ui::SURFACE2, ui::TEXT, a);
            }
            yy += tileH + 14;
            const int sec = int((linkUntil - now + 999) / 1000);
            char b[16]; std::snprintf(b, sizeof b, "%d:%02d", sec / 60, sec % 60);
            char m[96]; std::snprintf(m, sizeof m, tr(K::ProgLinkExpires), b);
            ring(g, cx - gfx::textWidth(g, ui::F_SMALL, m) / 2 - 18, yy + sH / 2, 8, clamp01(float(linkUntil - now) / 600000.f), ui::alpha(blue, a), ui::alpha(ui::SURFACE2, a), 3);
            gfx::text(g, ui::F_SMALL, m, cx, yy, ui::alpha(ui::TEXT, a), 1); yy += sH + 8;
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(K::ProgLinkWhere), w - 40), cx, yy, ui::alpha(ui::MUTED, a), 1);
        } else if (linkLast == rank::LOADING) {
            spinner(g, cx, yy + 24, 16, t);
            gfx::text(g, ui::F_SMALL, tr(K::ProgLinkMaking), cx, yy + 52, ui::alpha(ui::MUTED, a), 1);
        } else {
            const char* bl = tr(K::ProgLinkShow);
            const float bw = gfx::textWidth(g, ui::F_SMALL, bl) + 92;
            notices::bigButton(g, cx - bw / 2, yy, "A", XA, bl, linkFocus == 0, a);
            yy += 64;
            if (linkErrAt && now - linkErrAt < 6000) gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::ProgLinkFail), w - 40), cx, yy, ui::alpha(rgb(0xff6b6b), a), 1);
        }
        if (p->linked) {  // ya vinculada
            const string lb = tr(K::ProgLinked);
            const float pw = gfx::textWidth(g, ui::F_SMALL, lb) + 52, ph = sH + 14, py = bottom - 24 - ph;
            gfx::rect(g, cx - pw / 2, py, pw, ph, ui::alpha(ui::mix(ui::SURFACE2, green, 0.2f), a), ph / 2);
            check(g, cx - pw / 2 + 20, py + ph / 2, 6, ui::alpha(green, a));
            gfx::text(g, ui::F_SMALL, lb, cx + 12, py + 7, ui::alpha(green, a), 1);
        }
        // ---- Código da outra Xbox ----
        x = x0 + w + gap;
        gfx::shadow(g, x, y + 8, w, H, 20, 26, 0.35f * a);
        if (linkFocus == 1) gfx::rect(g, x - 3, y - 3, w + 6, H + 6, ui::alpha(ui::A1, 0.8f * a), 23);  // foco: borda
        card(g, x, y, w, H, a);
        const float rx = x + w / 2;
        yy = y + 30;
        if (joinOkAt) {
            const float pop = ui::fxOff() ? 1 : easeOut(std::min(1.f, float(now - joinOkAt) / 500.f));
            yy += 30;
            if (!ui::reduced() && now - joinOkAt < 1600) { const float k = float(now - joinOkAt) / 1600.f; circle(g, rx, yy + 40, 40 + 70 * k, ui::alpha(green, 0.3f * (1 - k) * a), 6); }
            circle(g, rx, yy + 40, 40 * pop, ui::alpha(green, a));
            check(g, rx, yy + 40, 22 * pop, ui::alpha(rgb(0xffffff), a));
            yy += 104;
            gfx::text(g, ui::F_H2, tr(K::ProgJoinDone), rx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 8;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, joinName, w - 60), rx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 6;
            gfx::text(g, ui::F_SMALL, string(tr(K::ProgLevel)) + " " + std::to_string(p->level()) + "  ·  " + std::to_string(p->xp) + " " + tr(K::ProgXp), rx, yy, ui::alpha(rgb(0xffd23f), a), 1);
            return;
        }
        gfx::text(g, ui::F_H2, tr(K::ProgJoinTitle), rx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 4;
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::ProgJoinHint), w - 40), rx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 10;
        {   // aviso: o progresso desta Xbox é trocado
            const string wl = gfx::ellipsize(g, ui::F_TINY, tr(K::ProgJoinWarn), w - 80);
            const float ww = gfx::textWidth(g, ui::F_TINY, wl) + 40, wh = tH + 12;
            gfx::rect(g, rx - ww / 2, yy, ww, wh, ui::alpha(ui::mix(ui::SURFACE2, amber, 0.18f), a), wh / 2);
            gfx::text(g, ui::F_TINY, "!", rx - ww / 2 + 14, yy + 6, ui::alpha(amber, a), 1);
            gfx::text(g, ui::F_TINY, wl, rx + 8, yy + 6, ui::alpha(amber, a), 1);
            yy += wh + 14;
        }
        const string jerr = tr(joinErr == "not_found" ? K::ProgJoinBad : joinErr == "full" ? K::ProgJoinFull : joinErr == "busy" ? K::ProgJoinBusy : K::ProgOffline);
        yy = drawCodeKeys(g, lang, t, x, yy, w, joinLast == rank::LOADING, joinLast == rank::OFFLINE || joinLast == rank::NO_SERVER ? jerr : string(), linkFocus == 1, a);
        const float hy = bottom - 30 - 24;
        float hx = x + 24;
        auto hint = [&](const char* bt, Color c, K k) {
            hx += buttonGlyph(g, hx, hy, bt, c) + 8; gfx::text(g, ui::F_SMALL, tr(k), hx, hy + (24 - sH) / 2, ui::alpha(ui::TEXT, a)); hx += gfx::textWidth(g, ui::F_SMALL, tr(k)) + 20;
        };
        if (linkFocus == 1) { hint("A", XA, K::ProgCodeType); hint("X", XX, K::ProgCodeBack); hint("Y", XY, K::ProgCodeClear); }
    }

    // ----- Conquistas e missões semanais -----
    static string fmtN(const char* f, int n) { char b[160]; std::snprintf(b, sizeof(b), f, n); return b; }
    static string missionText(const prog::Mission& m, i18n::Lang lang) {
        const K keys[prog::M_KIND_COUNT] = {K::ProgMisMinutes, K::ProgMisVideos, K::ProgMisDays, K::ProgMisGoals, K::ProgMisXp};
        return fmtN(i18n::get(lang, keys[std::clamp(m.kind, 0, prog::M_KIND_COUNT - 1)]), m.target);
    }
    static string achText(int i, i18n::Lang lang) {
        const auto& in = prog::achInfo(i);
        auto tr = [&](K k) { return i18n::get(lang, k); };
        switch (in.kind) {
        case prog::A_VIDEOS: return in.target == 1 ? string(tr(K::ProgAchVideo1)) : fmtN(tr(K::ProgMisVideos), in.target);
        case prog::A_MINUTES: return fmtN(tr(K::ProgMisMinutes), in.target);
        case prog::A_STREAK: return fmtN(tr(K::ProgAchStreak), in.target);
        case prog::A_LEVEL: return fmtN(tr(K::ProgAchLevel), in.target);
        case prog::A_GOALS: return fmtN(tr(K::ProgMisGoals), in.target);
        case prog::A_FRIENDS: return in.target == 1 ? string(tr(K::ProgAchFriend1)) : fmtN(tr(K::ProgAchFriends), in.target);
        case prog::A_WEEKS: return in.target == 1 ? string(tr(K::ProgAchWeeks)) : fmtN(tr(K::ProgAchWeeksN), in.target);
        case prog::A_HEARTS: return fmtN(tr(K::ProgAchHearts), in.target);
        case prog::A_COLLECT_ALL: return fmtN(tr(K::ProgAchCollectAll), in.target);
        case prog::A_CHEST: return tr(K::ProgAchChest);
        case prog::A_PASS: return fmtN(tr(K::ProgAchPass), in.target);
        case prog::A_LINKED: return tr(K::ProgAchLinked);
        case prog::A_UPDATED: return tr(K::ProgAchUpdated);
        case prog::A_MISSIONS: return fmtN(tr(K::ProgAchMissions), in.target);
        case prog::A_EQUIP: return tr(K::ProgAchEquip);
        case prog::A_GIFT: return tr(K::ProgAchGift);
        case prog::A_COLLECT: {
            const K heads[prog::CAT_COUNT] = {K::ProgAccent, K::ProgEffect, K::ProgFrame, K::ProgTitle, K::ProgBarSkin, K::ProgSaver};
            char b[200]; std::snprintf(b, sizeof(b), tr(K::ProgAchCollect), tr(heads[std::clamp(in.target, 0, prog::CAT_COUNT - 1)])); return b;
        }
        default: return tr(K::ProgAchReferred);
        }
    }
    static uint32_t missionColor(int kind) { const uint32_t c[prog::M_KIND_COUNT] = {0x38bdf8, 0xf43f5e, 0xfb923c, 0x34d399, 0xfbbf24}; return c[std::clamp(kind, 0, prog::M_KIND_COUNT - 1)]; }
    void missionIcon(gfx::Gfx& g, int kind, float cx, float cy, float r, double t, float a) {
        const Color c = rgb(missionColor(kind)), w = ui::alpha(rgb(0xffffff), a);
        circle(g, cx, cy, r, ui::alpha(ui::mix(ui::SURFACE2, c, 0.28f), a));
        switch (kind) {
        case prog::M_MINUTES: ring(g, cx, cy, r * 0.5f, 0.75f, ui::alpha(c, a), ui::alpha(ui::SURFACE2, a), r * 0.09f, 20); segment(g, cx, cy, cx, cy - r * 0.32f, 3, ui::alpha(c, a)); break;
        case prog::M_VIDEOS: gfx::triangle(g, cx - r * 0.3f, cy - r * 0.42f, cx - r * 0.3f, cy + r * 0.42f, cx + r * 0.45f, cy, ui::alpha(c, a)); break;
        case prog::M_DAYS: flame(g, cx, cy + r * 0.1f, r * 0.55f, ui::alpha(c, a), ui::alpha(rgb(0xfde047), a), ui::reduced() ? 0 : t); break;
        case prog::M_GOALS: star(g, cx, cy, r * 0.55f, ui::alpha(c, a)); break;
        default: bolt(g, cx, cy, r * 0.5f, ui::alpha(c, a)); break;
        }
        (void)w;
    }
    // Desenho de cada conquista (5.7.1): mostra o que ela pede. s = meia altura do desenho; fg = desenho; bg = disco por baixo.
    static void achIcon(gfx::Gfx& g, int i, float cx, float cy, float s, Color fg, Color bg, double t) {
        const auto& in = prog::achInfo(i);
        auto R = [&](float x, float y, float w, float h, Color c, float rad) { gfx::rect(g, cx + x * s, cy + y * s, w * s, h * s, c, rad * s); };
        auto T = [&](float x0, float y0, float x1, float y1, float x2, float y2, Color c) { gfx::triangle(g, cx + x0 * s, cy + y0 * s, cx + x1 * s, cy + y1 * s, cx + x2 * s, cy + y2 * s, c); };
        auto C = [&](float x, float y, float r, Color c) { circle(g, cx + x * s, cy + y * s, r * s, c); };
        switch (in.kind) {
        case prog::A_VIDEOS: T(-0.5f, -0.8f, -0.5f, 0.8f, 0.85f, 0, fg); break;  // play
        case prog::A_MINUTES:  // relógio
            C(0, 0, 0.95f, fg); C(0, 0, 0.72f, bg);
            segment(g, cx, cy, cx, cy - s * 0.5f, s * 0.17f, fg); segment(g, cx, cy, cx + s * 0.4f, cy + s * 0.2f, s * 0.17f, fg); C(0, 0, 0.13f, fg);
            break;
        case prog::A_STREAK: flame(g, cx, cy + s * 0.08f, s * 0.95f, fg, ui::mix(fg, bg, 0.5f), t); break;
        case prog::A_LEVEL:
            if (in.target >= prog::MAX_LEVEL) {  // coroa
                R(-0.85f, 0.25f, 1.7f, 0.4f, fg, 0.08f);
                T(-0.85f, 0.3f, -0.2f, 0.3f, -0.9f, -0.6f, fg); T(-0.42f, 0.3f, 0.42f, 0.3f, 0, -0.85f, fg); T(0.2f, 0.3f, 0.85f, 0.3f, 0.9f, -0.6f, fg);
                C(-0.9f, -0.62f, 0.14f, fg); C(0, -0.88f, 0.14f, fg); C(0.9f, -0.62f, 0.14f, fg);
            } else { shieldIcon(g, cx, cy, s * 0.92f, fg, bg); T(-0.32f, 0.12f, 0.32f, 0.12f, 0, -0.38f, fg); }  // escudo com seta para cima
            break;
        case prog::A_GOALS:  // alvo
            C(0, 0, 0.95f, fg); C(0, 0, 0.72f, bg); C(0, 0, 0.5f, fg); C(0, 0, 0.28f, bg); C(0, 0, 0.13f, fg); break;
        case prog::A_MISSIONS:  // bandeira
            R(-0.62f, -0.92f, 0.17f, 1.84f, fg, 0.06f); R(-0.48f, -0.86f, 1.18f, 0.84f, fg, 0.04f); T(0.71f, -0.87f, 0.71f, -0.01f, 0.32f, -0.44f, bg); break;
        case prog::A_WEEKS:  // calendário com visto
            R(-0.85f, -0.68f, 1.7f, 1.55f, fg, 0.18f); R(-0.68f, -0.26f, 1.36f, 0.96f, bg, 0.08f);
            R(-0.5f, -0.92f, 0.17f, 0.45f, fg, 0.08f); R(0.33f, -0.92f, 0.17f, 0.45f, fg, 0.08f);
            check(g, cx, cy + s * 0.22f, s * 0.62f, fg); break;
        case prog::A_FRIENDS:  // duas pessoas
            C(0.45f, -0.4f, 0.3f, fg); R(0.08f, -0.02f, 0.78f, 0.72f, fg, 0.3f);
            C(-0.2f, -0.32f, 0.46f, bg); R(-0.86f, 0.05f, 1.28f, 0.9f, bg, 0.42f);
            C(-0.2f, -0.32f, 0.36f, fg); R(-0.76f, 0.15f, 1.1f, 0.72f, fg, 0.36f); break;
        case prog::A_REFERRED:  // pessoa e brilho
            C(-0.2f, -0.35f, 0.38f, fg); R(-0.8f, 0.15f, 1.2f, 0.72f, fg, 0.36f); star(g, cx + s * 0.58f, cy - s * 0.55f, s * 0.4f, fg); break;
        case prog::A_EQUIP:  // camiseta
            R(-0.5f, -0.62f, 1.0f, 1.5f, fg, 0.1f);
            T(-0.5f, -0.62f, -1.0f, -0.08f, -0.5f, 0.05f, fg); T(-1.0f, -0.08f, -0.72f, 0.2f, -0.5f, 0.05f, fg);
            T(0.5f, -0.62f, 1.0f, -0.08f, 0.5f, 0.05f, fg); T(1.0f, -0.08f, 0.72f, 0.2f, 0.5f, 0.05f, fg);
            C(0, -0.66f, 0.26f, bg); break;
        case prog::A_GIFT: giftBox(g, cx, cy + s * 0.15f, s * 0.78f, fg, bg); break;
        case prog::A_COLLECT:
            switch (in.target) {
            case prog::CAT_ACCENT:  // paleta
                C(0, 0, 0.92f, fg); C(-0.42f, -0.3f, 0.17f, bg); C(0.05f, -0.52f, 0.17f, bg); C(0.48f, -0.25f, 0.17f, bg); C(0.3f, 0.42f, 0.22f, bg); break;
            case prog::CAT_EFFECT: star(g, cx - s * 0.15f, cy + s * 0.08f, s * 0.88f, fg); star(g, cx + s * 0.6f, cy - s * 0.58f, s * 0.42f, fg); break;
            case prog::CAT_FRAME: C(0, 0, 0.9f, fg); C(0, 0, 0.64f, bg); C(0, 0.06f, 0.32f, fg); star(g, cx, cy - s * 0.82f, s * 0.36f, fg); break;
            case prog::CAT_TITLE:  // etiqueta
                R(-0.75f, -0.48f, 1.15f, 0.96f, fg, 0.14f); T(0.38f, -0.48f, 0.38f, 0.48f, 0.92f, 0, fg); C(-0.42f, 0, 0.15f, bg); break;
            case prog::CAT_BAR:  // barras
                R(-0.85f, -0.62f, 1.7f, 0.32f, fg, 0.16f); R(-0.85f, -0.14f, 1.1f, 0.32f, fg, 0.16f); R(-0.85f, 0.34f, 1.45f, 0.32f, fg, 0.16f); break;
            default:  // proteção de tela: monitor
                R(-0.92f, -0.72f, 1.84f, 1.22f, fg, 0.12f); R(-0.74f, -0.56f, 1.48f, 0.9f, bg, 0.06f);
                star(g, cx, cy - s * 0.11f, s * 0.32f, fg); R(-0.1f, 0.48f, 0.2f, 0.28f, fg, 0); R(-0.46f, 0.72f, 0.92f, 0.17f, fg, 0.08f); break;
            }
            break;
        case prog::A_HEARTS: heart(g, cx, cy - s * 0.08f, s * 0.68f, fg); break;
        case prog::A_DUELS: C(-0.36f, 0.04f, 0.56f, fg); C(0.36f, 0.04f, 0.56f, fg); C(0, 0.04f, 0.3f, bg); star(g, cx, cy + s * 0.04f, s * 0.26f, fg); break;
        case prog::A_COLLECT_ALL: trophy(g, cx, cy + s * 0.08f, s * 0.95f, fg, bg); break;
        case prog::A_CHEST: chestIcon(g, cx, cy + s * 0.12f, s * 0.82f, Color{fg.r, fg.g, fg.b, 1}, Color{bg.r, bg.g, bg.b, 1}, 0, fg.a); break;
        case prog::A_PASS:  // ingresso
            R(-0.92f, -0.56f, 1.84f, 1.12f, fg, 0.12f); C(-0.92f, 0, 0.24f, bg); C(0.92f, 0, 0.24f, bg); star(g, cx, cy, s * 0.4f, bg); break;
        case prog::A_LINKED:  // dois consoles ligados
            R(-0.98f, -0.5f, 0.76f, 1.0f, fg, 0.12f); R(0.22f, -0.5f, 0.76f, 1.0f, fg, 0.12f); R(-0.26f, -0.07f, 0.52f, 0.14f, fg, 0.05f);
            C(-0.6f, 0.26f, 0.11f, bg); C(0.6f, 0.26f, 0.11f, bg); R(-0.82f, -0.34f, 0.44f, 0.1f, bg, 0.04f); R(0.38f, -0.34f, 0.44f, 0.1f, bg, 0.04f); break;
        case prog::A_UPDATED:  // seta de baixar
            R(-0.15f, -0.9f, 0.3f, 0.75f, fg, 0.06f); T(-0.55f, -0.22f, 0.55f, -0.22f, 0, 0.38f, fg); R(-0.82f, 0.56f, 1.64f, 0.26f, fg, 0.12f); break;
        default: star(g, cx, cy, s * 0.9f, fg); break;
        }
    }
    // Medalha: disco com o desenho. Ganha: na cor da conquista (a série vai de bronze a ultra), com o degrau em algarismo romano.
    // Não ganha: escura; com avanço, anel e desenho tingidos; sem avanço, um cadeado pequeno.
    static void medalAt(gfx::Gfx& g, int i, bool on, float frac, float cx, float cy, float r, bool sel, double t, float a, bool badge) {
        const auto& in = prog::achInfo(i);
        const Color c = rgb(in.color), white = rgb(0xffffff);
        if (sel) circle(g, cx, cy, r + 6, ui::alpha(ui::A1, a));
        if (sel) circle(g, cx, cy, r + 3, ui::alpha(ui::SURFACE, a));
        if (on) {
            circle(g, cx, cy, r, ui::alpha(ui::mix(c, white, 0.3f), a));
            circle(g, cx, cy, r - std::max(2.f, r * 0.1f), ui::alpha(c, a));
            achIcon(g, i, cx, cy, r * 0.5f, ui::alpha(white, a), ui::alpha(c, a), t);
            if (sel && !ui::reduced()) { const float k = 0.5f + 0.5f * std::sin(float(t) * 3); star(g, cx + r * 0.7f, cy - r * 0.7f, 5 + 2 * k, ui::alpha(rgb(0xfff3b0), a)); }
        } else {
            circle(g, cx, cy, r, ui::alpha(ui::SURFACE2, a));
            if (frac > 0) ring(g, cx, cy, r - 3, frac, ui::alpha(c, 0.9f * a), ui::alpha(ui::SURFACE2, a), std::max(1.4f, r * 0.055f), 32);
            const Color ic = frac > 0 ? ui::mix(ui::SURFACE2, c, 0.5f) : ui::mix(ui::SURFACE2, ui::MUTED, 0.38f);
            achIcon(g, i, cx, cy, r * 0.44f, ui::alpha(ic, a), ui::alpha(ui::SURFACE2, a), t);
            if (frac <= 0 && r >= 16) {
                const float lx = cx + r * 0.7f, ly = cy + r * 0.7f;
                circle(g, lx, ly, r * 0.32f, ui::alpha(ui::SURFACE, a));
                lock(g, lx, ly + r * 0.07f, r * 0.2f, ui::alpha(ui::MUTED, a), ui::alpha(ui::SURFACE, a));
            }
        }
        if (badge && in.tier >= 0 && (on || frac > 0) && r >= 16) {
            static const char* roman[5] = {"I", "II", "III", "IV", "V"};
            const string rn = roman[std::clamp(in.tier, 0, 4)];
            const float tw = gfx::textWidth(g, ui::F_TINY, rn) + 10, th = g.fonts[ui::F_TINY].lineH + 2, bx = cx + r * 0.72f - tw / 2, by = cy + r * 0.72f - th / 2;
            gfx::rect(g, bx - 2, by - 2, tw + 4, th + 4, ui::alpha(ui::SURFACE, a), th / 2 + 2);
            gfx::rect(g, bx, by, tw, th, ui::alpha(ui::SURFACE2, a), th / 2);
            gfx::text(g, ui::F_TINY, rn, bx + tw / 2, by + 1, ui::alpha(on ? c : ui::MUTED, a), 1);
        }
    }
    void medal(gfx::Gfx& g, int i, float cx, float cy, float r, bool sel, double t, float a) {
        const bool on = p->achieved(i);
        const float f = on ? 1.f : clamp01(float(p->achValue(i)) / float(std::max(1, p->achTarget(i))));
        medalAt(g, i, on, f, cx, cy, r, sel, t, a, true);
    }
    // ===== Hoje, Meu caminho e Coleção (7.2.0) =====
    // ----- Peças comuns: anel de foco que desliza, aviso curto, dicas e entrada em cascata -----
    struct Box { float x = 0, y = 0, w = 0, h = 0; };
    struct Hint { const char* btn; Color c; const char* label; };
    float tbRing[5] = {-1, 0, 0, 0, 0}; uint64_t tbPressAt = 0, tbBumpAt = 0, tbSayAt = 0; bool tbBumpX = false; string tbSay;
    void say(const string& s, bool bad = true) { tbSay = s; tbSayAt = SDL_GetTicks(); play(bad ? uisound::BUMP : uisound::SELECT); }
    void bump(bool x) { tbBumpAt = SDL_GetTicks(); tbBumpX = x; play(uisound::BUMP); }
    float enterK(int i) const { return ui::fxOff() ? 1.f : easeOut((float(SDL_GetTicks() - tabAt) - i * 55.f) / 340.f); }
    static float pulse01(double t, float sp) { return ui::reduced() ? 0.5f : 0.5f + 0.5f * float(std::sin(t * sp)); }
    // O anel fica por baixo dos cartões: chamar antes de desenhá-los.
    void focusRing(gfx::Gfx& g, const Box& b, float rad, double t, float a) {
        const float to[5] = {b.x, b.y, b.w, b.h, rad};
        if (tbRing[0] < 0 || ui::fxOff()) for (int i = 0; i < 5; ++i) tbRing[i] = to[i];
        for (int i = 0; i < 5; ++i) tbRing[i] += (to[i] - tbRing[i]) * ui::ease(0.34f);
        const uint64_t e = SDL_GetTicks() - tbBumpAt;
        const float sh = tbBumpAt && e < 240 && !ui::reduced() ? 6 * float(std::sin(e / 240.0 * 6.2832)) : 0;
        const float x = tbRing[0] + (tbBumpX ? sh : 0), y = tbRing[1] + (tbBumpX ? 0 : sh), w = tbRing[2], h = tbRing[3], r = tbRing[4];
        if (!ui::reduced()) gfx::rect(g, x - 9, y - 9, w + 18, h + 18, ui::alpha(ui::A1, (0.22f + 0.14f * pulse01(t, 3.2f)) * a), r + 9, 12);
        gfx::rect(g, x - 3, y - 3, w + 6, h + 6, ui::alpha(rgb(0xffffff), a), r + 3);
    }
    void drawHints(gfx::Gfx& g, float x0, float cw, const std::vector<Hint>& hs, float a) {
        float x = x0; const float y = ui::H - 46;
        for (const Hint& h : hs) {
            if (x + gfx::textWidth(g, ui::F_SMALL, h.label) + 44 > x0 + cw) break;
            x = hintRow(g, x, y, h.btn, h.c, h.label, a);
        }
    }
    void drawSay(gfx::Gfx& g, float cx, float maxW, float a) {
        if (!tbSayAt || tbSay.empty()) return;
        const float e = float(SDL_GetTicks() - tbSayAt); if (e > 2800) { tbSayAt = 0; return; }
        const float k = ui::fxOff() ? 1 : std::min(easeOut(e / 240.f), easeOut((2800 - e) / 240.f)), sH = g.fonts[ui::F_SMALL].lineH;
        const auto ls = gfx::wrap(g, ui::F_SMALL, tbSay, maxW - 90, 2);
        float w = 0; for (auto& l : ls) w = std::max(w, gfx::textWidth(g, ui::F_SMALL, l)); w += 52;
        const float h = ls.size() * (sH + 3) + 22, y = ui::H - 66 - h + (1 - k) * 24;
        gfx::shadow(g, cx - w / 2, y + 8, w, h, 22, 26, 0.7f * k * a);
        gfx::rect(g, cx - w / 2, y, w, h, ui::alpha(rgb(0x34353e), k * a), std::min(24.f, h / 2));
        float ty = y + 11; for (auto& l : ls) { gfx::text(g, ui::F_SMALL, l, cx, ty, ui::alpha(ui::TEXT, k * a), 1); ty += sH + 3; }
    }
    // Texto na maior das fontes que couber (da maior para a menor); corta só se nem a menor couber.
    static float fitText(gfx::Gfx& g, int big, int small, const string& s, float x, float y, float maxW, Color c, int align = 0) {
        int f = big; if (gfx::textWidth(g, f, s) > maxW) f = small;
        return gfx::text(g, f, gfx::ellipsize(g, f, s, maxW), x, y + (g.fonts[big].lineH - g.fonts[f].lineH) / 2, c, align);
    }
    static string withRest(const string& head, const string& rest) { return head + "  ·  " + rest; }

    // ----- Hoje: três cartões que se abrem, o baú, as missões e a estrada do passe -----
    int tdRow = 1, tdCol = 0, tdMis = 0, tdStep = 0, tdHits = 0; uint64_t tdHitAt = 0;
    float tdOpen[3] = {1, 0, 0}, tdMisK[4] = {}, tdLane = -1;
    static constexpr float TD_GAP = 78;
    bool todayInput(Input& in, i18n::Lang lang) {  // true: abrir o menu lateral
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const int was = tdRow * 1000 + tdCol * 100 + tdMis * 40 + tdStep, cur0 = std::clamp(p->passTier + 1, 1, int(prog::PASS_TIERS));
        auto toPass = [&] { tdRow = 2; tdStep = cur0; };
        if (in.hit(Input::X)) { if (p->active && p->welcomed) showSpin(); else bump(false); return false; }
        if (recapSeason() && in.hit(Input::START)) { recapRequested = true; play(uisound::SELECT); return false; }
        if (tdRow == 0) {
            if (in.hit(Input::LEFT)) { if (tdCol > 0) --tdCol; else return true; }
            if (in.hit(Input::RIGHT)) { if (tdCol < 2) ++tdCol; else bump(true); }
            if (in.hit(Input::UP)) bump(false);
            if (in.hit(Input::DOWN)) { tdRow = 1; tdMis = 0; tdCol = tdCol > 0 ? 1 : 0; }
        } else if (tdRow == 1) {
            if (in.hit(Input::LEFT)) { if (tdCol > 0) tdCol = 0; else return true; }
            if (in.hit(Input::RIGHT)) { if (tdCol == 0) tdCol = 1; else bump(true); }
            if (in.hit(Input::UP)) { if (tdCol && tdMis > 0) --tdMis; else tdRow = 0; }
            if (in.hit(Input::DOWN)) { if (tdCol && tdMis < 3) ++tdMis; else toPass(); }
        } else {
            if (in.hit(Input::LEFT)) { if (tdStep > 1) --tdStep; else return true; }
            if (in.hit(Input::RIGHT)) { if (tdStep < prog::PASS_TIERS) ++tdStep; else bump(true); }
            if (in.hit(Input::UP)) { tdRow = 1; if (tdCol > 1) tdCol = 1; }
            if (in.hit(Input::DOWN)) bump(false);
        }
        if (tdRow * 1000 + tdCol * 100 + tdMis * 40 + tdStep != was) { play(uisound::MOVE); tbSayAt = 0; return false; }
        if (!in.hit(Input::A)) return false;
        tbPressAt = now;
        if (tdRow == 0) {
            if (tdCol == 0) setView(0, 1);
            else if (tdCol == 1) say(tr(K::ProgShieldHelp), false);
            else say(p->goalDone ? string(tr(K::TdGoalDone)) : fmtN(tr(K::ProgGoalLeft), std::max(0, prog::DAILY_GOAL - p->todayXp)), false);
        } else if (tdRow == 1 && tdCol == 0) {
            if (!p->chestAvailable()) { say(p->date.valid ? fmtS(tr(K::ProgChestIn), prog::countdown(prog::secsToMidnight())).c_str() : tr(K::ProgChestTomorrow)); return false; }
            if (now - tdHitAt > 5000) tdHits = 0;
            ++tdHits; tdHitAt = now;
            if (tdHits < CHEST_HITS && !ui::fxOff()) { play(uisound::UPD_TICK, 0.9f + 0.25f * tdHits); haptics::play(haptics::HIT, 0.5f + 0.25f * tdHits); }
            else { tdHits = 0; chestOpen = chestAsked = true; breakChest(); }  // o terceiro golpe abre: a janela mostra o prêmio
        } else if (tdRow == 1) {
            if (tdMis == 3) say(tr(K::ProgMissionBonus), false);
            else { const prog::Mission m = p->mission(tdMis); say(p->missionDone(tdMis) ? string(tr(K::TdMisDone)) : missionText(m, lang) + ": " + std::to_string(std::min(p->missionValue(m.kind), m.target)) + " / " + std::to_string(m.target), false); }
        } else say(tdStep <= p->passTier ? tr(K::TdGot) : tr(K::ProgPassHelp), false);
        return false;
    }
    void passIcon(gfx::Gfx& g, int i, float cx, float cy, float r, bool got, double t, float a) {
        const int rw = prog::passReward(i); const float ia = got ? a : 0.75f * a;
        circle(g, cx, cy, r, ui::alpha(got ? rgb(0x8b5cf6) : rgb(0x3a2d58), a));
        if (rw == prog::PR_FRAME) { frameRing(g, prog::monthFrame(p->date.m), cx, cy, r * 0.62f, t, ia); circle(g, cx, cy, r * 0.62f, ui::alpha(rgb(0x1b1526), ia)); }
        else if (rw == prog::PR_SHIELD) shieldIcon(g, cx, cy, r * 0.5f, ui::alpha(rgb(0x38bdf8), ia), ui::alpha(rgb(0xbae6fd), ia));
        else if (rw == prog::PR_CHEST) chestIcon(g, cx, cy + 2, r * 0.46f, rgb(0x9a3412), rgb(0xfbbf24), 0, ia);
        else gfx::text(g, ui::F_TINY, "+" + std::to_string(prog::PASS_XP), cx, cy - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(got ? rgb(0xffffff) : rgb(0xcdbcf2), a), 1);
    }
    // Você na estrada: emblema pequeno que flutua com uma seta para baixo.
    void walker(gfx::Gfx& g, float cx, float footY, double t, float a) {
        const auto& rk = prog::rankInfo(p->rank());
        const float r = 15, cy = footY - r - 9 - 3 * pulse01(t, 4);
        gfx::triangle(g, cx - 6, cy + r - 2, cx + 6, cy + r - 2, cx, cy + r + 7, ui::alpha(rgb(0xffffff), a));
        circle(g, cx, cy, r + 2, ui::alpha(rgb(0xffffff), a));
        gfx::vgrad(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(rk.c2), a), ui::alpha(rgb(rk.c1), a), r);
        gfx::text(g, ui::F_TINY, std::to_string(p->level()), cx, cy - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(ui::TEXT, a), 1);
    }
    void drawToday(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const bool fx = !ui::fxOff(), pfx = fx && !ui::reduced(), narrow = cw < 900;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, tH = g.fonts[ui::F_TINY].lineH, hH = g.fonts[ui::F_H2].lineH;
        const Color gold = rgb(0xffd23f), green = rgb(0x4ade80), orange = rgb(0xff7a00), white = rgb(0xffffff), dark = rgb(0x101014);
        const float bot = ui::H - 62, gap = 14, bandH = std::max(90.f, bH + sH + 32), passH = sH + tH + 128, midY = y0 + bandH + gap, midH = bot - passH - gap - midY, passY = bot - passH;
        const float lw = std::floor((cw - gap) * 0.36f), mx = x0 + lw + gap, mw = cw - lw - gap;
        // ----- medidas -----
        Box band[3]; {
            const int op = tdRow == 0 ? tdCol : tdOpen[1] > 0.5f ? 1 : tdOpen[2] > 0.5f ? 2 : 0;
            float sum = 0, f[3]; for (int i = 0; i < 3; ++i) { tdOpen[i] += ((i == op ? 1.f : 0.f) - tdOpen[i]) * (fx ? ui::ease(0.22f) : 1.f); f[i] = 1 + (narrow ? 1.5f : 1.7f) * tdOpen[i]; sum += f[i]; }
            float x = x0; for (int i = 0; i < 3; ++i) { const float w = (cw - 2 * gap) * f[i] / sum; band[i] = {x, y0, w, bandH}; x += w + gap; }
        }
        Box mis[4]; {
            float sum = 0, f[4]; for (int i = 0; i < 4; ++i) { const bool on = tdRow == 1 && tdCol && tdMis == i; tdMisK[i] += ((on ? 1.f : 0.f) - tdMisK[i]) * (fx ? ui::ease(0.28f) : 1.f); f[i] = (i == 3 ? 0.9f : 1.f) + 0.55f * tdMisK[i]; sum += f[i]; }
            float y = midY; for (int i = 0; i < 4; ++i) { const float h = (midH - 3 * 8) * f[i] / sum; mis[i] = {mx, y, mw, h}; y += h + 8; }
        }
        const Box chest{x0, midY, lw, midH}, pass{x0, passY, cw, passH};
        if (tdRow < 2) focusRing(g, tdRow == 0 ? band[tdCol] : tdCol ? mis[tdMis] : chest, 18, t, a); else tbRing[0] = -1;
        // ----- nível, racha e meta -----
        for (int i = 0; i < 3; ++i) {
            const float e = a * enterK(i), o = tdOpen[i] * tdOpen[i]; const Box& b = band[i];
            gfx::rect(g, b.x, b.y + (1 - enterK(i)) * 20, b.w, b.h, ui::alpha(ui::mix(ui::SURFACE, ui::SURFACE2, o), e), 18);
            const float pad = narrow ? 12 : 18, r = std::min(33.f, bandH / 2 - 14) * (narrow ? 0.86f : 1.f), icx = b.x + pad + r, icy = b.y + bandH / 2 + (1 - enterK(i)) * 20;
            string big, small; Color sc = ui::MUTED;
            if (i == 0) {
                const int lv = p->level(); const auto& rk = prog::rankInfo(p->rank());
                const int have = p->xp - prog::xpAt(lv), need = std::max(1, prog::xpAt(lv + 1) - prog::xpAt(lv));
                const float f = lv >= prog::MAX_LEVEL ? 1 : clamp01(float(have) / need) * (fx ? easeOut(float(now - tabAt) / 900.f) : 1);
                gfx::arc(g, icx, icy, r - 3, 6, 1, ui::alpha(white, 0.12f * e), ui::alpha(white, 0.12f * e));
                gfx::arc(g, icx, icy, r - 3, 6, f, ui::alpha(rgb(rk.c2), e), ui::alpha(rgb(rk.c2), e));
                gfx::text(g, ui::F_BODY, std::to_string(lv), icx, icy - bH / 2, ui::alpha(ui::TEXT, e), 1);
                big = rk.name.get(lang); small = lv < prog::MAX_LEVEL ? fmtN(tr(K::TdLack), need - have) : groupDigits(p->xp) + " " + tr(K::ProgXp);
            } else if (i == 1) {
                const bool lit = p->lastDay == p->date.day && p->streak > 0;
                if (lit && pfx) circle(g, icx, icy, r * 0.9f, ui::alpha(orange, 0.16f * pulse01(t, 3) * e), 14);
                flame(g, icx, icy - 1, r * 0.72f, ui::alpha(lit ? orange : ui::FAINT, e), ui::alpha(lit ? gold : ui::SURFACE2, e), pfx ? t : 0);
                big = std::to_string(p->streak) + " " + tr(p->streak == 1 ? K::ProgStreakDay : K::ProgStreakDays); small = tr(K::ProgStreakShort);
                if (p->rescuing()) { small = fmtS(tr(K::RiskBand), std::to_string(p->rescueVid) + "/" + std::to_string(prog::RESCUE_NEED)); sc = orange; }
                if (narrow || big.size() > 12) big = fmtN(tr(K::ProfDays), p->streak);
            } else {
                const float f = clamp01(float(p->todayXp) / prog::DAILY_GOAL) * (fx ? easeOut(float(now - tabAt) / 900.f) : 1);
                gfx::arc(g, icx, icy, r - 4, 8, 1, ui::alpha(white, 0.12f * e), ui::alpha(white, 0.12f * e));
                gfx::arc(g, icx, icy, r - 4, 8, f, ui::alpha(p->goalDone ? green : ui::A1, e), ui::alpha(p->goalDone ? green : ui::A2, e));
                if (p->goalDone) { circle(g, icx, icy, r * 0.42f, ui::alpha(green, e)); check(g, icx, icy, r * 0.3f, ui::alpha(ui::INK, e)); }
                else star(g, icx, icy, r * 0.42f, ui::alpha(gold, e));
                big = std::to_string(std::min(p->todayXp, prog::DAILY_GOAL)) + " / " + std::to_string(prog::DAILY_GOAL); small = tr(K::ProgDailyGoal);
            }
            const float tx = icx + r + (narrow ? 9 : 14), full = b.x + b.w - pad - tx;
            if (gfx::textWidth(g, ui::F_SMALL, big) > full && i == 0) big = string(tr(K::ProgLevel)) + " " + std::to_string(p->level());  // apertado: textos mais curtos
            if (gfx::textWidth(g, ui::F_TINY, small) > full) small = i == 2 ? string(tr(K::ProgToday)) : i == 0 && p->level() < prog::MAX_LEVEL ? std::to_string(prog::xpAt(p->level() + 1) - p->xp) + " " + tr(K::ProgXp) : small;
            const float natural = std::max(gfx::textWidth(g, ui::F_BODY, big), gfx::textWidth(g, ui::F_SMALL, small));
            const float tw = std::min(full, o > 0.3f ? std::min(natural, full * 0.5f) + (1 - o) * full * 0.5f : full), ty = icy - (bH + sH + 2) / 2;
            fitText(g, ui::F_BODY, ui::F_SMALL, big, tx, ty, tw, ui::alpha(ui::TEXT, e));
            fitText(g, ui::F_SMALL, ui::F_TINY, small, tx, ty + bH + 2, tw, ui::alpha(sc, e));
            const float ox = tx + std::min(natural, full * 0.5f) + 22 + (1 - o) * 26, ow = b.x + b.w - pad - ox, oa = clamp01(o * 2 - 1) * e;
            if (oa <= 0.01f || ow < 60) continue;
            if (i == 0) {  // o que vem no próximo nível e a barra
                const int lv = p->level(); string next;
                if (lv < prog::MAX_LEVEL) { const auto& W = wayStops(); for (auto& w : W) if (w.lv > lv) { next = string(tr(K::ProgLevel)) + " " + std::to_string(w.lv) + ": " + wayName(w.it[0], lang); break; } }
                const float yy = icy - (2 * sH + 22) / 2, f = lv >= prog::MAX_LEVEL ? 1 : clamp01(float(p->xp - prog::xpAt(lv)) / std::max(1, prog::xpAt(lv + 1) - prog::xpAt(lv)));
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, next, ow), ox, yy, ui::alpha(ui::TEXT, oa));
                gfx::rect(g, ox, yy + sH + 7, ow, 8, ui::alpha(dark, oa), 4);
                if (f > 0) gfx::hgrad(g, ox, yy + sH + 7, std::max(8.f, ow * f), 8, ui::alpha(ui::A1, oa), ui::alpha(ui::A2, oa), 4);
                const string cnt = groupDigits(p->xp) + " / " + groupDigits(prog::xpAt(std::min(lv + 1, int(prog::MAX_LEVEL)))), unit = string(" ") + tr(K::ProgXp);
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, gfx::textWidth(g, ui::F_SMALL, cnt + unit) <= ow ? cnt + unit : cnt, ow), ox, yy + sH + 22, ui::alpha(ui::MUTED, oa));
            } else if (i == 1) {  // a semana e os protetores
                const string ini = tr(K::ProgWeekdays); std::vector<string> d = rank::split(ini, ' ');
                const int ti = p->date.valid ? prog::weekdayMon0(p->date.day) : -1, mon = p->date.day - std::max(0, ti);
                const float shw = 2 * 30.f, sp = std::min(36.f, (ow - shw - 14) / 7), dr = std::min(12.f, sp * 0.4f), dy = icy + tH / 2;
                for (int k = 0; k < 7; ++k) {
                    const float dx = ox + sp * (k + 0.5f); const bool on = p->date.valid && p->activeOn(mon + k);
                    if (k < (int)d.size()) gfx::text(g, ui::F_TINY, d[(size_t)k], dx, dy - dr - tH - 3, ui::alpha(k == ti ? ui::TEXT : ui::MUTED, oa), 1);
                    if (on) gfx::vgrad(g, dx - dr, dy - dr, 2 * dr, 2 * dr, ui::alpha(gold, oa), ui::alpha(orange, oa), dr); else circle(g, dx, dy, dr, ui::alpha(dark, oa));
                    if (k == ti) circle(g, dx, dy + dr + 6, 2.5f, ui::alpha(white, oa));
                }
                for (int k = 0; k < prog::MAX_SHIELDS; ++k) { const bool on = k < p->shields; shieldIcon(g, ox + ow - shw + 15 + k * 30, icy, 12, ui::alpha(on ? rgb(0x38bdf8) : dark, oa), ui::alpha(on ? rgb(0xbae6fd) : ui::SURFACE2, oa)); }
            } else {
                string gt = p->goalDone ? string(tr(K::TdGoalDone)) : fmtN(tr(K::ProgGoalLeft), std::max(0, prog::DAILY_GOAL - p->todayXp));
                if (p->happyStart() >= 0) { char hh[24]; const int hs0 = p->happyStart() / 60; std::snprintf(hh, sizeof hh, "%02d:00-%02d:00", hs0, (hs0 + 1) % 24);
                    gt += " \xC2\xB7 " + (p->happyNow() ? string(tr(K::HappyNow)) : fmtS(tr(K::HappyToday), hh)); }
                const auto ls = gfx::wrap(g, ui::F_SMALL, gt, ow, 3);
                float yy = icy - ls.size() * (sH + 2) / 2; for (auto& l : ls) { gfx::text(g, ui::F_SMALL, l, ox, yy, ui::alpha(ui::MUTED, oa)); yy += sH + 2; }
            }
        }
        {   // ----- baú: três golpes com A ali mesmo -----
            const float e = enterK(2), ca = a * e, y = chest.y + (1 - e) * 20; const bool any = p->chestAvailable(), focus = tdRow == 1 && tdCol == 0;
            gfx::rect(g, chest.x, y, lw, midH, ui::alpha(ui::SURFACE, ca), 18);
            const float calH = tH + 34, top = 14 + sH, cy = y + top + (midH - top - calH) / 2 + 4, s = std::clamp((midH - top - calH) * 0.34f, 24.f, 48.f), cx = chest.x + lw / 2;
            if (any) circle(g, cx, cy, std::min(s * 1.5f, (midH - 20) / 2), ui::alpha(rgb(0xf59e0b), (0.16f + 0.08f * tdHits) * ca), s);
            if (any && pfx) for (int i = 0; i < 10; ++i) {  // raios que giram
                const float an = float(t) * 0.35f + i * 0.6283f, r2 = s * (1.75f + 0.2f * tdHits);
                gfx::triangle(g, cx + std::cos(an - 0.09f) * s * 0.4f, cy + std::sin(an - 0.09f) * s * 0.4f, cx + std::cos(an + 0.09f) * s * 0.4f, cy + std::sin(an + 0.09f) * s * 0.4f, cx + std::cos(an) * r2, cy + std::sin(an) * r2, ui::alpha(gold, (focus ? 0.13f : 0.06f) * ca));
            }
            const float he = tdHitAt ? float(now - tdHitAt) / 1000.f : 9.f;
            if (he > 5) tdHits = 0;
            const float shake = pfx && he < 0.45f ? float(std::sin(he * 70)) * 11 * (1 - he / 0.45f) : 0, br = any && focus && pfx ? 1 + 0.035f * float(std::sin(t * 4)) : 1;
            chestIcon(g, cx + shake, cy + s * 0.05f, s * br, any ? rgb(0x9a3412) : rgb(0x57534e), any ? rgb(0xfbbf24) : rgb(0xa8a29e), any ? tdHits * 0.06f : 0.f, ca);
            if (pfx && he < 0.6f) for (int i = 0; i < 12; ++i) {
                const float an = hash01(uint32_t(tdHitAt) + i * 7) * 6.2831853f, d = s * (0.6f + he * 2.2f);
                circle(g, cx + std::cos(an) * d, cy + std::sin(an) * d * 0.7f, 3.2f * (1 - he / 0.6f) + 0.5f, ui::alpha(i % 3 ? gold : white, (1 - he / 0.6f) * ca));
            }
            const string rt = !any ? string(tr(K::ProgChestBack)) : p->chestReady() ? fmtN(tr(K::ProgChestDay), p->chestNextRun()) : fmtN(tr(K::ProgChestExtra), p->chestKeys);
            if (!any && p->date.valid) {  // contagem até o próximo baú: anel que se enche e hora que não treme
                const int left = prog::secsToMidnight(); const string cd = prog::countdown(left), full = fmtS(tr(K::ProgChestIn), cd);
                string wide = full, bare = cd; for (char& c : wide) if (c >= '0' && c <= '9') c = '0'; for (char& c : bare) if (c >= '0' && c <= '9') c = '0';
                const float nameW = gfx::textWidth(g, ui::F_SMALL, tr(K::ProgChest)), room = lw - 36 - 24; const bool name = nameW + gfx::textWidth(g, ui::F_SMALL, bare) + 16 <= room, all = (name ? nameW + 16 : 0) + gfx::textWidth(g, ui::F_SMALL, wide) <= room;
                const float w = gfx::textWidth(g, ui::F_SMALL, all ? wide : bare), tx = name ? chest.x + lw - 18 - w : cx - w / 2 + 12, ay = y + 12 + sH / 2; const Color cc = left <= 3600 ? gold : green;
                if (name) gfx::text(g, ui::F_SMALL, tr(K::ProgChest), chest.x + 18, y + 12, ui::alpha(ui::TEXT, ca));
                gfx::arc(g, tx - 16, ay, 8, 3.5f, 1, ui::alpha(white, 0.16f * ca), ui::alpha(white, 0.16f * ca));
                gfx::arc(g, tx - 16, ay, 8, 3.5f, std::max(0.02f, 1 - float(left) / 86400.f), ui::alpha(cc, ca), ui::alpha(cc, ca));
                gfx::text(g, ui::F_SMALL, all ? full : cd, tx, y + 12, ui::alpha(left <= 3600 ? gold : ui::TEXT, ca));
            } else {
            const float rtW = gfx::textWidth(g, ui::F_TINY, rt); const bool both = gfx::textWidth(g, ui::F_TINY, tr(K::ProgChest)) + rtW + 46 <= lw;  // apertado: só o estado
            const float rw = std::min(rtW, lw - 36), lt = lw - 36 - rw - 10;
            if (both) fitText(g, ui::F_SMALL, ui::F_TINY, tr(K::ProgChest), chest.x + 18, y + 12, lt, ui::alpha(ui::TEXT, ca));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, rt, rw + 1), both ? chest.x + lw - 18 : cx, y + 12 + (sH - tH) / 2, ui::alpha(any ? gold : ui::MUTED, ca), both ? 2 : 1);
            }
            const int done = p->chestShownRun(), next = p->chestReady() ? p->chestNextRun() : 0; const float sp = (lw - 24) / prog::CHEST_DAYS, dy = y + midH - tH - 24;
            for (int d = 1; d <= prog::CHEST_DAYS; ++d) {
                const float dx = chest.x + 12 + sp * (d - 0.5f), dr = d == prog::CHEST_DAYS ? 13.f : 10.f;
                if (d == next && pfx) { const float ph = float(std::fmod(t * 0.7, 1.0)); circle(g, dx, dy, dr + 9 * ph, ui::alpha(gold, 0.5f * (1 - ph) * ca), 2); }
                circle(g, dx, dy, dr, ui::alpha(d <= done ? green : d == next ? gold : rgb(0x34343c), ca));
                if (d <= done) check(g, dx, dy, dr * 0.62f, ui::alpha(ui::INK, ca)); else if (d == prog::CHEST_DAYS) star(g, dx, dy, 7, ui::alpha(d == next ? ui::INK : gold, ca));
                gfx::text(g, ui::F_TINY, std::to_string(d), dx, y + midH - tH - 6, ui::alpha(d == next ? ui::TEXT : ui::MUTED, ca), 1);
            }
        }
        // ----- missões da semana e o bônus -----
        const string misIn = p->date.valid ? fmtS(tr(K::ProgMissionsIn), prog::countdown(p->weekSecsLeft(), lang == i18n::Lang::AR)) : string(tr(K::ProgMissionsReset));
        for (int i = 0; i < 4; ++i) {
            const float e = enterK(2 + i), ma = a * e, o = tdMisK[i]; const Box& b = mis[i]; const float x = b.x + (1 - e) * 40, icy = b.y + b.h / 2, ir = std::min(19.f, b.h / 2 - 5) * (1 + 0.12f * o), tx = x + 58;
            if (i == 3) {
                const bool got = p->wkDone & 8u; const string rw = "+" + std::to_string(prog::MISSION_BONUS); const float rwW = gfx::textWidth(g, ui::F_BODY, rw), pips = gfx::textWidth(g, ui::F_TINY, tr(K::ProgMissionBonus)) > b.w - 58 - rwW - 114 ? 0.f : 3 * 26.f;
                gfx::rect(g, x, b.y, b.w, b.h, ui::alpha(ui::mix(ui::SURFACE, gold, got ? 0.26f : 0.12f), ma), 16);
                giftBox(g, x + 30, icy + 3, ir * 0.56f, ui::alpha(ui::A1, ma), ui::alpha(gold, ma));
                const bool sub = b.h >= sH + tH + 10; const float bw = b.w - 58 - rwW - pips - 36, by = icy - (sub ? sH + tH + 1 : sH) / 2;  // embaixo, quanto falta para as novas
                fitText(g, ui::F_SMALL, ui::F_TINY, tr(got ? K::TdMisDone : K::ProgMissionBonus), tx, by, bw, ui::alpha(ui::TEXT, ma));
                if (sub) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, misIn, bw), tx, by + sH + 1, ui::alpha(gold, 0.8f * ma));
                if (pips > 0) for (int s = 0; s < 3; ++s) gfx::rect(g, x + b.w - 18 - rwW - 12 - pips + s * 26, icy - 5, 22, 10, ui::alpha(p->missionDone(s) ? gold : rgb(0x453b20), ma), 5);
                if (got) { circle(g, x + b.w - 30, icy, 11, ui::alpha(green, ma)); check(g, x + b.w - 30, icy, 8, ui::alpha(ui::INK, ma)); }
                else gfx::text(g, ui::F_BODY, rw, x + b.w - 18, icy - bH / 2, ui::alpha(gold, ma), 2);
                continue;
            }
            const prog::Mission m = p->mission(i); const bool done = p->missionDone(i); const int val = std::min(p->missionValue(m.kind), m.target);
            const Color c = rgb(missionColor(m.kind)); const float f = clamp01(float(val) / std::max(1, m.target)) * (fx ? easeOut((float(now - tabAt) - 200 - i * 90) / 800.f) : 1);
            gfx::rect(g, x, b.y, b.w, b.h, ui::alpha(ui::SURFACE, ma), 16);
            if (f > 0) gfx::hgrad(g, x, b.y, std::max(32.f, b.w * f), b.h, ui::alpha(ui::mix(ui::SURFACE, c, 0.06f), ma), ui::alpha(ui::mix(ui::SURFACE, c, 0.42f), ma), 16);
            missionIcon(g, m.kind, x + 30, icy, ir, t, ma);
            const string rw = "+" + std::to_string(m.xp), q = std::to_string(val) + "/" + std::to_string(m.target);
            const float rwW = gfx::textWidth(g, ui::F_BODY, rw), qW = gfx::textWidth(g, ui::F_SMALL, q), tw = b.w - 58 - rwW - qW - 50;
            const bool two = b.h >= sH + tH + 12; const float oo = two ? clamp01(o * 2 - 1) : 0, ty = icy - sH / 2 - oo * (tH + 2) / 2;
            fitText(g, ui::F_SMALL, ui::F_TINY, missionText(m, lang), tx, ty, tw, ui::alpha(ui::TEXT, ma));
            if (oo > 0.01f) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, misIn, tw), tx, ty + sH + 2, ui::alpha(ui::MUTED, oo * ma));
            gfx::text(g, ui::F_SMALL, q, x + b.w - 18 - rwW - 14, icy - sH / 2, ui::alpha(ui::MUTED, ma), 2);
            if (done) { circle(g, x + b.w - 30, icy, 11, ui::alpha(green, ma)); check(g, x + b.w - 30, icy, 8, ui::alpha(ui::INK, ma)); }
            else gfx::text(g, ui::F_BODY, rw, x + b.w - 18, icy - bH / 2, ui::alpha(gold, ma), 2);
        }
        {   // ----- a estrada do passe -----
            const float e = enterK(5), pa = a * e, y = pass.y + (1 - e) * 24; const int tier = std::clamp(p->passTier, 0, int(prog::PASS_TIERS)), cur1 = std::min(tier + 1, int(prog::PASS_TIERS)), at = tdRow == 2 ? tdStep : cur1;
            gfx::hgrad(g, x0, y, cw, passH, ui::alpha(rgb(0x2a1c48), pa), ui::alpha(rgb(0x191522), pa), 18);
            const float inner = cw - 24, max = std::max(0.f, 44 + prog::PASS_TIERS * TD_GAP + 44 - cw), to = std::clamp(44 + at * TD_GAP - inner * 0.42f, 0.f, max);
            if (tdLane < 0 || !fx) tdLane = to; tdLane += (to - tdLane) * ui::ease(0.22f);
            auto X = [&](float i) { return x0 + 44 + i * TD_GAP - tdLane; };
            const float ly = y + passH - tH - 42, L = x0 + 14, R = x0 + cw - 14;
            const float fr = tier >= prog::PASS_TIERS ? float(tier) : tier + clamp01(float(p->passXp - tier * prog::PASS_STEP) / prog::PASS_STEP), me = X(fr);
            auto seg = [&](float a0, float a1, Color c) { a0 = std::max(a0, L); a1 = std::min(a1, R); if (a1 > a0) gfx::rect(g, a0, ly - 3, a1 - a0, 6, c, 3); };
            seg(X(0), X(float(prog::PASS_TIERS)), ui::alpha(white, 0.1f * pa)); seg(X(0), me, ui::alpha(rgb(0x9b5cff), pa));
            for (int i = 0; i <= prog::PASS_TIERS; ++i) {
                const float px = X(float(i)), fa = clamp01((px - L - 14) / 26) * clamp01((R - 14 - px) / 26) * pa; if (fa <= 0.01f) continue;
                if (!i) { circle(g, px, ly, 9, ui::alpha(rgb(0x8b5cf6), fa)); continue; }
                const bool on = tdRow == 2 && i == tdStep; const float r = (prog::passReward(i) == prog::PR_XP ? 21.f : 26.f) * (on ? 1.14f : 1.f);
                if (on) { circle(g, px, ly, r + 10, ui::alpha(rgb(0x9b5cff), 0.4f * fa), 10); circle(g, px, ly, r + 3.5f, ui::alpha(white, fa)); }
                passIcon(g, i, px, ly, r, i <= tier, t, fa);
                gfx::text(g, ui::F_TINY, std::to_string(i), px, y + passH - tH - 8, ui::alpha(on ? ui::TEXT : rgb(0x9c8fbd), fa), 1);
            }
            if (me > L + 18 && me < R - 18) walker(g, me, ly - 27, t, pa);
            const int rw = prog::passReward(at);
            const string prize = rw == prog::PR_FRAME ? string(prog::frameInfo(prog::monthFrame(p->date.m)).name.get(lang)) : rw == prog::PR_SHIELD ? string(tr(K::ProgShield)) : rw == prog::PR_CHEST ? string(tr(K::ProgWhyChest)) : "+" + std::to_string(prog::PASS_XP) + " " + tr(K::ProgXp);
            const string right = tier >= prog::PASS_TIERS ? string(tr(K::ProgPassDone)) : at <= tier ? string(tr(K::TdGot)) : at == tier + 1 ? withRest(std::to_string(std::max(0, p->passXp - tier * prog::PASS_STEP)) + " / " + std::to_string(prog::PASS_STEP) + " " + tr(K::ProgXp), p->date.valid ? fmtS(tr(K::BdEnds), prog::countdown(p->passSecsLeft(), lang == i18n::Lang::AR)) : fmtN(tr(K::ProgPassDays), p->passDaysLeft())) : fmtN(tr(K::TdLack), at * prog::PASS_STEP - p->passXp);
            const float rwid = std::min(gfx::textWidth(g, ui::F_SMALL, right), cw * 0.46f);
            fitText(g, ui::F_SMALL, ui::F_TINY, right, x0 + cw - 20, y + 11, cw * 0.46f, ui::alpha(at <= tier ? green : rgb(0xb9aed4), pa), 2);
            const float lx = x0 + 20 + gfx::text(g, ui::F_SMALL, tr(K::ProgPass), x0 + 20, y + 11, ui::alpha(ui::TEXT, pa)), room = x0 + cw - 20 - rwid - 18 - lx;
            if (room > 50) gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, "  ·  " + std::to_string(at) + ": " + prize, room), lx, y + 11, ui::alpha(rgb(0xb9aed4), pa));
        }
        (void)hH;
        std::vector<Hint> hs;
        if (tdRow == 0) hs.push_back({"A", XA, tr(tdCol == 0 ? K::TdWay : K::TdInfo)});
        else if (tdRow == 1 && tdCol == 0) { if (p->chestAvailable()) hs.push_back({"A", XA, tr(tdHits == 0 ? K::ProgChestOpen : tdHits == 1 ? K::TdAgain : K::TdAlmost)}); }
        else hs.push_back({"A", XA, tr(K::TdInfo)});
        if (p->active && p->welcomed) hs.push_back({"X", XX, tr(K::SpinTitle)});
        if (recapSeason()) hs.push_back({"Start", XG, tr(K::RecapYear)});
        if (tdRow || tdCol) hs.push_back({"Y", XY, tr(K::TdWay)});
        hs.push_back({"B", XB, tr(K::Close)});
        drawHints(g, x0, cw, hs, a);
        if (p->canSpin() && !hs.empty() && pfx) {  // punto que late junto a la X mientras la ruleta espera
            float hx = x0; for (const Hint& h : hs) { if (h.btn[0] == 'X' && !h.btn[1]) break; hx = hintRow(g, hx, -10000, h.btn, h.c, h.label, 0); }
            circle(g, hx + 23, ui::H - 46 + 1, 4.5f + 1.5f * pulse01(t, 3), ui::alpha(rgb(0xffd23f), a));
        }
        drawSay(g, x0 + cw / 2, cw, a);
    }

    // ----- Hoje > Meu caminho: todos os níveis que dão alguma coisa, numa estrada que sobe e desce -----
    static constexpr int SC_AVATAR = prog::CAT_COUNT, SC_ACH = prog::CAT_COUNT + 1, SC_RANK = prog::CAT_COUNT + 2;  // depois das 6 categorias
    struct WayStop { int lv; std::vector<std::pair<int, int>> it; };
    static const std::vector<WayStop>& wayStops() {
        static const std::vector<WayStop> W = [] {
            std::vector<WayStop> out;
            for (int lv = 1; lv <= prog::MAX_LEVEL; ++lv) {
                WayStop w; w.lv = lv;
                for (int r = 0; r < prog::RANK_COUNT; ++r) if (prog::rankInfo(r).level == lv) w.it.push_back({SC_RANK, r});
                for (int c = 0; c < prog::CAT_COUNT; ++c) for (int i = 0; i < prog::catCount(c); ++i) if (prog::itemLevel(c, i) == lv && lv > 1) w.it.push_back({c, i});
                for (int i = 1; i <= AVATAR_TIERS; ++i) if (avatarInfo(i).level == lv) w.it.push_back({SC_AVATAR, i - 1});
                if (!w.it.empty()) out.push_back(w);
            }
            return out;
        }();
        return W;
    }
    static string wayName(const std::pair<int, int>& it, i18n::Lang lang) {
        return it.first == SC_RANK ? prog::rankInfo(it.second).name.get(lang) : it.first == SC_AVATAR ? avatarInfo(it.second + 1).name.get(lang) : prog::itemName(it.first, it.second, lang);
    }
    static K catName(int c) { static const K n[9] = {K::ProgCatColors, K::ProgCatEffects, K::ProgCatFrames, K::ProgCatTitles, K::ProgCatBars, K::ProgCatSavers, K::ProgCatAvatars, K::ProgAchievements, K::TdRank}; return n[std::clamp(c, 0, 8)]; }
    int wySel = 0, wyItem = 0; float wyLane = -1; uint64_t wyAt = 0;
    int wayNext() const { const auto& W = wayStops(); int i = 0; while (i + 1 < (int)W.size() && W[(size_t)i].lv <= p->level()) ++i; return i; }
    bool wayInput(Input& in) {
        const auto& W = wayStops(); const int was = wySel;
        if (in.hit(Input::LEFT)) { if (wySel > 0) --wySel; else return true; }
        if (in.hit(Input::RIGHT)) { if (wySel + 1 < (int)W.size()) ++wySel; else bump(true); }
        if (in.hit(Input::UP)) bump(false);
        if (in.hit(Input::DOWN)) bump(false);
        if (wySel != was) { wyItem = 0; wyAt = SDL_GetTicks(); play(uisound::MOVE); return false; }
        if (in.hit(Input::A)) { const int n = (int)W[(size_t)wySel].it.size(); if (n > 1) { wyItem = (wyItem + 1) % n; wyAt = SDL_GetTicks(); play(uisound::SELECT); } else bump(true); }
        return false;
    }
    void drawWay(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const auto& W = wayStops(); wySel = std::clamp(wySel, 0, (int)W.size() - 1);
        const WayStop& w = W[(size_t)wySel]; wyItem = std::clamp(wyItem, 0, (int)w.it.size() - 1); const auto it = w.it[(size_t)wyItem];
        const bool fx = !ui::fxOff(); const uint64_t now = SDL_GetTicks();
        const float sH = g.fonts[ui::F_SMALL].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color white = rgb(0xffffff), green = rgb(0x4ade80);
        const float bot = ui::H - 62, gap = 14, H = bot - y0, sh = std::max(H * 0.47f, 3 * sH + hH + 84), ry = y0 + sh + gap, rh = bot - ry;
        const int lv = p->level(); const Color c = rgb(prog::rankInfo(prog::rankOf(w.lv)).c2);
        // palco
        gfx::rect(g, x0, y0, cw, sh, ui::alpha(ui::SURFACE, a), 18);
        gfx::hgrad(g, x0, y0, cw * 0.7f, sh, ui::alpha(ui::mix(ui::SURFACE, c, 0.26f), a), ui::alpha(ui::SURFACE, a), 18);
        const float sw = std::min(cw * 0.38f, (sh - 32) * 1.78f), k = fx ? easeOut(float(now - wyAt) / 260.f) : 1, tx = x0 + 16 + sw + 28 + (1 - k) * 24, tw = cw - sw - 64;
        stageScene(g, lang, it.first, it.second, {x0 + 16, y0 + 16, sw, sh - 32}, t, a, float(now - wyAt) / 1000.f);
        float y = y0 + std::max(14.f, (sh - (3 * sH + hH + 52)) / 2);
        string head = withRest(string(tr(K::ProgLevel)) + " " + std::to_string(w.lv), tr(catName(it.first)));
        if (w.it.size() > 1) head += "  ·  " + std::to_string(wyItem + 1) + " / " + std::to_string(w.it.size());
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, head, tw), tx, y, ui::alpha(ui::MUTED, a * k)); y += sH + 6;
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, wayName(it, lang), tw), tx, y, ui::alpha(ui::TEXT, a * k)); y += hH + 6;
        const int need = prog::xpAt(w.lv) - p->xp;
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, need <= 0 ? string(tr(K::TdGot)) : fmtN(tr(K::TdLack), need), tw), tx, y, ui::alpha(need <= 0 ? green : rgb(0xffd23f), a * k)); y += sH + 10;
        const float bw = std::min(tw, 340.f), f = need <= 0 ? 1 : clamp01(float(p->xp) / std::max(1, prog::xpAt(w.lv)));
        gfx::rect(g, tx, y, bw, 8, ui::alpha(rgb(0x0c0c0f), a), 4); gfx::hgrad(g, tx, y, std::max(8.f, bw * f * k), 8, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 4); y += 22;
        const string st = withRest(withRest(std::to_string(p->videos) + " " + tr(K::ProgVideos), std::to_string(p->minutes) + " " + tr(K::ProgMinutes)), string(tr(K::ProgBest)) + ": " + std::to_string(p->best));
        fitText(g, ui::F_SMALL, ui::F_TINY, st, tx, y, tw, ui::alpha(ui::MUTED, a));
        // estrada
        gfx::rect(g, x0, ry, cw, rh, ui::alpha(rgb(0x141418), a), 18);
        const float G = cw < 900 ? 112.f : 124.f, n = float(W.size()), L = x0 + 16, R = x0 + cw - 16, mid = ry + (rh - tH * 2) / 2 + 8, amp = std::max(0.f, std::min(34.f, (rh - 2 * tH - 112) / 2));
        const float to = std::clamp(70 + wySel * G - cw * 0.42f, 0.f, std::max(0.f, 70 + (n - 1) * G + 80 - cw));
        if (wyLane < 0 || !fx) wyLane = to; wyLane += (to - wyLane) * ui::ease(0.22f);
        auto X = [&](float i) { return x0 + 70 + i * G - wyLane; }; auto Y = [&](float i) { return mid + std::sin(i * 1.05f) * amp; };
        auto fade = [&](float px) { return clamp01((px - L - 10) / 34) * clamp01((R - 10 - px) / 34); };
        int cur1 = 0; while (cur1 + 1 < (int)W.size() && W[(size_t)cur1 + 1].lv <= lv) ++cur1;
        float me = float(cur1);
        if (cur1 + 1 < (int)W.size()) { const int x1 = prog::xpAt(W[(size_t)cur1].lv), x2 = prog::xpAt(W[(size_t)cur1 + 1].lv); me += 0.82f * clamp01(float(p->xp - x1) / std::max(1, x2 - x1)); }
        const Color mc = rgb(prog::rankInfo(p->rank()).c2);
        for (int s = 0; s < int(n - 1) * 8; ++s) {  // traço em pedaços curtos, some nas bordas
            const float i0 = s / 8.f, i1 = (s + 1) / 8.f, fa = fade((X(i0) + X(i1)) / 2) * a; if (fa <= 0.01f) continue;
            segment(g, X(i0), Y(i0), X(i1) + 1, Y(i1), 9, i1 <= me ? ui::alpha(mc, fa) : ui::alpha(rgb(0x2d2d35), fa));
        }
        for (int i = 0; i < (int)W.size(); ++i) {
            const float px = X(float(i)), py = Y(float(i)), fa = fade(px) * a; if (fa <= 0.01f) continue;
            const WayStop& s = W[(size_t)i]; const bool got = s.lv <= lv, on = i == wySel, rankUp = s.it[0].first == SC_RANK; const Color sc = rgb(prog::rankInfo(prog::rankOf(s.lv)).c2);
            const float r = 24 * (on ? 1.16f : 1.f), rr = rankUp ? r * 0.55f : r;
            if (on) { gfx::rect(g, px - r - 11, py - r - 11, 2 * r + 22, 2 * r + 22, ui::alpha(sc, 0.35f * fa), rr + 11, 12); gfx::rect(g, px - r - 3.5f, py - r - 3.5f, 2 * r + 7, 2 * r + 7, ui::alpha(white, fa), rr + 3.5f); }
            gfx::rect(g, px - r, py - r, 2 * r, 2 * r, ui::alpha(got ? ui::mix(sc, rgb(0x101014), 0.12f) : rgb(0x2a2a31), fa), rr);
            gfx::text(g, ui::F_SMALL, std::to_string(s.lv), px, py - sH / 2, ui::alpha(got || on ? ui::TEXT : ui::MUTED, fa), 1);
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, wayName(s.it[0], lang), G - 10), px, py + 24 * 1.16f + 8, ui::alpha(on ? ui::TEXT : ui::MUTED, (got || on ? 1.f : 0.7f) * fa), 1);
        }
        if (fade(X(me)) > 0.2f) walker(g, X(me), Y(me) - (me == float(cur1) ? 29.f : 12.f), t, a);
        std::vector<Hint> hs; if (w.it.size() > 1) hs.push_back({"A", XA, tr(K::TdNext)});
        hs.push_back({"Y", XY, tr(K::ProgTabToday)}); hs.push_back({"B", XB, tr(K::Back)});
        drawHints(g, x0, cw, hs, a);
    }

    // ----- Palco: mostra o objeto em movimento, como ele fica de verdade -----
    static void auroraBands(gfx::Gfx& g, const Box& b, Color c1, Color c2, Color c3, double t, float a) {
        const Color c[3] = {c1, c2, c3};
        for (int k = 0; k < 3; ++k) {
            const float w = b.w * 0.42f, h = b.h * 0.3f, x = b.x + b.w * (0.12f + 0.2f * k) + float(std::sin(t * 0.6 + k * 2)) * b.w * 0.08f, y = b.y + b.h * (0.2f + 0.15f * k) + float(std::cos(t * 0.5 + k)) * b.h * 0.05f;
            gfx::rect(g, x, y, w, h, ui::alpha(c[k], (0.42f + 0.1f * float(std::sin(t + k))) * a), h / 2, h * 0.7f);
        }
    }
    void stageScene(gfx::Gfx& g, i18n::Lang lang, int cat, int idx, const Box& b, double t, float a, float el) {
        if (ui::reduced()) t = 2.4;
        const float cx = b.x + b.w / 2, cy = b.y + b.h / 2, m = std::min(b.w, b.h), pop = ui::fxOff() ? 1 : easeOut(el / 0.35f);
        const Color white = rgb(0xffffff);
        const Box in{b.x + 28, b.y + 36, b.w - 56, b.h - 72};
        gfx::rect(g, b.x, b.y, b.w, b.h, ui::alpha(rgb(0x0e0e12), a), 14);
        auto glow = [&](Color c) { circle(g, cx, cy, m * 0.46f, ui::alpha(c, 0.22f * a), m * 0.3f); };
        auto stars = [&](Color c1, Color c2, bool spin) {
            for (int i = 0; i < 34; ++i) {
                const float an = hash01(i * 13u + 1) * 6.2831853f + (spin ? float(t) * 0.22f : 0), d = 0.08f + 0.4f * hash01(i * 7u + 3), tw = 0.35f + 0.65f * std::fabs(float(std::sin(t * 1.4 + i)));
                circle(g, cx + std::cos(an) * d * b.w, cy + std::sin(an) * d * b.h, 1.2f + 1.6f * hash01(i + 90u), ui::alpha(i % 3 ? c1 : c2, tw * a));
            }
        };
        switch (cat) {
        case prog::CAT_ACCENT: {  // o app em miniatura com essa cor
            const auto& ac = prog::accentInfo(idx); Color c1 = rgb(ac.c1), c2 = rgb(ac.c2);
            if (idx == prog::ACCENT_RAINBOW) { c1 = hue(float(t) * 0.15f); c2 = hue(float(t) * 0.15f + 0.22f); }
            const float u = b.w / 744, v = b.h / 465; const Color off = rgb(0x2a2a31);
            auto R = [&](float x, float y, float w, float h, Color c, float r) { gfx::rect(g, b.x + x * u, b.y + y * v, w * u, h * v, ui::alpha(c, c.a * a), std::min({r * v, w * u / 2, h * v / 2})); };
            auto G = [&](float x, float y, float w, float h, float r) { gfx::hgrad(g, b.x + x * u, b.y + y * v, w * u, h * v, ui::alpha(c1, a), ui::alpha(c2, a), std::min({r * v, w * u / 2, h * v / 2})); };
            gfx::rectGrad(g, b.x, b.y, b.w, b.h * 0.6f, ui::alpha(c1, 0.34f * a), ui::alpha(c2, 0.34f * a), ui::alpha(c2, 0.04f * a), ui::alpha(c1, 0.04f * a), 14);
            for (int i = 0; i < 5; ++i) circle(g, b.x + 36 * u, b.y + (96 + i * 68) * v, 9 * v, ui::alpha(i == 1 ? c2 : rgb(0x5a5a64), a));
            G(96, 36, 150, 46, 23); R(262, 36, 124, 46, off, 23); R(402, 36, 124, 46, off, 23);
            const int f = int(t * 0.8) % 3;
            for (int i = 0; i < 3; ++i) { const float X = 96.f + i * 208; if (i == f) G(X - 7, 111, 202, 144, 18); R(X, 118, 188, 130, rgb(0x26262d), 13); R(X, 268, i == f ? 168.f : 138.f, 14, i == f ? white : rgb(0x55555f), 7); R(X, 294, 100, 11, rgb(0x3a3a42), 5); }
            const float q = float(std::fmod(t * 0.1, 0.75)) + 0.2f; R(96, 396, 604, 14, off, 7); G(96, 396, 604 * q, 14, 7); circle(g, b.x + (96 + 604 * q) * u, b.y + 403 * v, 13 * v, ui::alpha(white, a));
            break;
        }
        case prog::CAT_EFFECT: {
            const auto& ei = prog::effectInfo(idx); const prog::Fx f = ei.fx;
            const Color e1 = ei.c1 ? rgb(ei.c1) : ui::A1, e2 = ei.c1 ? rgb(ei.c2) : ui::A2;
            gfx::vgrad(g, b.x, b.y, b.w, b.h, ui::alpha(rgb(0x1b1b25), a), ui::alpha(rgb(0x0b0b0e), a), 14);
            if (f == prog::FX_NONE) gfx::rect(g, cx - m * 0.16f, cy - 3, m * 0.32f, 6, ui::alpha(ui::MUTED, a), 3);
            else if (f == prog::FX_AURORA) auroraBands(g, in, rgb(0x34d399), rgb(0x38bdf8), ui::A1, t, a);
            else if (f == prog::FX_FIREFLIES) { const Box q{in.x + 34, in.y + 22, in.w - 68, in.h - 44}; particles(g, f, ui::A1, ui::A2, t, a, 16, q.x, q.y, q.w, q.h); }
            else particles(g, f, e1, e2, t * 1.3, a, 22, in.x, in.y, in.w, in.h);
            break;
        }
        case prog::CAT_FRAME: {
            const float r = m * 0.26f * (0.8f + 0.2f * pop); glow(rgb(prog::frameInfo(idx).c1));
            avatar(g, cx, cy + (idx && prog::frameInfo(idx).style == 4 ? r * 0.15f : 0), r, p->level(), idx, true, t, a, [&] { emblem(g, cx, cy, r, p->level(), t, a, false); });
            break;
        }
        case prog::CAT_TITLE: {
            const auto& ti = prog::titleInfo(idx); const float bH = g.fonts[ui::F_BODY].lineH, sH = g.fonts[ui::F_SMALL].lineH, w = in.w, h = std::min(in.h, bH + sH + 44), y = cy - h / 2, r = h / 2 - 12;
            gfx::rect(g, in.x, y, w, h, ui::alpha(ui::SURFACE2, a), h / 2);
            emblem(g, in.x + h / 2, cy, r, p->level(), t, a, false);
            const float tx = in.x + h + 6, tw = w - h - 24;
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, p->displayName(), tw), tx, cy - (bH + sH + 2) / 2, ui::alpha(ui::TEXT, a));
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, ti.name.get(lang), tw), tx + (1 - pop) * 40, cy - (bH + sH + 2) / 2 + bH + 2, ui::alpha(rgb(ti.color), pop * a));
            break;
        }
        case prog::CAT_BAR: {
            gfx::rectGrad(g, b.x, b.y, b.w, b.h, ui::alpha(rgb(0x274060), a), ui::alpha(rgb(0x3a2f5c), a), ui::alpha(rgb(0x3b1b30), a), ui::alpha(rgb(0x101622), a), 14);
            circle(g, cx, cy - 8, m * 0.14f, ui::alpha(white, 0.16f * a)); gfx::triangle(g, cx - m * 0.045f, cy - 8 - m * 0.07f, cx - m * 0.045f, cy - 8 + m * 0.07f, cx + m * 0.075f, cy - 8, ui::alpha(white, 0.9f * a));
            const float L = b.w * 0.08f, w = b.w - 2 * L, y = b.y + b.h * 0.84f, q = 0.12f + float(std::fmod(t * 0.11, 0.8)), h = std::max(8.f, b.h * 0.045f);
            gfx::rect(g, b.x + L, y - h / 2, w, h, ui::alpha(white, 0.28f * a), h / 2);
            barSkinFill(g, idx, b.x + L, y - h / 2, w * q, h, h / 2, t, a);
            circle(g, b.x + L + w * q, y, h * 1.15f, ui::alpha(white, a));
            break;
        }
        case prog::CAT_SAVER: {
            const auto& si = prog::saverInfo(idx); const Color c1 = rgb(si.c1), c2 = rgb(si.c2);
            idx = prog::saverBase(idx);
            if (idx == 1) { gfx::text(g, ui::F_BIG, "21:45", cx, cy - g.fonts[ui::F_BIG].lineH / 2 + 6 * float(std::sin(t * 0.8)), ui::alpha(white, a), 1); break; }
            if (idx == 3) { auroraBands(g, in, c1, rgb(0x22d3ee), c2, t, a); break; }
            if (idx == 4) {  // sol e grade em movimento
                gfx::vgrad(g, b.x, b.y, b.w, b.h * 0.56f, ui::alpha(rgb(0x1a0a2e), a), ui::alpha(ui::mix(rgb(0x1a0a2e), c1, 0.75f), a), 14);
                const float hy = b.y + b.h * 0.56f, sr = m * 0.2f;
                circle(g, cx, hy - sr * 0.25f, sr, ui::alpha(rgb(0xffd23f), a));
                gfx::rect(g, b.x, hy, b.w, b.h * 0.44f - 14, ui::alpha(rgb(0x0e0e12), a), 0);
                gfx::rect(g, b.x, b.y + b.h - 28, b.w, 28, ui::alpha(rgb(0x0e0e12), a), 14);
                for (int i = 0; i < 7; ++i) { const float ph = float(std::fmod(i + t * 1.1, 7.0)) / 7, y = hy + ph * ph * b.h * 0.42f; gfx::rect(g, b.x + 4, y, b.w - 8, 1.6f, ui::alpha(c2, 0.9f * a), 0); }
                for (int i = -5; i <= 5; ++i) segment(g, cx + i * b.w * 0.045f, hy, cx + i * b.w * 0.095f, b.y + b.h - 3, 1.6f, ui::alpha(c2, 0.7f * a));
                break;
            }
            if (idx == 6) { particles(g, prog::FX_FIREWORKS, c1, c2, t, a, 22, in.x, in.y, in.w, in.h); break; }
            glow(c1); if (idx == 0) circle(g, cx + float(std::sin(t * 0.6)) * b.w * 0.14f, cy + float(std::cos(t * 0.5)) * b.h * 0.1f, m * 0.22f, ui::alpha(c2, 0.5f * a), m * 0.18f);
            else stars(white, c2, idx >= 5);
            break;
        }
        case SC_AVATAR: {
            const int lv = avatarInfo(idx + 1).level; Color c1, c2, c3; avatarColors(lv, c1, c2, c3); const float r = m * 0.23f * (0.8f + 0.2f * pop); glow(c1);
            avatar(g, cx, cy + r * 0.12f, r, lv, 0, true, t, a, [&] { emblem(g, cx, cy + r * 0.12f, r, lv, t, a, false); });
            break;
        }
        case SC_ACH: {
            const int i = prog::ACH_ORDER[std::clamp(idx, 0, prog::ACH_COUNT - 1)]; const bool on = p->achieved(i); const Color c = rgb(prog::achInfo(i).color); const float r = m * 0.3f * (0.75f + 0.25f * pop);
            glow(on ? c : ui::FAINT);
            if (on && !ui::reduced()) for (int k = 0; k < 12; ++k) { const float an = float(t) * 0.4f + k * 0.5236f; gfx::triangle(g, cx + std::cos(an - 0.07f) * r, cy + std::sin(an - 0.07f) * r, cx + std::cos(an + 0.07f) * r, cy + std::sin(an + 0.07f) * r, cx + std::cos(an) * r * 1.5f, cy + std::sin(an) * r * 1.5f, ui::alpha(c, 0.35f * a)); }
            medalAt(g, i, on, on ? 1 : clamp01(float(p->achValue(i)) / std::max(1, p->achTarget(i))), cx, cy, r, false, t, a, true);
            break;
        }
        default: {
            const auto& rk = prog::rankInfo(idx); glow(rgb(rk.c2)); const float r = m * 0.3f * (0.8f + 0.2f * pop);
            emblem(g, cx, cy, r, rk.level, t, a, true);
        }
        }
    }

    // ----- Coleção: categorias em cima, o palco à esquerda e os objetos à direita -----
    int coRow = 1, coIdx = 0, coBurst = -1; uint64_t coAt = 0, coEquipAt = 0, coNoAt = 0; float coScroll = 0, coStrip[prog::CAT_COUNT + 2] = {};
    static constexpr int CO_CATS = prog::CAT_COUNT + 2;
    static int coSize(int c) { return c < prog::CAT_COUNT ? prog::catCount(c) : c == SC_AVATAR ? AVATAR_TIERS : int(prog::ACH_COUNT); }
    static int coCount(int c) { return coSize(c) + (c == prog::CAT_EFFECT ? 1 : 0); }  // Efeitos: no fim, "temas das datas"
    int coOwned(int c) const { return c < prog::CAT_COUNT ? p->collected(c) : c == SC_AVATAR ? avatarTier(p->level()) : p->achCount(); }
    int coCols() const { return contentW() < 900 ? 2 : 3; }
    struct CoInfo { string name, how, status, rar; Color c; bool own = false, used = false; float frac = 0; };
    CoInfo coInfo(int c, int i, i18n::Lang lang) const {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        CoInfo o;
        if (c == SC_ACH) {
            const int id = prog::ACH_ORDER[std::clamp(i, 0, prog::ACH_COUNT - 1)]; const auto& in = prog::achInfo(id);
            o.name = in.name.get(lang); o.own = p->achieved(id); o.c = rgb(in.color); o.how = achText(id, lang);
            o.rar = prog::achGroupName(prog::achGroupOf(i)).get(lang); if (in.tier >= 0) o.rar = withRest(o.rar, prog::leagueInfo(in.tier).name.get(lang)); o.rar = withRest(o.rar, "+" + std::to_string(in.xp) + " " + tr(K::ProgXp));
            const int goal = p->achTarget(id), v = std::min(p->achValue(id), goal); o.frac = clamp01(float(v) / std::max(1, goal));
            o.status = o.own ? string(tr(K::ProgUnlocked)) : std::to_string(v) + " / " + std::to_string(goal);
            return o;
        }
        int need, rar;
        if (c == SC_AVATAR) {
            need = avatarInfo(i + 1).level; o.name = avatarInfo(i + 1).name.get(lang); o.own = need <= p->level(); o.used = avatarTier(p->level()) == i + 1; rar = need >= 60 ? prog::RAR_LEGEND : need >= 35 ? prog::RAR_EPIC : need >= 15 ? prog::RAR_RARE : prog::RAR_COMMON;
        } else {
            need = prog::itemLevel(c, i); o.name = prog::itemName(c, i, lang); o.own = p->unlocked(c, i); o.used = p->equippedC(c) == i; rar = prog::itemRarity(c, i);
            if (c == prog::CAT_FRAME && prog::frameInfo(i).season) need = 0;
        }
        o.c = rgb(prog::rarityInfo(rar).color); o.rar = prog::rarityInfo(rar).name.get(lang);
        static const K desc[CO_CATS] = {K::CoDescColor, K::CoDescEffect, K::CoDescFrame, K::CoDescTitle, K::CoDescBar, K::ProgSaverNote, K::ProgAvatarHint, K::None};
        if (o.own) { o.how = tr(desc[c]); o.status = o.used ? string(tr(K::ProgInUse)) : o.rar; o.frac = 1; return o; }
        if (need == prog::LV_CHEST) { o.how = tr(K::CoHowChest); o.status = tr(K::ProgWhyChest); }
        else if (need == prog::LV_PASS) { o.how = tr(K::CoHowPass); o.status = tr(K::ProgPass); }
        else if (need == 0) { o.how = tr(K::CoHowSeason); o.status = tr(K::ProgSeasonEvent); }
        else {
            char b[200]; std::snprintf(b, sizeof b, tr(K::CoHowLevel), need, std::max(0, prog::xpAt(need) - p->xp)); o.how = b;
            o.status = string(tr(K::ProgLevel)) + " " + std::to_string(need); o.frac = clamp01(float(p->xp) / std::max(1, prog::xpAt(need)));
        }
        return o;
    }
    void coEnter(int c) {  // entrou na categoria: começa no que está em uso
        itemCat = c; coIdx = c < prog::CAT_COUNT ? std::max(0, p ? p->equippedC(c) : 0) : c == SC_AVATAR ? std::max(0, avatarTier(p ? p->level() : 1) - 1) : 0;
        coIdx = std::clamp(coIdx, 0, coCount(c) - 1); coScroll = -1; coAt = SDL_GetTicks(); coBurst = -1;
    }
    bool collectionInput(Input& in, i18n::Lang lang) {
        const int c = itemCat, n = coCount(c), cols = coCols(), was = coRow * 1000 + coIdx; const uint64_t now = SDL_GetTicks();
        if (coRow == 0) {
            if (in.hit(Input::LEFT)) { if (c > 0) { setView(2, c - 1); return false; } return true; }
            if (in.hit(Input::RIGHT)) { if (c + 1 < CO_CATS) { setView(2, c + 1); return false; } bump(true); }
            if (in.hit(Input::UP)) bump(false);
            if (in.hit(Input::DOWN) || in.hit(Input::A)) coRow = 1;
        } else {
            const int col = coIdx % cols;
            if (in.hit(Input::LEFT)) { if (col > 0) --coIdx; else return true; }
            if (in.hit(Input::RIGHT)) { if (col < cols - 1 && coIdx + 1 < n) ++coIdx; else bump(true); }
            if (in.hit(Input::UP)) { if (coIdx >= cols) coIdx -= cols; else coRow = 0; }
            if (in.hit(Input::DOWN)) { if (coIdx / cols < (n - 1) / cols) coIdx = std::min(coIdx + cols, n - 1); else bump(false); }
        }
        if (coRow * 1000 + coIdx != was) { coAt = now; play(uisound::MOVE); return false; }
        if (coRow == 0 || !in.hit(Input::A)) return false;
        tbPressAt = now;
        if (c == prog::CAT_EFFECT && coIdx == coSize(c)) { p->seasonal = !p->seasonal; p->dirty = true; play(p->seasonal ? uisound::ON : uisound::OFF); return false; }
        const CoInfo o = coInfo(c, coIdx, lang);
        if (!o.own) { coNoAt = now; say(o.how); return false; }
        if (c == SC_AVATAR) { say(i18n::get(lang, K::ProgAvatarHint), false); return false; }
        coBurst = coIdx; coEquipAt = now; play(uisound::SELECT);
        if (c == SC_ACH || o.used) return false;
        p->equipped(c) = coIdx; p->dirty = true;
        if (c == prog::CAT_ACCENT) accentDirty = true;
        if (c == prog::CAT_FRAME || c == prog::CAT_TITLE) syncSoon();
        p->check();
        return false;
    }
    static void catIcon(gfx::Gfx& g, int c, float cx, float cy, float s, Color fg, Color bg) {
        if (c == SC_AVATAR) { circle(g, cx, cy - s * 0.42f, s * 0.42f, fg); gfx::rect(g, cx - s * 0.75f, cy + s * 0.12f, s * 1.5f, s * 0.78f, fg, s * 0.38f); return; }
        if (c == SC_ACH) { trophy(g, cx, cy + s * 0.08f, s * 0.95f, fg, bg); return; }
        for (int i = 0; i < prog::ACH_COUNT; ++i) if (prog::achInfo(i).kind == prog::A_COLLECT && prog::achInfo(i).target == c) { achIcon(g, i, cx, cy, s, fg, bg, 0); return; }
        star(g, cx, cy, s, fg);
    }
    void drawCollection(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks(); const bool fx = !ui::fxOff(), pfx = fx && !ui::reduced();
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color green = rgb(0x4ade80), white = rgb(0xffffff);
        const int c = itemCat, n = coCount(c), cols = coCols(); coIdx = std::clamp(coIdx, 0, n - 1);
        const bool seasonalTile = c == prog::CAT_EFFECT && coIdx == coSize(c);
        const float bot = ui::H - 62, stripH = std::max(46.f, sH + 20), gy = y0 + stripH + 16, gap = 11, lw = std::floor(cw * (cols == 2 ? 0.4f : 0.375f)), gx = x0 + lw + 22, gw = cw - lw - 22, iw = (gw - gap * (cols - 1)) / cols, ih = std::max(66.f, sH + tH + 24);
        // medidas da fileira de categorias
        Box st[CO_CATS]; {
            float sum = 0, f[CO_CATS]; for (int i = 0; i < CO_CATS; ++i) { coStrip[i] += ((i == c ? 1.f : 0.f) - coStrip[i]) * (fx ? ui::ease(0.28f) : 1.f); f[i] = 1 + (cols == 2 ? 2.9f : 1.9f) * coStrip[i]; sum += f[i]; }
            float x = x0; for (int i = 0; i < CO_CATS; ++i) { const float w = (cw - 7 * 8) * f[i] / sum; st[i] = {x, y0, w, stripH}; x += w + 8; }
        }
        // rolagem: a linha escolhida e um pedaço da próxima ficam à vista
        const float viewH = bot - gy, total = ((n + cols - 1) / cols) * (ih + gap) - gap, sy = (coIdx / cols) * (ih + gap);
        float to = coScroll < 0 ? 0 : coScroll; if (sy < to + 8) to = sy - (coIdx >= cols ? ih * 0.4f : 0); if (sy + ih > to + viewH - 8) to = sy + ih - viewH + (coIdx / cols < (n - 1) / cols ? ih * 0.4f : 0);
        to = std::clamp(to, 0.f, std::max(0.f, total - viewH));
        if (coScroll < 0 || !fx) coScroll = to; coScroll += (to - coScroll) * ui::ease(0.3f);
        auto tile = [&](int i) { return Box{gx + (i % cols) * (iw + gap), gy + (i / cols) * (ih + gap) - coScroll, iw, ih}; };
        focusRing(g, coRow == 0 ? st[c] : tile(coIdx), coRow == 0 ? 14.f : 16.f, t, a);
        for (int i = 0; i < CO_CATS; ++i) {
            const Box& b = st[i]; const bool on = i == c; const Color fg = on ? ui::TEXT : ui::MUTED;
            if (on) gfx::hgrad(g, b.x, b.y, b.w, b.h, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 14); else gfx::rect(g, b.x, b.y, b.w, b.h, ui::alpha(ui::SURFACE, a), 14);
            const string cnt = std::to_string(coOwned(i)) + "/" + std::to_string(coSize(i)), nm = tr(catName(i));
            const float cntW = gfx::textWidth(g, ui::F_TINY, cnt), is = 10, room = b.w - 24 - 2 * is; const bool showC = room > cntW + 10;
            const float nw = on ? std::min(gfx::textWidth(g, ui::F_SMALL, nm), room - (showC ? cntW + 18 : 8)) : 0, all = 2 * is + (nw > 8 ? 9 + nw : 0) + (showC ? 9 + cntW : 0);
            float x = b.x + (b.w - all) / 2; const float cy = b.y + b.h / 2;
            catIcon(g, i, x + is, cy, is, ui::alpha(fg, a), ui::alpha(on ? ui::A1 : ui::SURFACE, a)); x += 2 * is + 9;
            if (nw > 8) { gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, nm, nw + 1), x, cy - sH / 2, ui::alpha(fg, a)); x += nw + 9; }
            if (showC) gfx::text(g, ui::F_TINY, cnt, x, cy - tH / 2, ui::alpha(fg, 0.9f * a));
        }
        {   // ----- palco -----
            const float e = enterK(1), sa = a * e, x = x0 - (1 - e) * 30; gfx::rect(g, x, gy, lw, viewH, ui::alpha(ui::SURFACE, sa), 18);
            const float textH = bH + 2 * sH + 2 * (sH + 2) + 46, sch = std::clamp(viewH - textH, viewH * 0.36f, (lw - 24) * 0.66f), k = fx ? easeOut(float(now - coAt) / 260.f) : 1;
            stageScene(g, lang, c, seasonalTile ? 0 : coIdx, {x + 12, gy + 12, lw - 24, sch}, t, sa, float(now - coAt) / 1000.f);
            float y = gy + 12 + sch + 12; const float tx = x + 20 + (1 - k) * 22, tw = lw - 40;
            if (seasonalTile) {
                for (auto& l : gfx::wrap(g, ui::F_BODY, tr(K::ProgSeasonal), tw, 2)) { gfx::text(g, ui::F_BODY, l, tx, y, ui::alpha(ui::TEXT, sa * k)); y += bH + 2; }
                gfx::text(g, ui::F_SMALL, tr(p->seasonal ? K::SettingOn : K::SettingOff), tx, y, ui::alpha(p->seasonal ? green : ui::MUTED, sa * k));
            } else {
                const CoInfo o = coInfo(c, coIdx, lang);
                fitText(g, ui::F_BODY, ui::F_SMALL, o.name, tx, y, tw, ui::alpha(ui::TEXT, sa * k)); y += bH + 2;
                float lx = tx; if (o.used || (c == SC_ACH && o.own)) lx += gfx::text(g, ui::F_SMALL, string(o.used ? tr(K::ProgInUse) : tr(K::ProgUnlocked)) + "  ·  ", tx, y, ui::alpha(green, sa * k));
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, o.rar, tx + tw - lx), lx, y, ui::alpha(o.c, sa * k)); y += sH + 5;
                const float end = gy + viewH - sH - 14;
                for (auto& l : gfx::wrap(g, ui::F_SMALL, o.how, tw, 3)) { if (y + sH > end - (o.own ? 0 : 14)) break; gfx::text(g, ui::F_SMALL, l, tx, y, ui::alpha(ui::MUTED, sa * k)); y += sH + 2; }
                if (!o.own && y + 14 < end) { gfx::rect(g, x + 20, y + 5, tw, 7, ui::alpha(rgb(0x0c0c0f), sa), 3.5f); if (o.frac > 0) gfx::hgrad(g, x + 20, y + 5, std::max(7.f, tw * o.frac * k), 7, ui::alpha(ui::A1, sa), ui::alpha(ui::A2, sa), 3.5f); }
            }
            int got = 0, all = 0; for (int i = 0; i < prog::CAT_COUNT; ++i) { got += p->collected(i); all += prog::catCount(i); }
            char b[96]; std::snprintf(b, sizeof b, tr(K::CoTotal), got, all); fitText(g, ui::F_SMALL, ui::F_TINY, b, x + 20, gy + viewH - sH - 10, tw, ui::alpha(ui::FAINT, sa));
            if (coBurst >= 0) burstAt(g, x + lw / 2, gy + 12 + sch / 2, coEquipAt, ui::A1, rgb(0xffd23f), sa, false);
        }
        // ----- objetos -----
        for (int i = 0; i < n; ++i) {
            Box b = tile(i); const float over = std::max(gy - b.y, b.y + ih - bot) / ih; if (over > 0.5f) continue;
            const float e = enterK(1 + std::min(i, 11) / 2), ia = a * e * (over > 0.02f ? clamp01(1 - over / 0.5f) : 1.f); const bool on = coRow == 1 && i == coIdx;
            b.y += (1 - e) * 24; if (on && pfx && coNoAt && now - coNoAt < 340) b.x += float(std::sin((now - coNoAt) / 340.0 * 18.8)) * 6 * (1 - (now - coNoAt) / 340.f);
            gfx::rect(g, b.x, b.y, b.w, b.h, ui::alpha(on ? ui::SURFACE2 : ui::SURFACE, ia), 16);
            const float icx = b.x + 36, icy = b.y + ih / 2;
            if (c == prog::CAT_EFFECT && i == coSize(c)) {  // temas das datas comemorativas
                const float kx = p->seasonal ? 1.f : 0.f; gfx::rect(g, icx - 19, icy - 11, 38, 22, ui::alpha(p->seasonal ? green : rgb(0x44444d), ia), 11); circle(g, icx - 8 + 16 * kx, icy, 8, ui::alpha(white, ia));
                fitText(g, ui::F_SMALL, ui::F_TINY, tr(K::ProgSeasonal), b.x + 66, icy - sH / 2, b.w - 76, ui::alpha(ui::TEXT, ia)); continue;
            }
            const CoInfo o = coInfo(c, i, lang);
            gfx::rect(g, b.x, b.y + 16, 4, ih - 32, ui::alpha(o.c, (o.own ? 1.f : 0.4f) * ia), 2);
            if (c == SC_ACH) medal(g, prog::ACH_ORDER[i], icx, icy, 23, false, on ? t : 0, ia);
            else if (c == SC_AVATAR) {
                const int lv = avatarInfo(i + 1).level; const float r = 15, aa = o.own || on ? ia : 0.4f * ia;
                avatar(g, icx, icy + 2, r, lv, 0, false, on ? t : 0, aa, [&] { circle(g, icx, icy + 2, r, ui::alpha(ui::mix(ui::SURFACE2, o.c, 0.2f), aa)); });
            } else itemIcon(g, c, i, icx, icy, o.own, on || o.used ? t : 0, ia);
            if (!o.own && c != SC_ACH) lock(g, icx + 14, icy + 12, 9, ui::alpha(ui::TEXT, ia), ui::alpha(on ? ui::SURFACE2 : ui::SURFACE, ia));
            const float tx = b.x + 68, tw = b.w - 68 - (o.used ? 30 : 10), ty = icy - (sH + tH + 2) / 2;
            fitText(g, ui::F_SMALL, ui::F_TINY, o.name, tx, ty, tw, ui::alpha(o.own ? ui::TEXT : ui::MUTED, ia));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, o.status, tw), tx, ty + sH + 2, ui::alpha(o.used || (c == SC_ACH && o.own) ? green : o.own ? o.c : ui::FAINT, ia));
            if (o.used) { circle(g, b.x + b.w - 17, b.y + 17, 10, ui::alpha(green, ia)); check(g, b.x + b.w - 17, b.y + 17, 7, ui::alpha(ui::INK, ia)); }
            if (i == coBurst) burstAt(g, icx, icy, coEquipAt, ui::A1, rgb(0xffd23f), ia, false);
        }
        std::vector<Hint> hs;
        if (coRow == 0) hs.push_back({"A", XA, tr(K::CoItems)});
        else if (seasonalTile) hs.push_back({"A", XA, tr(K::FrToggle)});
        else if (c < prog::CAT_COUNT && p->unlocked(c, coIdx) && p->equippedC(c) != coIdx) hs.push_back({"A", XA, tr(K::CoUse)});
        hs.push_back({"Y", XY, tr(K::CoNextCat)}); hs.push_back({"B", XB, tr(coRow ? K::Back : K::Close)});
        drawHints(g, x0, cw, hs, a);
        drawSay(g, x0 + cw / 2, cw, a);
    }

    // ----- Competir (7.2.0): pódio vivo, lista que troca de lugar e a corrida até a bandeira -----
    // Cada jogador tem a sua animação (posição, tamanho, pontos): ao atualizar, quem passa outro desliza até o lugar novo.
    struct BdA { int key = 0; float x = 0, y = 0, r = 0, score = 0, dot = -1; int move = 0, gain = 0; bool live = false; };
    std::vector<BdA> bdA; std::vector<rank::Row> bdLast;
    uint64_t bdTab = 0, bdEnter = 0, bdAt = 0, bdAskAt = 0, bdGainAt = 0, bdPassAt = 0, bdSayAt = 0, bdPressAt = 0, bdBumpAt = 0; bool bdBumpX = false, bdReady = false, bdMore = false;
    int bdLg = -1; float bdScroll = 0, bdCol[3] = {}, bdSpot = -1, bdLead = 0; int bdFirst = 0; string bdPass, bdSay;
    static int bdKey(const rank::Row& r) { return r.me ? -1 : r.id > 0 ? r.id : -2 - int(std::hash<string>{}(r.name) & 0x3fffffff); }
    BdA& bdOf(int key) { for (auto& a : bdA) if (a.key == key) return a; bdA.push_back({}); bdA.back().key = key; return bdA.back(); }
    int bdMe() const { for (size_t i = 0; i < shownRows.size(); ++i) if (shownRows[i].me) return (int)i; return -1; }
    // Foco: 0..2 pódio (na tela 2.º, 1.º, 3.º), 3.. lista, n = "convidar" (só quando a lista está vazia).
    void boardInput(Input& in, const std::function<void()>& prevTab, const std::function<void()>& nextTab) {
        const rank::BoardId id = tab == 1 ? rank::WEEK : tab == 2 ? rank::GLOBAL : rank::FRIENDS;
        const uint64_t now = SDL_GetTicks();
        if (net && in.hit(Input::X)) { net->request(id, true); if (tab == 1) net->request(rank::LEAGUE, true); bdAskAt = now; play(uisound::SELECT); }
        const int n = (int)shownRows.size();
        if (!n) { if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); prevTab(); } if (in.hit(Input::RIGHT)) nextTab(); return; }
        const bool invite = n <= 3; const int last = invite ? n : n - 1, was = boardSel;
        boardSel = std::clamp(boardSel, 0, last);
        auto bump = [&](bool x) { play(uisound::BUMP); bdBumpAt = now; bdBumpX = x; };
        static const int place[3] = {1, 0, 2};  // posição na tela <-> lugar no pódio (a tabela é a própria inversa)
        const bool pod = boardSel < std::min(3, n);
        if (in.hit(Input::UP)) { if (pod) bump(false); else boardSel = boardSel == 3 || boardSel == n ? 0 : boardSel - 1; }
        if (in.hit(Input::DOWN)) { if (pod) boardSel = std::min(3, n); else if (boardSel < last) ++boardSel; else bump(false); }
        if (in.fired[Input::LEFT]) {
            in.hit(Input::LEFT);
            if (!pod) boardSel = n >= 3 ? 2 : 0;
            else { int c = place[boardSel] - 1; while (c >= 0 && place[c] >= n) --c; if (c >= 0) boardSel = place[c]; else { prevTab(); return; } }
        }
        if (in.hit(Input::RIGHT)) {
            if (!pod) { nextTab(); return; }
            int c = place[boardSel] + 1; while (c < 3 && place[c] >= n) ++c;
            boardSel = c < 3 ? place[c] : invite ? n : std::clamp(bdFirst + 3, 3, n - 1);
        }
        if (in.hit(Input::RS)) { const int me = bdMe(); if (me >= 0 && me != boardSel) boardSel = me; else bump(false); }
        if (boardSel != was) play(uisound::MOVE);
        if (in.hit(Input::A)) { bdPressAt = now; if (boardSel == n) setView(3, 1); else openProfile(boardSel); }
    }
    void drawBoard(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a, rank::BoardId id) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        rank::Board b = net ? net->board(id) : rank::Board{};
        const uint64_t now = SDL_GetTicks();
        const bool fx = !ui::fxOff(), pfx = fx && !ui::reduced();
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, tH = g.fonts[ui::F_TINY].lineH, hH = g.fonts[ui::F_H2].lineH;
        const Color gold = rgb(0xffd23f), green = rgb(0x4ade80), red = rgb(0xf87171), white = rgb(0xffffff), fire = rgb(0xff7a00);
        bool league = false;
        if (id == rank::WEEK && net) { rank::Board lb = net->board(rank::LEAGUE); if (lb.state == rank::READY && lb.league >= 0) { b = lb; league = true; } }
        if (bdTab != tabAt) { bdTab = tabAt; bdReady = false; bdA.clear(); bdLast.clear(); shownRows.clear(); bdAt = bdAskAt = bdGainAt = bdPassAt = bdSayAt = 0; bdSay.clear(); bdPass.clear(); bdScroll = 0; bdFirst = 0; bdSpot = -1; bdLead = 0; for (float& c : bdCol) c = 0; }
        // ----- linha de cima: regras à esquerda, quanto falta para a semana acabar à direita -----
        float noteW = cw;
        if (id != rank::GLOBAL && p->date.valid) {
            const int64_t secs = int64_t(std::time(nullptr)), day = secs / 86400;  // a semana do servidor vira segunda, 00:00 UTC
            const int64_t left = ((day + 3) / 7 * 7 + 4) * 86400 - secs; const int dd = int(left / 86400), hh = int(left % 86400 / 3600), mm = int(left % 3600 / 60);
            char c[32]; if (dd) std::snprintf(c, sizeof c, "%d d %d h", dd, hh); else std::snprintf(c, sizeof c, "%d h %02d min", hh, mm);
            const string full = fmtS(tr(K::BdEnds), c), s = gfx::textWidth(g, ui::F_SMALL, full) < cw * 0.34f ? full : string(c);
            const float w = gfx::textWidth(g, ui::F_SMALL, s), ax = x0 + cw - w - 20;
            gfx::text(g, ui::F_SMALL, s, x0 + cw - w, y0, ui::alpha(ui::TEXT, a));
            gfx::arc(g, ax, y0 + sH / 2, 8, 3.5f, 1, ui::alpha(white, 0.16f * a), ui::alpha(white, 0.16f * a));
            const Color cc = dd ? gold : rgb(0xff4d4d);  // último dia: vermelho
            gfx::arc(g, ax, y0 + sH / 2, 8, 3.5f, clamp01(float(left) / 604800.f), ui::alpha(cc, a), ui::alpha(cc, a));
            noteW = cw - w - 50;
        }
        if (league) {
            const auto& lg = prog::leagueInfo(b.league);
            shieldIcon(g, x0 + 12, y0 + sH / 2, 12, ui::alpha(rgb(lg.c1), a), ui::alpha(rgb(lg.c2), a));
            float lx = x0 + 32 + gfx::text(g, ui::F_SMALL, string(tr(K::ProgLeague)) + " " + lg.name.get(lang), x0 + 32, y0, ui::alpha(rgb(lg.c2), a));
            string rules;
            if (b.promote > 0) rules += fmtN(tr(K::ProgLeagueUp), b.promote);
            if (b.demote > 0) rules += (rules.empty() ? "" : ", ") + fmtN(tr(K::ProgLeagueDown), b.demote);
            if (b.players <= 0) rules = tr(K::ProgLeagueWait);
            if (!rules.empty() && noteW - (lx - x0) > 60) gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, "  ·  " + rules, noteW - (lx - x0)), lx, y0, ui::alpha(ui::MUTED, a));
        } else
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(id == rank::WEEK ? K::ProgWeekReset : id == rank::FRIENDS ? K::FrBoardNote : K::ProgGlobalNote), noteW), x0, y0, ui::alpha(ui::MUTED, a));
        const float listY = y0 + sH + 14, cx = x0 + cw / 2, hintY = ui::H - 48;
        auto retry = [&] { hintRow(g, x0, hintY, "X", XX, tr(K::ProgRefresh), a); };
        if ((b.state == rank::LOADING || b.state == rank::IDLE) && b.rows.empty()) {
            spinner(g, cx, listY + 120, 22, t);
            gfx::text(g, ui::F_BODY, tr(K::ProgLoading), cx, listY + 160, ui::alpha(ui::MUTED, a), 1);
            return;
        }
        if (b.rows.empty()) {
            const bool down = b.state == rank::OFFLINE || b.state == rank::NO_SERVER;
            trophy(g, cx, listY + 110, 34, ui::alpha(down ? ui::FAINT : ui::A1, a), ui::BG);
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, tr(b.state == rank::NO_SERVER ? K::ProgNoServer : down ? K::ProgOffline : K::ProgEmpty), cw), cx, listY + 160, ui::alpha(ui::MUTED, a), 1);
            shownRows.clear(); retry();
            return;
        }
        if (id == rank::FRIENDS && b.rows.size() <= 1) {  // só eu: como achar amigos
            shownRows.clear();
            circle(g, cx - 22, listY + 90, 26, ui::alpha(ui::A1, 0.9f * a)); circle(g, cx + 22, listY + 90, 26, ui::alpha(rgb(0xff4d8d), 0.9f * a));
            float yy = listY + 140;
            gfx::text(g, ui::F_H2, tr(K::FrEmpty), cx, yy, ui::alpha(ui::TEXT, a), 1); yy += hH + 12;
            for (auto& l : gfx::wrap(g, ui::F_BODY, tr(K::FrEmptyBody), std::min(cw - 80, 900.f), 5)) { gfx::text(g, ui::F_BODY, l, cx, yy, ui::alpha(ui::MUTED, a), 1); yy += bH + 4; }
            retry();
            return;
        }
        // ----- os jogadores (eu sempre apareço) -----
        std::vector<rank::Row> rows = b.rows;
        bool meShown = false; for (auto& r : rows) meShown = meShown || r.me;
        if (!meShown && b.myRank > 0) { rank::Row me; me.rank = b.myRank; me.name = p->displayName(); me.level = p->level(); me.score = b.myScore; me.streak = p->streak; me.me = true; rows.push_back(me); }
        for (auto& r : rows) if (r.me) {  // o meu, sempre atual
            r.frame = p->frame; r.title = p->title; r.name = p->displayName(); r.hearts = p->heartsGot; r.videos = p->videos; r.minutes = p->minutes; r.best = p->best; r.ach = p->ach; r.act = p->activeWeek();
        }
        shownRows = rows;
        const int n = (int)rows.size(), me = bdMe(); const bool invite = n <= 3;
        if (!bdReady) { bdReady = true; bdEnter = now; bdAt = b.at; bdLg = league ? b.league : -1; bdLast = rows; boardSel = me >= 0 ? me : 0; }
        else if (bdLg != (league ? b.league : -1)) { bdLg = league ? b.league : -1; bdAt = b.at; bdLast = rows; boardSel = me >= 0 ? me : 0; }  // a liga chegou depois da semana: é outra lista, ninguém passou ninguém
        else if (b.at != bdAt) {  // chegou uma lista nova: quem subiu, quem desceu e quanto cada um ganhou
            bdAt = b.at; bdAskAt = 0;
            const int focKey = boardSel < (int)bdLast.size() ? bdKey(bdLast[(size_t)boardSel]) : 0; int wasMe = -1; bool any = false;
            std::vector<int> moves(rows.size(), 0), gains(rows.size(), 0);
            for (size_t i = 0; i < rows.size(); ++i) for (size_t j = 0; j < bdLast.size(); ++j) if (bdKey(bdLast[j]) == bdKey(rows[i])) {
                moves[i] = bdLast[j].rank - rows[i].rank; gains[i] = std::max(0, rows[i].score - bdLast[j].score); any = any || moves[i] || gains[i];
                if (rows[i].me) wasMe = (int)j;
            }
            if (any) {
                bdGainAt = now; for (auto& x : bdA) x.move = x.gain = 0;
                for (size_t i = 0; i < rows.size(); ++i) { BdA& x = bdOf(bdKey(rows[i])); x.move = moves[i]; x.gain = gains[i]; }
            }
            for (int i = 0; i < n; ++i) if (bdKey(rows[(size_t)i]) == focKey) boardSel = i;  // o foco segue o jogador
            if (me >= 0 && wasMe >= 0 && moves[(size_t)me] > 0) {  // passei alguém
                boardSel = me; bdPassAt = now; play(uisound::UPD_READY);
                bdPass = me + 1 < n ? fmtS(tr(K::BdPassed), rows[(size_t)me + 1].name) : string();
            }
            bdLast = rows;
        }
        boardSel = std::clamp(boardSel, 0, invite ? n : n - 1);
        // ----- medidas -----
        const float stripH = sH + 56, stripY = hintY - 14 - stripH, bodyB = stripY - 14, bodyH = bodyB - listY, gap = cw < 900 ? 22 : 34;
        const float podW = std::clamp(cw * 0.43f, 300.f, 500.f), colW = (podW - 16) / 3, lx = x0 + podW + gap, lw = cw - podW - gap;
        const float infoH = bH + sH + 14, r1 = std::clamp(bodyH * 0.115f, 28.f, 44.f), r2 = r1 * 0.84f;
        const float h1 = std::max(80.f, bodyH - 32 - 2 * r1 - 16 - infoH - 12);
        const float colH[3] = {h1, h1 * 0.80f, h1 * 0.64f};
        const float sx[3] = {x0 + colW + 8, x0, x0 + 2 * (colW + 8)};
        const uint32_t metal[3] = {0xffd23f, 0xd5d8e0, 0xd98b4a};
        const float rowH = std::max(54.f, bH + tH + 14), rgap = 8, step = rowH + rgap; const int fit = std::max(1, int((bodyH + rgap) / step));
        const bool podFoc = boardSel < std::min(3, n);
        if (boardSel >= 3 && boardSel < n) {  // deixa sempre ver o vizinho de cima e o de baixo
            const int s = boardSel - 3, m = n - 3, pad = fit > 2 ? 1 : 0;
            if (s - pad < bdFirst) bdFirst = s - pad;
            if (s + pad >= bdFirst + fit) bdFirst = s + pad - fit + 1;
            bdFirst = std::clamp(bdFirst, 0, std::max(0, m - fit));
        } else bdFirst = std::clamp(bdFirst, 0, std::max(0, n - 3 - fit));
        bdScroll += (bdFirst * step - bdScroll) * ui::ease(0.28f);
        float bx = 0, by = 0;
        if (bdBumpAt && now - bdBumpAt < 240 && pfx) { const float q = (now - bdBumpAt) / 240.f, s = float(std::sin(q * 12.566)) * 6 * (1 - q); (bdBumpX ? bx : by) = s; }
        auto rankCol = [&](const rank::Row& r) -> const prog::RankInfo& { return prog::rankInfo(prog::rankOf(std::max(1, r.level))); };
        auto badge = [&](const rank::Row& r, float ax, float ay, float ar, float al) {
            const auto& rk = rankCol(r); const int f = ar > 34 ? ui::F_H2 : ar > 24 ? ui::F_BODY : ui::F_TINY;
            avatar(g, ax, ay, ar, std::max(1, r.level), r.frame, r.me, t, al, [&] {
                gfx::vgrad(g, ax - ar, ay - ar, 2 * ar, 2 * ar, ui::alpha(rgb(rk.c2), al), ui::alpha(rgb(rk.c1), al), ar);
                gfx::text(g, f, std::to_string(r.level), ax, ay - g.fonts[f].lineH / 2, ui::alpha(ui::TEXT, al), 1);
            });
        };
        auto gainUp = [&](const BdA& an, float gx, float gy) {  // "+25" que sobe
            if (!an.gain || !bdGainAt || now - bdGainAt > 1400) return;
            const float q = (now - bdGainAt) / 1400.f;
            gfx::text(g, ui::F_BODY, "+" + std::to_string(an.gain), gx, gy - 34 * easeOut(q), ui::alpha(green, a * std::min(1.f, (1 - q) * 2.2f)), 2);
        };
        for (auto& x : bdA) x.live = false;
        // ----- luz do jogador escolhido -----
        {
            const float to = podFoc ? sx[boardSel] + colW / 2 : lx + lw / 2;
            if (bdSpot < 0 || !fx) bdSpot = to; else bdSpot += (to - bdSpot) * ui::ease(0.16f);
            const Color c = boardSel < n ? rgb(rankCol(rows[(size_t)boardSel]).c1) : ui::A1;
            if (!ui::reduced()) circle(g, bdSpot, listY + bodyH * 0.36f, 250, ui::alpha(c, 0.30f * a), 240);
        }
        // ----- pódio -----
        for (int i = 0; i < 3; ++i) {
            const bool on = podFoc && boardSel == i, has = i < n;
            const float up = fx ? easeOut((float(now - bdEnter) - (2 - i) * 110) / 420.f) : 1;
            const float to = ((has ? colH[i] : 34) + (on ? 12 : 0)) * up;
            if (!fx) bdCol[i] = to; else bdCol[i] += (to - bdCol[i]) * ui::ease(0.24f);
            const float h = std::max(10.f, bdCol[i]), x = sx[i] + (podFoc ? bx : 0), y = bodyB - h + (podFoc ? by : 0); const Color m = rgb(metal[i]);
            const float dim = podFoc && !on ? 0.62f : 1.f;
            if (on) {
                if (pfx) gfx::rect(g, x - 9, y - 9, colW + 18, h + 18, ui::alpha(m, (0.20f + 0.08f * float(std::sin(t * 3.2))) * a), 24, 14);
                gfx::rect(g, x - 3, y - 3, colW + 6, h + 6, ui::alpha(white, a), 19);
            }
            gfx::vgrad(g, x, y, colW, h, ui::alpha(ui::mix(rgb(0x121216), m, (has ? 0.58f : 0.16f) * dim), a), ui::alpha(ui::mix(rgb(0x0c0c0f), m, 0.18f * dim), a), 16);
            gfx::rect(g, x, y, colW, std::min(h, 10.f), ui::alpha(ui::mix(rgb(0x121216), m, has ? dim : 0.3f), a), 5);
            const float nums = 18 + hH + tH; int nf = ui::F_BIG;
            if (h < nums + g.fonts[nf].lineH + 8) nf = ui::F_H2;
            if (h > nums + g.fonts[nf].lineH + 4) gfx::text(g, nf, std::to_string(i + 1), x + colW / 2, bodyB - g.fonts[nf].lineH - 6, ui::alpha(white, 0.24f * a), 1);
            if (!has) continue;
            const auto& r = rows[(size_t)i]; BdA& an = bdOf(bdKey(r)); an.live = true;
            an.score += (float(r.score) - an.score) * ui::ease(0.14f); if (std::fabs(an.score - r.score) < 0.6f) an.score = float(r.score);
            if (h > nums) {
                const string sc = std::to_string(int(std::lround(an.score))); const int f = gfx::textWidth(g, ui::F_H2, sc) <= colW - 16 ? ui::F_H2 : ui::F_BODY;
                gfx::text(g, f, sc, x + colW / 2, y + 16 + (hH - g.fonts[f].lineH) / 2, ui::alpha(ui::TEXT, a * dim), 1);
                gfx::text(g, ui::F_TINY, tr(K::ProgXp), x + colW / 2, y + 16 + hH, ui::alpha(ui::TEXT, 0.75f * a * dim), 1);
            }
            const float ar0 = i ? r2 : r1, ax = sx[i] + colW / 2, ay = bodyB - h - infoH - 10 - ar0;
            if (an.r <= 0 || !fx) { an.x = ax; an.y = ay; an.r = ar0; } else { const float e = ui::ease(0.22f); an.x += (ax - an.x) * e; an.y += (ay - an.y) * e; an.r += (ar0 - an.r) * e; }
        }
        for (int i = std::min(3, n) - 1; i >= 0; --i) {
            const auto& r = rows[(size_t)i]; BdA& an = bdOf(bdKey(r)); const bool on = podFoc && boardSel == i;
            const float al = a * (fx ? easeOut((float(now - bdEnter) - (2 - i) * 110 - 120) / 300.f) : 1); if (al <= 0.01f) continue;
            const float hop = on && pfx ? std::fabs(float(std::sin(t * 3.6))) * 8 : 0, press = on && bdPressAt && now - bdPressAt < 140 ? 0.93f : 1.f;
            const float ar = an.r * (on ? 1.06f : 1.f) * press, ax = an.x + (podFoc ? bx : 0), ay = an.y - hop + (podFoc ? by : 0);
            if (on) circle(g, ax, ay, ar + 5, ui::alpha(white, al));
            badge(r, ax, ay, ar, al);
            if (i == 0) {  // coroa que balança
                const float sw = pfx ? float(std::sin(t * 2.4)) * 3 : 0, cy = ay - ar - 9, w = ar * 0.46f;
                const Color c = ui::alpha(gold, al), c2 = ui::alpha(rgb(0xe09a00), al);
                gfx::triangle(g, ax - w, cy, ax - w + sw, cy - 17, ax - w * 0.05f, cy, c); gfx::triangle(g, ax + w * 0.05f, cy, ax + w + sw, cy - 17, ax + w, cy, c);
                gfx::triangle(g, ax - w * 0.6f, cy, ax + sw, cy - 23, ax + w * 0.6f, cy, c);
                gfx::rect(g, ax - w, cy - 1, 2 * w, 6, c2, 2); circle(g, ax + sw, cy - 24, 3, c);
            }
            const float ny = an.y + an.r + 10, nx = an.x;
            string nm = r.me ? string(tr(K::DuelYou)) : r.name;
            if (gfx::textWidth(g, ui::F_SMALL, nm) > colW) { const size_t sp = nm.find(' '); if (sp != string::npos && sp > 2) nm.resize(sp); }  // coluna estreita: só o primeiro nome
            const int f = gfx::textWidth(g, ui::F_BODY, nm) <= colW ? ui::F_BODY : ui::F_SMALL;
            gfx::text(g, f, gfx::ellipsize(g, f, nm, colW), nx, ny + (bH - g.fonts[f].lineH) / 2, ui::alpha(r.me ? ui::mix(ui::A1, white, 0.45f) : ui::TEXT, al), 1);
            const string st = std::to_string(r.streak); const float stw = gfx::textWidth(g, ui::F_SMALL, st) + 18; float ix = nx - stw / 2;
            string mv; if (an.move) mv = std::to_string(std::abs(an.move)); const float mvw = mv.empty() ? 0 : gfx::textWidth(g, ui::F_SMALL, mv) + 28; ix -= mvw / 2;
            flame(g, ix + 6, ny + bH + 2 + sH / 2, 7, ui::alpha(r.streak > 0 ? fire : ui::FAINT, al), ui::alpha(r.streak > 0 ? gold : ui::MUTED, al), on && pfx ? t : 0);
            gfx::text(g, ui::F_SMALL, st, ix + 18, ny + bH + 2, ui::alpha(ui::MUTED, al));
            if (!mv.empty()) moveMark(g, ix + stw + 16, ny + bH + 2 + sH / 2, an.move > 0, ui::alpha(an.move > 0 ? green : red, al), mv, al);
            gainUp(an, an.x + colW / 2 - 6, an.y - 6);
        }
        // ----- lista -----
        const float top = std::max(1.f, float(rows[0].score));
        for (int i = 3; i < n; ++i) {
            const auto& r = rows[(size_t)i]; BdA& an = bdOf(bdKey(r)); an.live = true; const bool on = boardSel == i;
            an.score += (float(r.score) - an.score) * ui::ease(0.14f); if (std::fabs(an.score - r.score) < 0.6f) an.score = float(r.score);
            const float ar0 = rowH / 2 - 9, posW = gfx::textWidth(g, ui::F_SMALL, "88") + 18, ax = lx + posW + ar0 + 6, ay = listY + (i - 3) * step + rowH / 2;  // sem a rolagem
            if (an.r <= 0 || !fx) { an.x = ax; an.y = ay; an.r = ar0; } else { const float e = ui::ease(0.20f); an.x += (ax - an.x) * e; an.y += (ay - an.y) * e; an.r += (ar0 - an.r) * e; }
            const float y = an.y - rowH / 2 - bdScroll, over = std::max(listY - y, y + rowH - (bodyB + 1));
            const float ap = fx ? easeOut((float(now - bdEnter) - 160 - (i - 3) * 45) / 300.f) : 1, al = a * ap * clamp01(1 - over / (rowH * 0.45f)); if (al <= 0.01f) continue;
            const float x = lx + (1 - ap) * 40 + (on ? bx : 0), yy = y + (on ? by : 0), my = yy + rowH / 2;
            if (on) { if (!ui::reduced()) gfx::rect(g, x - 8, yy - 8, lw + 16, rowH + 16, ui::alpha(ui::A1, 0.2f * al), 24, 12); gfx::rect(g, x - 3, yy - 3, lw + 6, rowH + 6, ui::alpha(white, al), 20); }
            gfx::rect(g, x, yy, lw, rowH, ui::alpha(r.me ? ui::mix(ui::SURFACE, ui::A1, on ? 0.38f : 0.28f) : on ? ui::SURFACE2 : ui::SURFACE, al), 17);
            const float fw = lw * clamp01(an.score / top) * (fx ? easeOut((float(now - bdEnter) - 260 - (i - 3) * 45) / 700.f) : 1);  // quanto tem do primeiro
            if (fw > 36) gfx::hgrad(g, x, yy, fw, rowH, ui::alpha(rgb(rankCol(r).c1), 0), ui::alpha(rgb(rankCol(r).c1), 0.34f * al), 17);
            const bool zUp = league && r.rank <= b.promote, zDown = league && b.demote > 0 && r.rank > b.players - b.demote;  // liga: quem sobe e quem desce
            if (zUp || zDown) gfx::rect(g, x, yy + rowH * 0.22f, 4, rowH * 0.56f, ui::alpha(zUp ? green : red, al), 2);
            gfx::text(g, ui::F_SMALL, std::to_string(r.rank), x + posW - 4, my - sH / 2, ui::alpha(zUp ? green : zDown ? red : ui::MUTED, al), 2);
            const float avx = an.x + (x - lx);
            badge(r, avx, my, an.r * (on ? 1.10f : 1.f), al);
            const float right = x + lw - 18; const string sc = std::to_string(int(std::lround(an.score)));
            const float uw = lw > 480 ? gfx::textWidth(g, ui::F_TINY, tr(K::ProgXp)) + 5 : 0, scw = gfx::textWidth(g, ui::F_BODY, sc);
            if (uw > 0) gfx::text(g, ui::F_TINY, tr(K::ProgXp), right, my + bH / 2 - tH - 2, ui::alpha(ui::MUTED, al), 2);
            gfx::text(g, ui::F_BODY, sc, right - uw, my - bH / 2, ui::alpha(r.me ? ui::TEXT : gold, al), 2);
            float rx = right - uw - scw - 14;
            if (an.move) { const string mv = std::to_string(std::abs(an.move)); const float w = gfx::textWidth(g, ui::F_SMALL, mv); moveMark(g, rx - w - 12, my, an.move > 0, ui::alpha(an.move > 0 ? green : red, al), mv, al); rx -= w + 30; }
            const float nx = avx + ar0 + 14, nw = rx - nx;
            const auto& ti = prog::titleInfo(std::clamp(r.title, 0, prog::TITLE_COUNT - 1)); const float ny = my - (bH + tH + 2) / 2;
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, r.me ? string(tr(K::DuelYou)) : r.name, nw), nx, ny, ui::alpha(ui::TEXT, al));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, ti.name.get(lang), nw), nx, ny + bH + 2, ui::alpha(rgb(ti.color), al));
            gainUp(an, right, my - bH / 2);
        }
        if (invite) {  // pouca gente: chamar mais rivais
            const bool on = boardSel == n; const float ih = std::max(58.f, bH + 30), x = lx + (on ? bx : 0), y = listY + (on ? by : 0);
            if (on) { if (!ui::reduced()) gfx::rect(g, x - 8, y - 8, lw + 16, ih + 16, ui::alpha(ui::A1, 0.28f * a), 24, 12); gfx::rect(g, x - 3, y - 3, lw + 6, ih + 6, ui::alpha(white, a), 20); }
            gfx::hgrad(g, x, y, lw, ih, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 17);
            gfx::rect(g, x + 20, y + ih / 2 - 1.5f, 16, 3, ui::alpha(white, a), 1.5f); gfx::rect(g, x + 26.5f, y + ih / 2 - 8, 3, 16, ui::alpha(white, a), 1.5f);
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, tr(K::BdInvite), lw - 70), x + 50, y + (ih - bH) / 2, ui::alpha(ui::TEXT, a));
            for (int i = 0; i < 3; ++i) {  // lugares vazios que respiram
                const float gy = listY + ih + 10 + i * step; if (gy + rowH > bodyB + 1) break;
                const float q = a * (fx ? easeOut((float(now - bdEnter) - 250 - i * 90) / 320.f) : 1), br = pfx ? 0.5f + 0.5f * float(std::sin(t * 2.2 - i * 0.9)) : 0.5f;
                gfx::rect(g, lx, gy, lw, rowH, ui::alpha(ui::SURFACE, (0.45f + 0.25f * br) * q), 17);
                circle(g, lx + 34, gy + rowH / 2, rowH / 2 - 11, ui::alpha(ui::SURFACE2, q));
                if (i == 0) gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::BdGhost), lw - 80), lx + 34 + rowH / 2 + 6, gy + (rowH - sH) / 2, ui::alpha(ui::MUTED, q));
            }
        }
        // ----- a corrida -----
        {
            const int f = boardSel < n ? boardSel : me; const string& nmF = f >= 0 ? rows[(size_t)f].name : rows[0].name; const int myS = me >= 0 ? rows[(size_t)me].score : 0;
            gfx::rect(g, x0, stripY, cw, stripH, ui::alpha(rgb(0x141418), a), 20);
            string s, s2; Color sc = ui::TEXT;
            if (bdPassAt && now - bdPassAt < 3200) { s = (bdPass.empty() ? string() : bdPass + "  ·  ") + (me == 0 ? string(tr(K::BdTop)) : string(tr(K::ProgYourPlace)) + ": #" + std::to_string(rows[(size_t)std::max(0, me)].rank)); sc = green; }
            else if (me < 0) s = tr(K::BdJoin);
            else if (f == me) {
                if (rows[(size_t)me].rank == 1 || me == 0) s = tr(K::BdTop);
                else { const auto& r = rows[(size_t)me - 1]; const int d = r.score - myS; s = d > 0 ? fmtS(fmtNs(tr(K::BdBehind), d).c_str(), r.name) : fmtS(tr(K::BdTied), r.name); }
                if (me + 1 < n) s2 = fmtS(fmtNs(tr(K::BdFollows), myS - rows[(size_t)me + 1].score).c_str(), rows[(size_t)me + 1].name);
            } else { const int d = rows[(size_t)f].score - myS; s = d ? fmtS(fmtNs(tr(d > 0 ? K::BdTheyLead : K::BdYouLead), std::abs(d)).c_str(), nmF) : fmtS(tr(K::BdTied), nmF); }
            if (s != bdSay) { bdSay = s; bdSayAt = now; }
            const float q = fx ? easeOut(float(now - bdSayAt) / 240.f) : 1, ty = stripY + 12; string plc;
            if (b.players > 0) plc = (b.myRank > 0 ? "#" + std::to_string(b.myRank) + "  ·  " : string()) + std::to_string(b.players) + " " + tr(K::ProgPlayers);
            const float pw = gfx::textWidth(g, ui::F_SMALL, plc), room = cw - 44 - pw - 24;
            gfx::text(g, ui::F_SMALL, plc, x0 + cw - 22, ty, ui::alpha(ui::MUTED, a), 2);
            const string shown = gfx::ellipsize(g, ui::F_SMALL, s, room); const float w1 = gfx::textWidth(g, ui::F_SMALL, shown);
            gfx::text(g, ui::F_SMALL, shown, x0 + 22, ty + (1 - q) * 8, ui::alpha(sc, a * q));
            if (!s2.empty() && w1 + 20 + gfx::textWidth(g, ui::F_SMALL, s2) <= room) gfx::text(g, ui::F_SMALL, "  ·  " + s2, x0 + 22 + w1, ty + (1 - q) * 8, ui::alpha(ui::MUTED, a * q));
            const float tx = x0 + 40, tw = cw - 40 - 70, py = stripY + stripH - 25, mr = 15;
            gfx::rect(g, tx, py - 3, tw, 6, ui::alpha(rgb(0x2c2c34), a), 3);
            auto at = [&](int i) { return tw * clamp01(rows[(size_t)i].score / top); };
            float mx = me >= 0 ? at(me) : 0, ox = f >= 0 ? at(f) : 0;
            if (me >= 0 && f != me && std::fabs(mx - ox) < 2 * mr + 10) {  // muito juntos: separa o bastante para ver os dois
                const float mid = (mx + ox) / 2, sg = ox > mx || (ox == mx && f < me) ? 1.f : -1.f, hf = mr + 5; mx = mid - sg * hf; ox = mid + sg * hf;
                const float o = std::max(mx, ox) - tw, u = -std::min(mx, ox); if (o > 0) { mx -= o; ox -= o; } else if (u > 0) { mx += u; ox += u; }
            }
            const float start = fx ? easeOut((float(now - bdEnter) - 200) / 800.f) : 1;
            if (me >= 0) { if (!fx) bdLead = mx; else bdLead += (mx - bdLead) * ui::ease(0.14f); const float w = bdLead * start; if (w > 6) gfx::hgrad(g, tx, py - 3, w, 6, ui::alpha(ui::A1, 0.1f * a), ui::alpha(ui::A1, a), 3); }
            {   // bandeira da chegada
                const float fx0 = tx + tw + 24, wv = pfx ? float(std::sin(t * 3)) * 2.5f : 0;
                gfx::rect(g, fx0, py - 14, 3, 28, ui::alpha(rgb(0xd5d8e0), a), 1.5f);
                gfx::triangle(g, fx0 + 3, py - 14, fx0 + 24, py - 6 + wv, fx0 + 3, py + 2, ui::alpha(gold, a));
            }
            for (int pass = 0; pass < 3; ++pass) for (int i = n - 1; i >= 0; --i) {  // pontos; depois o escolhido; eu por cima
                const int kind = i == me ? 2 : i == f ? 1 : 0; if (kind != pass) continue;
                const auto& r = rows[(size_t)i]; BdA& an = bdOf(bdKey(r)); const float to = kind == 2 ? mx : kind == 1 ? ox : at(i);
                if (an.dot < 0 || !fx) an.dot = to; else an.dot += (to - an.dot) * ui::ease(0.14f);
                const float dx = tx + an.dot * start; const auto& rk = rankCol(r);
                if (!kind) { circle(g, dx, py, 5.5f, ui::alpha(rgb(rk.c2), 0.8f * a)); continue; }
                circle(g, dx, py, mr + 5, ui::alpha(kind == 2 ? ui::A1 : white, a)); circle(g, dx, py, mr + 2.5f, ui::alpha(rgb(0x141418), a));
                gfx::vgrad(g, dx - mr, py - mr, 2 * mr, 2 * mr, ui::alpha(rgb(rk.c2), a), ui::alpha(rgb(rk.c1), a), mr);
                if (r.me && hasPhoto && drawPhoto && hasPhoto()) drawPhoto(g, dx, py, mr, a);
                else gfx::text(g, ui::F_TINY, std::to_string(r.level), dx, py - tH / 2, ui::alpha(ui::TEXT, a), 1);
            }
        }
        if (bdPassAt && me >= 0) {
            const BdA& an = bdOf(-1); const float py = an.y - (me >= 3 ? bdScroll : 0);
            burstAt(g, an.x, py, bdPassAt, gold, ui::A1, a, false);
            if (me < 3) { burstAt(g, an.x - 70, py + 20, bdPassAt + 160, green, gold, a, false); burstAt(g, an.x + 70, py + 20, bdPassAt + 260, rgb(0xff4d8d), gold, a, true); }
        }
        {   // botões
            float hx = hintRow(g, x0, hintY, "A", XA, tr(boardSel == n ? K::BdInvite : K::ProgSeeProfile), a);
            const bool busy = bdAskAt && now - bdAskAt < 12000;
            const float xw = gfx::textWidth(g, ui::F_SMALL, tr(K::ProgRefresh)) + 58, rw = gfx::textWidth(g, ui::F_SMALL, tr(K::BdGoMe)) + 66;
            if (hx + xw <= x0 + cw) { hx = hintRow(g, hx, hintY, "X", XX, tr(K::ProgRefresh), a); if (busy) { spinner(g, hx - 10, hintY + 12, 8, t); hx += 18; } }
            if (me >= 0 && me != boardSel && hx + rw <= x0 + cw) hintRow(g, hx, hintY, "RS", XG, tr(K::BdGoMe), a);
        }
        bdA.erase(std::remove_if(bdA.begin(), bdA.end(), [](const BdA& x) { return !x.live; }), bdA.end());
    }
    // Seta de quem subiu ou desceu, com quantos lugares.
    static void moveMark(gfx::Gfx& g, float x, float y, bool up, Color c, const string& n, float) {
        if (up) gfx::triangle(g, x, y - 6, x - 6, y + 5, x + 6, y + 5, c); else gfx::triangle(g, x, y + 6, x - 6, y - 5, x + 6, y - 5, c);
        gfx::text(g, ui::F_SMALL, n, x + 10, y - g.fonts[ui::F_SMALL].lineH / 2, c);
    }
    // Troca só o %d de um texto que também tem %s (a ordem muda conforme o idioma).
    static string fmtNs(const char* f, int n) { string s = f; const size_t at = s.find("%d"); if (at != string::npos) s.replace(at, 2, std::to_string(n)); return s; }

    // ----- Perfil de um jogador (A na lista) e corações -----
    std::vector<rank::Row> shownRows; int boardSel = 0;
    bool profOpen = false; int profIdx = 0; rank::Row prof; uint64_t profAt = 0, heartAt = 0, heartMsgAt = 0; K heartMsg = K::None; bool heartBusy = false;
    void openProfile(int i, int dir = 0) {
        if (i < 0 || i >= (int)shownRows.size()) return;
        frBlockArm = 0;
        profIdx = i; prof = shownRows[(size_t)i]; profOpen = true; profAt = SDL_GetTicks(); heartAt = 0; heartMsg = K::None; heartBusy = false;
        pfEnter(dir);
        play(dir ? uisound::MOVE : uisound::SELECT);
    }
    void giveHeart() {
        if (heartBusy) return;
        auto say = [&](K k) { heartMsg = k; heartMsgAt = SDL_GetTicks(); play(uisound::BUMP); };
        if (prof.me) return say(K::ProgHeartSelf);
        if (p->gaveHeart(prof.id)) return say(K::ProgHeartAlready);
        if (prof.id <= 0 || !net) return say(K::ProgHeartFail);
        if (p->level() < 3) return say(K::ProgHeartLevel);
        net->heart(p->uid, p->key, prof.id); heartBusy = true; heartMsg = K::ProgHeartSending; heartMsgAt = SDL_GetTicks();
        play(uisound::SELECT);
    }
    void pollHeart() {
        if (!heartBusy || !net) return;
        int forId = 0, count = 0; string err;
        const rank::State st = net->heartStatus(forId, count, err);
        if (st == rank::LOADING || st == rank::IDLE) return;
        heartBusy = false; net->heartSeen(); heartMsgAt = SDL_GetTicks();
        if (st == rank::READY) {
            p->markHeart(forId);
            for (auto& r : shownRows) if (r.id == forId) r.hearts = count;
            if (prof.id == forId) prof.hearts = count;
            heartMsg = K::ProgHeartSent; heartAt = SDL_GetTicks(); play(uisound::UPD_READY);
            return;
        }
        if (err == "already") p->markHeart(forId);
        heartMsg = err == "already" ? K::ProgHeartAlready : err == "self" ? K::ProgHeartSelf : err == "level" ? K::ProgHeartLevel
                 : err == "limit" ? K::ProgHeartLimit : K::ProgHeartFail;
        play(uisound::BUMP);
    }
    // Perfil em tela cheia (7.2.0): à esquerda o jogador e o que dá para fazer com ele; à direita os quatro números
    // (o focado abre e mostra o detalhe), a vitrine de medalhas e o caminho de corações até o baú.
    enum PfAct { PA_HEART = 1, PA_DUEL, PA_REACT, PA_FRIEND };
    static constexpr int PF_STAT = 10, PF_MED = 20;             // foco: 0.. ações, 10..13 números, 20.. medalhas
    int pfSel = 0, pfStat = 0, pfDir = 0, pfPick = 0, pfPickSel = 0, pfMedFirst = 0;
    uint64_t pfStatAt = 0, pfMedAt = 0, pfPickAt = 0, pfPressAt = 0, pfBumpAt = 0; bool pfBumpX = false;
    float pfRing[4] = {-1, 0, 0, 0}, pfOpen[4] = {1, 0, 0, 0};
    std::vector<int> pfMeds;                                    // conquistas ganhas, as mais difíceis primeiro
    int pfActions(int out[4]) const {
        if (prof.me) return 0;
        int n = 0; out[n++] = PA_HEART;
        const int fs = friendState(prof.id);
        if (fs == 3) { out[n++] = PA_DUEL; out[n++] = PA_REACT; }
        else if (fs < 3) out[n++] = PA_FRIEND;
        return n;
    }
    int pfSlots() const { return ui::W < 1100 ? 4 : 5; }        // medalhas à vista
    int pfMedCount() const { return std::max((int)pfMeds.size(), pfSlots()); }
    void pfEnter(int dir) {
        pfDir = dir; pfPick = 0; pfMedFirst = 0; pfMeds.clear(); pfStatAt = SDL_GetTicks() + 250; pfMedAt = 0; pfPressAt = pfBumpAt = 0;
        for (int i = prog::ACH_COUNT - 1; i >= 0; --i) if ((prof.ach >> i) & 1) pfMeds.push_back(i);
        int acts[4]; const int n = pfActions(acts);
        if (!dir) { pfSel = n ? 0 : PF_STAT; pfStat = 0; pfRing[0] = -1; for (int i = 0; i < 4; ++i) pfOpen[i] = i == 0; }
        if (pfSel < PF_STAT) pfSel = n ? std::min(pfSel, n - 1) : PF_STAT + pfStat;
        else if (pfSel >= PF_MED) pfSel = std::min(pfSel, PF_MED + pfMedCount() - 1);
    }
    void pfSwitch(int d) {
        const int to = profIdx + d;
        if (to < 0 || to >= (int)shownRows.size()) { play(uisound::BUMP); pfBumpAt = SDL_GetTicks(); pfBumpX = true; return; }
        boardSel = to; openProfile(to, d);
    }
    void profileInput(Input& in) {
        const uint64_t now = SDL_GetTicks();
        auto bump = [&](bool x) { play(uisound::BUMP); pfBumpAt = now; pfBumpX = x; };
        int acts[4]; const int nAct = pfActions(acts);
        if (pfSel < PF_STAT && pfSel >= nAct) pfSel = nAct ? nAct - 1 : PF_STAT + pfStat;  // a lista mudou (virou amigo, bloqueou)
        if (pfPick) {  // escolher a reação ou o duelo
            const int n = pfPick == 1 ? 4 : 2;
            if (in.hit(Input::LEFT)) { if (pfPickSel > 0) { --pfPickSel; play(uisound::MOVE); } else bump(true); }
            if (in.hit(Input::RIGHT)) { if (pfPickSel + 1 < n) { ++pfPickSel; play(uisound::MOVE); } else bump(true); }
            if (in.hit(Input::B)) { pfPick = 0; play(uisound::BACK); return; }
            if (in.hit(Input::A)) {
                const int kind = pfPick; pfPick = 0;
                if (friendState(prof.id) != 3) return frSay(K::ShareNotFriends, prof.id, true);
                if (kind == 1) return friendAct("react", prof.id, "&r=" + std::to_string(pfPickSel));
                const rank::Duel* d = duelWith(prof.id, pfPickSel);
                if (d && !d->done) return frSay(K::DuelAlready, prof.id, true);
                friendAct(pfPickSel == 0 ? "xp" : "streak", prof.id);
            }
            return;
        }
        if (in.hit(Input::B)) { profOpen = false; play(uisound::BACK); return; }
        if (in.hit(Input::LB)) return pfSwitch(-1);
        if (in.hit(Input::RB)) return pfSwitch(1);
        if (in.hit(Input::X) && !prof.me && friendState(prof.id) != 3) askFriend();
        if (in.hit(Input::Y)) { if (prof.me) play(uisound::BUMP); else askBlock(); }
        const int was = pfSel, meds = pfMedCount();
        bool moved = false;
        auto toStat = [&](int i) { pfSel = PF_STAT + i; pfStat = i; pfStatAt = now; };
        if (in.hit(Input::UP)) {
            moved = true;
            if (pfSel >= PF_MED) toStat(std::clamp((pfSel - PF_MED - pfMedFirst) * 4 / std::max(1, pfSlots()), 0, 3));
            else if (pfSel < PF_STAT && pfSel > 0) --pfSel;
            else bump(false);
        }
        if (in.hit(Input::DOWN)) {
            moved = true;
            if (pfSel >= PF_STAT && pfSel < PF_MED) pfSel = PF_MED + std::min(meds - 1, pfMedFirst + std::min(pfSel - PF_STAT, pfSlots() - 1));
            else if (pfSel < PF_STAT && pfSel + 1 < nAct) ++pfSel;
            else bump(false);
        }
        if (in.hit(Input::LEFT)) {
            moved = true;
            if (pfSel > PF_MED) --pfSel;
            else if (pfSel == PF_MED && nAct) pfSel = 0;
            else if (pfSel > PF_STAT && pfSel < PF_MED) toStat(pfSel - PF_STAT - 1);
            else if (pfSel == PF_STAT && nAct) pfSel = 0;
            else bump(true);
        }
        if (in.hit(Input::RIGHT)) {
            moved = true;
            if (pfSel >= PF_MED) { if (pfSel + 1 < PF_MED + meds) ++pfSel; else bump(true); }
            else if (pfSel >= PF_STAT) { if (pfSel < PF_STAT + 3) toStat(pfSel - PF_STAT + 1); else bump(true); }
            else pfSel = PF_MED + pfMedFirst;  // dos botões, a vitrine é a que fica ao lado
        }
        if (moved) frBlockArm = 0;
        if (pfSel != was) { play(uisound::MOVE); if (pfSel >= PF_MED) pfMedAt = now; }
        if (in.hit(Input::A)) {
            pfPressAt = now;
            if (pfSel >= PF_MED) { if (pfSel - PF_MED < (int)pfMeds.size()) { pfMedAt = now; play(uisound::ON, 1.3f); } else play(uisound::BUMP); }
            else if (pfSel >= PF_STAT) { pfStatAt = now; play(uisound::SELECT); }
            else if (pfSel < nAct) switch (acts[pfSel]) {
                case PA_HEART: giveHeart(); break;
                case PA_FRIEND: askFriend(); break;
                default: pfPick = acts[pfSel] == PA_REACT ? 1 : 2; pfPickSel = 0; pfPickAt = now; play(uisound::SELECT); break;
            }
        }
    }
    // Rolo de filme que gira.
    static void reel(gfx::Gfx& g, float cx, float cy, float r, Color c, Color hole, float ang) {
        circle(g, cx, cy, r, c);
        for (int i = 0; i < 5; ++i) { const float a = ang + i * 1.2566f - 1.5708f; circle(g, cx + std::cos(a) * r * 0.58f, cy + std::sin(a) * r * 0.58f, r * 0.23f, hole); }
        circle(g, cx, cy, r * 0.11f, hole);
    }
    void drawProfile(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!profOpen) return;
        if (prof.rank <= 0 && net) {  // aberto desde Amigos: completa quando chega a tabela
            const rank::Board fb = net->board(rank::FRIENDS);
            for (size_t i = 0; i < fb.rows.size(); ++i) if (fb.rows[i].id == prof.id) { shownRows = fb.rows; profIdx = (int)i; prof = fb.rows[i]; break; }
        }
        pollHeart();
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const bool fx = !ui::fxOff(), pfx = fx && !ui::reduced();
        const float k = fx ? easeOut(float(now - profAt) / 300.f) : 1, k0 = pfDir ? 1.f : k;  // trocando de jogador o fundo não pisca
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH, hH = g.fonts[ui::F_H2].lineH, bH = g.fonts[ui::F_BODY].lineH, gH = g.fonts[ui::F_BIG].lineH;
        const Color gold = rgb(0xffd23f), pink = rgb(0xff4d8d), green = rgb(0x34c759), fire = rgb(0xff7a00), off = rgb(0x3a3a42), white = rgb(0xffffff);
        const auto& rk = prog::rankInfo(prog::rankOf(std::max(1, prof.level)));
        const Color c1 = rgb(rk.c1), c2 = rgb(rk.c2);
        const bool narrow = ui::W < 1100;
        // fundo: a luz tem a cor do posto do jogador
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, ui::alpha(rgb(0x08080a), k0), 0);
        {
            const float d = pfx ? float(std::sin(t * 0.35)) : 0;
            circle(g, 150 + 40 * d, 130 + 24 * d, 330, ui::alpha(c1, 0.30f * k), 300);
            circle(g, 420 - 50 * d, ui::H + 40, 260, ui::alpha(c2, 0.14f * k), 240);
        }
        const float M = narrow ? 34 : 48, top = 34, bot = ui::H - 74, gap = narrow ? 20 : 28;
        const float lw = std::clamp(ui::W * 0.258f, 240.f, 330.f);
        const float slide = (1 - k) * 110 * (pfDir > 0 ? 1.f : pfDir < 0 ? -1.f : 0.f);
        const float L = M + slide, rx = L + lw + gap, rw = ui::W - M - (M + lw + gap);
        const float ck = fx ? easeOut((float(now - profAt) - 120) / 800.f) : 1;  // os números contam até o valor
        auto cnt = [&](int v) { return std::to_string(int(std::lround(v * ck))); };
        int acts[4]; const int nAct = pfActions(acts);
        const int sel = pfSel < PF_STAT && pfSel >= nAct ? (nAct ? nAct - 1 : PF_STAT + pfStat) : pfSel;
        const bool pressed = pfPressAt && now - pfPressAt < 130;

        // ----- medidas (antes de desenhar: o anel de foco vai por baixo de tudo) -----
        const float roadH = sH + 84, shelfMin = 132, statH = std::clamp(bot - top - roadH - shelfMin - 36, 170.f, 240.f);
        const float shelfY = top + statH + 18, roadY = bot - roadH, shelfH = roadY - 18 - shelfY;
        float sxs[4], sws[4];
        {
            const float sg = 14, big = narrow ? 3.9f : 3.4f; float sum = 0, f[4];
            for (int i = 0; i < 4; ++i) { const float to = i == pfStat ? 1.f : 0.f; pfOpen[i] += (to - pfOpen[i]) * (fx ? ui::ease(0.22f) : 1.f); f[i] = 1 + (big - 1) * pfOpen[i]; sum += f[i]; }
            float x = rx; for (int i = 0; i < 4; ++i) { sxs[i] = x; sws[i] = (rw - 3 * sg) * f[i] / sum; x += sws[i] + sg; }
        }
        const int slots = pfSlots(), meds = pfMedCount();
        if (sel >= PF_MED) { if (sel - PF_MED < pfMedFirst) pfMedFirst = sel - PF_MED; if (sel - PF_MED >= pfMedFirst + slots) pfMedFirst = sel - PF_MED - slots + 1; }
        pfMedFirst = std::clamp(pfMedFirst, 0, std::max(0, meds - slots));
        const float mr = std::min(narrow ? 34.f : 48.f, (shelfH - 46) / 2), mgap = narrow ? 14 : 18, my = shelfY + (shelfH - 18) / 2;
        auto medX = [&](int slot) { return rx + 22 + mr + slot * (2 * mr + mgap); };
        const float actH = std::max(52.f, sH + 28), actGap = 10, actY = bot - nAct * actH - std::max(0, nAct - 1) * actGap;
        {   // anel que desliza entre tudo
            float tx, ty, tw, th;
            if (sel >= PF_MED) { const float r = mr * 1.12f; tx = medX(sel - PF_MED - pfMedFirst) - r; ty = my - 4 - r; tw = th = 2 * r; }
            else if (sel >= PF_STAT) { tx = sxs[sel - PF_STAT]; ty = top; tw = sws[sel - PF_STAT]; th = statH; }
            else { tx = L; ty = actY + sel * (actH + actGap); tw = lw; th = actH; }
            const float to[4] = {tx - slide, ty, tw, th};
            if (pfRing[0] < 0 || !fx) for (int i = 0; i < 4; ++i) pfRing[i] = to[i];
            else for (int i = 0; i < 4; ++i) pfRing[i] += (to[i] - pfRing[i]) * ui::ease(0.34f);
            float bx = 0, by = 0;
            if (pfBumpAt && now - pfBumpAt < 240 && !ui::reduced()) { const float q = (now - pfBumpAt) / 240.f, s = float(std::sin(q * 12.566)) * 6 * (1 - q); (pfBumpX ? bx : by) = s; }
            const float x = pfRing[0] + slide + bx, y = pfRing[1] + by, w = pfRing[2], h = pfRing[3], rad = sel >= PF_MED ? h / 2 + 4 : sel >= PF_STAT ? 24.f : 20.f;
            if (!ui::reduced()) gfx::rect(g, x - 10, y - 10, w + 20, h + 20, ui::alpha(ui::A1, (0.16f + 0.08f * float(std::sin(t * 3.2))) * k), rad + 6, 14);
            if (sel < PF_MED) gfx::rect(g, x - 4, y - 4, w + 8, h + 8, ui::alpha(ui::A1, k), rad);
        }

        // ----- coluna do jogador -----
        const float ar = std::min(narrow ? 66.f : 78.f, std::max(44.f, (actY - top - hH * 2 - 2 * sH - 60) / 2 - 16)), acx = L + lw / 2, acy = top + ar + 18;
        {
            int pct = -1;  // só onde se sabe a EXP total: no meu perfil e no top global
            const int xp = prof.me ? p->xp : tab == 2 ? prof.score : -1;
            if (xp >= 0 && prof.level < prog::MAX_LEVEL) { const int a = prog::xpAt(prof.level), b = prog::xpAt(prof.level + 1); pct = std::clamp((xp - a) * 100 / std::max(1, b - a), 0, 100); }
            const float hit = frCelebAt && now - frCelebAt < 500 && pfx ? 0.10f * float(std::sin((now - frCelebAt) / 500.f * 3.1416f)) : 0, r = ar * (0.86f + 0.14f * k) * (1 + hit);
            if (pct >= 0) {
                gfx::arc(g, acx, acy, r + 15, 6, 1, ui::alpha(white, 0.13f * k), ui::alpha(white, 0.13f * k));
                gfx::arc(g, acx, acy, r + 15, 6, std::max(0.02f, pct / 100.f * ck), ui::alpha(white, k), ui::alpha(gold, k));
            }
            if (pfx) for (int i = 0; i < 2; ++i) {  // luzes em órbita
                const float an = float(t) * (i ? -0.55f : 0.8f) + i * 2.6f, ox = acx + std::cos(an) * (r + 15), oy = acy + std::sin(an) * (r + 15);
                circle(g, ox, oy, 9, ui::alpha(i ? fire : gold, 0.35f * k), 8); circle(g, ox, oy, 4.5f, ui::alpha(i ? fire : gold, k));
            }
            avatar(g, acx, acy, r, std::max(1, prof.level), prof.frame, prof.me, t, k, [&] {
                gfx::vgrad(g, acx - r, acy - r, 2 * r, 2 * r, ui::alpha(c2, k), ui::alpha(c1, k), r);
                gfx::text(g, ui::F_BIG, std::to_string(std::max(1, prof.level)), acx, acy - gH / 2 + 6, ui::alpha(ui::TEXT, k), 1);
                gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(K::ProgLevel), r * 1.2f), acx, acy - gH / 2 + 6 - tH * 0.8f, ui::alpha(white, 0.85f * k), 1);
            });
            float y = acy + ar + 30;
            const string name = prof.name + (prof.me ? string(" (") + tr(K::ProgYou) + ")" : "");
            for (auto& l : gfx::wrap(g, ui::F_H2, name, lw, 2)) { gfx::text(g, ui::F_H2, l, acx, y, ui::alpha(ui::TEXT, k), 1); y += hH + 2; }
            const auto& ti = prog::titleInfo(std::clamp(prof.title, 0, prog::TITLE_COUNT - 1));
            const string rkTxt = prof.rank > 0 ? "  ·  #" + std::to_string(prof.rank) : string();
            const string sub = string(ti.name.get(lang)) + "  ·  " + rk.name.get(lang) + rkTxt, shorter = string(ti.name.get(lang)) + rkTxt;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, gfx::textWidth(g, ui::F_SMALL, sub) <= lw ? sub : shorter, lw), acx, y + 4, ui::alpha(ui::mix(rgb(ti.color), white, 0.15f), k), 1); y += sH + 12;
            const int fs = prof.me ? -1 : friendState(prof.id);
            string st; Color sc = ui::MUTED; bool dot = false;
            if (fs == 4) st = tr(K::FrBlockedBadge);
            else if (fs == 3) { for (auto& f : fr.list) if (f.id == prof.id) { dot = f.away < 2; st = dot ? string(tr(K::FrActive)) : fmtN(tr(K::FrAway), f.away); } }
            else if (fs == 2) { st = tr(K::FrWantsYou); sc = pink; }
            else if (fs == 1) st = tr(K::FrPending);
            if (!st.empty() && y + sH < actY - 6) {
                st = gfx::ellipsize(g, ui::F_SMALL, st, lw - 30);
                const float w = gfx::textWidth(g, ui::F_SMALL, st), x = acx - w / 2 + (dot ? 9 : 0);
                if (dot) { const float q = pfx ? std::fmod(float(t) * 0.7f, 1.f) : 0; if (q > 0) circle(g, x - 14, y + sH / 2, 4 + 8 * q, ui::alpha(green, 0.45f * (1 - q) * k), 2); circle(g, x - 14, y + sH / 2, 4.5f, ui::alpha(green, k)); }
                gfx::text(g, ui::F_SMALL, st, x, y, ui::alpha(sc, k));
            }
        }
        const bool given = p->gaveHeart(prof.id);
        float heartX = acx, heartY = actY + actH / 2;
        for (int i = 0; i < nAct; ++i) {
            const float e = fx && !pfDir ? easeOut((float(now - profAt) - 120 - i * 70) / 320.f) : 1, a = k * e;
            const bool on = sel == i; const float sq = on && pressed && !ui::reduced() ? 3 : 0;
            const float x = L + sq - (1 - e) * 30, y = actY + i * (actH + actGap) + sq, w = lw - 2 * sq, h = actH - 2 * sq, ix = x + 30, iy = y + h / 2;
            const char* label = "";
            if (acts[i] == PA_HEART) {
                heartX = ix; heartY = iy;
                if (given) gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x48202f), a), 16);
                else gfx::hgrad(g, x, y, w, h, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 16);
                const float beat = given || ui::reduced() ? 0 : std::max(0.f, float(std::sin(t * 5))) * 0.22f;
                heart(g, ix, iy, 11 * (1 + beat), ui::alpha(given ? pink : white, a));
                label = tr(heartBusy ? K::ProgHeartSending : given ? K::ProfHeartDone : K::ProgGiveHeart);
            } else {
                gfx::rect(g, x, y, w, h, ui::alpha(on ? ui::mix(ui::SURFACE2, white, 0.07f) : ui::SURFACE2, a), 16);
                if (acts[i] == PA_DUEL) { star(g, ix, iy, 12, ui::alpha(gold, a)); label = tr(K::DuelStart); }
                else if (acts[i] == PA_REACT) { flame(g, ix, iy + 1, 11, ui::alpha(fire, a), ui::alpha(gold, a), ui::reduced() ? 0 : t); label = tr(K::ReactDo); }
                else {
                    const int fs = friendState(prof.id);
                    circle(g, ix - 2, iy - 5, 5, ui::alpha(ui::TEXT, a)); gfx::rect(g, ix - 11, iy + 2, 18, 9, ui::alpha(ui::TEXT, a), 4.5f);
                    if (fs == 1) check(g, ix + 11, iy - 5, 5, ui::alpha(green, a));
                    else { gfx::rect(g, ix + 6, iy - 6.5f, 10, 3, ui::alpha(ui::TEXT, a), 1); gfx::rect(g, ix + 9.5f, iy - 10, 3, 10, ui::alpha(ui::TEXT, a), 1); }
                    label = tr(fs == 2 ? K::FrAccept : fs == 1 ? K::FrPending : K::FrAdd);
                }
            }
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, label, w - 66), x + 54, y + (h - bH) / 2, ui::alpha(acts[i] == PA_HEART && given ? rgb(0xffb5cd) : ui::TEXT, a));
        }
        if (prof.me) {  // meu perfil: amigos e duelos ganhos no lugar dos botões
            const string ss[2] = {fmtN(tr(K::ProfFriendsN), (int)fr.list.size()), fmtN(tr(K::ProfDuelsWon), p->duelWins)};
            for (int i = 0; i < 2; ++i) {
                const float e = fx ? easeOut((float(now - profAt) - 200 - i * 100) / 320.f) : 1, y = bot - (2 - i) * (actH + actGap) + actGap + (1 - e) * 16;
                gfx::rect(g, L, y, lw, actH, ui::alpha(ui::alpha(ui::SURFACE2, 0.6f), e * k), 16);
                if (i == 0) heart(g, L + 30, y + actH / 2, 10, ui::alpha(pink, e * k)); else star(g, L + 30, y + actH / 2, 11, ui::alpha(gold, e * k));
                const int f = gfx::textWidth(g, ui::F_BODY, ss[i]) <= lw - 62 ? ui::F_BODY : ui::F_SMALL;
                gfx::text(g, f, gfx::ellipsize(g, f, ss[i], lw - 62), L + 54, y + (actH - g.fonts[f].lineH) / 2, ui::alpha(ui::TEXT, e * k));
            }
        }

        // ----- os quatro números -----
        int mine = tab == 2 ? p->xp : p->weekXp;  // a minha pontuação no mesmo top
        for (auto& r : shownRows) if (r.me) mine = r.score;
        const int achN = (int)pfMeds.size();
        for (int i = 0; i < 4; ++i) {
            const float e = fx && !pfDir ? easeOut((float(now - profAt) - 60 - i * 60) / 340.f) : 1, a = k * e, x = sxs[i], y = top + (1 - e) * 24, w = sws[i], o = pfOpen[i];
            gfx::rect(g, x, y, w, statH, ui::alpha(ui::mix(ui::SURFACE2, white, 0.05f * o), a), 20);
            const float pad = narrow ? 14 : 18, colH = 34 + 12 + sH + 4 + hH, cy0 = y + (statH - colH) / 2, icx = x + pad + 14, icy = cy0 + 16;
            if (i == 0) flame(g, icx, icy, 14, ui::alpha(prof.streak > 0 ? fire : off, a), ui::alpha(prof.streak > 0 ? gold : ui::FAINT, a), ui::reduced() ? 0 : t);
            else if (i == 1) star(g, icx, icy, 16, ui::alpha(gold, a));
            else if (i == 2) reel(g, icx, icy, 15, ui::alpha(rgb(0x5cb3ff), a), ui::alpha(ui::SURFACE2, a), pfx && o > 0.5f ? float(t) : 0);
            else trophy(g, icx, icy, 15, ui::alpha(gold, a), ui::alpha(ui::SURFACE2, a));
            const K labels[4] = {K::ProfStreak, K::ProfPoints, K::ProgVideosShort, K::ProfAch};
            const int vals[4] = {prof.streak, prof.score, prof.videos, achN};
            const string v = cnt(vals[i]), vmax = std::to_string(vals[i]);
            const string unit = i == 1 ? string(" ") + tr(K::ProgXp) : i == 3 ? "/" + std::to_string(prog::ACH_COUNT) : string();
            const float inner = w - 2 * pad, vw = gfx::textWidth(g, ui::F_H2, vmax), uw = unit.empty() ? 0 : gfx::textWidth(g, ui::F_TINY, unit) + 3;
            if (gfx::textWidth(g, ui::F_SMALL, tr(labels[i])) <= inner + 4) gfx::text(g, ui::F_SMALL, tr(labels[i]), x + pad, cy0 + 46, ui::alpha(ui::MUTED, a));  // estreita demais: fica o ícone
            const int vf = vw <= inner ? ui::F_H2 : gfx::textWidth(g, ui::F_SMALL, vmax) <= inner ? ui::F_SMALL : ui::F_TINY;  // o número nunca se corta
            gfx::text(g, vf, v, x + pad, cy0 + 50 + sH + (hH - g.fonts[vf].lineH) / 2, ui::alpha(ui::TEXT, a));
            const bool showUnit = uw > 0 && vw + uw <= inner;
            if (showUnit) gfx::text(g, ui::F_TINY, unit, x + pad + gfx::textWidth(g, ui::F_H2, v) + 3, cy0 + 50 + sH + hH - tH - 4, ui::alpha(ui::MUTED, a));
            // detalhe da tarjeta aberta
            const float da = std::clamp((o - 0.55f) / 0.4f, 0.f, 1.f) * a; if (da <= 0.01f) continue;
            const float col = std::max(gfx::textWidth(g, ui::F_SMALL, tr(labels[i])), vw + (showUnit ? uw : 0)) + pad + (narrow ? 18 : 30), dw = std::min(350.f, w - col - pad), dx = x + w - pad - dw + (1 - da) * 24, mid = y + statH / 2;
            if (dw < 90) continue;
            const float since = now > pfStatAt ? float(now - pfStatAt) : 0, dk = fx ? easeOut(since / 600.f) : 1;
            auto pop = [&](int n, int step) { if (!fx) return 1.f; const float q = clamp01((since - n * step) / 260.f); return q * (1 + 0.5f * float(std::sin(q * 3.1416f))); };
            auto line = [&](const string& s, float ly, Color c) { gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, s, dw), dx, ly, ui::alpha(c, da)); };
            if (i == 0) {  // últimos 7 dias, hoje à direita
                const float cell = dw / 7, r = std::min(15.f, cell * 0.36f), hT = 2 * r + 18 + 2 * (sH + 4), y0 = mid - hT / 2;
                for (int d = 0; d < 7; ++d) {
                    const bool on = (prof.act >> (6 - d)) & 1; const float q = pop(d, 60), fx0 = dx + cell * (d + 0.5f), fy = y0 + r;
                    if (on) flame(g, fx0, fy, r * q, ui::alpha(fire, da), ui::alpha(gold, da), ui::reduced() ? 0 : t + d * 0.7);
                    else circle(g, fx0, fy + r * 0.25f, r * 0.42f, ui::alpha(off, da));
                }
                line(fmtN(tr(K::ProfBest), std::max(prof.best, prof.streak)), y0 + 2 * r + 18, ui::TEXT);
                if (!prof.me) line(fmtN(tr(K::ProfYours), p->streak), y0 + 2 * r + 22 + sH, ui::MUTED);
            } else if (i == 1 && prof.me) {
                const int L0 = p->level(), b = prog::xpAt(L0), c = prog::xpAt(L0 + 1), left = std::max(0, c - p->xp);
                const float y0 = mid - (14 + 12 + 2 * (sH + 4)) / 2;
                gfx::rect(g, dx, y0, dw, 14, ui::alpha(off, da), 7);
                gfx::hgrad(g, dx, y0, std::max(14.f, dw * clamp01(float(p->xp - b) / std::max(1, c - b)) * dk), 14, ui::alpha(ui::A1, da), ui::alpha(gold, da), 7);
                float ly = y0 + 26; for (auto& l : gfx::wrap(g, ui::F_SMALL, fmtN(tr(K::ProgNoteNear), left), dw, 2)) { line(l, ly, ui::MUTED); ly += sH + 4; }
            } else if (i == 1) {  // ele contra mim
                const int hi = std::max({1, prof.score, mine}); const float rowT = sH + 18, y0 = mid - (2 * rowT + 14 + sH) / 2;
                for (int r = 0; r < 2; ++r) {
                    const int val = r ? mine : prof.score; const float yy = y0 + r * rowT;
                    const float w2 = gfx::textWidth(g, ui::F_SMALL, std::to_string(val));
                    gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, r ? string(tr(K::DuelYou)) : prof.name, dw - w2 - 14), dx, yy, ui::alpha(ui::TEXT, da));
                    gfx::text(g, ui::F_SMALL, std::to_string(int(std::lround(val * dk))), dx + dw, yy, ui::alpha(ui::TEXT, da), 2);
                    gfx::rect(g, dx, yy + sH + 3, dw, 9, ui::alpha(off, da), 4.5f);
                    if (val > 0) gfx::rect(g, dx, yy + sH + 3, std::max(9.f, dw * val / hi * dk), 9, ui::alpha(r ? ui::A1 : c2, da), 4.5f);
                }
                const int df = prof.score - mine;
                if (df) line(fmtN(tr(df > 0 ? K::ProfBehind : K::ProfAhead), std::abs(df)), y0 + 2 * rowT + 12, df > 0 ? pink : green);
            } else if (i == 2) {
                const float r = narrow ? 30.f : 46.f, tx = dx + 2 * r + 16, tw = dw - 2 * r - 16;
                reel(g, dx + r, mid, r, ui::alpha(rgb(0x5cb3ff), da), ui::alpha(ui::mix(ui::SURFACE2, white, 0.05f), da), pfx ? float(t) * 1.1f : 0);
                const int m = int(std::lround(prof.minutes * dk)); char b[32];
                if (prof.minutes >= 60) std::snprintf(b, sizeof b, "%d h %02d min", m / 60, m % 60); else std::snprintf(b, sizeof b, "%d min", m);
                const int f = gfx::textWidth(g, ui::F_H2, "88 h 88 min") <= tw ? ui::F_H2 : ui::F_SMALL;
                gfx::text(g, f, gfx::ellipsize(g, f, b, tw), tx, mid - g.fonts[f].lineH - 2, ui::alpha(ui::TEXT, da));
                if (prof.videos > 0) { float ly = mid + 4; for (auto& l : gfx::wrap(g, ui::F_SMALL, fmtN(tr(K::ProfEach), std::max(1, int(std::lround(float(prof.minutes) / prof.videos)))), tw, 2)) { gfx::text(g, ui::F_SMALL, l, tx, ly, ui::alpha(ui::MUTED, da)); ly += sH + 2; } }
            } else {  // um ponto por conquista
                const int cols = narrow ? 12 : 15, rowsN = (prog::ACH_COUNT + cols - 1) / cols; const float cell = std::min(dw / cols, 24.f), r = cell * 0.36f, y0 = mid - (rowsN * cell + 12 + sH) / 2;
                int on = 0;
                for (int d = 0; d < prog::ACH_COUNT; ++d) {
                    const bool y1 = (prof.ach >> d) & 1; const float q = y1 ? pop(on++, 45) : 1.f;
                    circle(g, dx + cell * (d % cols + 0.5f), y0 + cell * (d / cols + 0.5f), r * q, ui::alpha(y1 ? rgb(prog::achInfo(d).color) : off, da));
                }
                line(fmtN(tr(K::ProfAchLeft), prog::ACH_COUNT - achN), y0 + rowsN * cell + 12, ui::MUTED);
            }
        }

        // ----- vitrine de medalhas -----
        {
            gfx::vgrad(g, rx, shelfY, rw, shelfH, ui::alpha(rgb(0x1c1c21), k), ui::alpha(rgb(0x131316), k), 20);
            gfx::vgrad(g, rx + 14, my + mr + 5, rw - 28, 12, ui::alpha(rgb(0x34353d), k), ui::alpha(rgb(0x202127), k), 6);
            for (int s = 0; s < slots && pfMedFirst + s < meds; ++s) {
                const int m = pfMedFirst + s; const bool on = sel == PF_MED + m, has = m < (int)pfMeds.size();
                const float ap = fx ? easeOut((float(now - profAt) - 220 - s * 70) / 320.f) : 1; if (ap <= 0.05f) continue;
                const float hop = on && pfMedAt && now - pfMedAt < 420 && pfx ? float(std::sin((now - pfMedAt) / 420.f * 3.1416f)) : 0;  // salto ao escolher
                const float x = medX(s), y = my - (on ? 4 : 0) - 12 * hop, r = mr * (on ? 1.12f : 1.f) * ap * (1 + 0.06f * hop);
                gfx::rect(g, x - mr * 0.6f, my + mr + 5, mr * 1.2f, 6, ui::alpha(rgb(0x000000), 0.45f * ap * k), 3.5f, 5);
                if (on) circle(g, x, y, r + 5, ui::alpha(ui::A1, k));
                if (has) {
                    medalAt(g, pfMeds[(size_t)m], true, 1, x, y, r, false, t, k, true);
                    const float gl = pfx ? std::fmod(float(t) * 0.5f + s * 0.23f, 1.f) : 1;  // brilho que passa de vez em quando
                    if (gl < 0.25f) star(g, x - r * 0.45f, y - r * 0.5f, 9 * float(std::sin(gl * 12.566f)), ui::alpha(white, 0.9f * k));
                    if (on && pfMedAt == pfPressAt) burstAt(g, x, y, pfPressAt, gold, white, k, false);
                } else {
                    circle(g, x, y, r, ui::alpha(rgb(0x2a2b31), k)); circle(g, x, y, r - 3, ui::alpha(rgb(0x202126), k));
                    lock(g, x, y + r * 0.16f, r * 0.32f, ui::alpha(rgb(0x565660), k), ui::alpha(rgb(0x202126), k));
                }
            }
            const float tx = medX(slots - 1) + mr + 24, tw = rx + rw - 20 - tx;
            const int m = sel - PF_MED; const bool onMed = sel >= PF_MED, has = onMed && m < (int)pfMeds.size();
            const float e = fx && onMed ? easeOut(float(now - pfMedAt) / 260.f) : 1;
            const string h1 = has ? string(prog::achInfo(pfMeds[(size_t)m]).name.get(lang)) : string(tr(onMed ? K::ProfMedLocked : K::ProfMedals));
            const string h2 = has ? achText(pfMeds[(size_t)m], lang) : onMed ? fmtN(tr(K::ProfAchLeft), prog::ACH_COUNT - achN) : !achN ? string(tr(K::ProfAchNone)) : std::to_string(achN) + " / " + std::to_string(prog::ACH_COUNT);
            if (tw > 80) {
                auto l1 = gfx::wrap(g, ui::F_BODY, h1, tw, 2), l2 = gfx::wrap(g, ui::F_SMALL, h2, tw, narrow ? 3 : 2);
                float ty = std::max(shelfY + 10, my + mr - 4 - (l1.size() * (bH + 2) + 4 + l2.size() * (sH + 2))) + (1 - e) * 12;  // em cima da prateleira
                for (auto& l : l1) { gfx::text(g, ui::F_BODY, l, tx, ty, ui::alpha(ui::TEXT, e * k)); ty += bH + 2; }
                ty += 4; for (auto& l : l2) { gfx::text(g, ui::F_SMALL, l, tx, ty, ui::alpha(ui::MUTED, e * k)); ty += sH + 2; }
            }
            if (meds > slots) for (int i = 0; i < 2; ++i) {  // há mais medalhas para os lados
                if (i == 0 ? pfMedFirst == 0 : pfMedFirst + slots >= meds) continue;
                const float ax = i ? medX(slots - 1) + mr + 8 : rx + 14, d = i ? 7.f : -7.f;
                gfx::triangle(g, ax, my - 7, ax, my + 7, ax + d, my, ui::alpha(ui::MUTED, k));
            }
        }

        // ----- caminho de corações até o baú -----
        {
            const float fly = heartAt ? clamp01(float(now - heartAt) / 620.f) : 1; const bool flying = heartAt && fly < 1 && pfx && prof.hearts > 0;
            int cyc = prof.hearts % 10; const bool full = prof.hearts > 0 && cyc == 0 && heartAt && now - heartAt < 4000;  // o 10.º acabou de chegar
            if (full) cyc = 10;
            const int lit = flying ? std::max(0, cyc - 1) : cyc;
            gfx::hgrad(g, rx, roadY, rw, roadH, ui::alpha(rgb(0x4a1830), k), ui::alpha(rgb(0x2a1620), k), 20);
            const string hs = std::to_string(std::max(0, prof.hearts - (flying ? 1 : 0))), hl = full && !flying ? "+100 " + string(tr(K::ProgXp)) + "!" : fmtN(tr(K::ProgHeartsLeft), 10 - cyc % 10);
            heart(g, rx + 32, roadY + 14 + sH / 2, 9, ui::alpha(pink, k));
            gfx::text(g, ui::F_SMALL, hs, rx + 50, roadY + 14, ui::alpha(ui::TEXT, k));
            const float hw = gfx::textWidth(g, ui::F_SMALL, hs), rest = rw - 76 - hw, lw2 = std::min(gfx::textWidth(g, ui::F_SMALL, hl), rest * 0.62f);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::ProgHearts), rest - lw2 - 20), rx + 56 + hw, roadY + 14, ui::alpha(ui::MUTED, k));
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, hl, lw2 + 1), rx + rw - 22, roadY + 14, ui::alpha(rgb(0xffb5cd), k), 2);
            const float py = roadY + 14 + sH + 34, x0 = rx + 38, cs = 24, x1 = rx + rw - 22 - cs, step = (x1 - cs - 36 - x0) / 9;
            gfx::rect(g, x0, py - 2, x1 - x0, 4, ui::alpha(white, 0.11f * k), 2);
            if (lit > 0) gfx::rect(g, x0, py - 2, std::max(1.f, (full && !flying ? x1 - x0 : step * (lit - 1)) * ck), 4, ui::alpha(pink, k), 2);
            for (int i = 0; i < 10; ++i) {
                const bool on = i < lit; const float hx = x0 + i * step;
                float s = on ? 12 : 10.5f;
                if (on && i == cyc - 1 && heartAt && now - heartAt < 1100 && pfx) s *= 1 + 0.5f * float(std::sin(clamp01((float(now - heartAt) - 620) / 480.f) * 3.1416f));
                if (!on && i == lit && !given && !prof.me && pfx) s *= 1 + 0.16f * float(std::sin(t * 4.6));  // o próximo é o seu
                if (on && !ui::reduced()) circle(g, hx, py, 15, ui::alpha(pink, 0.16f * k), 8);
                heart(g, hx, py, s, ui::alpha(on ? pink : rgb(0x5b3346), k));
            }
            const bool landed = heartAt && now >= heartAt + 620;
            const float sh = full && !flying && pfx && now - heartAt < 1300 ? float(std::sin((now - heartAt) / 35.f)) * 4 : 0;
            chestIcon(g, x1 + sh, py - 2, cs * 0.86f, rgb(0xb45309), rgb(0xfbbf24), full && !flying ? 0.8f : 0.f, k);
            if (landed) burstAt(g, full ? x1 : x0 + std::max(0, cyc - 1) * step, py, heartAt + 620, pink, gold, k, true);
            if (flying) {  // voa do botão até o seu lugar
                const float q = fly * fly * (3 - 2 * fly), tx = x0 + std::max(0, cyc - 1) * step, up = float(std::sin(fly * 3.1416f));
                heart(g, heartX + (tx - heartX) * q, heartY + (py - heartY) * q - 150 * up, 12 + 12 * up, ui::alpha(pink, k));
            }
            if (heartAt) burstAt(g, heartX, heartY, heartAt, pink, ui::A1, k, true);
        }
        if (frCelebKind && frMsgFor == prof.id) burstAt(g, acx, acy, frCelebAt, frCelebKind == 2 ? gold : pink, frCelebKind == 2 ? fire : gold, k, frCelebKind != 2);

        // ----- aviso do que acabou de acontecer (cai do alto) -----
        {
            string m; Color mc = ui::TEXT; uint64_t at = 0;
            if (heartMsg != K::None && (heartBusy || now - heartMsgAt < 2600)) { m = tr(heartMsg); at = heartMsgAt; mc = heartMsg == K::ProgHeartSent ? pink : ui::TEXT; }
            if (frMsg != K::None && frMsgFor == prof.id && (frBusy || now - frMsgAt < 2600) && frMsgAt >= at) { m = tr(frMsg); at = frMsgAt; mc = frMsg == K::FrSent || frMsg == K::FrNowFriends || frMsg == K::DuelSent || frMsg == K::ReactSent ? green : ui::TEXT; }
            if (frBlockArm && frBlockArm == prof.id) { m = tr(K::FrBlockAsk); at = 0; mc = pink; }
            if (!m.empty()) {
                const float e = fx && at ? easeOut(float(now - at) / 240.f) : 1, w = std::min(ui::W - 80.f, gfx::textWidth(g, ui::F_SMALL, m) + 48), h = sH + 22, x = (ui::W - w) / 2, y = 20 - (1 - e) * 60;
                gfx::shadow(g, x, y + 6, w, h, h / 2, 20, 0.6f * e);
                gfx::rect(g, x, y, w, h, ui::alpha(rgb(0x2b2c33), e), h / 2);
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, m, w - 40), x + w / 2, y + 11, ui::alpha(mc, e), 1);
            }
        }
        if (pfPick) {  // escolher reação ou duelo
            const float e = fx ? easeOut(float(now - pfPickAt) / 220.f) : 1; const int n = pfPick == 1 ? 4 : 2;
            gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, ui::alpha(rgb(0x08080a), 0.86f * e), 0);
            const float cell = std::min(n == 4 ? 180.f : 260.f, (ui::W - 80.f) / n), r0 = std::min(54.f, cell * 0.32f), cy = ui::H / 2 + 10, xx = ui::W / 2 - cell * n / 2;
            gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, fmtS(tr(pfPick == 1 ? K::ReactTo : K::ProfDuelTo), prof.name), ui::W - 80), ui::W / 2, cy - r0 - 50 - hH, ui::alpha(ui::TEXT, e), 1);
            const K rl[4] = {K::ReactFireN, K::ReactHeartN, K::ReactStarN, K::ReactGG}, dl[2] = {K::DuelXpRule, K::DuelStreakRule};
            for (int i = 0; i < n; ++i) {
                const float q = fx ? easeOut((float(now - pfPickAt) - i * 45) / 300.f) : 1; const bool on = i == pfPickSel;
                const float x = xx + cell * (i + 0.5f), y = cy + (1 - q) * 50, r = r0 * (on ? 1.14f : 1.f), hop = on && pfx ? std::fabs(float(std::sin(t * 4.2))) * 7 : 0;
                if (on) { if (pfx) circle(g, x, y, r + 14, ui::alpha(ui::A1, 0.25f * q), 14); circle(g, x, y, r + 4, ui::alpha(ui::A1, q)); }
                circle(g, x, y, r, ui::alpha(on ? ui::mix(ui::SURFACE2, white, 0.05f) : ui::SURFACE2, q));
                reactIcon(g, pfPick == 1 ? i : i == 0 ? 2 : 0, x, y - hop, r * 0.5f, white, q, t);
                float ly = y + r0 * 1.14f + 18;
                for (auto& l : gfx::wrap(g, ui::F_SMALL, tr(pfPick == 1 ? rl[i] : dl[i]), cell - 20, 3)) { gfx::text(g, ui::F_SMALL, l, x, ly, ui::alpha(on ? ui::TEXT : ui::MUTED, q), 1); ly += sH + 2; }
            }
        }
        {   // dicas que cabem: B sempre; depois A, LB RB e Y
            struct H { const char* glyph; Color c; const char* label; };
            std::vector<H> hs;
            if (pfPick) hs.push_back({"A", XA, tr(K::ReactSend)});
            else {
                const int fs = prof.me ? -1 : friendState(prof.id);
                if (sel < nAct) {
                    if (acts[sel] == PA_HEART) { if (!given) hs.push_back({"A", XA, tr(K::ProgGiveHeart)}); }
                    else if (acts[sel] == PA_DUEL) hs.push_back({"A", XA, tr(K::DuelStart)});
                    else if (acts[sel] == PA_REACT) hs.push_back({"A", XA, tr(K::ReactDo)});
                    else if (fs != 1) hs.push_back({"A", XA, tr(fs == 2 ? K::FrAccept : K::FrAdd)});
                }
                if (shownRows.size() > 1) hs.push_back({"LB RB", XG, tr(K::ProfOther)});
                if (fs >= 0) hs.push_back({"Y", XY, tr(fs == 4 ? K::FrUnblock : K::FrBlock)});
            }
            const H b{"B", XB, tr(pfPick ? K::Back : K::Close)};
            auto hw = [&](const H& h) { return gfx::textWidth(g, ui::F_SMALL, h.glyph) + 24 + 8 + gfx::textWidth(g, ui::F_SMALL, h.label) + 26; };
            const string ps = shownRows.size() > 1 ? std::to_string(profIdx + 1) + " / " + std::to_string(shownRows.size()) : string();  // lugar na lista
            float hx = M, room = ui::W - 2 * M - hw(b) - (ps.empty() ? 0 : gfx::textWidth(g, ui::F_SMALL, ps)); const float hy = ui::H - 24 - 24;
            for (auto& h : hs) { const float w = hw(h); if (w > room) continue; room -= w; hx = hintRow(g, hx, hy, h.glyph, h.c, h.label, k0); }
            hintRow(g, hx, hy, b.glyph, b.c, b.label, k0);
            if (!ps.empty()) gfx::text(g, ui::F_SMALL, ps, ui::W - M, hy + (24 - sH) / 2, ui::alpha(ui::MUTED, k0), 2);
        }
    }
    // ----- Amigos e duelos (7.2.0) -----
    // Solicitação pelo perfil de um jogador do top (X). Aceita, aparece em Amigos > Meus amigos, onde se desafia
    // para um duelo de 7 dias: quem ganha mais EXP, ou quem tem a maior sequência no fim.
    static constexpr int TAB_FRIENDS = 10, TAB_FBOARD = 11;
    rank::Friends fr; uint64_t frPulled = 0;
    int frSel = 0, frFocus = 0, frCard = 0; float frScrollY = 0;
    std::vector<int> frAsked;  // solicitações enviadas nesta sessão (até a lista do servidor trazer)
    int frBlockArm = 0; uint64_t frPollAt = 0;
    bool frBusy = false, frRemoveArm = false; K frMsg = K::None; uint64_t frMsgAt = 0; int frMsgFor = 0;
    // animação: anel de foco que desliza, entrada das linhas, painel que troca, explosão ao aceitar/desafiar
    float frRingY = -1, frRingH = 0, frCardRing = -1; uint64_t frEnterAt = 0, frLastDraw = 0, frPanelAt = 0, frCelebAt = 0, frRemArmAt = 0;
    int frPanelId = -1, frCelebKind = 0; float frToggleK = -1; uint64_t frAheadAt = 0;
    bool frReactOpen = false; int frReact = 0; uint64_t frReactAt = 0;  // escolha da reação (X num duelo)
    static constexpr int SHARES_SHOWN = 5;                                // vídeos recomendados à vista na lista
    int shareN() const { return std::min(SHARES_SHOWN, (int)fr.shares.size()); }
    // Pedido para a tela principal: abrir este vídeo (recomendado por um amigo).
    string playVideo, playTitle;
    std::function<bool(gfx::Gfx&, const string&, float, float, float, float, float)> drawThumb;
    // Janela "Recomendar a um amigo", aberta pelo player.
    bool shareOpen = false; string shareVideo, shareTitle; int shareSel = 0; float shareScroll = 0; uint64_t shareAt = 0; std::vector<int> shareSent;  // 1 amigos, 2 duelo, 3 solicitação enviada
    // Partículas baratas (círculos e corações) que saem de um ponto e caem; ~0,9 s.
    void burstAt(gfx::Gfx& g, float cx, float cy, uint64_t t0, Color c1, Color c2, float a, bool hearts) {
        if (!t0 || ui::reduced()) return;
        const float ph0 = float(SDL_GetTicks() - t0) / 900.f; if (ph0 >= 1) return;
        for (int i = 0; i < 16; ++i) {
            const float ang = i * 0.3927f + 0.2f * std::sin(i * 7.1f), sp = 70 + 50 * std::fabs(std::sin(i * 3.3f));
            const float ph = easeOut(ph0), x = cx + std::cos(ang) * sp * ph, y = cy + std::sin(ang) * sp * ph + 60 * ph0 * ph0;
            const Color c = ui::alpha(i % 2 ? c1 : c2, a * (1 - ph0));
            if (hearts && i % 3 == 0) heart(g, x, y, 7 * (1 - 0.4f * ph0), c); else circle(g, x, y, 4 * (1 - 0.5f * ph0), c);
        }
    }
    void loadFriends(bool force = false) { if (net && p && p->active) net->requestFriends(p->uid, p->key, force, p->friendSeen); }
    void pullFriends() { if (net && SDL_GetTicks() - frPulled > 250) { fr = net->friendsData(); frPulled = SDL_GetTicks(); } }
    // 0 nada, 1 eu pedi, 2 ele me pediu, 3 amigos, 4 bloqueado por mim
    int friendState(int id) const {
        for (int x : fr.blocked) if (x == id) return 4;
        for (auto& f : fr.list) if (f.id == id) return 3;
        for (auto& r : fr.reqs) if (r.id == id) return 2;
        for (int x : fr.pending) if (x == id) return 1;
        for (int x : frAsked) if (x == id) return 1;
        return 0;
    }
    const rank::Duel* duelWith(int id, int kind) const {
        const rank::Duel* best = nullptr;
        for (auto& d : fr.duels) if (d.friendId == id && d.kind == kind && (!best || (best->done && !d.done))) best = &d;
        return best;
    }
    void frSay(K k, int forId, bool bad) { frMsg = k; frMsgAt = SDL_GetTicks(); frMsgFor = forId; play(bad ? uisound::BUMP : uisound::UPD_READY); }
    void friendAct(const char* op, int id, const string& extra = "") {
        const bool global = !std::strcmp(op, "noreq") || !std::strcmp(op, "allowreq");
        if (frBusy || !net || !p || (id <= 0 && !global)) { play(uisound::BUMP); return; }
        net->friendAct(p->uid, p->key, op, id, extra); frBusy = true; frMsg = K::FrSending; frMsgAt = SDL_GetTicks(); frMsgFor = id;
        play(uisound::SELECT);
    }
    // Avisos de amigos e duelos (mesmo com o Progresso fechado): a lista é pedida a cada 3 min.
    void watchFriends() {
        if (!net || !p || !p->active || !p->welcomed) return;
        const uint64_t now = SDL_GetTicks();
        if (!frPollAt || now - frPollAt > 180000) { frPollAt = now ? now : 1; loadFriends(); }
        pullFriends();
        if (fr.state != rank::READY) return;
        if (fr.wins > p->duelWins) { p->duelWins = fr.wins; p->dirty = true; p->check(); }
        if (fr.at != frAheadAt) {  // "te superou": amigos que passaram a minha EXP desta semana (uma vez por amigo e semana)
            frAheadAt = fr.at;
            const int wk = prog::weekOf(prog::today().day), mine = std::max(fr.myWxp, p->week == wk ? p->weekXp : 0);
            std::vector<int> was; if (p->frAheadWeek == wk) for (const string& s : rank::split(p->frAhead, ',')) if (!s.empty()) was.push_back(std::atoi(s.c_str()));
            string now = p->frAheadWeek == wk ? p->frAhead : string(); int told = 0;  // quem já avisou fica na lista até a semana acabar
            for (const auto& f : fr.list) {
                if (f.wxp <= mine || f.wxp <= 0) continue;
                if (std::find(was.begin(), was.end(), f.id) != was.end() || now.size() > 220) continue;  // a linha do arquivo vai até 255
                if (!now.empty()) now += ',';
                now += std::to_string(f.id);
                if (p->frAheadWeek == wk && told < 2) { noteUI(N_FR_PASSED, 0, f.name); ++told; }
            }
            if (p->frAheadWeek != wk || p->frAhead != now) { p->frAheadWeek = wk; p->frAhead = now; p->dirty = true; }
        }
        std::vector<rank::FriendEvent> fresh;
        for (auto& e : fr.events) if (e.t > p->friendSeen) fresh.push_back(e);
        if (fresh.empty()) return;
        std::sort(fresh.begin(), fresh.end(), [](const rank::FriendEvent& x, const rank::FriendEvent& y) { return x.t < y.t; });
        const bool first = p->friendSeen == 0;  // primeira vez: só os 2 mais novos
        for (size_t i = first && fresh.size() > 2 ? fresh.size() - 2 : 0; i < fresh.size(); ++i) {
            const auto& e = fresh[i];
            const string who = e.name.empty() ? string("?") : e.name;
            if (e.kind == 5) {  // vídeo recomendado: o título vem na lista S
                string title; for (auto& s : fr.shares) if (s.t == e.t) title = s.title;
                noteUI(N_SHARE, 0, who + "\n" + title);
            } else noteUI(e.kind == 1 ? N_FR_REQ : e.kind == 2 ? N_FR_OK : e.kind == 3 ? N_DUEL : e.kind == 6 ? N_REACT : N_DUEL_END, e.val, who);
        }
        p->friendSeen = fresh.back().t; p->dirty = true;
        loadFriends(true);  // a próxima lista já vem sem esses avisos
    }
    void askBlock() {
        if (prof.me || prof.id <= 0 || !net) return frSay(K::FrSelf, prof.id, true);
        if (friendState(prof.id) == 4) { frBlockArm = 0; return friendAct("unblock", prof.id); }
        if (frBlockArm != prof.id) { frBlockArm = prof.id; play(uisound::BUMP); return; }
        frBlockArm = 0; friendAct("block", prof.id);
    }
    void askFriend() {
        if (prof.me) return frSay(K::FrSelf, prof.id, true);
        if (prof.id <= 0 || !net) return frSay(K::FrFail, prof.id, true);
        const int fs = friendState(prof.id);
        if (fs == 3) return frSay(K::FrFriends, prof.id, true);
        if (fs == 4) return frSay(K::FrBlockedBadge, prof.id, true);
        if (fs == 1) return frSay(K::FrPending, prof.id, true);
        friendAct(fs == 2 ? "accept" : "req", prof.id);
    }
    void pollFriend() {
        if (!frBusy || !net) return;
        string op, result, err; int forId = 0;
        const rank::State st = net->actStatus(op, forId, result, err);
        if (st == rank::LOADING || st == rank::IDLE) return;
        frBusy = false; net->actSeen();
        const bool duel = op == "xp" || op == "streak";
        if (op == "share" || op == "react") {
            const bool sh = op == "share";
            if (st == rank::READY) {
                if (sh) shareSent.push_back(forId); else frFlyAt = SDL_GetTicks();
                frSay(sh ? K::ShareSent : K::ReactSent, forId, false);
            } else frSay(err == "busy" ? (sh ? K::ShareLimit : K::ReactWait) : err == "not_friends" ? K::ShareNotFriends : K::FrFail, forId, true);
            return;
        }
        if (st == rank::READY) {
            frSay(duel ? K::DuelSent : result == "friends" ? K::FrNowFriends : result == "pending" ? K::FrSent : result == "blocked" ? K::FrBlockedMsg
                  : result == "noreq" ? K::FrReqOff : result == "allowreq" ? K::FrReqOn : op == "unblock" ? K::FrUnblocked : op == "decline" ? K::FrDeclined : K::FrRemoved, forId, false);
            if (duel || result == "friends" || (op == "req" && result == "pending")) { frCelebAt = SDL_GetTicks(); frCelebKind = duel ? 2 : result == "friends" ? 1 : 3; }
            if (result == "friends" && op != "req") { frWant = forId; loadFriends(true); }
            if (op == "block") frAsked.erase(std::remove(frAsked.begin(), frAsked.end(), forId), frAsked.end());
            if (op == "req" && result == "pending") frAsked.push_back(forId);
            if (op == "remove" || op == "decline") frAsked.erase(std::remove(frAsked.begin(), frAsked.end(), forId), frAsked.end());
            if (op == "remove") { frFocus = 0; frRemoveArm = false; }
            return;
        }
        frSay(err == "self" ? K::FrSelf : err == "limit" ? (duel ? K::DuelLimit : K::FrLimit) : err == "busy" ? K::FrBusy : err == "already" ? K::DuelAlready
              : err == "closed" ? K::FrClosed : err == "blocked" ? K::FrBlockedBadge : K::FrFail, forId, true);
    }
    // Amigos: fileira de fotos (solicitações, amigos, convidar, receber solicitações), a arena dos duelos e os vídeos recomendados.
    // frFocus: 0 fotos, 1 arena, 2 vídeos. frCard: botão da arena. frKey: quem está escolhido (a lista pode mudar de lugar).
    int frKey = 0, frWant = 0, frShare = 0, frReactIcon = 0; float frLane = -1, frShLane = -1; bool frPickDuel = false; uint64_t frFlyAt = 0;
    static constexpr int FK_INVITE = -1, FK_TOGGLE = -2; static constexpr uint64_t FR_FLY_MS = 700;
    int frRingN() const { return int(fr.reqs.size() + fr.list.size()) + 2; }
    int frIdAt(int i) const {
        const int r = (int)fr.reqs.size(), l = (int)fr.list.size();
        return i < r ? fr.reqs[(size_t)i].id : i < r + l ? fr.list[(size_t)(i - r)].id : i == r + l ? FK_INVITE : FK_TOGGLE;
    }
    const rank::FriendReq* frReq() const { return frSel < (int)fr.reqs.size() ? &fr.reqs[(size_t)frSel] : nullptr; }
    const rank::Friend* frFriend() const { const int i = frSel - (int)fr.reqs.size(); return i >= 0 && i < (int)fr.list.size() ? &fr.list[(size_t)i] : nullptr; }
    void frSettle() {  // a lista chegou ou mudou: continua em quem estava escolhido; quem acabou de aceitar vira o escolhido
        const int n = frRingN();
        if (frWant) for (int i = (int)fr.reqs.size(); i < n; ++i) if (frIdAt(i) == frWant) { frSel = i; frKey = frWant; frWant = 0; break; }
        frSel = std::clamp(frSel, 0, n - 1);
        if (frKey && frIdAt(frSel) != frKey) for (int i = 0; i < n; ++i) if (frIdAt(i) == frKey) { frSel = i; break; }
        if (frIdAt(frSel) != frKey) { frKey = frIdAt(frSel); frPanelAt = SDL_GetTicks(); frCard = 0; frRemoveArm = false; }
        frShare = std::clamp(frShare, 0, std::max(0, shareN() - 1));
        if (frFocus == 2 && !shareN()) frFocus = 0;
        if (frFocus == 1 && frKey == FK_TOGGLE) frFocus = 0;
    }
    int frButtons() const { return frReq() ? 2 : frFriend() ? 3 : 1; }
    void frChallenge(const rank::Friend& f) {
        const rank::Duel* x = duelWith(f.id, 0), *s = duelWith(f.id, 1); const bool fx0 = !x || x->done, fs0 = !s || s->done;
        if (!fx0 && !fs0) return frSay(K::DuelAlready, f.id, true);
        if (fx0 && fs0) { frReactOpen = frPickDuel = true; frReact = 0; frReactAt = SDL_GetTicks(); play(uisound::SELECT); return; }
        friendAct(fx0 ? "xp" : "streak", f.id);
    }
    void frProfile(const rank::Friend& f) {  // o mesmo perfil do top; com os dados da tabela de amigos, se já chegou
        rank::Row r; r.id = f.id; r.name = f.name; r.level = f.level; r.streak = f.streak; r.frame = f.frame; r.title = f.title; r.score = f.wxp; r.rank = 0;
        shownRows.assign(1, r); int at = 0;
        if (net) { const rank::Board b = net->board(rank::FRIENDS); for (size_t i = 0; i < b.rows.size(); ++i) if (b.rows[i].id == f.id) { shownRows = b.rows; at = (int)i; break; } }
        openProfile(at);
    }
    bool friendsInput(Input& in) {  // true: abrir o menu lateral
        frSettle();
        const int n = frRingN(), was = frFocus * 10000 + frSel * 100 + frCard * 10 + frShare; const uint64_t now = SDL_GetTicks();
        const rank::FriendReq* rq = frReq(); const rank::Friend* f = frFriend();
        if (frReactOpen) {  // escolher a reação (4) ou o duelo (2)
            if (!f) { frReactOpen = false; return false; }
            const int c = frPickDuel ? 2 : 4;
            if (in.hit(Input::LEFT)) { if (frReact > 0) { --frReact; play(uisound::MOVE); } else play(uisound::BUMP); }
            if (in.hit(Input::RIGHT)) { if (frReact + 1 < c) { ++frReact; play(uisound::MOVE); } else play(uisound::BUMP); }
            if (in.hit(Input::A)) { if (frPickDuel) friendAct(frReact ? "streak" : "xp", f->id); else { frReactIcon = frReact; friendAct("react", f->id, "&r=" + std::to_string(frReact)); } frReactOpen = false; }
            return false;
        }
        if (fr.state != rank::READY && n == 2) {  // ainda sem a lista
            if (in.hit(Input::LEFT)) return true;
            if (in.hit(Input::X)) { loadFriends(true); play(uisound::SELECT); }
            return false;
        }
        if (frFocus == 0) {
            if (in.hit(Input::LEFT)) { if (frSel > 0) --frSel; else return true; }
            if (in.hit(Input::RIGHT)) { if (frSel + 1 < n) ++frSel; else bump(true); }
            if (in.hit(Input::UP)) bump(false);
            if (in.hit(Input::DOWN)) { if (frKey == FK_TOGGLE) { if (shareN()) frFocus = 2; else bump(false); } else { frFocus = 1; frCard = 0; } }
        } else if (frFocus == 1) {
            if (in.hit(Input::LEFT)) { if (frCard > 0) --frCard; else return true; }
            if (in.hit(Input::RIGHT)) { if (frCard + 1 < frButtons()) ++frCard; else bump(true); }
            if (in.hit(Input::UP)) frFocus = 0;
            if (in.hit(Input::DOWN)) { if (shareN()) frFocus = 2; else bump(false); }
        } else {
            if (in.hit(Input::LEFT)) { if (frShare > 0) --frShare; else return true; }
            if (in.hit(Input::RIGHT)) { if (frShare + 1 < shareN()) ++frShare; else bump(true); }
            if (in.hit(Input::UP)) frFocus = frKey == FK_TOGGLE ? 0 : 1;
            if (in.hit(Input::DOWN)) bump(false);
        }
        if (frFocus * 10000 + frSel * 100 + frCard * 10 + frShare != was) { frKey = frIdAt(frSel); if (frSel * 100 / 100 != (was % 10000) / 100) { frPanelAt = now; frCard = 0; } frRemoveArm = false; play(uisound::MOVE); return false; }
        if (in.hit(Input::X) && frFocus != 2) {
            if (rq) friendAct("decline", rq->id);
            else if (f) {
                if (!frRemoveArm || now - frRemArmAt > 5000) { frRemoveArm = true; frRemArmAt = now; play(uisound::BUMP); } else { frRemoveArm = false; friendAct("remove", f->id); }
            }
            return false;
        }
        if (!in.hit(Input::A)) return false;
        tbPressAt = now; frRemoveArm = false;
        if (frFocus == 2) { const auto& s = fr.shares[(size_t)frShare]; playVideo = s.video; playTitle = s.title; play(uisound::SELECT); return false; }
        if (frKey == FK_TOGGLE) { if (fr.state == rank::READY) friendAct(fr.noReq ? "allowreq" : "noreq", 0); else play(uisound::BUMP); return false; }
        if (frKey == FK_INVITE) { setView(3, 1); return false; }
        if (frFocus == 0) { frFocus = 1; frCard = 0; play(uisound::MOVE); return false; }
        if (rq) { friendAct(frCard == 0 ? "accept" : "decline", rq->id); return false; }
        if (!f) return false;
        if (frCard == 0) frChallenge(*f);
        else if (frCard == 1) { frReactOpen = true; frPickDuel = false; frReact = 0; frReactAt = now; play(uisound::SELECT); }
        else frProfile(*f);
        return false;
    }
    static string timeLeft(const char* days, const char* hours, int secs) {
        char b[96];
        if (secs >= 86400) std::snprintf(b, sizeof b, days, (secs + 43200) / 86400);
        else std::snprintf(b, sizeof b, hours, std::max(1, (secs + 3599) / 3600));
        return b;
    }
    void playerBadge(gfx::Gfx& g, float cx, float cy, float r, int level, int frame, double t, float a) {
        level = std::max(1, level); const auto& rk = prog::rankInfo(prog::rankOf(level)); const int f = r > 26 ? ui::F_H2 : r > 17 ? ui::F_SMALL : ui::F_TINY;
        avatar(g, cx, cy, r, level, frame, false, t, a, [&] {
            gfx::vgrad(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(rk.c2), a), ui::alpha(rgb(rk.c1), a), r);
            gfx::text(g, f, std::to_string(level), cx, cy - g.fonts[f].lineH / 2, ui::alpha(ui::TEXT, a), 1);
        });
    }
    // Um duelo: cabo de guerra entre você (cor do app) e o amigo (rosa).
    void duelBox(gfx::Gfx& g, i18n::Lang lang, const Box& b, const rank::Duel* d, int kind, double t, float a, float k) {
        auto tr = [&](K q) { return i18n::get(lang, q); };
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, tH = g.fonts[ui::F_TINY].lineH; const Color gold = rgb(0xffd23f), orange = rgb(0xff7a00), pink = rgb(0xff4d8d), green = rgb(0x4ade80), white = rgb(0xffffff);
        gfx::rect(g, b.x, b.y, b.w, b.h, ui::alpha(rgb(0x101014), 0.55f * a), 16);
        const float px = b.x + 16, pw = b.w - 32, all = d ? sH + bH + 22 : sH + 2 * tH + 10, y = b.y + std::max(6.f, (b.h - all) / 2);
        if (kind == 0) star(g, px + 8, y + sH / 2, 8, ui::alpha(gold, a)); else flame(g, px + 8, y + sH / 2, 7, ui::alpha(orange, a), ui::alpha(gold, a), ui::reduced() ? 0 : t);
        const string left = d && !d->done ? timeLeft(tr(K::DuelDays), tr(K::DuelHours), d->secs) : string(); const float lw = left.empty() ? 0 : std::min(gfx::textWidth(g, ui::F_TINY, left), pw * 0.45f);
        fitText(g, ui::F_SMALL, ui::F_TINY, tr(kind == 0 ? K::DuelXp : K::DuelStreak), px + 24, y, pw - 24 - lw - 10, ui::alpha(ui::TEXT, a));
        if (lw > 0) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, left, lw + 1), px + pw, y + (sH - tH) / 2, ui::alpha(ui::MUTED, a), 2);
        if (!d) {
            float ly = y + sH + 6; for (auto& l : gfx::wrap(g, ui::F_TINY, tr(kind == 0 ? K::DuelXpRule : K::DuelStreakRule), pw, 2)) { if (ly + tH > b.y + b.h - 4) break; gfx::text(g, ui::F_TINY, l, px, ly, ui::alpha(ui::MUTED, a)); ly += tH + 2; }
            return;
        }
        const string mv = std::to_string(int(std::lround(d->mine * k))), tv = std::to_string(int(std::lround(d->theirs * k)));
        gfx::text(g, ui::F_BODY, mv, px, y + sH + 3, ui::alpha(d->result >= 0 ? ui::TEXT : ui::MUTED, a)); gfx::text(g, ui::F_BODY, tv, px + pw, y + sH + 3, ui::alpha(d->result <= 0 ? ui::TEXT : ui::MUTED, a), 2);
        const K st = d->done ? (d->result > 0 ? K::DuelWon : d->result < 0 ? K::DuelLost : K::DuelTie) : d->result > 0 ? K::DuelWinning : d->result < 0 ? K::DuelLosing : K::DuelTied;
        fitText(g, ui::F_SMALL, ui::F_TINY, tr(st), b.x + b.w / 2, y + sH + 3 + (bH - sH) / 2, pw - 2 * std::max(gfx::textWidth(g, ui::F_BODY, mv), gfx::textWidth(g, ui::F_BODY, tv)) - 20, ui::alpha(d->result > 0 ? green : d->result < 0 ? rgb(0xff7da9) : ui::TEXT, a), 1);
        const float ry = y + sH + bH + 10, tot = float(d->mine + d->theirs), q = tot > 0 ? std::clamp(d->mine / tot, 0.07f, 0.93f) : 0.5f, tug = !d->done && !ui::reduced() ? 3 * float(std::sin(t * 5 + kind)) : 0, mx = pw * (0.5f + (q - 0.5f) * k) + tug;
        gfx::hgrad(g, px, ry, pw, 12, ui::alpha(rgb(0xd42a6c), a), ui::alpha(rgb(0xff8fb8), a), 6);
        gfx::hgrad(g, px, ry, mx, 12, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 6);
        if (!d->done && !ui::reduced()) circle(g, px + mx, ry + 6, 15 + 4 * pulse01(t, 8), ui::alpha(white, 0.2f * a), 8);
        circle(g, px + mx, ry + 6, 11, ui::alpha(rgb(0x17171b), a)); circle(g, px + mx, ry + 6, 7.5f, ui::alpha(white, a));
        (void)pink;
    }
    void drawFriends(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks(); const bool fx = !ui::fxOff(), pfx = fx && !ui::reduced();
        loadFriends();  // a cada minuto
        frSettle();
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f), pink = rgb(0xff4d8d), green = rgb(0x4ade80), white = rgb(0xffffff);
        const int nReq = (int)fr.reqs.size(), n = frRingN(), nSh = shareN(); const bool ready = fr.state == rank::READY || n > 2, narrow = cw < 900;
        const float bot = ui::H - 62, ar = narrow ? 30.f : 33.f, cellW = narrow ? 116.f : 132.f, ringH = 14 + 2 * ar + 18 + sH + tH + 4, shelfH = nSh ? std::max(88.f, 2 * sH + tH + 18) : 0, arY = y0 + ringH + 10, arH = bot - arY - (nSh ? shelfH + 14 : 0);
        const float pk = fx ? easeOut(float(now - frPanelAt) / 300.f) : 1, btnH = std::max(46.f, sH + 20), btnY = arY + arH - btnH - 14;
        const rank::FriendReq* rq = frReq(); const rank::Friend* f = frFriend();
        // medidas dos botões e dos vídeos
        Box btn[3]; const int nb = frButtons(); { const float bw = nb == 1 ? std::min(360.f, cw - 40) : (cw - 40 - (nb - 1) * 12) / nb; for (int i = 0; i < nb; ++i) btn[i] = {nb == 1 ? x0 + (cw - bw) / 2 : x0 + 20 + i * (bw + 12), btnY, bw, btnH}; }
        const float shW = nSh > 2 ? (cw - 14) / 2 - 24 : nSh ? (cw - 14 * (nSh - 1)) / nSh : 0, shTo = std::clamp(frShare * (shW + 14) - (cw - shW) / 2, 0.f, std::max(0.f, nSh * (shW + 14) - 14 - cw));
        if (frShLane < 0 || !fx) frShLane = shTo; frShLane += (shTo - frShLane) * ui::ease(0.26f);
        auto shelf = [&](int i) { return Box{x0 + i * (shW + 14) - frShLane, bot - shelfH, shW, shelfH}; };
        // ----- arena: o fundo mistura a sua cor com a do escolhido -----
        Color oc = ui::SURFACE2; if (rq) oc = pink; else if (f) oc = rgb(prog::rankInfo(prog::rankOf(std::max(1, f->level))).c1);
        gfx::rect(g, x0, arY, cw, arH, ui::alpha(ui::SURFACE, a), 20);
        if (rq || f) gfx::hgrad(g, x0, arY, cw * 0.46f, arH, ui::alpha(ui::mix(ui::SURFACE, rgb(prog::rankInfo(p->rank()).c1), 0.42f), a), ui::alpha(ui::SURFACE, a), 20);
        if (rq || f) gfx::hgrad(g, x0 + cw * 0.54f, arY, cw * 0.46f, arH, ui::alpha(ui::SURFACE, a), ui::alpha(ui::mix(ui::SURFACE, oc, 0.45f), a), 20);
        if (frFocus == 1 && ready && !frReactOpen && frKey != FK_TOGGLE) focusRing(g, btn[std::clamp(frCard, 0, nb - 1)], 16, t, a); else if (frFocus == 2) focusRing(g, shelf(frShare), 16, t, a); else tbRing[0] = -1;
        // ----- fileira de fotos -----
        const float lto = std::clamp((frSel + 0.5f) * cellW - cw * 0.5f, 0.f, std::max(0.f, n * cellW - cw));
        if (frLane < 0 || !fx) frLane = lto; frLane += (lto - frLane) * ui::ease(0.26f);
        float selX = x0 + cw / 2, selY = y0 + 14 + ar;
        for (int i = 0; i < n && ready; ++i) {
            const float cx = x0 + (i + 0.5f) * cellW - frLane, fa = clamp01((cx - x0) / (cellW * 0.45f)) * clamp01((x0 + cw - cx) / (cellW * 0.45f)), e = enterK(i); if (fa <= 0.01f) continue;
            const float ia = a * fa * e, cy = y0 + 14 + ar + (1 - e) * 24; const bool on = i == frSel, foc = on && frFocus == 0; const int id = frIdAt(i); const float r = ar * (on ? 1.06f : 0.94f);
            if (on) { selX = cx; selY = cy; }
            if (foc) { circle(g, cx, cy, r + 15, ui::alpha(ui::A1, (0.25f + 0.15f * pulse01(t, 3.2f)) * ia), 10); circle(g, cx, cy, r + 8, ui::alpha(white, ia)); circle(g, cx, cy, r + 5, ui::alpha(ui::BG, ia)); }
            else if (on) { circle(g, cx, cy, r + 7, ui::alpha(ui::A1, ia)); circle(g, cx, cy, r + 5, ui::alpha(ui::BG, ia)); }
            string nm, sub; Color sc = rgb(0x8a8a95);
            if (i < nReq) {
                const auto& q = fr.reqs[(size_t)i]; nm = q.name; sub = tr(K::FrWantsYou); sc = pink;
                if (pfx) { const float ph = float(std::fmod(t * 0.7 + i * 0.3, 1.0)); circle(g, cx, cy, r + 4 + 16 * ph, ui::alpha(pink, 0.5f * (1 - ph) * ia), 3); }
                playerBadge(g, cx, cy, r, q.level, 0, t, ia); const float hb = pfx ? 1 + 0.2f * std::max(0.f, float(std::sin(t * 7))) : 1;
                circle(g, cx + r * 0.74f, cy - r * 0.66f, 12, ui::alpha(ui::BG, ia)); heart(g, cx + r * 0.74f, cy - r * 0.66f, 7 * hb, ui::alpha(pink, ia));
            } else if (id == FK_INVITE) {
                circle(g, cx, cy, r, ui::alpha(ui::SURFACE, ia)); for (int k = 0; k < 18; ++k) { const float an = k * 0.349f + (pfx ? float(t) * 0.25f : 0); circle(g, cx + std::cos(an) * (r - 2), cy + std::sin(an) * (r - 2), 2, ui::alpha(ui::MUTED, 0.7f * ia)); }
                gfx::rect(g, cx - 11, cy - 1.5f, 22, 3, ui::alpha(on ? ui::TEXT : ui::MUTED, ia), 1.5f); gfx::rect(g, cx - 1.5f, cy - 11, 3, 22, ui::alpha(on ? ui::TEXT : ui::MUTED, ia), 1.5f); nm = tr(K::ProgInvite);
            } else if (id == FK_TOGGLE) {
                circle(g, cx, cy, r, ui::alpha(ui::SURFACE, ia)); if (frToggleK < 0 || !fx) frToggleK = fr.noReq ? 0.f : 1.f; frToggleK += ((fr.noReq ? 0.f : 1.f) - frToggleK) * ui::ease(0.3f);
                gfx::rect(g, cx - 21, cy - 12, 42, 24, ui::alpha(ui::mix(rgb(0x44444d), green, frToggleK), ia), 12); circle(g, cx - 9 + 18 * frToggleK, cy, 9, ui::alpha(white, ia)); nm = tr(K::FrReqsShort); sub = tr(fr.noReq ? K::SettingOff : K::SettingOn); if (!fr.noReq) sc = green;
            } else {
                const auto& q = fr.list[(size_t)(i - nReq)]; nm = q.name; sub = q.away >= 2 ? fmtN(tr(K::FrAwayShort), q.away) : fmtN(tr(K::ProfDays), q.streak); playerBadge(g, cx, cy, r, q.level, q.frame, t, ia);
                if (q.away < 2) { circle(g, cx + r * 0.74f, cy + r * 0.7f, 9.5f, ui::alpha(ui::BG, ia)); circle(g, cx + r * 0.74f, cy + r * 0.7f, 6 + pulse01(t, 4), ui::alpha(green, ia)); }
                bool act = false; for (auto& d : fr.duels) act = act || (d.friendId == q.id && !d.done);
                if (act) { const float vw = gfx::textWidth(g, ui::F_TINY, "VS") + 16, vh = tH + 2; gfx::hgrad(g, cx - vw / 2, cy - r - vh * 0.6f, vw, vh, ui::alpha(gold, ia), ui::alpha(rgb(0xff7a00), ia), vh / 2); gfx::text(g, ui::F_TINY, "VS", cx, cy - r - vh * 0.6f + 1, ui::alpha(rgb(0x2b1500), ia), 1); }
            }
            const float ty = y0 + 14 + 2 * ar + 18; fitText(g, ui::F_SMALL, ui::F_TINY, nm, cx, ty, cellW - 8, ui::alpha(on ? ui::TEXT : ui::MUTED, ia), 1);
            if (!sub.empty()) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, sub, cellW - 8), cx, ty + sH + 1, ui::alpha(sc, ia), 1);
        }
        // ----- dentro da arena -----
        const float pa = a * (0.15f + 0.85f * pk), px = x0 + 20 + (1 - pk) * 26, pw = cw - 40, mid = x0 + cw / 2;
        auto center = [&](const string& title, const string& body, float top, float bottom) {
            const auto ls = gfx::wrap(g, ui::F_SMALL, body, std::min(pw - 20, 760.f), std::max(1, int((bottom - top - hH - 10) / (sH + 3)))); float y = top + std::max(0.f, (bottom - top - hH - 8 - ls.size() * (sH + 3)) / 2);
            fitText(g, ui::F_H2, ui::F_BODY, title, mid, y, pw, ui::alpha(ui::TEXT, pa), 1); y += hH + 8; for (auto& l : ls) { gfx::text(g, ui::F_SMALL, l, mid, y, ui::alpha(ui::MUTED, pa), 1); y += sH + 3; }
        };
        auto button = [&](int i, const char* label, int icon, bool hot) {
            Box b = btn[i]; const bool on = frFocus == 1 && frCard == i; if (on && now - tbPressAt < 130) { b.x += 3; b.y += 2; b.w -= 6; b.h -= 4; }
            if (hot) gfx::hgrad(g, b.x, b.y, b.w, b.h, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 15); else gfx::rect(g, b.x, b.y, b.w, b.h, ui::alpha(on ? rgb(0x3d3e48) : ui::SURFACE2, a), 15);
            const float is = icon >= 0 ? 28 : 0, lw = std::min(gfx::textWidth(g, ui::F_SMALL, label), b.w - is - 20), x = b.x + (b.w - lw - is) / 2, cy = b.y + b.h / 2;
            if (icon == 0) star(g, x + 9, cy, 11, ui::alpha(gold, a)); else if (icon == 1) flame(g, x + 9, cy, 9, ui::alpha(rgb(0xff7a00), a), ui::alpha(gold, a), on && pfx ? t : 0); else if (icon == 2) heart(g, x + 9, cy - 1, 8, ui::alpha(white, a));
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, label, lw + 1), x + is, cy - sH / 2, ui::alpha(ui::TEXT, a));
        };
        if (!ready) {
            const bool loading = fr.state == rank::LOADING || fr.state == rank::IDLE;
            if (loading) { spinner(g, mid, arY + arH / 2 - 20, 20, t); gfx::text(g, ui::F_SMALL, tr(K::FrLoading), mid, arY + arH / 2 + 16, ui::alpha(ui::MUTED, a), 1); } else center(tr(K::FrOffline), "", arY + 10, arY + arH - 10);
        } else if (rq) {
            const float r = std::clamp((btnY - arY - hH - sH - 40) / 2, 20.f, 40.f), top = arY + std::max(10.f, (btnY - arY - 2 * r - hH - sH - 26) / 2);
            if (pfx) for (int i = 0; i < 3; ++i) { const float an = -float(t) * 1.3f + i * 2.094f; heart(g, mid + std::cos(an) * (r + 22), top + r + std::sin(an) * (r * 0.7f), 6 + float(std::sin(t * 6 + i)), ui::alpha(pink, 0.9f * pa)); }
            playerBadge(g, mid, top + r, r, rq->level, 0, t, pa); fitText(g, ui::F_H2, ui::F_BODY, withRest(rq->name, tr(K::FrWantsYou)), mid, top + 2 * r + 12, pw, ui::alpha(ui::TEXT, pa), 1);
            const string perks = withRest(withRest(tr(K::DuelXp), tr(K::DuelStreak)), tr(K::FrPerkBoard)); fitText(g, ui::F_SMALL, ui::F_TINY, perks, mid, top + 2 * r + 16 + hH, pw, ui::alpha(ui::MUTED, pa), 1);
            button(0, tr(K::FrAccept), 2, true); button(1, tr(K::FrDecline), -1, false);
        } else if (f) {
            const float hr = 18, hy = arY + 14 + hr, dy = hy + hr + 12, dh = btnY - 12 - dy, k = fx ? easeOut((float(now - frPanelAt) - 120) / 800.f) : 1, half = pw / 2 - 2 * hr - 30;
            avatar(g, px + hr + 4, hy, hr, p->level(), p->frame, true, t, pa, [&] { const auto& rk = prog::rankInfo(p->rank()); gfx::vgrad(g, px + 4, hy - hr, 2 * hr, 2 * hr, ui::alpha(rgb(rk.c2), pa), ui::alpha(rgb(rk.c1), pa), hr); gfx::text(g, ui::F_SMALL, std::to_string(p->level()), px + hr + 4, hy - sH / 2, ui::alpha(ui::TEXT, pa), 1); });
            gfx::text(g, ui::F_BODY, tr(K::DuelYou), px + 2 * hr + 20, hy - bH / 2, ui::alpha(ui::TEXT, pa)); playerBadge(g, px + pw - hr - 4, hy, hr, f->level, f->frame, t, pa);
            const auto& ti = prog::titleInfo(std::clamp(f->title, 0, prog::TITLE_COUNT - 1)); const string tn = string("  ·  ") + ti.name.get(lang); const float nx = px + pw - 2 * hr - 20, tnW = gfx::textWidth(g, ui::F_SMALL, tn), nmW = gfx::textWidth(g, ui::F_BODY, f->name); const bool both = nmW + tnW < half * 1.5f;
            if (both) { gfx::text(g, ui::F_SMALL, tn, nx, hy - sH / 2, ui::alpha(rgb(ti.color), pa), 2); gfx::text(g, ui::F_BODY, f->name, nx - tnW, hy - bH / 2, ui::alpha(ui::TEXT, pa), 2); } else fitText(g, ui::F_BODY, ui::F_SMALL, f->name, nx, hy - bH / 2, half, ui::alpha(ui::TEXT, pa), 2);
            const float dw = (pw - 14) / 2; for (int kind = 0; kind < 2; ++kind) { const Box b{px + kind * (dw + 14), dy, dw, dh}; duelBox(g, lang, b, duelWith(f->id, kind), kind, t, pa, k); }
            if (frCelebKind == 2) burstAt(g, mid, dy + dh / 2, frCelebAt, gold, ui::A1, a, false);
            const rank::Duel* x = duelWith(f->id, 0), *s = duelWith(f->id, 1); button(0, tr(K::DuelStart), 0, !x || x->done || !s || s->done); button(1, tr(K::ReactDo), 1, false); button(2, tr(K::FrSeeProfile), -1, false);
        } else if (frKey == FK_TOGGLE) center(tr(K::FrGetReqs), tr(K::FrGetReqsHelp), arY + 12, arY + arH - 12);
        else { center(tr(fr.list.empty() ? K::FrEmpty : K::ProgInvite), tr(fr.list.empty() ? K::FrEmptyBody : K::FrInviteBody), arY + 12, btnY - 8); button(0, tr(K::ProgInvite), 2, true); }
        // ----- vídeos recomendados -----
        for (int i = 0; i < nSh; ++i) {
            const Box b = shelf(i); const float vis = clamp01(1 - std::max(x0 - b.x, b.x + b.w - x0 - cw) / (b.w * 0.5f)); if (vis <= 0.01f) continue;
            const float e = enterK(4 + i), ia = a * e * vis; const bool on = frFocus == 2 && i == frShare; const auto& s = fr.shares[(size_t)i]; const float y = b.y + (1 - e) * 24, th = b.h - 20, tw = std::min(th * 16 / 9, b.w * 0.42f), tx = b.x + 10 + tw + 14, rw = b.x + b.w - 14 - tx;
            gfx::rect(g, b.x, y, b.w, b.h, ui::alpha(on ? ui::SURFACE2 : ui::SURFACE, ia), 16);
            if (!drawThumb || !drawThumb(g, s.video, b.x + 10, y + 10, tw, th, ia)) gfx::rectGrad(g, b.x + 10, y + 10, tw, th, ui::alpha(rgb(0x4a2a3a), ia), ui::alpha(rgb(0x2a3350), ia), ui::alpha(rgb(0x27406b), ia), ui::alpha(rgb(0x3a2436), ia), 10);
            const float pr = 15 * (on ? 1.1f + 0.08f * pulse01(t, 5) : 1.f); circle(g, b.x + 10 + tw / 2, y + b.h / 2, pr, ui::alpha(rgb(0x000000), 0.6f * ia)); reactIcon(g, -1, b.x + 10 + tw / 2, y + b.h / 2, pr * 0.6f, white, ia, t);
            const auto ls = gfx::wrap(g, ui::F_SMALL, s.title.empty() ? string(tr(K::ShareVideo)) : s.title, rw, 2); float ly = y + (b.h - ls.size() * (sH + 1) - tH - 2) / 2;
            for (auto& l : ls) { gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, l, rw), tx, ly, ui::alpha(ui::TEXT, ia)); ly += sH + 1; }
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, fmtS(tr(K::ShareFrom), s.name), rw), tx, ly + 2, ui::alpha(pink, ia));
        }
        // ----- dicas, avisos e a escolha da reação ou do duelo -----
        if (!frReactOpen) {
            std::vector<Hint> hs;
            if (!ready) hs.push_back({"X", XX, tr(K::ProgRefresh)});
            else if (frFocus == 2) hs.push_back({"A", XA, tr(K::ShareWatch)});
            else {
                hs.push_back({"A", XA, tr(frKey == FK_INVITE ? K::ProgInvite : frKey == FK_TOGGLE ? K::FrToggle : frFocus == 0 ? K::FrPick : rq ? (frCard ? K::FrDecline : K::FrAccept) : frCard == 0 ? K::DuelStart : frCard == 1 ? K::ReactDo : K::FrSeeProfile)});
                if (rq) hs.push_back({"X", XX, tr(K::FrDecline)}); else if (f) hs.push_back({"X", XX, tr(frRemoveArm && now - frRemArmAt < 5000 ? K::FrRemoveX : K::FrRemove)});
            }
            hs.push_back({"Y", XY, tr(K::TdView)}); hs.push_back({"B", XB, tr(K::Close)});
            drawHints(g, x0, cw, hs, a);
        }
        if (frCelebKind == 1 || frCelebKind == 3) burstAt(g, selX, selY, frCelebAt, pink, gold, a, true);
        if (frFlyAt) {  // a reação voa até a foto do amigo e estoura ali
            const float e = fx ? float(now - frFlyAt) / FR_FLY_MS : 1;
            if (e < 1) { const float k = e * e * (3 - 2 * e), sx = x0 + cw / 2, sy = arY + arH / 2, x = sx + (selX - sx) * k, y = sy + (selY - sy) * k - std::sin(e * 3.1416f) * 60; reactIcon(g, frReactIcon, x, y, 26 * (1 + 0.6f * std::sin(e * 3.1416f)) * (1 - 0.4f * e), white, a, t); }
            else { frFlyAt = 0; frCelebAt = now; frCelebKind = 1; }
        }
        if (frMsg != K::None && (frBusy || now - frMsgAt < 2600)) {
            const bool good = frMsg == K::DuelSent || frMsg == K::FrNowFriends || frMsg == K::FrSent || frMsg == K::FrDeclined || frMsg == K::FrRemoved || frMsg == K::ReactSent || frMsg == K::FrReqOff || frMsg == K::FrReqOn; const float k = fx ? easeOut(float(now - frMsgAt) / 260.f) : 1;
            const char* m = tr(frMsg); const float w = std::min(cw - 40, gfx::textWidth(g, ui::F_SMALL, m) + 48), h = sH + 20, y = bot - h - 6 + (1 - k) * 20;
            gfx::shadow(g, mid - w / 2, y + 6, w, h, 16, 20, 0.6f * a); gfx::rect(g, mid - w / 2, y, w, h, ui::alpha(rgb(0x34353e), a), h / 2); gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, m, w - 30), mid, y + 10, ui::alpha(frMsg == K::FrSending ? ui::MUTED : good ? green : rgb(0xff7da9), a), 1);
        }
        if (frReactOpen && f) {
            const float e = fx ? easeOut(float(now - frReactAt) / 240.f) : 1, oa = a * e; const int c = frPickDuel ? 2 : 4; gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0x08080a), 0.88f * oa), 0);
            const float R = std::min(58.f, cw / 11), cell = frPickDuel ? std::min(300.f, cw * 0.4f) : 2 * R + 28, cy = ui::H * 0.5f + (1 - e) * 24;
            fitText(g, ui::F_H2, ui::F_BODY, fmtS(tr(frPickDuel ? K::ProfDuelTo : K::ReactTo), f->name), mid, cy - R - 40 - hH, cw, ui::alpha(ui::TEXT, oa), 1);
            for (int i = 0; i < c; ++i) {
                const float pop = fx ? easeOut((float(now - frReactAt) - i * 50) / 260.f) : 1, cx = mid + (i - (c - 1) / 2.f) * cell; const bool on = i == frReact; const float r = R * (on ? 1.12f : 0.94f) * (0.6f + 0.4f * pop);
                if (on) { circle(g, cx, cy, r + 12, ui::alpha(ui::A1, 0.35f * oa), 12); circle(g, cx, cy, r + 4, ui::alpha(white, oa)); }
                circle(g, cx, cy, r, ui::alpha(on ? rgb(0x3a3b45) : ui::SURFACE2, oa)); const float hop = on && pfx ? std::fabs(float(std::sin(t * 4))) * 6 : 0;
                reactIcon(g, frPickDuel ? (i ? 0 : 2) : i, cx, cy - hop, r * 0.52f, white, oa, t);
                static const K rn[4] = {K::ReactFireN, K::ReactHeartN, K::ReactStarN, K::ReactGG}; const char* l = tr(frPickDuel ? (i ? K::DuelStreak : K::DuelXp) : rn[i]);
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, l, cell - 6), cx, cy + R * 1.12f + 18, ui::alpha(on ? ui::TEXT : ui::MUTED, oa), 1);
                if (frPickDuel && on) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, tr(i ? K::DuelStreakRule : K::DuelXpRule), cw - 20), mid, cy + R * 1.12f + 26 + sH, ui::alpha(ui::MUTED, oa), 1);
            }
            drawHints(g, x0, cw, {{"A", XA, tr(frPickDuel ? K::DuelStart : K::ReactSend)}, {"B", XB, tr(K::Back)}}, oa);
        }
    }
    // ----- Recomendar a um amigo (janela por cima do player) -----
    void openShare(const string& id, const string& title) {
        shareOpen = true; shareVideo = id; shareTitle = title; shareSel = 0; shareScroll = 0; shareAt = SDL_GetTicks(); shareSent.clear(); frMsg = K::None;
        loadFriends(true);
    }
    bool shareInput(Input& in) {
        if (!shareOpen) return false;
        pullFriends(); pollFriend();
        const int n = (int)fr.list.size(); shareSel = std::clamp(shareSel, 0, std::max(0, n - 1));
        if (in.hit(Input::UP)) { if (shareSel > 0) { --shareSel; play(uisound::MOVE); } else play(uisound::BUMP); }
        if (in.hit(Input::DOWN)) { if (shareSel + 1 < n) { ++shareSel; play(uisound::MOVE); } else play(uisound::BUMP); }
        if (in.hit(Input::A) && n) {
            const int id = fr.list[(size_t)shareSel].id;
            if (std::find(shareSent.begin(), shareSent.end(), id) != shareSent.end()) play(uisound::BUMP);
            else friendAct("share", id, "&v=" + rank::urlEncode(shareVideo) + "&title=" + rank::urlEncode(shareTitle));
        }
        if (in.hit(Input::B)) { shareOpen = false; play(uisound::BACK); }
        for (int b = 0; b < Input::N; ++b) in.fired[b] = false;
        return true;
    }
    void drawShare(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!shareOpen) return;
        pullFriends(); pollFriend();
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float k = ui::fxOff() ? 1 : easeOut(float(now - shareAt) / 260.f);
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH;
        const Color green = rgb(0x34c759), pink = rgb(0xff4d8d);
        const int n = (int)fr.list.size(); shareSel = std::clamp(shareSel, 0, std::max(0, n - 1));
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.6f * k}, 0);
        const float W = std::min(620.f, ui::W - 60), rowH = std::max(60.f, bH + 26), headH = 24 + hH + sH + 22, footH = sH + 70;
        const int vis = std::clamp(int((ui::H - 60 - headH - footH) / rowH), 1, 5), rows = std::clamp(n, 2, vis);
        const float PH = headH + rows * rowH + footH, L = (ui::W - W) / 2, T = (ui::H - PH) / 2 + (1 - k) * 30;
        gfx::shadow(g, L, T + 12, W, PH, 28, 40, 0.7f * k);
        gfx::rect(g, L, T, W, PH, ui::alpha(ui::SURFACE, k), 26);
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(K::ShareTitle), W - 56), L + 28, T + 20, ui::alpha(ui::TEXT, k));
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, shareTitle, W - 56), L + 28, T + 24 + hH, ui::alpha(ui::MUTED, k));
        const float top = T + headH;
        if (!n) {
            const bool loading = fr.state == rank::LOADING || fr.state == rank::IDLE, off = fr.state == rank::OFFLINE || fr.state == rank::NO_SERVER;
            float y = top + 10;
            for (auto& l : gfx::wrap(g, ui::F_BODY, tr(loading ? K::FrLoading : off ? K::FrOffline : K::ShareNoFriends), W - 56, 3)) { gfx::text(g, ui::F_BODY, l, L + W / 2, y, ui::alpha(ui::MUTED, k), 1); y += bH + 4; }
        }
        const int first = std::clamp(shareSel - rows / 2, 0, std::max(0, n - rows));
        for (int i = first; i < std::min(n, first + rows); ++i) {
            const auto& f = fr.list[(size_t)i]; const bool on = i == shareSel;
            const float e = ui::fxOff() ? 1 : easeOut((float(now - shareAt) - 80 - (i - first) * 50) / 300.f), a = k * e, y = top + (i - first) * rowH, x = L + 18 - (1 - e) * 30, w = W - 36;
            if (on) { gfx::rect(g, x - 2, y + 1, w + 4, rowH - 2, ui::alpha(ui::A1, a), 16); gfx::rect(g, x, y + 3, w, rowH - 6, ui::alpha(ui::SURFACE2, a), 14); }
            const float r = 20, cx = x + 16 + r, cy = y + rowH / 2; const auto& rk = prog::rankInfo(prog::rankOf(std::max(1, f.level)));
            avatar(g, cx, cy, r, std::max(1, f.level), f.frame, false, t, a, [&] {
                gfx::vgrad(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(rk.c2), a), ui::alpha(rgb(rk.c1), a), r);
                gfx::text(g, ui::F_SMALL, std::to_string(std::max(1, f.level)), cx, cy - sH / 2, ui::alpha(ui::TEXT, a), 1);
            });
            const bool sent = std::find(shareSent.begin(), shareSent.end(), f.id) != shareSent.end();
            if (sent) check(g, x + w - 32, cy, 14, ui::alpha(green, a));
            else if (on) reactIcon(g, -1, x + w - 30 + (ui::reduced() ? 0 : 2 * float(std::sin(t * 5))), cy, 10, ui::A1, a, t);
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, f.name, w - 2 * r - 100), cx + r + 14, cy - bH / 2, ui::alpha(ui::TEXT, a));
        }
        if (frMsg != K::None && (frBusy || now - frMsgAt < 2600)) {
            const bool ok = frMsg == K::ShareSent;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(frMsg), W - 56), L + W / 2, T + PH - 24 - 16 - sH - 8, ui::alpha(ok ? green : frBusy ? ui::MUTED : pink, k), 1);
        }
        float hx = L + 28; const float hy = T + PH - 24 - 14;
        if (n) hx = hintRow(g, hx, hy, "A", XA, tr(K::ReactSend), k);
        hintRow(g, hx, hy, "B", XB, tr(K::Close), k);
    }
    float hintRow(gfx::Gfx& g, float x, float y, const char* glyph, Color c, const char* label, float a) {
        const float gw = buttonGlyph(g, x, y, glyph, ui::alpha(c, a));
        gfx::text(g, ui::F_SMALL, label, x + gw + 8, y + (24 - g.fonts[ui::F_SMALL].lineH) / 2, ui::alpha(ui::MUTED, a));
        return x + gw + 8 + gfx::textWidth(g, ui::F_SMALL, label) + 26;
    }
    // Quanto falta para salvar no servidor (a cada 10 min, só quando a EXP muda).
    void drawSaveStatus(gfx::Gfx& g, i18n::Lang lang, double t, float right, float cy, float a) {
        if (!p || !p->active || !p->welcomed || !net) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        string label; Color c = ui::MUTED; float frac = 1;
        if (p->linked && now - syncCheckAt > 1000) { syncCheckAt = now; syncClean = p->text(true) == p->baseText; }
        const bool saved = net->accepted() == p->xp && (!p->linked || syncClean);
        if (syncedAt && now - syncedAt < 6000) { label = tr(K::ProgSynced); c = rgb(0x38bdf8); }
        else if (saved) { label = tr(K::ProgSaved); c = rgb(0x4ade80); }
        else if (submitted == p->xp && submitAt && now - submitAt < 15000) label = tr(K::ProgSaving);
        else {
            uint64_t due = submitAt ? submitAt + 600000 : 30000;
            if (submitSoonAt) due = std::min(due, submitSoonAt);
            if (now >= due) label = tr(K::ProgSaving);
            else {
                const int sec = int((due - now + 999) / 1000);
                char b[16]; std::snprintf(b, sizeof b, "%d:%02d", sec / 60, sec % 60);
                char m[96]; std::snprintf(m, sizeof m, tr(K::ProgSaveIn), b); label = m;
                frac = submitAt ? clamp01(float(now - submitAt) / 600000.f) : 0;
            }
        }
        const float sH = g.fonts[ui::F_SMALL].lineH, w = gfx::textWidth(g, ui::F_SMALL, label);
        gfx::text(g, ui::F_SMALL, label, right, cy - sH / 2, ui::alpha(c, a), 2);
        const float rx = right - w - 16;
        ring(g, rx, cy, 9, frac, ui::alpha(c, a), ui::alpha(ui::SURFACE2, a), 3);
        if (saved || (syncedAt && now - syncedAt < 6000)) check(g, rx, cy, 7, ui::alpha(c, a));
        (void)t;
    }

    // Ícone de um objeto (tile da aba Objetos e "Próximo desbloqueio"), centrado em (icx, icy), ~36 px.
    void itemIcon(gfx::Gfx& g, int cat, int idx, float icx, float icy, bool unlocked, double t, float a) {
        const float dim = unlocked ? a : 0.35f * a;
        if (cat == prog::CAT_ACCENT) {
            const auto& ac = prog::accentInfo(idx);
            if (idx == prog::ACCENT_RAINBOW) gfx::hgrad(g, icx - 18, icy - 18, 36, 36, hue(float(t) * 0.1f, dim), hue(float(t) * 0.1f + 0.35f, dim), 18);
            else gfx::hgrad(g, icx - 18, icy - 18, 36, 36, ui::alpha(rgb(ac.c1), dim), ui::alpha(rgb(ac.c2), dim), 18);
        } else if (cat == prog::CAT_FRAME) {
            frameRing(g, idx, icx, icy, 12, unlocked ? t : 0, dim);
            circle(g, icx, icy, 12, ui::alpha(ui::BG, a));
            circle(g, icx, icy, 8, ui::alpha(ui::A1, dim));
        } else if (cat == prog::CAT_TITLE) {
            const auto& ti = prog::titleInfo(idx);
            gfx::rect(g, icx - 20, icy - 11, 40, 22, ui::alpha(rgb(ti.color), 0.25f * dim), 11);
            gfx::text(g, ui::F_TINY, "Aa", icx, icy - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(rgb(ti.color), dim), 1);
        } else if (cat == prog::CAT_SAVER) {
            // mini TV com o degradê do estilo e uma hora pequena
            const auto& si = prog::saverInfo(idx);
            gfx::rect(g, icx - 21, icy - 14, 42, 28, ui::alpha(rgb(0x3a3a42), a), 6);
            gfx::vgrad(g, icx - 19, icy - 12, 38, 24, ui::alpha(rgb(si.c1), dim), ui::alpha(rgb(si.c2), 0.55f * dim), 4);
            gfx::rect(g, icx - 9, icy - 3, 18, 3, ui::alpha(rgb(0xffffff), 0.9f * dim), 1.5f);
            gfx::rect(g, icx - 6, icy + 3, 12, 2, ui::alpha(rgb(0xffffff), 0.6f * dim), 1);
            gfx::rect(g, icx - 6, icy + 15, 12, 3, ui::alpha(rgb(0x3a3a42), a), 1.5f);
        } else if (cat == prog::CAT_BAR) {
            gfx::rect(g, icx - 20, icy - 3, 40, 6, ui::alpha(ui::SURFACE2, a), 3);
            barSkinFill(g, idx, icx - 20, icy - 3, 26, 6, 3, unlocked ? t : 0, dim);
            circle(g, icx + 6, icy, 5, ui::alpha(rgb(0xffffff), dim));
        } else {
            const auto& ei = prog::effectInfo(idx); const prog::Fx fx = ei.fx;
            const Color c = ui::alpha(unlocked ? (ei.c1 ? rgb(ei.c2) : ui::A2) : ui::FAINT, a);
            circle(g, icx, icy, 18, ui::alpha(ui::BG, a));
            switch (fx) {
            case prog::FX_NONE: gfx::rect(g, icx - 10, icy - 1.5f, 20, 3, c, 1.5f); break;
            case prog::FX_BUBBLES: circle(g, icx - 4, icy + 3, 7, ui::alpha(c, 0.5f)); circle(g, icx + 6, icy - 6, 4, ui::alpha(c, 0.7f)); break;
            case prog::FX_STARS: star(g, icx - 4, icy + 2, 9, c); star(g, icx + 8, icy - 7, 5, c); break;
            case prog::FX_FIREFLIES: circle(g, icx, icy, 9, ui::alpha(rgb(0xfde047), unlocked ? 0.35f * a : 0.1f * a), 8); circle(g, icx, icy, 3, ui::alpha(unlocked ? rgb(0xfef9c3) : ui::FAINT, a)); break;
            case prog::FX_SNOW: circle(g, icx - 6, icy - 4, 3.5f, c); circle(g, icx + 5, icy + 1, 4.5f, c); circle(g, icx - 1, icy + 8, 2.5f, c); break;
            case prog::FX_PETALS: gfx::rect(g, icx - 10, icy - 6, 14, 8, c, 4); gfx::rect(g, icx, icy + 2, 11, 7, ui::alpha(c, 0.7f), 3.5f); break;
            case prog::FX_CONFETTI: gfx::rect(g, icx - 10, icy - 8, 6, 4, c, 1); gfx::rect(g, icx + 2, icy - 2, 7, 4, ui::alpha(unlocked ? rgb(0x4ade80) : ui::FAINT, a), 1); gfx::rect(g, icx - 5, icy + 5, 5, 4, ui::alpha(unlocked ? rgb(0x60a5fa) : ui::FAINT, a), 1); break;
            case prog::FX_HEARTS: heart(g, icx, icy - 2, 8, c); break;
            case prog::FX_AURORA: gfx::hgrad(g, icx - 14, icy - 6, 28, 12, ui::alpha(ui::A1, dim), ui::alpha(rgb(0x22d3ee), dim), 6); break;
            case prog::FX_NOTES: note(g, icx - 3, icy + 6, 11, c); break;
            case prog::FX_LEAVES: gfx::rect(g, icx - 11, icy - 7, 14, 8, ui::alpha(unlocked ? rgb(0xd97706) : ui::FAINT, a), 4); gfx::rect(g, icx - 1, icy + 1, 12, 7, ui::alpha(unlocked ? rgb(0xef4444) : ui::FAINT, a), 3.5f); break;
            case prog::FX_RAIN: for (int k = 0; k < 3; ++k) gfx::rect(g, icx - 8 + k * 7, icy - 9 + (k % 2) * 5, 2, 11, ui::alpha(unlocked ? rgb(0xbfdbfe) : ui::FAINT, a), 1); break;
            case prog::FX_PIXELS: gfx::rect(g, icx - 9, icy - 2, 6, 6, c, 0); gfx::rect(g, icx + 1, icy - 9, 5, 5, ui::alpha(ui::A1, dim), 0); gfx::rect(g, icx + 3, icy + 4, 4, 4, c, 0); break;
            case prog::FX_LIGHTNING: bolt(g, icx, icy, 11, ui::alpha(unlocked ? rgb(0xfde047) : ui::FAINT, a)); break;
            case prog::FX_FIREWORKS: for (int k = 0; k < 8; ++k) circle(g, icx + std::cos(k * 0.785f) * 9, icy + std::sin(k * 0.785f) * 9, 2.2f, k % 2 ? c : ui::alpha(unlocked ? rgb(0xfde047) : ui::FAINT, a)); break;
            default: break;
            }
        }
    }
};
}  // namespace progui
