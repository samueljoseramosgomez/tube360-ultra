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

// ---------- Tela ----------
struct ProgressUI {
    prog::Progress* p = nullptr;
    rank::Client* net = nullptr;
    uisound::Player* sound = nullptr;
    string version;
    bool open = false;
    int tab = 0, sel = 0;
    uint64_t openAt = 0, tabAt = 0;
    float tabX = -1, tabW = 0, scrollY = 0;
    bool accentDirty = false;  // main aplica a cor em ui::A1/A2
    // Boas-vindas
    bool welcomeOpen = false, welcomePending = false;
    uint64_t welcomeAt = 0;
    // Avisos
    struct Toast { int xp = 0; prog::Reason why = prog::R_DAILY; int level = 0, oldLevel = 0; int season = 0; int item = -1; uint64_t at = 0;
                   int extra = 0; string who;  // avisos (R_NOTE): número e nome
                   bool notice() const { return why == prog::R_SHIELD || why == prog::R_LOST || why == prog::R_NOTE || (why == prog::R_PASS && xp == 0); }
                   bool special() const { return why == prog::R_MUSIC || why == prog::R_FIRST || why == prog::R_MISSION || why == prog::R_ACHIEVE || why == prog::R_UPDATE || why == prog::R_PASS || why == prog::R_DAYVIDEO || why == prog::R_GUEST || why == prog::R_WELCOME || why == prog::R_HEARTS || notice(); } };
    enum NoteKind { N_LEAGUE_UP = 1, N_LEAGUE_DOWN, N_PASSED, N_NEAR, N_CHEST };
    void noteUI(int kind, int extra = 0, const string& who = string()) { Toast t; t.why = prog::R_NOTE; t.item = kind; t.extra = extra; t.who = who; queue.push_back(t); }
    // Cofre diário (janela por cima de tudo): 0 fechado esperando A, 1 abrindo, 2 mostrando o prêmio.
    bool chestOpen = false, chestAsked = false, nearDone = false, leagueOn = false;
    int chestPhase = 0, chestHits = 0; uint64_t chestAt = 0, chestHitAt = 0, leagueReadAt = 0; prog::ChestResult chestRes;
    static constexpr int CHEST_HITS = 3;  // golpes com A para abrir
    std::vector<Toast> queue;
    Toast cur; bool showing = false;
    int greetSeason = 0;
    // Guia
    int lastStep = -1; uint64_t stepAt = 0;
    uint64_t submitAt = 0, submitSoonAt = 0; int submitted = -1;
    bool loginRequested = false;
    const prog::Guest* guest = nullptr;  // EXP de convidado (sem sessão)
    int welcomeGuest = 0;                // EXP de convidado que esta conta recebeu ao entrar (mostra nas boas-vindas)
    int guestToastXp = 0; uint64_t guestToastAt = 0;
    int guestXp() const { return guest && !guest->claimed ? guest->xp : 0; }
    // Ganhou EXP sem sessão: aviso "+N EXP sin guardar" no máximo a cada 10 minutos.
    void guestGain(int n) {
        const uint64_t now = SDL_GetTicks();
        if (n <= 0 || (guestToastAt && now - guestToastAt < 600000)) return;
        guestToastXp = n; guestToastAt = std::max<uint64_t>(1, now);
    }
    void drawGuestToast(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!guestToastAt) return;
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
        codeLen = 0; keySel = 0; codeErrAt = codeOkAt = 0; referLast = rank::IDLE;
        profOpen = false; shownRows.clear(); boardSel = 0;
        linkFocus = 0; linkLast = joinLast = rank::IDLE; linkCode.clear(); linkUntil = linkErrAt = joinOkAt = syncedAt = syncCheckAt = 0; syncClean = true;
        open = welcomeOpen = welcomePending = showing = lvPending = false; group = 0; for (int& v : gsub) v = 0; itemCat = 0;
        chestOpen = chestAsked = nearDone = leagueOn = false; chestPhase = 0;
        queue.clear(); greetSeason = 0; lastStep = -1;
        submitAt = submitSoonAt = 0; submitted = -1; chipXp = -1; chipTarget = -1; floatAmount = 0; lvAt = 0; weekAskAt = 0; weekPos = 0;
    }
    bool chipVisible() const { return SDL_GetTicks() - chipDrawnAt < 250; }

    void play(uisound::Kind k, float pitch = 1) { if (sound) sound->play(k, pitch); }
    // Vistas (tab): 0 Perfil, 1 Liga/Semana, 2 Top global, 3 Objetos (uma categoria), 4 Convidar, 5 Conquistas, 6 Recompensas, 7 Hoje.
    static constexpr int TAB_INVITE = 4, TAB_ACH = 5, TAB_REWARDS = 6, TAB_TODAY = 7, TAB_LINK = 8, TAB_AVATARS = 9;
    // 4 abas (LB/RB); cada uma com suas vistas (Y, LT/RT): Hoje {Resumo, Recompensas, Perfil}, Competir {Liga, Global},
    // Coleção {6 categorias, Conquistas}, Amigos {Convidar}.
    static constexpr int GROUPS = 4;
    int group = 0, gsub[GROUPS] = {}, itemCat = 0;
    static int subCount(int gr) { static const int n[GROUPS] = {3, 2, prog::CAT_COUNT + 2, 2}; return n[gr]; }
    static int viewOf(int gr, int s) {
        if (gr == 0) { static const int v[3] = {TAB_TODAY, TAB_REWARDS, 0}; return v[s]; }
        if (gr == 1) return s ? 2 : 1;
        if (gr == 2) return s < prog::CAT_COUNT ? 3 : s == prog::CAT_COUNT ? TAB_AVATARS : TAB_ACH;
        return s ? TAB_LINK : TAB_INVITE;
    }
    static int flatCount() { int n = 0; for (int i = 0; i < GROUPS; ++i) n += subCount(i); return n; }
    int flatPos() const { int n = 0; for (int i = 0; i < group; ++i) n += subCount(i); return n + gsub[group]; }
    void setView(int gr, int s, bool sound = true) {
        gr = (gr % GROUPS + GROUPS) % GROUPS; s = std::clamp(s, 0, subCount(gr) - 1);
        const int v = viewOf(gr, s);
        const bool same = gr == group && s == gsub[gr] && v == tab;
        group = gr; gsub[gr] = s;
        if (same) return;
        tab = v; tabAt = SDL_GetTicks(); scrollY = 0;
        if (sound) play(uisound::MOVE);
        if (net) { if (tab == 1 || tab == TAB_TODAY) { net->request(rank::WEEK); net->request(rank::LEAGUE); } if (tab == 2) net->request(rank::GLOBAL); }
        if (tab == 3) { itemCat = s; sel = s * 100 + std::max(0, p ? p->equippedC(s) : 0); }
        if (tab == TAB_AVATARS) avSel = std::max(0, avatarTier(p ? p->level() : 1) - 1);
        if (tab == TAB_INVITE || tab == TAB_LINK) { sync(true); codeLen = 0; codeErrAt = 0; linkFocus = 0; }
    }
    void setFlat(int f) {
        const int n = flatCount(); f = (f % n + n) % n;
        for (int gr = 0; gr < GROUPS; ++gr) { if (f < subCount(gr)) { setView(gr, f); return; } f -= subCount(gr); }
    }
    static constexpr int ACH_COLS = 9;
    int achSel = 0;
    static constexpr int AV_COLS = 5;
    int avSel = 0;  // marco animado escolhido na vista "Foto de perfil" (0 = nível 5)
    // Foto da conta do YouTube (main.cpp): há foto? e desenhá-la num círculo.
    std::function<bool()> hasPhoto;
    std::function<void(gfx::Gfx&, float, float, float, float)> drawPhoto;

    void show() {
        open = true; group = 0; gsub[0] = 0; tab = TAB_TODAY; sel = p ? p->accent : 0; openAt = tabAt = SDL_GetTicks(); scrollY = 0;
        if (net) net->request(rank::LEAGUE);
        if (p) { p->step(prog::STEP_OPEN_PROGRESS); p->markSeen(); }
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

    // ----- Itens (aba Objetos): layout comum ao desenho e à navegação -----
    struct Tile { float x, y, w, h; int id; };  // id = categoria * 100 + índice
    static constexpr int SEASONAL_ID = 999;
    float sectionH(gfx::Gfx& g) const { return g.fonts[ui::F_BODY].lineH + 12; }
    float tileH(gfx::Gfx& g) const { return std::max(70.f, g.fonts[ui::F_SMALL].lineH + g.fonts[ui::F_TINY].lineH + 26); }
    std::vector<Tile> tiles(gfx::Gfx& g, float x0, float y0, float w, float* secY = nullptr) const {
        std::vector<Tile> out;
        const int cols = w < 900 ? 4 : 6; const float gap = 12, tw = (w - gap * (cols - 1)) / cols, th = tileH(g);
        float y = y0;
        for (int c = 0; c < prog::CAT_COUNT; ++c) {
            if (c != itemCat) continue;
            if (secY) secY[c] = y;
            y += sectionH(g);
            const int n = prog::catCount(c);
            for (int i = 0; i < n; ++i) out.push_back({x0 + (i % cols) * (tw + gap), y + (i / cols) * (th + gap), tw, th, c * 100 + i});
            y += ((n + cols - 1) / cols) * (th + gap) + 14;
        }
        if (itemCat == prog::CAT_EFFECT) out.push_back({x0, y, std::min(w, 560.f), std::max(56.f, g.fonts[ui::F_BODY].lineH + 22), SEASONAL_ID});
        return out;
    }
    gfx::Gfx* lastG = nullptr;  // para a navegação usar o mesmo layout do último desenho
    float contentX() const { return ui::X0; }
    float contentW() const { return ui::W - ui::X0 - 48; }
    float contentTop(gfx::Gfx& g) const { return 104 + std::max(40.f, g.fonts[ui::F_SMALL].lineH + 16) + 20; }

    // Vizinho mais próximo na direção (dx, dy) entre os retângulos da aba Objetos.
    void moveSel(int dx, int dy) {
        if (!lastG) return;
        auto list = tiles(*lastG, contentX(), 0, contentW());
        const Tile* from = nullptr; for (auto& t : list) if (t.id == sel) from = &t;
        if (!from) { sel = 0; return; }
        float fx = from->x + from->w / 2, fy = from->y + from->h / 2; int best = -1; float bestD = 1e9f;
        for (auto& t : list) {
            if (t.id == sel) continue;
            float tx = t.x + t.w / 2, ty = t.y + t.h / 2, ddx = tx - fx, ddy = ty - fy;
            if (dx && (ddx * dx <= 4 || std::abs(ddy) > from->h * 0.5f)) continue;
            if (dy && ddy * dy <= 4) continue;
            float d = dx ? std::abs(ddx) : std::abs(ddy) * 3 + std::abs(ddx);
            if (d < bestD) { bestD = d; best = t.id; }
        }
        if (best >= 0) { sel = best; play(uisound::MOVE); } else play(uisound::BUMP);
    }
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
        if (in.hit(Input::B)) { close(); in.clear(); return 2; }
        if (tab == 3) {
            if (in.hit(Input::UP)) moveSel(0, -1);
            if (in.hit(Input::DOWN)) moveSel(0, 1);
            if (in.fired[Input::LEFT]) {
                in.hit(Input::LEFT);
                int before = sel; moveSel(-1, 0);
                if (before == sel) { in.clear(); return 2; }
            }
            if (in.hit(Input::RIGHT)) moveSel(1, 0);
            if (in.hit(Input::A)) {
                if (sel == SEASONAL_ID) { p->seasonal = !p->seasonal; p->dirty = true; play(p->seasonal ? uisound::ON : uisound::OFF); }
                else {
                    const int c = sel / 100, i = sel % 100;
                    if (p->unlocked(c, i)) {
                        p->equipped(c) = i; p->dirty = true; play(uisound::SELECT);
                        if (c == prog::CAT_ACCENT) accentDirty = true;
                        if (c == prog::CAT_FRAME || c == prog::CAT_TITLE) syncSoon();
                        p->check();
                    } else play(uisound::BUMP);
                }
            }
        } else if (tab == TAB_INVITE) {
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
        } else if (tab == TAB_AVATARS) {
            const int col = avSel % AV_COLS;
            auto go = [&](int to) { if (to >= 0 && to < AVATAR_TIERS) { avSel = to; play(uisound::MOVE); } else play(uisound::BUMP); };
            if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (col > 0) go(avSel - 1); else prevTab(); }
            if (in.hit(Input::RIGHT)) { if (col < AV_COLS - 1 && avSel + 1 < AVATAR_TIERS) go(avSel + 1); else nextTab(); }
            if (in.hit(Input::UP)) go(avSel - AV_COLS);
            if (in.hit(Input::DOWN)) go(avSel + AV_COLS);
        } else if (tab == TAB_ACH) {
            const int col = achSel % ACH_COLS, rows = (prog::ACH_COUNT + ACH_COLS - 1) / ACH_COLS;
            auto go = [&](int to) { if (to >= 0 && to < prog::ACH_COUNT) { achSel = to; play(uisound::MOVE); } else play(uisound::BUMP); };
            if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (col > 0) go(achSel - 1); else prevTab(); }
            if (in.hit(Input::RIGHT)) { if (col < ACH_COLS - 1 && achSel + 1 < prog::ACH_COUNT) go(achSel + 1); else nextTab(); }
            if (in.hit(Input::UP)) go(achSel - ACH_COLS);
            if (in.hit(Input::DOWN)) go(achSel / ACH_COLS + 1 < rows ? std::min(achSel + ACH_COLS, prog::ACH_COUNT - 1) : -1);
        } else {
            if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (flatPos() == 0) { in.clear(); return 2; } prevTab(); }
            if (in.hit(Input::RIGHT)) nextTab();
            (void)lang;
            if ((tab == 1 || tab == 2) && net && in.hit(Input::X)) { net->request(tab == 1 ? rank::WEEK : rank::GLOBAL, true); if (tab == 1) net->request(rank::LEAGUE, true); play(uisound::SELECT); }
            if ((tab == 1 || tab == 2) && !shownRows.empty()) {  // lista: escolher um jogador e abrir o perfil
                const int n = (int)shownRows.size();
                if (in.hit(Input::UP)) { if (boardSel > 0) { --boardSel; play(uisound::MOVE); } else play(uisound::BUMP); }
                if (in.hit(Input::DOWN)) { if (boardSel + 1 < n) { ++boardSel; play(uisound::MOVE); } else play(uisound::BUMP); }
                boardSel = std::clamp(boardSel, 0, n - 1);
                if (in.hit(Input::A)) openProfile(boardSel);
            }
            if (tab == TAB_REWARDS && in.hit(Input::A)) { if (p->chestAvailable()) showChest(); else play(uisound::BUMP); }
            if (tab == TAB_TODAY && in.hit(Input::A)) { if (p->chestAvailable()) showChest(); else setView(0, 1); }
        }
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
        if (i == 0) { if (p->chestAvailable()) showChest(); else { show(); setView(0, 1, false); } }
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
                } else { title = tr(K::ProgChestDone); line = tr(K::ProgChestBack); }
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
            const bool special = e.why == prog::R_MISSION || e.why == prog::R_ACHIEVE || e.why == prog::R_UPDATE || e.why == prog::R_PASS || e.why == prog::R_SHIELD || e.why == prog::R_LOST;
            if (!levelUp && !special && !queue.empty() && queue.back().level <= queue.back().oldLevel && !queue.back().season && !queue.back().special()) { queue.back().xp += e.xp; continue; }  // um aviso só com a soma
            Toast t; t.xp = e.xp; t.why = e.why; t.level = e.level; t.oldLevel = e.oldLevel; t.item = e.item; queue.push_back(t);
        }
        p->events.clear();
        watchLeague();
        if (canShow && !nearDone && p->active && p->welcomed && !chestOpen) {  // uma vez por sessão: falta pouco para o próximo nível
            nearDone = true;
            const int L = p->level(), need = prog::xpAt(L + 1) - prog::xpAt(L), left = prog::xpAt(L + 1) - p->xp;
            if (L < prog::MAX_LEVEL && left > 0 && left <= std::max(15, need / 5)) noteUI(N_NEAR, left);
        }
        if (greetSeason) { Toast t; t.season = greetSeason; queue.insert(queue.begin(), t); greetSeason = 0; }
        const uint64_t now = SDL_GetTicks();
        if (chipShown) {
            queue.erase(std::remove_if(queue.begin(), queue.end(), [](const Toast& q) { return !q.season && !q.special(); }), queue.end());
            if (showing && !cur.season && !cur.special()) showing = false;
        }
        if (showing && now - cur.at > holdMs(cur)) showing = false;
        if (!showing && canShow && !queue.empty()) {
            cur = queue.front(); queue.erase(queue.begin()); cur.at = now; showing = true;
            if (cur.season || cur.level > cur.oldLevel) play(uisound::UPD_READY); else play(uisound::ON, 1.2f);
        }
        if (!canShow && showing && now - cur.at > 600) showing = false;  // abriu um vídeo: o resto espera
    }
    static uint64_t holdMs(const Toast& t) { return t.season || t.level > t.oldLevel || t.notice() ? 4200 : t.special() ? 3800 : 2600; }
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
        if (!p) return 0;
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
            if (flyFromX >= 0 && !ui::reduced()) { flyAt = now; flyX0 = flyFromX; flyY0 = flyFromY; chipTweenAt = now + FLY_MS; floatAt = now + FLY_MS; }  // a barra enche quando a EXP chega
            else play(uisound::ON, 1.35f);
        }
        if (flyAt && now >= chipTweenAt && now - chipTweenAt < 40) play(uisound::ON, 1.35f);
        const float k = ui::fxOff() || !chipTweenAt ? 1.f : now < chipTweenAt ? 0.f : easeOut(float(now - chipTweenAt) / 700.f);
        chipXp = k >= 1 ? float(chipTarget) : chipFrom + (float(chipTarget) - chipFrom) * k;
        if (lvPending && k >= 1) { lvPending = false; lvAt = now; play(uisound::UPD_READY); }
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
    void drawLevelBanner(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!p || !p->active || !lvAt || !chipVisible()) return;
        const uint64_t now = SDL_GetTicks(), el = now - lvAt;
        if (el > 3400) { lvAt = el > 5000 ? 0 : lvAt; return; }
        if (!ui::reduced() && el < 1800) {  // 6.7: destello en la pantalla, "¡NIVEL N!" grande y confeti saliendo del chip
          if (el < 500) gfx::rect(g, 0, 0, ui::W, ui::H, ui::alpha(rgb(0xffe9a8), .28f * (1 - float(el) / 500.f)));
          const float ecx = chipX + chipH / 2, ecy = chipY + chipH / 2, kk = float(el) / 1800.f, tt = float(el) / 1000.f;
          const Color cc[5] = {rgb(0xffd23f), rgb(0xff3d6e), rgb(0x4ade80), rgb(0x60a5fa), rgb(0xffffff)};
          for (int i = 0; i < 46; ++i) {
            const uint32_t sd = uint32_t(lvAt) + uint32_t(i) * 7919u;
            const float ang = 3.14159f * (.08f + .84f * hash01(sd + 1)), sp = 260 + 380 * hash01(sd + 2);
            const float px = ecx + std::cos(ang) * sp * tt, py = ecy - std::sin(ang) * sp * tt * .6f + 520 * tt * tt;
            const float sz = 4 + 5 * hash01(sd + 3), spin = std::abs(std::sin(tt * (6 + 8 * hash01(sd + 4)) + i));
            gfx::rect(g, px, py, sz * 1.2f * spin + 1, sz * .6f, ui::alpha(cc[i % 5], 1 - kk), 1.5f);
          }
          if (el < 1400) {
            const string big = string(i18n::get(lang, K::ProgLevelUp)) + "  " + std::to_string(lvTo);
            const float u = easeOut(clamp01(float(el) / 380.f)), fa = std::min(u, el < 1000 ? 1.f : 1 - float(el - 1000) / 400.f);
            const float by = ui::H * .40f + (1 - u) * 40;
            gfx::text(g, ui::F_HERO, big, ui::W / 2 + 3, by + 4, ui::alpha(rgb(0x000000), .5f * fa), 1);
            gfx::text(g, ui::F_HERO, big, ui::W / 2, by, ui::alpha(rgb(0xffd23f), fa), 1);
          }
        }
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float in = ui::fxOff() ? 1 : easeOut(float(el) / 420.f), out = ui::fxOff() ? 1 : clamp01(float(3400 - el) / 300.f), a = std::min(in, out);
        const int r0 = prog::rankOf(lvFrom), r1 = prog::rankOf(lvTo);
        const string title = r1 != r0 ? string(tr(K::ProgNewRank)) + ": " + prog::rankInfo(r1).name.get(lang)
                                      : string(tr(K::ProgLevelUp)) + "  " + tr(K::ProgLevel) + " " + std::to_string(lvTo);
        string un = unlockedBetween(lvFrom, lvTo, lang);
        const string sub = un.empty() ? string(tr(K::ProgLevel)) + " " + std::to_string(lvTo) : string(tr(K::ProgUnlocked)) + ": " + un;
        const float sH = g.fonts[ui::F_SMALL].lineH, hH = g.fonts[ui::F_BODY].lineH, h = hH + sH + 30;
        const float w = std::min(460.f, std::max(gfx::textWidth(g, ui::F_BODY, title), gfx::textWidth(g, ui::F_SMALL, sub)) + h + 40);
        const float x = chipX, y = chipY + chipH + 8 - (1 - in) * 14;
        gfx::shadow(g, x, y + 10, w, h, 18, 30, 0.6f * a);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.98f * a), 18);
        gfx::hgrad(g, x, y, w, h, ui::alpha(rgb(0x3a2a06), 0.9f * a), ui::alpha(ui::SURFACE, 0), 18);
        gfx::rect(g, x + 0.5f, y + 0.5f, w - 1, 2, ui::alpha(rgb(0xffd23f), 0.6f * a), 1);
        const float cx = x + h / 2 + 4, cy = y + h / 2, r = h / 2 - 9;
        if (!ui::reduced()) circle(g, cx, cy, r + 7, ui::alpha(rgb(0xffd23f), 0.22f * a), 6);
        gfx::vgrad(g, cx - r, cy - r, 2 * r, 2 * r, ui::alpha(rgb(0xfde68a), a), ui::alpha(rgb(0xf59e0b), a), r);
        gfx::text(g, ui::F_BODY, std::to_string(lvTo), cx, cy - hH / 2, ui::alpha(ui::INK, a), 1);
        const float tx = x + h + 10;
        gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, title, w - h - 24), tx, y + 14, ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, sub, w - h - 24), tx, y + 18 + hH, ui::alpha(rgb(0xffd23f), a));
        (void)t;
    }

    void drawToast(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!showing || !p) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks(), el = now - cur.at, hold = holdMs(cur);
        const float in = ui::fxOff() ? 1 : easeOut(float(el) / 280.f), out = ui::fxOff() ? (el > hold ? 0.f : 1.f) : clamp01(float(hold - std::min(el, hold)) / 300.f);
        const float a = std::min(in, out);
        if (a <= 0.01f) return;
        const bool big = cur.season || cur.level > cur.oldLevel;
        if (big) {
            // Subiu de nível / saudação da data: faixa no alto, centralizada.
            string title, sub;
            Color c1 = ui::A1, c2 = ui::A2;
            if (cur.season) {
                const auto& s = prog::seasonInfo(cur.season);
                title = s.greeting.get(lang); sub = tr(K::ProgDoubleXp); c1 = rgb(s.c1); c2 = rgb(s.c2);
            } else {
                title = string(tr(K::ProgLevelUp)) + "  " + tr(K::ProgLevel) + " " + std::to_string(cur.level);
                const int r0 = prog::rankOf(cur.oldLevel), r1 = prog::rankOf(cur.level);
                if (r1 != r0) sub = string(tr(K::ProgNewRank)) + ": " + prog::rankInfo(r1).name.get(lang);
                if (sub.empty()) { string un = unlockedBetween(cur.oldLevel, cur.level, lang); if (!un.empty()) sub = string(tr(K::ProgUnlocked)) + ": " + un; }
                if (sub.empty()) sub = "+" + std::to_string(cur.xp) + " " + tr(K::ProgXp);
                const auto& rk = prog::rankInfo(r1); c1 = rgb(rk.c1); c2 = rgb(rk.c2);
            }
            const float tw = std::max(gfx::textWidth(g, ui::F_H2, title), gfx::textWidth(g, ui::F_SMALL, sub));
            const float w = std::min(ui::W - 80, tw + 150), h = g.fonts[ui::F_H2].lineH + g.fonts[ui::F_SMALL].lineH + 34;
            // Con el chip de nivel en la cabecera, el aviso sale debajo de él (y del cartel de nivel si está a la vista).
            const bool under = chipVisible();
            const bool banner = under && lvAt && SDL_GetTicks() - lvAt < 3400;
            const float x = under ? std::min(chipX, ui::W - 20 - w) : (ui::W - w) / 2;
            const float y = (under ? chipY + chipH + 10 + (banner ? g.fonts[ui::F_BODY].lineH + g.fonts[ui::F_SMALL].lineH + 38 : 0) : 22) - (1 - in) * 30;
            gfx::shadow(g, x, y + 8, w, h, h / 2, 30, 0.6f * a);
            gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.97f * a), h / 2);
            gfx::hgrad(g, x + h / 2, y, w - h, 3, ui::alpha(c1, a), ui::alpha(c2, a), 1.5f);
            const float cx = x + h / 2 + 6, cy = y + h / 2;
            if (cur.season) {
                const auto& s = prog::seasonInfo(cur.season);
                if (s.fx == prog::FX_BATS) pumpkin(g, cx, cy + 4, 22, a);
                else if (s.fx == prog::FX_HEARTS) heart(g, cx, cy - 4, 15, ui::alpha(c1, a));
                else if (s.fx == prog::FX_SNOW) star(g, cx, cy, 22, ui::alpha(rgb(0xffffff), a));
                else if (s.fx == prog::FX_BALLOONS) balloon(g, cx, cy - 6, 15, ui::alpha(c1, a));
                else star(g, cx, cy, 22, ui::alpha(c1, a));
            } else emblem(g, cx, cy, h / 2 - 10, cur.level, t, a, false);
            const float tx = x + h + 8;
            gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, title, w - h - 30), tx, y + 14, ui::alpha(ui::TEXT, a));
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, sub, w - h - 30), tx, y + 18 + g.fonts[ui::F_H2].lineH, ui::alpha(c2, a));
            return;
        }
        if (cur.notice()) { drawNotice(g, lang, t, a, in); return; }
        const string amount = "+" + std::to_string(cur.xp) + " " + tr(K::ProgXp);
        string why = tr(reasonKey(cur.why));
        if (cur.why == prog::R_MUSIC && cur.item >= 10) {  // 7.1: juegos y combo de la Música
            static const K mk[7] = {K::MusicXpCombo, K::MusicDiscover, K::MusicQuiz, K::MusicRadio, K::MusicAlbum, K::MusicWeekly, K::MusicWeekly};  // 15 reto, 16 cofre
            why = tr(mk[std::min(cur.item - 10, 6)]);
        }
        if (cur.why == prog::R_PASS) why = fmtN(tr(K::ProgPassReward), cur.item);
        if (cur.why == prog::R_MISSION && cur.item == 3) why = tr(K::ProgWhyMissionAll);
        else if (cur.why == prog::R_ACHIEVE && cur.item >= 0) why = why + ": " + prog::achInfo(cur.item).name.get(lang);
        const float h = std::max(56.f, g.fonts[ui::F_BODY].lineH + 26);
        const float w = gfx::textWidth(g, ui::F_BODY, amount) + gfx::textWidth(g, ui::F_SMALL, why) + h + 48;
        const float x = ui::W - w - 28 + (1 - in) * 60, y = 22;
        gfx::shadow(g, x, y + 6, w, h, h / 2, 24, 0.5f * a);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.97f * a), h / 2);
        const float cx = x + h / 2, cy = y + h / 2;
        if (cur.why == prog::R_ACHIEVE && cur.item >= 0) circle(g, cx, cy, h / 2 - 8, ui::alpha(rgb(prog::achInfo(cur.item).color), a));
        else if (cur.why == prog::R_MISSION) circle(g, cx, cy, h / 2 - 8, ui::alpha(rgb(0x34d399), a));
        else circle(g, cx, cy, h / 2 - 8, ui::alpha(rgb(0xffd23f), a));
        if (cur.why == prog::R_MISSION) check(g, cx, cy, h / 2 - 16, ui::alpha(rgb(0xffffff), a));
        else if (cur.why == prog::R_ACHIEVE && cur.item >= 0) achIcon(g, cur.item, cx, cy, (h / 2 - 8) * 0.5f, ui::alpha(rgb(0xffffff), a), ui::alpha(rgb(prog::achInfo(cur.item).color), a), 0);
        else star(g, cx, cy, h / 2 - 15, ui::alpha(rgb(0xffffff), a));
        float tx = x + h + 4;
        tx += gfx::text(g, ui::F_BODY, amount, tx, cy - g.fonts[ui::F_BODY].lineH / 2, ui::alpha(rgb(0xffd23f), a)) + 12;
        gfx::text(g, ui::F_SMALL, why, tx, cy - g.fonts[ui::F_SMALL].lineH / 2, ui::alpha(ui::MUTED, a));
    }

    static string fmtS(const char* f, const string& v) { char b[200]; std::snprintf(b, sizeof(b), f, v.c_str()); return b; }
    // Aviso com título e subtítulo (protetor, racha perdida, liga, prêmio do passe, falta pouco para o nível).
    void drawNotice(gfx::Gfx& g, i18n::Lang lang, double t, float a, float in) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        string head, sub; Color c = rgb(0xffd23f); int icon = 0;  // 0 estrela, 1 escudo, 2 chama, 3 liga, 4 baú, 5 moldura
        switch (cur.why) {
        case prog::R_SHIELD:
            icon = 1; c = rgb(0x38bdf8);
            head = tr(cur.item > 0 ? K::ProgNoteShieldUsed : K::ProgNoteShieldGot);
            sub = string(tr(K::ProgShields)) + ": " + std::to_string(p->shields) + " / " + std::to_string(prog::MAX_SHIELDS);
            break;
        case prog::R_LOST: icon = 2; c = rgb(0xff7a00); head = fmtN(tr(K::ProgNoteLost), cur.item); sub = tr(K::ProgNoteLostSub); break;
        case prog::R_PASS: {
            const int rw = prog::passReward(cur.item);
            head = fmtN(tr(K::ProgPassReward), cur.item); c = rgb(0xc084fc);
            if (rw == prog::PR_FRAME) { icon = 5; sub = string(tr(K::ProgUnlocked)) + ": " + prog::frameInfo(prog::monthFrame(p->date.m)).name.get(lang); }
            else if (rw == prog::PR_SHIELD) { icon = 1; sub = tr(K::ProgNoteShieldGot); }
            else { icon = 4; sub = fmtN(tr(K::ProgChestExtra), p->chestKeys); }
            break;
        }
        default:
            switch (cur.item) {
            case N_LEAGUE_UP: case N_LEAGUE_DOWN: {
                const auto& lg = prog::leagueInfo(cur.extra);
                icon = 3; c = rgb(lg.c2);
                head = fmtS(tr(cur.item == N_LEAGUE_UP ? K::ProgNoteUp : K::ProgNoteDown), lg.name.get(lang)); sub = tr(K::ProgNoteLeagueSub);
                break;
            }
            case N_PASSED: icon = 3; c = rgb(0xff5a52); head = fmtS(tr(K::ProgNotePassed), cur.who); sub = tr(K::ProgNotePassedSub); break;
            case N_NEAR: icon = 0; head = fmtN(tr(K::ProgNoteNear), cur.extra); sub = string(tr(K::ProgLevel)) + " " + std::to_string(p->level() + 1); break;
            default: icon = 4; head = tr(K::ProgNoteChest); sub = tr(K::ProgChest); break;
            }
        }
        const float bH = g.fonts[ui::F_BODY].lineH, sH = g.fonts[ui::F_SMALL].lineH, h = bH + sH + 30;
        const float w = std::min(ui::W - 80.f, std::max(gfx::textWidth(g, ui::F_BODY, head), gfx::textWidth(g, ui::F_SMALL, sub)) + h + 44);
        const float x = ui::W - w - 28 + (1 - in) * 60, y = 22;
        gfx::shadow(g, x, y + 6, w, h, 22, 24, 0.5f * a);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.97f * a), 22);
        gfx::rect(g, x + 0.5f, y + 0.5f, 4, h - 1, ui::alpha(c, a), 2);
        const float cx = x + h / 2 + 4, cy = y + h / 2, r = h / 2 - 10;
        circle(g, cx, cy, r, ui::alpha(ui::mix(ui::SURFACE2, c, 0.3f), a));
        switch (icon) {
        case 1: shieldIcon(g, cx, cy, r * 0.62f, ui::alpha(c, a), ui::alpha(ui::mix(c, rgb(0xffffff), 0.45f), a)); break;
        case 2: flame(g, cx, cy + 2, r * 0.55f, ui::alpha(c, a), ui::alpha(rgb(0xffd23f), a), ui::reduced() ? 0 : t); break;
        case 3: trophy(g, cx, cy + 2, r * 0.6f, ui::alpha(c, a), ui::alpha(ui::SURFACE2, a)); break;
        case 4: chestIcon(g, cx, cy + 2, r * 0.5f, rgb(0xb45309), rgb(0xfbbf24), 0, a); break;
        case 5: frameRing(g, prog::monthFrame(p->date.m), cx, cy, r * 0.55f, t, a); circle(g, cx, cy, r * 0.55f, ui::alpha(ui::SURFACE2, a)); break;
        default: star(g, cx, cy, r * 0.6f, ui::alpha(c, a)); break;
        }
        const float tx = x + h + 10;
        gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, head, w - h - 26), tx, y + 14, ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, sub, w - h - 26), tx, y + 18 + bH, ui::alpha(c, a));
    }

    // ----- Baú diário -----
    bool chestDue() const { return p && p->chestReady() && !chestAsked && !chestOpen && !welcomeOpen && !welcomePending; }
    void showChest() { chestOpen = true; chestAsked = true; chestPhase = 0; chestHits = 0; chestHitAt = 0; chestAt = SDL_GetTicks(); play(uisound::UPD_FOUND); }
    bool chestInput(Input& in) {
        if (!chestOpen) return false;
        const uint64_t now = SDL_GetTicks();
        if (chestPhase == 0) {
            if (in.hit(Input::A)) {
                // Cada golpe sacode o baú e soa mais agudo; no terceiro ele abre (sem animações, abre no primeiro).
                ++chestHits; chestHitAt = now;
                if (chestHits < CHEST_HITS && !ui::fxOff()) play(uisound::UPD_TICK, 0.9f + 0.25f * chestHits);
                else {
                    chestRes = p ? p->openChest() : prog::ChestResult{};
                    if (!chestRes.ok) { chestOpen = false; play(uisound::BUMP); }
                    else { chestPhase = 1; chestAt = now; play(uisound::SELECT, 1.5f); if (chestRes.cat == prog::CAT_FRAME || chestRes.cat == prog::CAT_TITLE) syncSoon(); }
                }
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

    // ----- Aba Recompensas: baú diário, protetores e passe do mês -----
    // Cartão do baú diário: calendário, o baú que balança e o botão.
    void chestCard(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float lw, float chestH, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float sH = g.fonts[ui::F_SMALL].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        card(g, x0, y0, lw, chestH, a);
        gfx::text(g, ui::F_H2, tr(K::ProgChest), x0 + 24, y0 + 20, ui::alpha(ui::TEXT, a));
        const bool ready = p->chestReady(), any = p->chestAvailable();
        if (ready) gfx::text(g, ui::F_SMALL, fmtN(tr(K::ProgChestDay), p->chestNextRun()), x0 + lw - 24, y0 + 26, ui::alpha(rgb(0xffd23f), a), 2);
        chestCalendar(g, lang, t, x0 + 18, y0 + 30 + hH, lw - 36, a);
        const float ccy = y0 + 30 + hH + 60 + (chestH - (30 + hH + 60) - 52 - 30) / 2;
        const float bob = any && !ui::reduced() ? float(std::sin(t * 2.4)) * 4 : 0;
        const float wig = any && !ui::reduced() && std::fmod(t, 3.0) < 0.5 ? float(std::sin(t * 40)) * 4 * float(1 - std::fmod(t, 3.0) / 0.5) : 0;
        if (any && !ui::reduced()) circle(g, x0 + lw / 2, ccy, 60, ui::alpha(rgb(0xffd23f), 0.1f * a), 30);
        chestIcon(g, x0 + lw / 2 + wig, ccy + bob, 34, any ? rgb(0x9a3412) : rgb(0x57534e), any ? rgb(0xfbbf24) : rgb(0xa8a29e), any ? 0 : 0.5f, a);
        const float by = y0 + chestH - 24 - 52;
        if (any) {
            const char* lb = tr(K::ProgChestOpen);
            const float bw = gfx::textWidth(g, ui::F_SMALL, lb) + 92;
            notices::bigButton(g, x0 + (lw - bw) / 2, by, "A", XA, lb, true, a);
            if (p->chestKeys > 0) gfx::text(g, ui::F_TINY, fmtN(tr(K::ProgChestExtra), p->chestKeys), x0 + lw / 2, by - tH - 6, ui::alpha(rgb(0xffd23f), a), 1);
        } else {
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::ProgChestTomorrow), lw - 40), x0 + lw / 2, by + 6, ui::alpha(ui::MUTED, a), 1);
            auto hl = gfx::wrap(g, ui::F_TINY, tr(K::ProgChestHint), lw - 48, 2);
            float hy = by + 12 + sH; for (auto& l : hl) { gfx::text(g, ui::F_TINY, l, x0 + lw / 2, hy, ui::alpha(ui::FAINT, a), 1); hy += tH + 2; }
        }
    }

    void drawRewards(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float bottom = ui::H - 36, H = bottom - y0, gap = 20, lw = std::floor(cw * 0.42f), rw = cw - lw - gap;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        // Baú
        const float chestH = H * 0.6f;
        chestCard(g, lang, t, x0, y0, lw, chestH, a);
        // Protetores
        const float y2 = y0 + chestH + 16, h2 = bottom - y2;
        card(g, x0, y2, lw, h2, a);
        gfx::text(g, ui::F_BODY, tr(K::ProgShields), x0 + 24, y2 + 18, ui::alpha(ui::TEXT, a));
        for (int i = 0; i < prog::MAX_SHIELDS; ++i) {
            const bool have = i < p->shields;
            const float sx = x0 + lw - 40 - i * 40, sy = y2 + 18 + bH / 2;
            shieldIcon(g, sx, sy, 15, ui::alpha(have ? rgb(0x38bdf8) : ui::SURFACE2, a), ui::alpha(have ? rgb(0xbae6fd) : ui::BG, a));
        }
        auto hl = gfx::wrap(g, ui::F_SMALL, tr(K::ProgShieldHelp), lw - 48, std::max(1, int((h2 - 30 - bH - 14) / (sH + 2))));
        float hy = y2 + 26 + bH; for (auto& l : hl) { gfx::text(g, ui::F_SMALL, l, x0 + 24, hy, ui::alpha(ui::MUTED, a)); hy += sH + 2; }
        // Passe do mês
        const float rx = x0 + lw + gap;
        card(g, rx, y0, rw, H, a);
        gfx::text(g, ui::F_H2, tr(K::ProgPass), rx + 24, y0 + 20, ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_SMALL, fmtN(tr(K::ProgPassDays), p->passDaysLeft()), rx + rw - 24, y0 + 26, ui::alpha(ui::MUTED, a), 2);
        float y = y0 + 30 + hH;
        const int tier = p->passTier;
        const string tline = tier >= prog::PASS_TIERS ? string(tr(K::ProgPassDone)) : fmtN(tr(K::ProgPassTier), tier);
        gfx::text(g, ui::F_BODY, tline, rx + 24, y, ui::alpha(rgb(0xc084fc), a));
        if (tier < prog::PASS_TIERS) {
            const int have = p->passXp - tier * prog::PASS_STEP;
            gfx::text(g, ui::F_SMALL, std::to_string(std::max(0, have)) + " / " + std::to_string(prog::PASS_STEP) + " " + tr(K::ProgXp), rx + rw - 24, y + 3, ui::alpha(ui::MUTED, a), 2);
            y += bH + 8;
            gfx::rect(g, rx + 24, y, rw - 48, 10, ui::alpha(ui::SURFACE2, a), 5);
            const float f = clamp01(float(have) / prog::PASS_STEP);
            if (f > 0) gfx::hgrad(g, rx + 24, y, (rw - 48) * f, 10, ui::alpha(rgb(0x7c3aed), a), ui::alpha(rgb(0xc084fc), a), 5);
            y += 24;
        } else y += bH + 32;
        // 30 degraus em 3 linhas
        const int cols = 10; const float cg = 8, cwid = (rw - 48 - cg * (cols - 1)) / cols, ch = std::min(64.f, cwid * 1.05f);
        for (int i = 1; i <= prog::PASS_TIERS; ++i) {
            const int c = (i - 1) % cols, r = (i - 1) / cols;
            const float cx0 = rx + 24 + c * (cwid + cg), cy0 = y + r * (ch + cg), ccx = cx0 + cwid / 2, ccy = cy0 + ch / 2 + 6;
            const bool got = i <= tier, nxt = i == tier + 1;
            const int rwd = prog::passReward(i);
            gfx::rect(g, cx0, cy0, cwid, ch, ui::alpha(got ? ui::mix(ui::SURFACE2, rgb(0x7c3aed), 0.45f) : ui::SURFACE2, a), 10);
            if (nxt) gfx::rect(g, cx0 - 2, cy0 - 2, cwid + 4, ch + 4, ui::alpha(rgb(0xc084fc), (0.5f + 0.3f * float(std::sin(t * 4))) * a), 12, 3);
            gfx::text(g, ui::F_TINY, std::to_string(i), cx0 + 6, cy0 + 3, ui::alpha(got ? ui::TEXT : ui::MUTED, a));
            const float ia = got ? a : 0.55f * a;
            if (rwd == prog::PR_FRAME) { frameRing(g, prog::monthFrame(p->date.m), ccx, ccy, 9, t, ia); circle(g, ccx, ccy, 9, ui::alpha(ui::SURFACE2, a)); }
            else if (rwd == prog::PR_SHIELD) shieldIcon(g, ccx, ccy, 10, ui::alpha(rgb(0x38bdf8), ia), ui::alpha(rgb(0xbae6fd), ia));
            else if (rwd == prog::PR_CHEST) chestIcon(g, ccx, ccy + 2, 9, rgb(0x9a3412), rgb(0xfbbf24), 0, ia);
            else gfx::text(g, ui::F_TINY, "+" + std::to_string(prog::PASS_XP), ccx, ccy - tH / 2, ui::alpha(rgb(0xffd23f), ia), 1);
            if (got) { circle(g, cx0 + cwid - 8, cy0 + 8, 6, ui::alpha(rgb(0x4ade80), a)); check(g, cx0 + cwid - 8, cy0 + 8, 4.5f, ui::alpha(ui::INK, a)); }
            if (got && !ui::reduced()) {  // onda de brilho que percorre os degraus ganhos
                const float wave = std::fmod(float(t) * 6.f, float(tier) + 8.f) - float(i);
                if (wave > 0 && wave < 1.5f) gfx::rect(g, cx0, cy0, cwid, ch, ui::alpha(rgb(0xffffff), 0.18f * (1 - std::abs(wave - 0.75f) / 0.75f) * a), 10);
            }
        }
        y += 3 * (ch + cg) + 14;
        // Prêmio final: a moldura do mês
        const int mf = prog::monthFrame(p->date.m);
        const float fy = y + 30;
        if (fy + 40 < y0 + H) {
            frameRing(g, mf, rx + 24 + 28, fy, 22, t, a);
            circle(g, rx + 24 + 28, fy, 22, ui::alpha(ui::BG, a));
            circle(g, rx + 24 + 28, fy, 15, ui::alpha(ui::A1, a));
            gfx::text(g, ui::F_SMALL, tr(K::ProgPassFinal), rx + 24 + 70, fy - sH - 1, ui::alpha(ui::MUTED, a));
            gfx::text(g, ui::F_BODY, prog::frameInfo(mf).name.get(lang), rx + 24 + 70, fy + 1, ui::alpha(ui::TEXT, a));
            const auto& ri = prog::rarityInfo(prog::RAR_LEGEND);
            const string tag = string(ri.name.get(lang)) + " · " + tr(K::ProgPassOnly);
            gfx::text(g, ui::F_TINY, tag, rx + rw - 24, fy - tH / 2, ui::alpha(rgb(ri.color), a), 2);
        }
        if (fy + 40 + sH + 10 < y0 + H)
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::ProgPassHelp), rw - 48), rx + 24, y0 + H - 22 - sH, ui::alpha(ui::FAINT, a));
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
        if (tab == 0) drawProfile(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == 1 || tab == 2) drawBoard(g, lang, t, x0, top + slide, cw, kt, tab == 1 ? rank::WEEK : rank::GLOBAL);
        else if (tab == TAB_INVITE) drawInvite(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_LINK) drawLink(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_ACH) drawAchievements(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_AVATARS) drawAvatars(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_REWARDS) drawRewards(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == TAB_TODAY) drawToday(g, lang, t, x0, top + slide, cw, kt);
        else drawItems(g, lang, t, x0, top, cw, kt);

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
        auto dot = [&](int i) {
            const float pulse = ui::reduced() ? 0 : 0.5f + 0.5f * std::sin(float(t) * 4);
            circle(g, xs[i] + ws[i] - 10, ty + 8, 7 + 3 * pulse, ui::alpha(rgb(0xffd23f), 0.25f * pulse), 4);
            circle(g, xs[i] + ws[i] - 10, ty + 8, 5, rgb(0xffd23f));
        };
        if (group != 3 && !p->referred && p->invited == 0) dot(3);                                          // Amigos: ainda sem convite
        if (!(group == 0 && (tab == TAB_TODAY || tab == TAB_REWARDS)) && p->chestAvailable()) dot(0);         // Hoje: baú esperando
        const float rbEnd = tx + 4 + buttonGlyph(g, tx + 4, ty + (th - 24) / 2, "RB", XG);
        // Vistas da aba, à direita (Y troca). Se não couberem, só a atual com pontinhos.
        const int n = subCount(group);
        if (n > 1) {
            std::vector<string> vn;
            if (group == 0) vn = {tr(K::ProgSummary), tr(K::ProgRewards), tr(K::ProgProfile)};
            else if (group == 1) vn = {tr(leagueOn ? K::ProgLeague : K::ProgWeekly), tr(K::ProgGlobal)};
            else if (group == 3) vn = {tr(K::ProgInvite), tr(K::ProgLinkTab)};
            else vn = {tr(K::ProgCatColors), tr(K::ProgCatEffects), tr(K::ProgCatFrames), tr(K::ProgCatTitles), tr(K::ProgCatBars), tr(K::ProgCatSavers), tr(K::ProgCatAvatars), tr(K::ProgAchievements)};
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
                const float w = gfx::textWidth(g, ui::F_SMALL, v) + 28, dw = n * 12.f, px = x0 + cw - w - dw - 12;
                buttonGlyph(g, px - 34, ty + (th - 24) / 2, "Y", XY);
                gfx::rect(g, px, ty + (th - (g.fonts[ui::F_SMALL].lineH + 14)) / 2, w, g.fonts[ui::F_SMALL].lineH + 14, ui::TEXT, (g.fonts[ui::F_SMALL].lineH + 14) / 2);
                gfx::text(g, ui::F_SMALL, v, px + w / 2, ty + (th - g.fonts[ui::F_SMALL].lineH) / 2, ui::INK, 1);
                for (int i = 0; i < n; ++i) circle(g, px + w + 16 + i * 12, ty + th / 2, 3.5f, i == gsub[group] ? ui::TEXT : ui::FAINT);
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
    // Aba Hoje: nível, sequência, meta e liga no topo; baú, missões e passe do mês embaixo.
    void drawToday(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float bottom = ui::H - 36, gap = 18;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f), green = rgb(0x4ade80), purple = rgb(0xc084fc);
        // ---- Topo ----
        const float heroH = std::max(100.f, bH + sH + 48);
        card(g, x0, y0, cw, heroH, a);
        const int level = p->level();
        const auto& rk = prog::rankInfo(p->rank());
        const bool fancy = avatarTier(level) > 0;  // marco animado: menor, com espaço para os efeitos
        const float er = (heroH / 2 - 16) * (fancy ? 0.78f : 1.f), ecx = x0 + 26 + er * (fancy ? 1.45f : 1.f), ecy = y0 + heroH / 2 + (fancy ? er * 0.12f : 0);
        avatar(g, ecx, ecy, er, level, p->frame, true, t, a, [&] { emblem(g, ecx, ecy, er, level, t, a, false); });
        const float sw = std::min(190.f, cw * 0.17f), statsX = x0 + cw - 3 * sw - 6, hx = ecx + er + 24, infoW = statsX - hx - 28;
        float hy = ecy - (bH + 8 + 10 + 8 + sH) / 2;
        const string lv = string(tr(K::ProgLevel)) + " " + std::to_string(level);
        const float lvW = gfx::text(g, ui::F_BODY, lv, hx, hy, ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, string("  ·  ") + rk.name.get(lang), infoW - lvW), hx + lvW, hy, ui::alpha(rgb(rk.c2), a));
        hy += bH + 8;
        const int need = prog::xpAt(level + 1) - prog::xpAt(level), have = p->xp - prog::xpAt(level);
        const float frac = level >= prog::MAX_LEVEL ? 1.f : clamp01(float(have) / float(std::max(1, need)));
        gfx::rect(g, hx, hy, infoW, 10, ui::alpha(ui::SURFACE2, a), 5);
        if (frac > 0) gfx::hgrad(g, hx, hy, std::max(10.f, infoW * frac), 10, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 5);
        hy += 18;
        const string left = level < prog::MAX_LEVEL ? std::to_string(need - have) + " " + tr(K::ProgXp) + " " + tr(K::ProgToNext) + " " + std::to_string(level + 1)
                                                    : std::to_string(p->xp) + " " + tr(K::ProgXp);
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, left, infoW), hx, hy, ui::alpha(level < prog::MAX_LEVEL ? gold : ui::MUTED, a));
        // Três números à direita, separados por linhas finas.
        const float ly = ecy - (sH + 4 + hH) / 2, vy = ly + sH + 4;
        for (int i = 0; i < 3; ++i) gfx::rect(g, statsX + i * sw, y0 + 20, 1, heroH - 40, ui::alpha(ui::SURFACE2, a), 0);
        {   // Sequência e protetores
            const float sx = statsX + 20;
            gfx::text(g, ui::F_SMALL, tr(K::ProgStreakShort), sx, ly, ui::alpha(ui::MUTED, a));
            const bool lit = p->lastDay == p->date.day && p->streak > 0;
            flame(g, sx + 10, vy + hH / 2, 10, ui::alpha(lit ? rgb(0xff7a00) : ui::FAINT, a), ui::alpha(lit ? gold : ui::SURFACE2, a), ui::reduced() ? 0 : t);
            const float nw = gfx::text(g, ui::F_H2, std::to_string(p->streak), sx + 26, vy, ui::alpha(ui::TEXT, a));
            for (int i = 0; i < prog::MAX_SHIELDS; ++i) {
                const bool on = i < p->shields;
                shieldIcon(g, sx + 26 + nw + 18 + i * 22, vy + hH / 2, 8, ui::alpha(on ? rgb(0x38bdf8) : ui::SURFACE2, a), ui::alpha(on ? rgb(0xbae6fd) : ui::BG, a));
            }
        }
        {   // Meta diária
            const float sx = statsX + sw + 20;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(K::ProgDailyGoal), sw - 30), sx, ly, ui::alpha(ui::MUTED, a));
            const string v = std::to_string(std::min(p->todayXp, prog::DAILY_GOAL)) + " / " + std::to_string(prog::DAILY_GOAL);
            const float vw = gfx::text(g, ui::F_H2, v, sx, vy, ui::alpha(p->goalDone ? green : ui::TEXT, a));
            if (p->goalDone) { circle(g, sx + vw + 16, vy + hH / 2, 9, ui::alpha(green, a)); check(g, sx + vw + 16, vy + hH / 2, 6.5f, ui::alpha(ui::INK, a)); }
        }
        {   // Liga (ou posição na semana)
            const float sx = statsX + 2 * sw + 20;
            string label = tr(K::ProgWeekly), value = "-";
            Color vc = ui::TEXT; bool tinted = false;
            if (net) {
                const rank::Board lb = net->board(rank::LEAGUE), wb = net->board(rank::WEEK);
                if (lb.state == rank::READY && lb.league >= 0 && lb.myRank > 0) {
                    const auto& lg = prog::leagueInfo(lb.league);
                    label = string(tr(K::ProgLeague)) + " " + lg.name.get(lang); value = "#" + std::to_string(lb.myRank); vc = rgb(lg.c2); tinted = true;
                    shieldIcon(g, sx + 9, vy + hH / 2, 9, ui::alpha(rgb(lg.c1), a), ui::alpha(rgb(lg.c2), a));
                } else if (wb.myRank > 0) value = "#" + std::to_string(wb.myRank);
            }
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, label, sw - 30), sx, ly, ui::alpha(ui::MUTED, a));
            gfx::text(g, ui::F_H2, value, sx + (tinted ? 26 : 0), vy, ui::alpha(vc, a));
        }
        // ---- Baú (esquerda) ----
        const float y1 = y0 + heroH + gap, h1 = bottom - y1, lw = std::floor(cw * 0.40f);
        chestCard(g, lang, t, x0, y1, lw, h1, a);
        // ---- Passe do mês (direita, embaixo) ----
        const float rx = x0 + lw + gap, rw = cw - lw - gap;
        const float passH = 20 + hH + 14 + 24 + 12 + sH + 18, py = bottom - passH;
        card(g, rx, py, rw, passH, a);
        gfx::text(g, ui::F_H2, tr(K::ProgPass), rx + 24, py + 20, ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_SMALL, fmtN(tr(K::ProgPassDays), p->passDaysLeft()), rx + rw - 24, py + 20 + (hH - sH) / 2, ui::alpha(ui::MUTED, a), 2);
        {
            const int tier = p->passTier;
            const float cy0 = py + 20 + hH + 14, cg = 3, cwid = (rw - 48 - cg * (prog::PASS_TIERS - 1)) / prog::PASS_TIERS;
            for (int i = 1; i <= prog::PASS_TIERS; ++i) {
                const float cx0 = rx + 24 + (i - 1) * (cwid + cg);
                const bool got = i <= tier, nxt = i == tier + 1;
                const int rwd = prog::passReward(i);
                Color c = got ? ui::mix(ui::SURFACE2, rgb(0x7c3aed), 0.6f) : ui::SURFACE2;
                gfx::rect(g, cx0, cy0, cwid, 24, ui::alpha(c, a), 5);
                if (got && !ui::reduced()) {
                    const float wave = std::fmod(float(t) * 6.f, float(tier) + 8.f) - float(i);
                    if (wave > 0 && wave < 1.5f) gfx::rect(g, cx0, cy0, cwid, 24, ui::alpha(rgb(0xffffff), 0.2f * (1 - std::abs(wave - 0.75f) / 0.75f) * a), 5);
                }
                if (nxt) gfx::rect(g, cx0 - 2, cy0 - 2, cwid + 4, 28, ui::alpha(purple, (0.5f + 0.3f * float(std::sin(t * 4))) * a), 7, 2);
                const float mx = cx0 + cwid / 2, my = cy0 + 12;
                if (rwd == prog::PR_FRAME) { frameRing(g, prog::monthFrame(p->date.m), mx, my, 6, t, got ? a : 0.6f * a); }
                else if (rwd == prog::PR_SHIELD) circle(g, mx, my, 3.5f, ui::alpha(rgb(0x38bdf8), got ? a : 0.6f * a));
                else if (rwd == prog::PR_CHEST) circle(g, mx, my, 3.5f, ui::alpha(rgb(0xfb923c), got ? a : 0.6f * a));
            }
            const float ty2 = cy0 + 24 + 12;
            const string tline = tier >= prog::PASS_TIERS ? string(tr(K::ProgPassDone)) : fmtN(tr(K::ProgPassTier), tier);
            gfx::text(g, ui::F_SMALL, tline, rx + 24, ty2, ui::alpha(purple, a));
            if (tier < prog::PASS_TIERS) {
                const int hv = std::max(0, p->passXp - tier * prog::PASS_STEP);
                gfx::text(g, ui::F_SMALL, std::to_string(hv) + " / " + std::to_string(prog::PASS_STEP) + " " + tr(K::ProgXp), rx + rw - 24, ty2, ui::alpha(ui::MUTED, a), 2);
            }
        }
        // ---- Missões da semana (direita, em cima) ----
        const float mh = py - gap - y1;
        card(g, rx, y1, rw, mh, a);
        float yy = y1 + 18;
        gfx::text(g, ui::F_H2, tr(K::ProgMissions), rx + 24, yy, ui::alpha(ui::TEXT, a));
        int dleft = 7; if (p->date.valid) dleft = 7 - prog::weekdayMon0(p->date.day);
        const bool all = p->missionsDoneCount() == prog::MISSION_COUNT;
        gfx::text(g, ui::F_SMALL, std::to_string(p->missionsDoneCount()) + " / " + std::to_string(prog::MISSION_COUNT) + "  ·  " + std::to_string(dleft) + "d",
                  rx + rw - 24, yy + (hH - sH) / 2, ui::alpha(all ? green : ui::MUTED, a), 2);
        yy += hH + 12;
        const float bonusH = sH + 14, rowH = std::min(64.f, std::max(bH + 22.f, (y1 + mh - 14 - bonusH - yy) / prog::MISSION_COUNT));
        for (int s = 0; s < prog::MISSION_COUNT; ++s) {
            const prog::Mission m = p->mission(s);
            const bool done = p->missionDone(s);
            const int val = std::min(p->missionValue(m.kind), m.target);
            const float bx = rx + 18, by = yy, bw = rw - 36, bh = rowH - 8;
            gfx::rect(g, bx, by, bw, bh, ui::alpha(done ? ui::mix(ui::SURFACE2, green, 0.12f) : ui::SURFACE2, a), 14);
            missionIcon(g, m.kind, bx + 26, by + bh / 2, 15, t, a);
            const string rew = "+" + std::to_string(m.xp);
            const float rewW = gfx::textWidth(g, ui::F_SMALL, rew), tx = bx + 52, tw = bw - 52 - rewW - 28;
            const float ty0 = by + (bh - (sH + 12)) / 2;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, missionText(m, lang), tw), tx, ty0, ui::alpha(ui::TEXT, a));
            const float f = clamp01(float(val) / float(std::max(1, m.target)));
            gfx::rect(g, tx, ty0 + sH + 6, tw, 6, ui::alpha(ui::BG, a), 3);
            if (f > 0) gfx::rect(g, tx, ty0 + sH + 6, std::max(6.f, tw * f), 6, ui::alpha(done ? green : rgb(missionColor(m.kind)), a), 3);
            if (done) { circle(g, bx + bw - 14 - rewW / 2, by + bh / 2, 10, ui::alpha(green, a)); check(g, bx + bw - 14 - rewW / 2, by + bh / 2, 7, ui::alpha(ui::INK, a)); }
            else gfx::text(g, ui::F_SMALL, rew, bx + bw - 14, by + (bh - sH) / 2, ui::alpha(gold, a), 2);
            yy += rowH;
        }
        const bool gotAll = p->wkDone & 8u;
        const string bonus = string(gotAll ? tr(K::ProgWhyMissionAll) : tr(K::ProgMissionBonus));
        const string brew = "+" + std::to_string(prog::MISSION_BONUS) + " " + tr(K::ProgXp);
        const float brW = gfx::textWidth(g, ui::F_SMALL, brew);
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, bonus, rw - 48 - brW - 16), rx + 24, yy + 4, ui::alpha(ui::MUTED, a));
        gfx::text(g, ui::F_SMALL, brew, rx + rw - 24, yy + 4, ui::alpha(gotAll ? green : gold, a), 2);
        (void)tH;
    }

    // Coleção > Foto de perfil: à esquerda o marco escolhido em grande; à direita os 20 marcos (os que faltam, em cinza).
    void drawAvatars(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float bottom = ui::H - 36, H = bottom - y0, gap = 20, lw = std::floor(cw * 0.38f), rw = cw - lw - gap;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f), green = rgb(0x4ade80);
        const int level = p->level(), mine = avatarTier(level), selT = std::clamp(avSel, 0, AVATAR_TIERS - 1) + 1;
        const auto& info = avatarInfo(selT);
        const bool got = info.level <= level;
        // ---- Marco escolhido ----
        float x = x0, y = y0;
        gfx::shadow(g, x, y + 8, lw, H, 20, 26, 0.35f * a);
        card(g, x, y, lw, H, a);
        Color c1, c2, c3; avatarColors(info.level, c1, c2, c3);
        gfx::hgrad(g, x + 20, y, lw - 40, 3, ui::alpha(c1, a), ui::alpha(c2, a), 1.5f);
        const float cx = x + lw / 2, big = std::min(78.f, std::min(lw * 0.2f, H * 0.16f)), cy = y + 40 + big * 1.6f;
        gfx::rect(g, x + 20, y + 20, lw - 40, big * 3.2f + 40, ui::alpha(ui::BG, 0.5f * a), 16);
        const float da = got ? a : 0.35f * a;
        avatar(g, cx, cy, big, info.level, 0, true, got ? t : 0, da, [&] { emblem(g, cx, cy, big, info.level, got ? t : 0, da, false); });
        if (!got) { circle(g, cx, cy, big * 0.42f, ui::alpha(ui::BG, 0.8f * a)); lock(g, cx, cy + big * 0.08f, big * 0.28f, ui::alpha(ui::TEXT, a), ui::alpha(ui::BG, a)); }
        float yy = y + 60 + big * 3.2f + 8;
        gfx::text(g, ui::F_H2, info.name.get(lang), cx, yy, ui::alpha(got ? ui::TEXT : ui::MUTED, a), 1); yy += hH + 6;
        char b[96];
        if (selT == mine) gfx::text(g, ui::F_SMALL, tr(K::ProgAvatarOn), cx, yy, ui::alpha(green, a), 1);
        else if (got) gfx::text(g, ui::F_SMALL, tr(K::ProgUnlocked), cx, yy, ui::alpha(green, a), 1);
        else { std::snprintf(b, sizeof b, tr(K::ProgAvatarAt), info.level); gfx::text(g, ui::F_SMALL, b, cx, yy, ui::alpha(gold, a), 1); }
        yy += sH + 12;
        if (!got) {  // barra até o nível
            const float bw = lw - 100, f = clamp01(float(level) / float(info.level));
            gfx::rect(g, cx - bw / 2, yy, bw, 8, ui::alpha(ui::BG, a), 4);
            gfx::hgrad(g, cx - bw / 2, yy, std::max(8.f, bw * f), 8, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 4);
            yy += 16;
            std::snprintf(b, sizeof b, tr(K::ProgAvatarLeft), info.level - level);
            gfx::text(g, ui::F_TINY, b, cx, yy, ui::alpha(ui::MUTED, a), 1);
            yy += tH + 10;
        }
        for (auto& l : gfx::wrap(g, ui::F_SMALL, tr(K::ProgAvatarHint), lw - 60, 3))
            if (yy + sH < y + H - 16) { gfx::text(g, ui::F_SMALL, l, cx, yy, ui::alpha(ui::MUTED, a), 1); yy += sH + 3; }
        // ---- Todos os marcos ----
        x = x0 + lw + gap;
        gfx::shadow(g, x, y + 8, rw, H, 20, 26, 0.35f * a);
        card(g, x, y, rw, H, a);
        gfx::hgrad(g, x + 20, y, rw - 40, 3, ui::alpha(gold, a), ui::alpha(ui::A2, a), 1.5f);
        yy = y + 22;
        gfx::text(g, ui::F_H2, tr(K::ProgCatAvatars), x + 24, yy, ui::alpha(ui::TEXT, a));
        const string have = std::to_string(mine) + " / " + std::to_string(AVATAR_TIERS);
        gfx::text(g, ui::F_BODY, have, x + rw - 24, yy + (hH - bH) / 2, ui::alpha(gold, a), 2);
        yy += hH + 10;
        const int rows = (AVATAR_TIERS + AV_COLS - 1) / AV_COLS;
        const float cellW = (rw - 40) / AV_COLS, cellH = (y + H - 16 - yy) / rows;
        const float r = std::max(12.f, std::min({cellW * 0.25f, (cellH - tH - 18) * 0.3f, 30.f}));
        for (int i = 0; i < AVATAR_TIERS; ++i) {
            const int col = i % AV_COLS, row = i / AV_COLS, tl = avatarInfo(i + 1).level;
            const bool on = tl <= level, selc = i == avSel;
            const float ccx = x + 20 + cellW * (col + 0.5f), ccy = yy + row * cellH + (cellH - tH - 8) / 2;
            if (selc) gfx::rect(g, ccx - cellW / 2 + 4, yy + row * cellH + 2, cellW - 8, cellH - 4, ui::alpha(ui::mix(ui::SURFACE2, ui::A1, 0.18f), a), 14);
            const float ca = on ? a : 0.3f * a;
            avatar(g, ccx, ccy, r, tl, 0, false, on ? t : 0, ca, [&] {
                Color e1, e2, e3; avatarColors(tl, e1, e2, e3);
                gfx::vgrad(g, ccx - r, ccy - r, 2 * r, 2 * r, ui::alpha(ui::SURFACE2, ca), ui::alpha(ui::mix(ui::SURFACE2, e1, 0.35f), ca), r);
                gfx::text(g, ui::F_TINY, std::to_string(tl), ccx, ccy - tH / 2, ui::alpha(ui::TEXT, ca), 1);
            });
            if (!on) lock(g, ccx + r * 0.75f, ccy + r * 0.7f, std::max(5.f, r * 0.26f), ui::alpha(ui::MUTED, a), ui::alpha(ui::SURFACE, a));
            const string nm = gfx::ellipsize(g, ui::F_TINY, avatarInfo(i + 1).name.get(lang), cellW - 10);
            gfx::text(g, ui::F_TINY, nm, ccx, yy + row * cellH + cellH - tH - 8, ui::alpha(on ? ui::TEXT : ui::MUTED, a), 1);
        }
        (void)bH;
    }

    void drawAchievements(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const float bottom = ui::H - 36, H = bottom - y0, gap = 20, lw = std::floor(cw * 0.44f), rw = cw - lw - gap;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, hH = g.fonts[ui::F_H2].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const Color gold = rgb(0xffd23f), green = rgb(0x4ade80);

        // ---- Missões da semana ----
        float x = x0, y = y0;
        gfx::shadow(g, x, y + 8, lw, H, 20, 26, 0.35f * a);
        card(g, x, y, lw, H, a);
        gfx::hgrad(g, x + 20, y, lw - 40, 3, ui::alpha(rgb(0x38bdf8), a), ui::alpha(ui::A1, a), 1.5f);
        float yy = y + 22;
        gfx::text(g, ui::F_H2, tr(K::ProgMissions), x + 24, yy, ui::alpha(ui::TEXT, a));
        const string cnt = std::to_string(p->missionsDoneCount()) + " / " + std::to_string(prog::MISSION_COUNT);
        gfx::text(g, ui::F_BODY, cnt, x + lw - 24, yy + (hH - bH) / 2, ui::alpha(p->missionsDoneCount() == prog::MISSION_COUNT ? green : ui::MUTED, a), 2);
        yy += hH + 2;
        int left = 7;
        if (p->date.valid) left = 7 - prog::weekdayMon0(p->date.day);
        gfx::text(g, ui::F_SMALL, string(tr(K::ProgMissionsReset)) + "  ·  " + std::to_string(left) + "d", x + 24, yy, ui::alpha(ui::MUTED, a));
        yy += sH + 16;
        const float rowH = std::max(92.f, bH + sH + 46), rowW = lw - 40;
        for (int s = 0; s < prog::MISSION_COUNT; ++s) {
            const prog::Mission m = p->mission(s);
            const bool done = p->missionDone(s);
            const int val = std::min(p->missionValue(m.kind), m.target);
            const float rx = x + 20, ry = yy;
            gfx::rect(g, rx, ry, rowW, rowH - 10, ui::alpha(done ? ui::mix(ui::SURFACE2, green, 0.12f) : ui::SURFACE2, a), 16);
            const float icx = rx + 38, icy = ry + (rowH - 10) / 2;
            missionIcon(g, m.kind, icx, icy, 24, t, a);
            const float tx = rx + 76, tw = rowW - 76 - 16;
            const string rew = "+" + std::to_string(m.xp) + " " + tr(K::ProgXp);
            const float rewW = gfx::textWidth(g, ui::F_SMALL, rew);
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, missionText(m, lang), tw - rewW - 12), tx, ry + 14, ui::alpha(ui::TEXT, a));
            gfx::text(g, ui::F_SMALL, rew, rx + rowW - 16, ry + 14 + (bH - sH) / 2, ui::alpha(done ? green : gold, a), 2);
            const float by = ry + 14 + bH + 10, bw = tw - 70;
            const float f = clamp01(float(val) / float(std::max(1, m.target)));
            gfx::rect(g, tx, by, bw, 8, ui::alpha(ui::BG, a), 4);
            if (f > 0) gfx::hgrad(g, tx, by, std::max(8.f, bw * f), 8, ui::alpha(done ? green : rgb(missionColor(m.kind)), a), ui::alpha(done ? green : ui::mix(rgb(missionColor(m.kind)), rgb(0xffffff), 0.3f), a), 4);
            if (done) {
                circle(g, rx + rowW - 30, by + 4, 11, ui::alpha(green, a));
                check(g, rx + rowW - 30, by + 4, 8, ui::alpha(ui::INK, a));
            } else gfx::text(g, ui::F_SMALL, std::to_string(val) + "/" + std::to_string(m.target), rx + rowW - 16, by + 4 - sH / 2, ui::alpha(ui::MUTED, a), 2);
            yy += rowH;
        }
        // Bônus por completar as três.
        {
            const bool got = p->wkDone & 8u;
            const float rx = x + 20, ry = yy + 4, rh = std::max(64.f, bH + 30);
            if (ry + rh <= y + H - 12) {
                gfx::rect(g, rx, ry, rowW, rh, ui::alpha(ui::mix(ui::SURFACE2, gold, got ? 0.3f : 0.14f), a), 16);
                giftBox(g, rx + 38, ry + rh / 2 + 3, 14, ui::alpha(ui::A1, a), ui::alpha(gold, a));
                const string rew = "+" + std::to_string(prog::MISSION_BONUS) + " " + tr(K::ProgXp);
                const float rewW = gfx::textWidth(g, ui::F_BODY, rew);
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, got ? string(tr(K::ProgWhyMissionAll)) : string(tr(K::ProgMissionBonus)), rowW - 76 - rewW - 28), rx + 76, ry + (rh - sH) / 2, ui::alpha(ui::TEXT, a));
                gfx::text(g, ui::F_BODY, rew, rx + rowW - 16, ry + (rh - bH) / 2, ui::alpha(got ? green : gold, a), 2);
            }
        }

        // ---- Conquistas ----
        x = x0 + lw + gap; y = y0;
        gfx::shadow(g, x, y + 8, rw, H, 20, 26, 0.35f * a);
        card(g, x, y, rw, H, a);
        gfx::hgrad(g, x + 20, y, rw - 40, 3, ui::alpha(gold, a), ui::alpha(ui::A2, a), 1.5f);
        yy = y + 22;
        gfx::text(g, ui::F_H2, tr(K::ProgAchievements), x + 24, yy, ui::alpha(ui::TEXT, a));
        const string have = std::to_string(p->achCount()) + " / " + std::to_string(prog::ACH_COUNT) + " " + tr(K::ProgUnlockedOf);
        gfx::text(g, ui::F_BODY, have, x + rw - 24, yy + (hH - bH) / 2, ui::alpha(gold, a), 2);
        yy += hH + 14;
        const float cellW = (rw - 40) / ACH_COLS, r = std::min(33.f, cellW / 2 - 7), cellH = 2 * r + 18;
        for (int k = 0; k < prog::ACH_COUNT; ++k) {  // k = posição na tela (por grupo)
            const int col = k % ACH_COLS, row = k / ACH_COLS;
            medal(g, prog::ACH_ORDER[k], x + 20 + cellW * (col + 0.5f), yy + row * cellH + r + 8, r, k == achSel, t, a);
        }
        yy += ((prog::ACH_COUNT + ACH_COLS - 1) / ACH_COLS) * cellH + 12;
        // Detalhe da selecionada.
        const int i = prog::ACH_ORDER[std::clamp(achSel, 0, prog::ACH_COUNT - 1)];
        const auto& in = prog::achInfo(i);
        const bool on = p->achieved(i);
        const float dh = y + H - 20 - yy;
        if (dh > 60) {
            gfx::rect(g, x + 20, yy, rw - 40, dh, ui::alpha(ui::SURFACE2, a), 16);
            const float dx = x + 44;
            float dy = yy + std::max(12.f, (dh - (bH + sH + 30)) / 2);
            const string rew = "+" + std::to_string(in.xp) + " " + tr(K::ProgXp);
            const float rewW = gfx::textWidth(g, ui::F_BODY, rew);
            const float nameW = gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, in.name.get(lang), rw - 120 - rewW), dx, dy, ui::alpha(on ? rgb(in.color) : ui::TEXT, a));
            {   // grupo e degrau da série
                string grp = string("  ·  ") + prog::achGroupName(prog::achGroupOf(std::clamp(achSel, 0, prog::ACH_COUNT - 1))).get(lang);
                if (in.tier >= 0) grp += string("  ·  ") + prog::leagueInfo(in.tier).name.get(lang);
                const float room = rw - 120 - rewW - nameW;
                if (room > 60) gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, grp, room), dx + nameW, dy + (bH - sH) / 2, ui::alpha(ui::MUTED, a));
            }
            gfx::text(g, ui::F_BODY, rew, x + rw - 44, dy, ui::alpha(on ? green : gold, a), 2);
            dy += bH + 4;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, achText(i, lang), rw - 180), dx, dy, ui::alpha(ui::MUTED, a));
            if (on) gfx::text(g, ui::F_SMALL, tr(K::ProgUnlocked), x + rw - 44, dy, ui::alpha(green, a), 2);
            else {
                const int goal = p->achTarget(i), v = std::min(p->achValue(i), goal);
                gfx::text(g, ui::F_SMALL, std::to_string(v) + " / " + std::to_string(goal), x + rw - 44, dy, ui::alpha(ui::MUTED, a), 2);
                dy += sH + 10;
                const float bw = rw - 88, f = clamp01(float(v) / float(std::max(1, goal)));
                gfx::rect(g, dx, dy, bw, 6, ui::alpha(ui::BG, a), 3);
                if (f > 0) gfx::rect(g, dx, dy, std::max(6.f, bw * f), 6, ui::alpha(rgb(in.color), a), 3);
            }
        }
        (void)tH;
    }

    void drawProfile(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const int level = p->level(), rk = p->rank();
        const auto& rank = prog::rankInfo(rk);
        const float bottom = ui::H - 36, H = bottom - y0;
        const float lw = std::min(380.f, cw * 0.38f), gap = 20;
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH, tH = g.fonts[ui::F_TINY].lineH;
        // Coluna esquerda: emblema, rango, apelido, barra de EXP, estatísticas.
        card(g, x0, y0, lw, H, a);
        const float cx = x0 + lw / 2;
        const bool fancy = avatarTier(level) > 0;  // marco animado: deixa espaço para coroa, órbitas e brilho
        const float er = std::min(62.f, H * 0.14f) * (fancy ? 0.82f : 1.f);
        float y = y0 + 26 + (fancy ? er * 0.45f : 0);
        avatar(g, cx, y + er, er, level, p->frame, true, t, a, [&] { emblem(g, cx, y + er, er, level, t, a, true); });
        y += 2 * er + 14 + (fancy ? er * 0.4f : 0);
        gfx::text(g, ui::F_H2, rank.name.get(lang), cx, y, ui::alpha(rgb(rank.c2), a), 1); y += g.fonts[ui::F_H2].lineH + 4;
        gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, p->displayName(), lw - 40), cx, y, ui::alpha(ui::TEXT, a), 1); y += bH + 2;
        const auto& ti = prog::titleInfo(p->title);
        gfx::text(g, ui::F_SMALL, ti.name.get(lang), cx, y, ui::alpha(rgb(ti.color), a), 1); y += sH + 14;
        const int need = prog::xpAt(level + 1) - prog::xpAt(level), have = p->xp - prog::xpAt(level);
        const float frac = level >= prog::MAX_LEVEL ? 1.f : clamp01(float(have) / float(std::max(1, need)));
        gfx::text(g, ui::F_SMALL, std::to_string(p->xp) + " " + tr(K::ProgXp), x0 + 24, y, ui::alpha(ui::TEXT, a));
        if (level < prog::MAX_LEVEL) gfx::text(g, ui::F_SMALL, std::to_string(level) + " > " + std::to_string(level + 1), x0 + lw - 24, y, ui::alpha(ui::MUTED, a), 2);
        y += sH + 6;
        gfx::rect(g, x0 + 24, y, lw - 48, 12, ui::alpha(ui::SURFACE2, a), 6);
        if (frac > 0) gfx::hgrad(g, x0 + 24, y, (lw - 48) * frac, 12, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), 6);
        y += 20;
        if (level < prog::MAX_LEVEL) gfx::text(g, ui::F_SMALL, std::to_string(need - have) + " " + tr(K::ProgXp) + " " + tr(K::ProgToNext) + " " + std::to_string(level + 1), x0 + 24, y, ui::alpha(ui::MUTED, a));
        y += sH + 18;
        // Estatísticas
        const float half = (lw - 48 - 12) / 2;
        const string stats[2][2] = {{std::to_string(p->minutes), tr(K::ProgMinutes)}, {std::to_string(p->videos), tr(K::ProgVideos)}};
        const float statH = g.fonts[ui::F_H2].lineH + tH + 20;
        if (y + statH + 4 < y0 + H - 40) {
            for (int i = 0; i < 2; ++i) {
                const float sx = x0 + 24 + i * (half + 12);
                gfx::rect(g, sx, y, half, statH, ui::alpha(ui::SURFACE2, a), 14);
                gfx::text(g, ui::F_H2, stats[i][0], sx + 14, y + 8, ui::alpha(ui::TEXT, a));
                gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, stats[i][1], half - 20), sx + 14, y + 10 + g.fonts[ui::F_H2].lineH, ui::alpha(ui::MUTED, a));
            }
            y += statH + 22;
        }
        // Escada de rangos: o atual aceso, os próximos apagados, e quanto falta para o seguinte.
        if (y + sH + 40 < y0 + H - 44) {
            string next = rk + 1 < prog::RANK_COUNT ? string(tr(K::ProgNextRank)) + ": " + prog::rankInfo(rk + 1).name.get(lang) + " · " + tr(K::ProgLevel) + " " + std::to_string(prog::rankInfo(rk + 1).level) : rank.name.get(lang);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, next, lw - 48), x0 + 24, y, ui::alpha(ui::MUTED, a));
            y += sH + 18;
            const float span = (lw - 48 - 20) / float(prog::RANK_COUNT - 1);
            for (int i = 0; i < prog::RANK_COUNT; ++i) {
                const auto& ri = prog::rankInfo(i);
                const float dx = x0 + 34 + i * span;
                if (i + 1 < prog::RANK_COUNT) gfx::rect(g, dx, y - 1.5f, span, 3, ui::alpha(i < rk ? rgb(ri.c2) : ui::SURFACE2, a), 1.5f);
                if (i <= rk) gfx::vgrad(g, dx - 9, y - 9, 18, 18, ui::alpha(rgb(ri.c2), a), ui::alpha(rgb(ri.c1), a), 9);
                else circle(g, dx, y, 9, ui::alpha(ui::SURFACE2, a));
                if (i == rk) circle(g, dx, y, 14, ui::alpha(rgb(ri.c2), 0.25f * a), 4);
            }
        }

        // Coluna direita
        const float rx = x0 + lw + gap, rw = cw - lw - gap;
        // Racha
        const float dotR = 15, streakH = 26 + std::max(70.f, g.fonts[ui::F_BIG].lineH) + 16 + tH + 6 + 2 * dotR + 22;
        card(g, rx, y0, rw, streakH, a);
        const bool lit = p->lastDay == p->date.day && p->streak > 0;
        flame(g, rx + 56, y0 + 66, 30, ui::alpha(lit ? rgb(0xff7a00) : ui::FAINT, a), ui::alpha(lit ? rgb(0xffd23f) : ui::SURFACE2, a), ui::reduced() ? 0 : t);
        gfx::text(g, ui::F_BIG, std::to_string(p->streak), rx + 104, y0 + 22, ui::alpha(ui::TEXT, a));
        const float numW = gfx::textWidth(g, ui::F_BIG, std::to_string(p->streak));
        gfx::text(g, ui::F_BODY, tr(p->streak == 1 ? K::ProgStreakDay : K::ProgStreakDays), rx + 116 + numW, y0 + 30, ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_SMALL, string(tr(K::ProgBest)) + ": " + std::to_string(p->best), rx + 116 + numW, y0 + 34 + bH, ui::alpha(ui::MUTED, a));
        // Semana: segunda a domingo
        {
            const string initials = tr(K::ProgWeekdays);
            std::vector<string> d; size_t at = 0;
            while (at < initials.size()) { size_t e = initials.find(' ', at); if (e == string::npos) e = initials.size(); if (e > at) d.push_back(initials.substr(at, e - at)); at = e + 1; }
            const int todayIdx = p->date.valid ? prog::weekdayMon0(p->date.day) : -1;
            const int monday = p->date.day - (todayIdx < 0 ? 0 : todayIdx);
            const float span = std::min(64.f, (rw - 48) / 7), dx0 = rx + 24 + dotR, dy = y0 + streakH - 22 - dotR;
            for (int i = 0; i < 7; ++i) {
                const float dcx = dx0 + i * span;
                if (i < (int)d.size()) gfx::text(g, ui::F_TINY, d[i], dcx, dy - dotR - tH - 4, ui::alpha(i == todayIdx ? ui::TEXT : ui::MUTED, a), 1);
                const bool on = p->date.valid && p->activeOn(monday + i);
                if (on) gfx::vgrad(g, dcx - dotR, dy - dotR, 2 * dotR, 2 * dotR, ui::alpha(rgb(0xffd23f), a), ui::alpha(rgb(0xff7a00), a), dotR);
                else circle(g, dcx, dy, dotR, ui::alpha(ui::SURFACE2, a));
                if (on) check(g, dcx, dy, dotR * 0.8f, ui::alpha(ui::INK, a));
                if (i == todayIdx) gfx::rect(g, dcx - 3, dy + dotR + 5, 6, 6, ui::alpha(ui::TEXT, a), 3);
            }
        }
        // Meta diária
        float y2 = y0 + streakH + 16;
        const float goalH = std::max(118.f, 22 + bH + sH + 30);
        card(g, rx, y2, rw, goalH, a);
        {
            const float gcx = rx + 24 + 40, gcy = y2 + goalH / 2;
            const float f = clamp01(float(p->todayXp) / prog::DAILY_GOAL);
            ring(g, gcx, gcy, 36, f, ui::alpha(p->goalDone ? rgb(0x4ade80) : ui::A1, a), ui::alpha(ui::SURFACE2, a), 4);
            gfx::text(g, ui::F_H2, std::to_string(std::min(p->todayXp, 999)), gcx, gcy - g.fonts[ui::F_H2].lineH / 2, ui::alpha(ui::TEXT, a), 1);
            const float tx = gcx + 60;
            gfx::text(g, ui::F_BODY, tr(K::ProgDailyGoal), tx, y2 + 22, ui::alpha(ui::TEXT, a));
            string line = std::to_string(std::min(p->todayXp, prog::DAILY_GOAL)) + " / " + std::to_string(prog::DAILY_GOAL) + " " + tr(K::ProgXp) + " · " + tr(K::ProgToday);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, line, rx + rw - tx - 20), tx, y2 + 26 + bH, ui::alpha(p->goalDone ? rgb(0x4ade80) : ui::MUTED, a));
        }
        // Guia ou próximo desbloqueio
        float y3 = y2 + goalH + 16;
        const float h3 = y0 + H - y3;
        if (h3 < 80) return;
        card(g, rx, y3, rw, h3, a);
        if (p->guideActive()) {
            gfx::text(g, ui::F_BODY, string(tr(K::ProgGuide)) + "  " + std::to_string(p->guideCount()) + "/" + std::to_string(prog::STEP_COUNT), rx + 24, y3 + 18, ui::alpha(ui::TEXT, a));
            float sy = y3 + 24 + bH;
            const float lh = std::max(26.f, sH + 6);
            for (int i = 0; i < prog::STEP_COUNT && sy + lh < y3 + h3 - 8; ++i) {
                const bool done = p->guide & (1u << i);
                circle(g, rx + 36, sy + lh / 2, 9, ui::alpha(done ? rgb(0x4ade80) : ui::SURFACE2, a));
                if (done) check(g, rx + 36, sy + lh / 2, 7, ui::alpha(ui::INK, a));
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(stepKey(i)), rw - 120), rx + 56, sy + (lh - sH) / 2, ui::alpha(done ? ui::MUTED : ui::TEXT, a));
                if (!done) gfx::text(g, ui::F_SMALL, "+20", rx + rw - 24, sy + (lh - sH) / 2, ui::alpha(rgb(0xffd23f), a), 2);
                sy += lh;
            }
        } else {
            gfx::text(g, ui::F_BODY, tr(K::ProgNextUnlock), rx + 24, y3 + 18, ui::alpha(ui::TEXT, a));
            int bestLv = 1000, cat = -1, idx = -1;
            for (int c = 0; c < prog::CAT_COUNT; ++c)
                for (int i = 0; i < prog::catCount(c); ++i) { const int lv = prog::itemLevel(c, i); if (lv > level && lv < bestLv) { bestLv = lv; cat = c; idx = i; } }
            const float iy = y3 + 30 + bH + 22;
            if (cat >= 0) {
                itemIcon(g, cat, idx, rx + 44, iy, true, t, a);
                gfx::text(g, ui::F_BODY, prog::itemName(cat, idx, lang), rx + 80, iy - bH / 2, ui::alpha(ui::TEXT, a));
            }
            if (bestLv < 1000) gfx::text(g, ui::F_SMALL, string(tr(K::ProgLevel)) + " " + std::to_string(bestLv), rx + rw - 24, iy - sH / 2, ui::alpha(ui::MUTED, a), 2);
        }
    }

    void drawBoard(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a, rank::BoardId id) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        rank::Board b = net ? net->board(id) : rank::Board{};
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH;
        bool league = false;
        if (id == rank::WEEK && net) { rank::Board lb = net->board(rank::LEAGUE); if (lb.state == rank::READY && lb.league >= 0) { b = lb; league = true; } }
        if (league) {
            // Emblema e nome da liga; regras e quantos dias faltam.
            const auto& lg = prog::leagueInfo(b.league);
            shieldIcon(g, x0 + 12, y0 + sH / 2, 12, ui::alpha(rgb(lg.c1), a), ui::alpha(rgb(lg.c2), a));
            float lx = x0 + 32 + gfx::text(g, ui::F_SMALL, string(tr(K::ProgLeague)) + " " + lg.name.get(lang), x0 + 32, y0, ui::alpha(rgb(lg.c2), a));
            string rules;
            if (b.promote > 0) rules += fmtN(tr(K::ProgLeagueUp), b.promote);
            if (b.demote > 0) rules += (rules.empty() ? "" : ", ") + fmtN(tr(K::ProgLeagueDown), b.demote);
            const int left = p->date.valid ? 7 - prog::weekdayMon0(p->date.day) : 0;
            if (left > 0) rules += (rules.empty() ? "" : " · ") + fmtN(tr(K::ProgLeagueEnds), left);
            if (b.players <= 0) rules = tr(K::ProgLeagueWait);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, "  ·  " + rules, cw - (lx - x0) - 200), lx, y0, ui::alpha(ui::MUTED, a));
        } else
        gfx::text(g, ui::F_SMALL, tr(id == rank::WEEK ? K::ProgWeekReset : K::ProgGlobalNote), x0, y0, ui::alpha(ui::MUTED, a));
        {
            float hx = x0 + cw - gfx::textWidth(g, ui::F_SMALL, tr(K::ProgRefresh));
            gfx::text(g, ui::F_SMALL, tr(K::ProgRefresh), hx, y0, ui::alpha(ui::MUTED, a));
            buttonGlyph(g, hx - 34, y0 + (sH - 24) / 2, "X", XX);
        }
        const float listY = y0 + sH + 16, cx = x0 + cw / 2;
        if (b.state == rank::LOADING || b.state == rank::IDLE) {
            spinner(g, cx, listY + 120, 22, t);
            gfx::text(g, ui::F_BODY, tr(K::ProgLoading), cx, listY + 160, ui::alpha(ui::MUTED, a), 1);
            return;
        }
        if ((b.state == rank::OFFLINE || b.state == rank::NO_SERVER) && b.rows.empty()) {
            trophy(g, cx, listY + 110, 34, ui::alpha(ui::FAINT, a), ui::BG);
            gfx::text(g, ui::F_BODY, tr(b.state == rank::NO_SERVER ? K::ProgNoServer : K::ProgOffline), cx, listY + 160, ui::alpha(ui::MUTED, a), 1);
            return;
        }
        if (b.rows.empty()) {
            trophy(g, cx, listY + 110, 34, ui::alpha(ui::A1, a), ui::BG);
            gfx::text(g, ui::F_BODY, tr(K::ProgEmpty), cx, listY + 160, ui::alpha(ui::MUTED, a), 1);
            return;
        }
        const float tH = g.fonts[ui::F_TINY].lineH, rowH = std::max(52.f, bH + tH + 16), gap = 6;
        const float footH = sH + 20;
        const int fit = std::max(3, int((ui::H - 30 - footH - listY) / (rowH + gap)));
        std::vector<rank::Row> rows = b.rows;
        bool meShown = false; for (auto& r : rows) meShown = meShown || r.me;
        const bool addMe = !meShown && b.myRank > 0;
        const int maxTop = addMe ? fit - 1 : fit;
        if ((int)rows.size() > maxTop) rows.resize((size_t)maxTop);
        if (addMe) { rank::Row me; me.rank = b.myRank; me.name = p->displayName(); me.level = p->level(); me.score = b.myScore; me.streak = p->streak; me.me = true; rows.push_back(me); }
        for (auto& r : rows) if (r.me) { r.frame = p->frame; r.title = p->title; r.name = p->displayName(); }  // o meu, sempre atual
        for (auto& r : rows) if (r.me) { r.hearts = p->heartsGot; r.videos = p->videos; r.minutes = p->minutes; r.best = p->best; r.ach = p->ach; r.act = p->activeWeek(); }
        shownRows = rows; boardSel = std::clamp(boardSel, 0, (int)rows.size() - 1);
        float y = listY;
        const uint32_t medals[3] = {0xffd23f, 0xd4d4d8, 0xd08a4a};
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto& r = rows[i];
            const float appear = ui::fxOff() ? 1 : easeOut((float(SDL_GetTicks() - tabAt) - i * 35.f) / 260.f);
            const float ra = a * appear, rx = x0 + (1 - appear) * 24;
            if (addMe && i + 1 == rows.size()) { gfx::text(g, ui::F_SMALL, "· · ·", cx, y - 2, ui::alpha(ui::FAINT, ra), 1); y += sH; }
            if ((int)i == boardSel && !profOpen) {  // foco: A abre o perfil
                if (!ui::reduced()) gfx::rect(g, rx - 6, y - 6, cw + 12, rowH + 12, ui::alpha(ui::A1, 0.2f * ra), rowH / 2 + 6, 12);
                gfx::rect(g, rx - 3, y - 3, cw + 6, rowH + 6, ui::alpha(rgb(0xffffff), ra), rowH / 2 + 3);
            }
            gfx::rect(g, rx, y, cw, rowH, ui::alpha(r.me ? ui::mix(ui::SURFACE, ui::A1, 0.28f) : ui::SURFACE, ra), rowH / 2);
            if (r.me) gfx::rect(g, rx, y, 5, rowH, ui::alpha(ui::A1, ra), 2.5f);
            if (league) {  // zonas: sobem (verde) e descem (vermelho)
                const bool up = r.rank <= b.promote, down = b.demote > 0 && r.rank > b.players - b.demote;
                if (up) gfx::triangle(g, rx + cw - 12, y + rowH / 2 - 7, rx + cw - 18, y + rowH / 2 + 4, rx + cw - 6, y + rowH / 2 + 4, ui::alpha(rgb(0x4ade80), ra));
                if (down) gfx::triangle(g, rx + cw - 12, y + rowH / 2 + 7, rx + cw - 18, y + rowH / 2 - 4, rx + cw - 6, y + rowH / 2 - 4, ui::alpha(rgb(0xf87171), ra));
                if (up || down) gfx::rect(g, rx + 0.5f, y + 0.5f, cw - 1, rowH - 1, ui::alpha(up ? rgb(0x4ade80) : rgb(0xf87171), 0.16f * ra), rowH / 2, 1.5f);
            }
            const float my = y + rowH / 2;
            if (r.rank >= 1 && r.rank <= 3) {
                circle(g, rx + 34, my, 15, ui::alpha(rgb(medals[r.rank - 1]), ra));
                gfx::text(g, ui::F_SMALL, std::to_string(r.rank), rx + 34, my - sH / 2, ui::alpha(ui::INK, ra), 1);
            } else gfx::text(g, ui::F_SMALL, "#" + std::to_string(r.rank), rx + 34, my - sH / 2, ui::alpha(ui::MUTED, ra), 1);
            // Emblema: nível nas cores do rango, com a moldura do jogador
            const auto& rk = prog::rankInfo(prog::rankOf(std::max(1, r.level)));
            const string lv = std::to_string(r.level);
            const float ar = rowH / 2 - 9, acx = rx + 64 + ar + 2, lw = 2 * ar + 4;
            avatar(g, acx, my, ar, std::max(1, r.level), r.frame, r.me, t, ra, [&] {
                gfx::vgrad(g, acx - ar, my - ar, 2 * ar, 2 * ar, ui::alpha(rgb(rk.c2), ra), ui::alpha(rgb(rk.c1), ra), ar);
                gfx::text(g, ui::F_TINY, lv, acx, my - tH / 2, ui::alpha(ui::TEXT, ra), 1);
            });
            const string score = std::to_string(r.score) + " " + tr(K::ProgXp);
            const float scoreW = gfx::textWidth(g, ui::F_BODY, score);
            const string streak = std::to_string(r.streak);
            const float streakW = gfx::textWidth(g, ui::F_SMALL, streak) + 30;
            string name = r.name + (r.me ? string("  (") + tr(K::ProgYou) + ")" : "");
            const float nameW = cw - 64 - lw - 30 - scoreW - streakW - 50 - (r.hearts > 0 ? 60 : 0), nx = rx + 64 + lw + 16;
            const auto& ti = prog::titleInfo(std::clamp(r.title, 0, prog::TITLE_COUNT - 1));
            const float ny = my - (bH + tH + 2) / 2;
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, name, nameW), nx, ny, ui::alpha(ui::TEXT, ra));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, ti.name.get(lang), nameW), nx, ny + bH + 2, ui::alpha(rgb(ti.color), ra));
            gfx::text(g, ui::F_BODY, score, rx + cw - (league ? 30 : 22), my - bH / 2, ui::alpha(r.me ? ui::TEXT : rgb(0xffd23f), ra), 2);
            if (r.hearts > 0) {
                const string hs = std::to_string(r.hearts);
                const float hx = rx + cw - 22 - scoreW - streakW - 6 - (gfx::textWidth(g, ui::F_SMALL, hs) + 34);
                heart(g, hx + 9, my, 7, ui::alpha(rgb(0xff4d8d), ra));
                gfx::text(g, ui::F_SMALL, hs, hx + 21, my - sH / 2, ui::alpha(ui::MUTED, ra));
            }
            if (r.streak > 0) {
                const float fx = rx + cw - 22 - scoreW - streakW - 6;
                flame(g, fx + 8, my, 7, ui::alpha(rgb(0xff7a00), ra), ui::alpha(rgb(0xffd23f), ra), 0);
                gfx::text(g, ui::F_SMALL, streak, fx + 20, my - sH / 2, ui::alpha(ui::MUTED, ra));
            }
            y += rowH + gap;
        }
        if (b.players > 0) {
            string foot = b.myRank > 0 ? string(tr(K::ProgYourPlace)) + ": #" + std::to_string(b.myRank) + "  ·  " + std::to_string(b.players) + " " + tr(K::ProgPlayers)
                                       : std::to_string(b.players) + " " + tr(K::ProgPlayers);
            gfx::text(g, ui::F_SMALL, foot, x0, ui::H - 30 - sH, ui::alpha(ui::MUTED, a));
        }
        {
            const char* lb = tr(K::ProgSeeProfile);
            const float lw2 = gfx::textWidth(g, ui::F_SMALL, lb);
            gfx::text(g, ui::F_SMALL, lb, x0 + cw - lw2, ui::H - 30 - sH, ui::alpha(ui::MUTED, a));
            buttonGlyph(g, x0 + cw - lw2 - 34, ui::H - 30 - sH + (sH - 24) / 2, "A", XA);
        }
    }

    // ----- Perfil de um jogador (A na lista) e corações -----
    std::vector<rank::Row> shownRows; int boardSel = 0;
    bool profOpen = false; int profIdx = 0; rank::Row prof; uint64_t profAt = 0, heartAt = 0, heartMsgAt = 0; K heartMsg = K::None; bool heartBusy = false;
    void openProfile(int i) {
        if (i < 0 || i >= (int)shownRows.size()) return;
        profIdx = i; prof = shownRows[(size_t)i]; profOpen = true; profAt = SDL_GetTicks(); heartAt = 0; heartMsg = K::None; heartBusy = false;
        play(uisound::SELECT);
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
    void profileInput(Input& in) {
        const int n = (int)shownRows.size();
        if (in.hit(Input::B)) { profOpen = false; play(uisound::BACK); return; }
        if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (profIdx > 0) { boardSel = profIdx - 1; openProfile(profIdx - 1); } else play(uisound::BUMP); }
        if (in.hit(Input::RIGHT)) { if (profIdx + 1 < n) { boardSel = profIdx + 1; openProfile(profIdx + 1); } else play(uisound::BUMP); }
        if (in.hit(Input::A)) giveHeart();
    }
    void drawProfile(gfx::Gfx& g, i18n::Lang lang, double t) {
        if (!profOpen) return;
        pollHeart();
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const float k = ui::fxOff() ? 1 : easeOut(float(now - profAt) / 300.f);
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH, hH = g.fonts[ui::F_H2].lineH, bH = g.fonts[ui::F_BODY].lineH;
        const Color gold = rgb(0xffd23f), pink = rgb(0xff4d8d);
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.78f * k}, 0);
        const float P = std::min(940.f, ui::W - 60), PH = std::min(640.f, ui::H - 40), L = (ui::W - P) / 2, T = (ui::H - PH) / 2 + (1 - k) * 30;
        gfx::shadow(g, L, T + 12, P, PH, 28, 40, 0.7f * k);
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, k), 26);
        // faixa no topo com as cores do posto
        const auto& rk = prog::rankInfo(prog::rankOf(std::max(1, prof.level)));
        gfx::hgrad(g, L, T, P, 118, ui::alpha(rgb(rk.c1), 0.85f * k), ui::alpha(ui::mix(rgb(rk.c2), ui::A1, 0.5f), 0.85f * k), 26);
        gfx::rect(g, L, T + 92, P, 26, ui::alpha(ui::SURFACE, k), 0);
        gfx::vgrad(g, L, T + 60, P, 34, Color{0, 0, 0, 0}, ui::alpha(ui::SURFACE, 0.6f * k), 0);
        // avatar: nível no círculo do posto, com a moldura
        const float ar = 50, acx = L + 44 + ar, acy = T + 92;
        circle(g, acx, acy, ar + 6, ui::alpha(ui::SURFACE, k));
        avatar(g, acx, acy, ar, std::max(1, prof.level), prof.frame, prof.me, t, k, [&] {
            gfx::vgrad(g, acx - ar, acy - ar, 2 * ar, 2 * ar, ui::alpha(rgb(rk.c2), k), ui::alpha(rgb(rk.c1), k), ar);
            gfx::text(g, ui::F_H2, std::to_string(std::max(1, prof.level)), acx, acy - hH / 2, ui::alpha(ui::TEXT, k), 1);
        });
        const float nx = acx + ar + 24, nw = L + P - 40 - nx;
        const string name = prof.name + (prof.me ? string("  (") + tr(K::ProgYou) + ")" : "");
        gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, name, nw), nx, T + 100, ui::alpha(ui::TEXT, k));
        const auto& ti = prog::titleInfo(std::clamp(prof.title, 0, prog::TITLE_COUNT - 1));
        string sub = string(ti.name.get(lang)) + "  ·  " + rk.name.get(lang) + "  ·  #" + std::to_string(prof.rank);
        gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, sub, nw), nx, T + 104 + hH, ui::alpha(rgb(ti.color), k));
        // quatro números
        const float sy = T + 178, gap = 12, cw4 = (P - 80 - 3 * gap) / 4, ch = sH + hH + tH + 60;
        auto stat = [&](int i, const string& label, const string& value, const string& foot) {
            const float x = L + 40 + i * (cw4 + gap);
            gfx::rect(g, x, sy, cw4, ch, ui::alpha(ui::SURFACE2, k), 16);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, label, cw4 - 28), x + 16, sy + 12, ui::alpha(ui::MUTED, k));
            gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, value, cw4 - 28), x + 16, sy + 16 + sH, ui::alpha(ui::TEXT, k));
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, foot, cw4 - 28), x + 16, sy + 22 + sH + hH, ui::alpha(ui::FAINT, k));
            return x;
        };
        const float x0s = stat(0, tr(K::ProfStreak), fmtN(tr(K::ProfDays), prof.streak), fmtN(tr(K::ProfBest), std::max(prof.best, prof.streak)));
        if (prof.streak > 0) flame(g, x0s + cw4 - 26, sy + 24, 10, ui::alpha(rgb(0xff7a00), k), ui::alpha(gold, k), t);
        for (int d = 0; d < 7; ++d) {  // últimos 7 dias, hoje à direita
            const bool on = (prof.act >> (6 - d)) & 1;
            gfx::rect(g, x0s + 16 + d * 17, sy + ch - 24, 13, 13, ui::alpha(on ? rgb(0xf97316) : rgb(0x3a3a42), k), 4);
        }
        stat(1, tr(K::ProfPoints), std::to_string(prof.score) + " " + tr(K::ProgXp), "");
        stat(2, tr(K::ProfVideos), std::to_string(prof.videos), fmtN(tr(K::ProfMinutes), prof.minutes));
        int achN = 0; for (int i = 0; i < prog::ACH_COUNT; ++i) achN += (prof.ach >> i) & 1;
        stat(3, tr(K::ProfAch), std::to_string(achN) + " / " + std::to_string(prog::ACH_COUNT), "");
        // conquistas ganhas (até 10)
        const float by = sy + ch + 22, leftW = P - 80 - 320 - 20;
        gfx::text(g, ui::F_SMALL, tr(K::ProfAch), L + 40, by, ui::alpha(ui::MUTED, k));
        {
            float mx = L + 40 + 22; const float my = by + sH + 34; int shown = 0;
            for (int i = prog::ACH_COUNT - 1; i >= 0 && shown < 10; --i) {  // as mais novas e difíceis primeiro
                if (!((prof.ach >> i) & 1)) continue;
                if (mx + 22 > L + 40 + leftW) break;
                const auto& in = prog::achInfo(i);
                const float ap = ui::fxOff() ? 1 : easeOut((float(now - profAt) - 200 - shown * 60) / 300.f);
                (void)in;
                if (ap > 0.05f) medalAt(g, i, true, 1, mx, my, 21 * ap, false, t, k, false);
                mx += 52; ++shown;
            }
            if (!shown) gfx::text(g, ui::F_BODY, tr(K::ProfAchNone), L + 40, my - bH / 2, ui::alpha(ui::FAINT, k));
        }
        // corações
        const float hx = L + P - 40 - 320, hy = by - 6, hw = 320, hh = L + P > 0 ? (T + PH - 70) - hy : 0;
        gfx::vgrad(g, hx, hy, hw, hh, ui::alpha(rgb(0x3a0d22), k), ui::alpha(ui::SURFACE2, k), 18);
        gfx::rect(g, hx + 0.5f, hy + 0.5f, hw - 1, hh - 1, ui::alpha(pink, 0.22f * k), 18, 1.2f);
        const float beat = ui::reduced() ? 0 : std::max(0.f, float(std::sin(t * 6))) * 0.12f, pop = heartAt && now - heartAt < 500 ? 0.4f * (1 - (now - heartAt) / 500.f) : 0;
        if (!ui::reduced()) circle(g, hx + 40, hy + 42, 26, ui::alpha(pink, 0.18f * k), 12);
        heart(g, hx + 40, hy + 40, 18 * (1 + beat + pop), ui::alpha(pink, k));
        gfx::text(g, ui::F_H2, std::to_string(prof.hearts), hx + 74, hy + 22, ui::alpha(ui::TEXT, k));
        gfx::text(g, ui::F_TINY, tr(K::ProgHearts), hx + 74 + gfx::textWidth(g, ui::F_H2, std::to_string(prof.hearts)) + 8, hy + 22 + hH - tH - 4, ui::alpha(ui::MUTED, k));
        const int cyc = prof.hearts % 10;
        for (int i = 0; i < 10; ++i) gfx::rect(g, hx + 20 + i * 28.5f, hy + 76, 24, 8, ui::alpha(i < cyc ? pink : rgb(0x3a3a42), k), 4);
        gfx::text(g, ui::F_TINY, prof.me ? string(tr(K::ProgHeartsRule)) : fmtN(tr(K::ProgHeartsLeft), 10 - cyc), hx + 20, hy + 92, ui::alpha(ui::MUTED, k));
        const bool given = prof.me || p->gaveHeart(prof.id);
        const char* bl = tr(K::ProgGiveHeart);
        const float bw = gfx::textWidth(g, ui::F_SMALL, bl) + 92, bxx = hx + (hw - bw) / 2, byy = hy + hh - 52 - 16;
        if (heartMsg != K::None && (now - heartMsgAt < 2600 || heartBusy || given)) {
            const char* m = tr(heartMsg == K::None ? K::ProgHeartAlready : heartMsg);
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, m, hw - 30), hx + hw / 2, byy + (52 - sH) / 2, ui::alpha(heartMsg == K::ProgHeartSent ? pink : ui::MUTED, k), 1);
        } else if (given) gfx::text(g, ui::F_SMALL, tr(prof.me ? K::ProgHeartSelf : K::ProgHeartAlready), hx + hw / 2, byy + (52 - sH) / 2, ui::alpha(ui::MUTED, k), 1);
        else notices::bigButton(g, bxx, byy, "A", XA, bl, true, k);
        // corações subindo depois de enviar
        if (heartAt && !ui::reduced() && now - heartAt < 1400) {
            for (int i = 0; i < 9; ++i) {
                const float ph = clamp01((now - heartAt - i * 45) / 1100.f); if (ph <= 0) continue;
                const float dx = std::sin(i * 2.4f) * 70 * ph, dy = -150 * easeOut(ph);
                heart(g, hx + 40 + dx, hy + 40 + dy, 10 * (1 - 0.5f * ph), ui::alpha(pink, k * (1 - ph)));
            }
        }
        // dicas
        float fx = L + 40; const float fy = T + PH - 46;
        if (!given) fx = hintRow(g, fx, fy, "A", XA, tr(K::ProgGiveHeart), k);
        if (shownRows.size() > 1) fx = hintRow(g, fx, fy, "<>", XG, tr(K::ProfOther), k);
        hintRow(g, fx, fy, "B", XB, tr(K::Close), k);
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
            const prog::Fx fx = prog::effectInfo(idx).fx;
            const Color c = ui::alpha(unlocked ? ui::A2 : ui::FAINT, a);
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

    void drawItems(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        float secY[prog::CAT_COUNT] = {};
        auto list = tiles(g, x0, 0, cw, secY);
        // Rolagem: mantém o item escolhido visível.
        float selTop = 0, selBottom = 0;
        for (auto& tl : list) if (tl.id == sel) { selTop = tl.y; selBottom = tl.y + tl.h; }
        const float viewH = ui::H - 30 - y0;
        float target = scrollY;
        if (selBottom - target > viewH) target = selBottom - viewH;
        if (selTop - target < sectionH(g) + 4) target = std::max(0.f, selTop - sectionH(g) - 4);
        if (sel != SEASONAL_ID && sel % 100 < 6) target = 0;
        scrollY += (target - scrollY) * ui::ease(0.25f);
        const float oy = y0 - scrollY;
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const K heads[prog::CAT_COUNT] = {K::ProgAccent, K::ProgEffect, K::ProgFrame, K::ProgTitle, K::ProgBarSkin, K::ProgSaver};
        int got = 0, total = 0;
        for (int c = 0; c < prog::CAT_COUNT; ++c) for (int i = 0; i < prog::catCount(c); ++i) { ++total; got += p->unlocked(c, i); }
        for (int c = 0; c < prog::CAT_COUNT; ++c) {
            if (c != itemCat) continue;
            const float hy = oy + secY[c];
            if (hy < y0 - 40 || hy > ui::H) continue;
            const float hw = gfx::text(g, ui::F_BODY, tr(heads[c]), x0, hy, ui::alpha(ui::TEXT, a));
            if (c == prog::CAT_BAR) gfx::text(g, ui::F_SMALL, tr(K::ProgBarNote), x0 + hw + 14, hy + 3, ui::alpha(ui::MUTED, a));
            if (c == prog::CAT_SAVER) gfx::text(g, ui::F_SMALL, tr(K::ProgSaverNote), x0 + hw + 14, hy + 3, ui::alpha(ui::MUTED, a));
            const int cg = p->collected(c), cn = prog::catCount(c);
            gfx::text(g, ui::F_SMALL, std::to_string(cg) + " / " + std::to_string(cn) + "   ·   " + std::to_string(got) + " / " + std::to_string(total), x0 + cw, hy + 3,
                      ui::alpha(cg == cn ? rgb(0xffd23f) : ui::MUTED, a), 2);
        }
        for (auto& tl : list) {
            const float x = tl.x, y = tl.y + oy, w = tl.w, h = tl.h;
            if (y + h < y0 - 60 || y > ui::H) continue;
            const bool focus = tl.id == sel;
            if (focus) {
                if (!ui::reduced()) gfx::rect(g, x - 6, y - 6, w + 12, h + 12, ui::alpha(ui::A1, 0.25f * a), 18, 12);
                gfx::rect(g, x - 3, y - 3, w + 6, h + 6, ui::alpha(rgb(0xffffff), a), 17);
            }
            gfx::rect(g, x, y, w, h, ui::alpha(focus ? ui::SURFACE2 : ui::SURFACE, a), 14);
            if (tl.id == SEASONAL_ID) {
                gfx::text(g, ui::F_BODY, tr(K::ProgSeasonal), x + 20, y + (h - g.fonts[ui::F_BODY].lineH) / 2, ui::alpha(ui::TEXT, a));
                const float sw = 54, sh = 30, sx = x + w - sw - 18, sy = y + (h - sh) / 2;
                gfx::rect(g, sx, sy, sw, sh, ui::alpha(p->seasonal ? rgb(0x4ade80) : ui::FAINT, a), sh / 2);
                circle(g, p->seasonal ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - 4, ui::alpha(rgb(0xffffff), a));
                continue;
            }
            const int cat = tl.id / 100, idx = tl.id % 100, need = prog::itemLevel(cat, idx);
            const bool unlocked = p->unlocked(cat, idx), used = p->equippedC(cat) == idx;
            const float icx = x + 32, icy = y + h / 2;
            const auto& rar = prog::rarityInfo(prog::itemRarity(cat, idx));
            gfx::rect(g, x + 4, y + 10, 3, h - 20, ui::alpha(rgb(rar.color), (unlocked ? 0.9f : 0.35f) * a), 1.5f);
            itemIcon(g, cat, idx, icx, icy, unlocked, t, a);
            if (!unlocked) lock(g, icx + 14, icy + 12, 10, ui::alpha(ui::TEXT, a), ui::alpha(ui::SURFACE, a));
            const float tx = x + 62, tw = w - 70, ty = y + (h - sH - tH - 4) / 2;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, prog::itemName(cat, idx, lang), tw), tx, ty, ui::alpha(unlocked ? ui::TEXT : ui::MUTED, a));
            string status = used ? tr(K::ProgInUse) : unlocked ? rar.name.get(lang) : need == prog::LV_CHEST ? string(tr(K::ProgWhyChest))
                          : need == prog::LV_PASS ? string(tr(K::ProgPass)) : need == 0 || (cat == prog::CAT_FRAME && prog::frameInfo(idx).season) ? string(tr(K::ProgSeasonEvent))
                          : string(tr(K::ProgLevel)) + " " + std::to_string(need);
            if (!status.empty()) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, status, tw), tx, ty + sH + 4, ui::alpha(used ? rgb(0x4ade80) : unlocked ? rgb(rar.color) : ui::FAINT, a));
            if (used) { circle(g, x + w - 14, y + 14, 9, ui::alpha(rgb(0x4ade80), a)); check(g, x + w - 14, y + 14, 7, ui::alpha(ui::INK, a)); }
        }
    }
};
}  // namespace progui
