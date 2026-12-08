#pragma once
// Telas do progresso (incluído em main.cpp depois de notices.hpp; usa gfx, ui, Input, buttonGlyph, spinner e K):
//  - ProgressUI: tela "Progreso" do menu lateral com abas Perfil / Semana / Top global / Objetos (LB/RB).
//  - Boas-vindas: explica EXP, racha e rangos e começa a guia (+25 EXP).
//  - Cartão da guia: canto inferior direito, mostra o passo atual e quanto vale.
//  - Avisos "+20 EXP" e "¡Subiste de nivel!" (no player ficam na fila até sair do vídeo).
//  - Partículas da tela inicial: efeito escolhido ou o da data comemorativa (neve, corações, morcegos...).
// Pensado para o Xenon: só retângulos e triângulos, no máximo ~24 partículas, nada com animações desligadas.
#include <cmath>
#include <string>
#include <vector>
#include "progress.hpp"
#include "rank.hpp"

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
// Anel de progresso feito de pontos (o gfx não tem arcos).
inline void ring(gfx::Gfx& g, float cx, float cy, float r, float frac, Color on, Color off, float dot) {
    const int n = 36;
    for (int i = 0; i < n; ++i) {
        float a = -1.5707963f + i * 6.2831853f / n;
        circle(g, cx + std::cos(a) * r, cy + std::sin(a) * r, dot, (i + 0.5f) / n <= frac ? on : off);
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
    struct Toast { int xp = 0; prog::Reason why = prog::R_DAILY; int level = 0, oldLevel = 0; int season = 0; uint64_t at = 0; };
    std::vector<Toast> queue;
    Toast cur; bool showing = false;
    int greetSeason = 0;
    // Guia
    int lastStep = -1; uint64_t stepAt = 0;
    uint64_t submitAt = 0; int submitted = -1;

    void play(uisound::Kind k, float pitch = 1) { if (sound) sound->play(k, pitch); }
    static constexpr int TAB_COUNT = 4;

    void show() {
        open = true; tab = 0; sel = p ? p->accent : 0; openAt = tabAt = SDL_GetTicks(); scrollY = 0;
        if (p) p->step(prog::STEP_OPEN_PROGRESS);
        sync(true);
        play(uisound::SELECT);
    }
    void close() { open = false; play(uisound::BACK); }
    // Envia a EXP ao ranking: ao abrir a tela, a cada 10 min se mudou, e 30 s depois de abrir o app.
    void sync(bool now = false) {
        if (!p || !net || !p->welcomed) return;
        uint64_t t = SDL_GetTicks();
        if (!now && (t - submitAt < 600000 || submitted == p->xp) && !(submitAt == 0 && t > 30000)) return;
        submitAt = t; submitted = p->xp;
        rank::Snapshot s; s.uid = p->uid; s.key = p->key; s.name = p->name; s.xp = p->xp; s.level = p->level();
        s.streak = p->streak; s.week = p->week; s.weekXp = p->weekXp; s.version = version;
        net->submit(s);
        if (now) { net->request(rank::WEEK, true); net->request(rank::GLOBAL, true); }
    }

    // ----- Itens (aba Objetos): layout comum ao desenho e à navegação -----
    struct Tile { float x, y, w, h; int id; };
    static constexpr int SEASONAL_ID = prog::ACCENT_COUNT + prog::EFFECT_COUNT;
    float sectionH(gfx::Gfx& g) const { return g.fonts[ui::F_BODY].lineH + 12; }
    float tileH(gfx::Gfx& g) const { return std::max(70.f, g.fonts[ui::F_SMALL].lineH + g.fonts[ui::F_TINY].lineH + 26); }
    std::vector<Tile> tiles(gfx::Gfx& g, float x0, float y0, float w, float* secY = nullptr) const {
        std::vector<Tile> out;
        const int cols = w < 900 ? 4 : 6; const float gap = 12, tw = (w - gap * (cols - 1)) / cols, th = tileH(g);
        float y = y0 + sectionH(g);
        if (secY) secY[0] = y0;
        for (int i = 0; i < prog::ACCENT_COUNT; ++i) out.push_back({x0 + (i % cols) * (tw + gap), y + (i / cols) * (th + gap), tw, th, i});
        y += ((prog::ACCENT_COUNT + cols - 1) / cols) * (th + gap) + 14;
        if (secY) secY[1] = y;
        y += sectionH(g);
        for (int i = 0; i < prog::EFFECT_COUNT; ++i) out.push_back({x0 + (i % cols) * (tw + gap), y + (i / cols) * (th + gap), tw, th, prog::ACCENT_COUNT + i});
        y += ((prog::EFFECT_COUNT + cols - 1) / cols) * (th + gap) + 14;
        out.push_back({x0, y, std::min(w, 560.f), std::max(56.f, g.fonts[ui::F_BODY].lineH + 22), SEASONAL_ID});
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
        auto setTab = [&](int t) { t = (t + TAB_COUNT) % TAB_COUNT; if (t == tab) return; tab = t; tabAt = SDL_GetTicks(); scrollY = 0; play(uisound::MOVE);
                                   if (net) { if (tab == 1) net->request(rank::WEEK); if (tab == 2) net->request(rank::GLOBAL); } if (tab == 3) sel = p->accent; };
        if (in.hit(Input::LB)) setTab(tab - 1);
        if (in.hit(Input::RB)) setTab(tab + 1);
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
                else if (sel < prog::ACCENT_COUNT) {
                    if (p->unlockedAccent(sel)) { p->accent = sel; p->dirty = true; accentDirty = true; play(uisound::SELECT); } else play(uisound::BUMP);
                } else {
                    int e = sel - prog::ACCENT_COUNT;
                    if (p->unlockedEffect(e)) { p->effect = e; p->dirty = true; play(uisound::SELECT); } else play(uisound::BUMP);
                }
            }
        } else {
            if (in.fired[Input::LEFT]) { in.hit(Input::LEFT); if (tab == 0) { in.clear(); return 2; } setTab(tab - 1); }
            if (in.hit(Input::RIGHT)) setTab(tab + 1);
            if (tab == 0 && in.hit(Input::Y)) { p->rename(lang, SDL_GetPerformanceCounter()); submitted = -1; sync(true); play(uisound::SELECT); }
            if ((tab == 1 || tab == 2) && net && in.hit(Input::Y)) { net->request(tab == 1 ? rank::WEEK : rank::GLOBAL, true); play(uisound::SELECT); }
        }
        in.clear();
        return 1;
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
    void pump(bool canShow) {
        if (!p) return;
        for (auto& e : p->events) {
            bool levelUp = e.level > e.oldLevel;
            if (!levelUp && !queue.empty() && queue.back().level <= queue.back().oldLevel && !queue.back().season) { queue.back().xp += e.xp; continue; }  // um aviso só com a soma
            Toast t; t.xp = e.xp; t.why = e.why; t.level = e.level; t.oldLevel = e.oldLevel; queue.push_back(t);
        }
        p->events.clear();
        if (greetSeason) { Toast t; t.season = greetSeason; queue.insert(queue.begin(), t); greetSeason = 0; }
        const uint64_t now = SDL_GetTicks();
        if (showing && now - cur.at > holdMs(cur)) showing = false;
        if (!showing && canShow && !queue.empty()) {
            cur = queue.front(); queue.erase(queue.begin()); cur.at = now; showing = true;
            if (cur.season || cur.level > cur.oldLevel) play(uisound::UPD_READY); else play(uisound::ON, 1.2f);
        }
        if (!canShow && showing && now - cur.at > 600) showing = false;  // abriu um vídeo: o resto espera
    }
    static uint64_t holdMs(const Toast& t) { return t.season || t.level > t.oldLevel ? 4200 : 2600; }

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
        default: return K::ProgWhyGift;
        }
    }
    static K stepKey(int s) {
        const K keys[] = {K::ProgStep0, K::ProgStep1, K::ProgStep2, K::ProgStep3, K::ProgStep4};
        return keys[std::clamp(s, 0, 4)];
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
                for (int i = 0; i < prog::ACCENT_COUNT && sub.empty(); ++i) { int lv = prog::accentInfo(i).level; if (lv > cur.oldLevel && lv <= cur.level) sub = string(tr(K::ProgUnlocked)) + ": " + prog::accentInfo(i).name.get(lang); }
                for (int i = 0; i < prog::EFFECT_COUNT && sub.empty(); ++i) { int lv = prog::effectInfo(i).level; if (lv > cur.oldLevel && lv <= cur.level) sub = string(tr(K::ProgUnlocked)) + ": " + prog::effectInfo(i).name.get(lang); }
                if (sub.empty()) sub = "+" + std::to_string(cur.xp) + " " + tr(K::ProgXp);
                const auto& rk = prog::rankInfo(r1); c1 = rgb(rk.c1); c2 = rgb(rk.c2);
            }
            const float tw = std::max(gfx::textWidth(g, ui::F_H2, title), gfx::textWidth(g, ui::F_SMALL, sub));
            const float w = std::min(ui::W - 80, tw + 150), h = g.fonts[ui::F_H2].lineH + g.fonts[ui::F_SMALL].lineH + 34;
            const float x = (ui::W - w) / 2, y = 22 - (1 - in) * 30;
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
        const string amount = "+" + std::to_string(cur.xp) + " " + tr(K::ProgXp);
        const string why = tr(reasonKey(cur.why));
        const float h = std::max(56.f, g.fonts[ui::F_BODY].lineH + 26);
        const float w = gfx::textWidth(g, ui::F_BODY, amount) + gfx::textWidth(g, ui::F_SMALL, why) + h + 48;
        const float x = ui::W - w - 28 + (1 - in) * 60, y = 22;
        gfx::shadow(g, x, y + 6, w, h, h / 2, 24, 0.5f * a);
        gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, 0.97f * a), h / 2);
        const float cx = x + h / 2, cy = y + h / 2;
        circle(g, cx, cy, h / 2 - 8, ui::alpha(rgb(0xffd23f), a));
        star(g, cx, cy, h / 2 - 15, ui::alpha(rgb(0xffffff), a));
        float tx = x + h + 4;
        tx += gfx::text(g, ui::F_BODY, amount, tx, cy - g.fonts[ui::F_BODY].lineH / 2, ui::alpha(rgb(0xffd23f), a)) + 12;
        gfx::text(g, ui::F_SMALL, why, tx, cy - g.fonts[ui::F_SMALL].lineH / 2, ui::alpha(ui::MUTED, a));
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
        const float artH = 150, PH = std::min(720.f - 32, 30 + artH + titleH + 16 + 4 * rowH + 24 + 52 + 30);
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
        y += 16;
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

        if (tab == 0) drawProfile(g, lang, t, x0, top + slide, cw, kt);
        else if (tab == 1 || tab == 2) drawBoard(g, lang, t, x0, top + slide, cw, kt, tab == 1 ? rank::WEEK : rank::GLOBAL);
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
        // Abas
        const K names[TAB_COUNT] = {K::ProgProfile, K::ProgWeekly, K::ProgGlobal, K::ProgItems};
        const float th = std::max(40.f, g.fonts[ui::F_SMALL].lineH + 16), ty = 104;
        float tx = x0 + buttonGlyph(g, x0, ty + (th - 24) / 2, "LB", XG) + 12;
        float selX = 0, selW = 0;
        float xs[TAB_COUNT], ws[TAB_COUNT];
        for (int i = 0; i < TAB_COUNT; ++i) { ws[i] = gfx::textWidth(g, ui::F_SMALL, tr(names[i])) + 40; xs[i] = tx; tx += ws[i] + 8; }
        selX = xs[tab]; selW = ws[tab];
        if (tabX < 0) { tabX = selX; tabW = selW; }
        tabX += (selX - tabX) * ui::ease(0.3f); tabW += (selW - tabW) * ui::ease(0.3f);
        for (int i = 0; i < TAB_COUNT; ++i) gfx::rect(g, xs[i], ty, ws[i], th, ui::SURFACE, th / 2);
        gfx::hgrad(g, tabX, ty, tabW, th, ui::A1, ui::A2, th / 2);
        for (int i = 0; i < TAB_COUNT; ++i) gfx::text(g, ui::F_SMALL, tr(names[i]), xs[i] + ws[i] / 2, ty + (th - g.fonts[ui::F_SMALL].lineH) / 2, i == tab ? ui::TEXT : ui::MUTED, 1);
        buttonGlyph(g, tx + 4, ty + (th - 24) / 2, "RB", XG);
    }

    void card(gfx::Gfx& g, float x, float y, float w, float h, float a) { gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE, a), 20); }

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
        float y = y0 + 26;
        const float er = std::min(62.f, H * 0.14f);
        emblem(g, cx, y + er, er, level, t, a, true);
        y += 2 * er + 14;
        gfx::text(g, ui::F_H2, rank.name.get(lang), cx, y, ui::alpha(rgb(rank.c2), a), 1); y += g.fonts[ui::F_H2].lineH + 4;
        gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, p->name, lw - 40), cx, y, ui::alpha(ui::MUTED, a), 1); y += bH + 18;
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
        {
            const float hy = y0 + H - 40;
            float hx = x0 + 24 + buttonGlyph(g, x0 + 24, hy, "Y", XY) + 10;
            gfx::text(g, ui::F_SMALL, tr(K::ProgRename), hx, hy + (24 - sH) / 2, ui::alpha(ui::MUTED, a));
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
            int bestLv = 1000, accent = -1, effect = -1;
            for (int i = 0; i < prog::ACCENT_COUNT; ++i) if (prog::accentInfo(i).level > level && prog::accentInfo(i).level < bestLv) { bestLv = prog::accentInfo(i).level; accent = i; effect = -1; }
            for (int i = 0; i < prog::EFFECT_COUNT; ++i) if (prog::effectInfo(i).level > level && prog::effectInfo(i).level < bestLv) { bestLv = prog::effectInfo(i).level; effect = i; accent = -1; }
            const float iy = y3 + 30 + bH + 22;
            if (accent >= 0) {
                const auto& ac = prog::accentInfo(accent);
                gfx::hgrad(g, rx + 24, iy - 20, 40, 40, ui::alpha(rgb(ac.c1), a), ui::alpha(rgb(ac.c2), a), 20);
                gfx::text(g, ui::F_BODY, ac.name.get(lang), rx + 80, iy - bH / 2, ui::alpha(ui::TEXT, a));
            } else if (effect >= 0) {
                star(g, rx + 44, iy, 18, ui::alpha(ui::A2, a));
                gfx::text(g, ui::F_BODY, prog::effectInfo(effect).name.get(lang), rx + 80, iy - bH / 2, ui::alpha(ui::TEXT, a));
            }
            if (bestLv < 1000) gfx::text(g, ui::F_SMALL, string(tr(K::ProgLevel)) + " " + std::to_string(bestLv), rx + rw - 24, iy - sH / 2, ui::alpha(ui::MUTED, a), 2);
        }
    }

    void drawBoard(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a, rank::BoardId id) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        rank::Board b = net ? net->board(id) : rank::Board{};
        const float sH = g.fonts[ui::F_SMALL].lineH, bH = g.fonts[ui::F_BODY].lineH;
        gfx::text(g, ui::F_SMALL, tr(id == rank::WEEK ? K::ProgWeekReset : K::ProgGlobalNote), x0, y0, ui::alpha(ui::MUTED, a));
        {
            float hx = x0 + cw - gfx::textWidth(g, ui::F_SMALL, tr(K::ProgRefresh));
            gfx::text(g, ui::F_SMALL, tr(K::ProgRefresh), hx, y0, ui::alpha(ui::MUTED, a));
            buttonGlyph(g, hx - 34, y0 + (sH - 24) / 2, "Y", XY);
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
        const float rowH = std::max(44.f, bH + 14), gap = 6;
        const float footH = sH + 20;
        const int fit = std::max(3, int((ui::H - 30 - footH - listY) / (rowH + gap)));
        std::vector<rank::Row> rows = b.rows;
        bool meShown = false; for (auto& r : rows) meShown = meShown || r.me;
        const bool addMe = !meShown && b.myRank > 0;
        const int maxTop = addMe ? fit - 1 : fit;
        if ((int)rows.size() > maxTop) rows.resize((size_t)maxTop);
        if (addMe) { rank::Row me; me.rank = b.myRank; me.name = p->name; me.level = p->level(); me.score = b.myScore; me.streak = p->streak; me.me = true; rows.push_back(me); }
        float y = listY;
        const uint32_t medals[3] = {0xffd23f, 0xd4d4d8, 0xd08a4a};
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto& r = rows[i];
            const float appear = ui::fxOff() ? 1 : easeOut((float(SDL_GetTicks() - tabAt) - i * 35.f) / 260.f);
            const float ra = a * appear, rx = x0 + (1 - appear) * 24;
            if (addMe && i + 1 == rows.size()) { gfx::text(g, ui::F_SMALL, "· · ·", cx, y - 2, ui::alpha(ui::FAINT, ra), 1); y += sH; }
            gfx::rect(g, rx, y, cw, rowH, ui::alpha(r.me ? ui::mix(ui::SURFACE, ui::A1, 0.28f) : ui::SURFACE, ra), rowH / 2);
            if (r.me) gfx::rect(g, rx, y, 5, rowH, ui::alpha(ui::A1, ra), 2.5f);
            const float my = y + rowH / 2;
            if (r.rank >= 1 && r.rank <= 3) {
                circle(g, rx + 34, my, 15, ui::alpha(rgb(medals[r.rank - 1]), ra));
                gfx::text(g, ui::F_SMALL, std::to_string(r.rank), rx + 34, my - sH / 2, ui::alpha(ui::INK, ra), 1);
            } else gfx::text(g, ui::F_SMALL, "#" + std::to_string(r.rank), rx + 34, my - sH / 2, ui::alpha(ui::MUTED, ra), 1);
            // Nível com as cores do rango
            const auto& rk = prog::rankInfo(prog::rankOf(std::max(1, r.level)));
            const string lv = std::to_string(r.level);
            const float lw = std::max(34.f, gfx::textWidth(g, ui::F_TINY, lv) + 18), lh = g.fonts[ui::F_TINY].lineH + 8;
            gfx::hgrad(g, rx + 64, my - lh / 2, lw, lh, ui::alpha(rgb(rk.c1), ra), ui::alpha(rgb(rk.c2), ra), lh / 2);
            gfx::text(g, ui::F_TINY, lv, rx + 64 + lw / 2, my - g.fonts[ui::F_TINY].lineH / 2, ui::alpha(ui::TEXT, ra), 1);
            const string score = std::to_string(r.score) + " " + tr(K::ProgXp);
            const float scoreW = gfx::textWidth(g, ui::F_BODY, score);
            const string streak = std::to_string(r.streak);
            const float streakW = gfx::textWidth(g, ui::F_SMALL, streak) + 30;
            string name = r.name + (r.me ? string("  (") + tr(K::ProgYou) + ")" : "");
            gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, name, cw - 64 - lw - 30 - scoreW - streakW - 50), rx + 64 + lw + 14, my - bH / 2, ui::alpha(ui::TEXT, ra));
            gfx::text(g, ui::F_BODY, score, rx + cw - 22, my - bH / 2, ui::alpha(r.me ? ui::TEXT : rgb(0xffd23f), ra), 2);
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
    }

    void drawItems(gfx::Gfx& g, i18n::Lang lang, double t, float x0, float y0, float cw, float a) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        float secY[2] = {};
        auto list = tiles(g, x0, 0, cw, secY);
        // Rolagem: mantém o item escolhido visível.
        float selTop = 0, selBottom = 0;
        for (auto& tl : list) if (tl.id == sel) { selTop = tl.y; selBottom = tl.y + tl.h; }
        const float viewH = ui::H - 30 - y0;
        float target = scrollY;
        if (selBottom - target > viewH) target = selBottom - viewH;
        if (selTop - target < sectionH(g) + 4) target = std::max(0.f, selTop - sectionH(g) - 4);
        if (sel < 6) target = 0;
        scrollY += (target - scrollY) * ui::ease(0.25f);
        const float oy = y0 - scrollY;
        const float sH = g.fonts[ui::F_SMALL].lineH, tH = g.fonts[ui::F_TINY].lineH;
        const int level = p->level();
        gfx::text(g, ui::F_BODY, tr(K::ProgAccent), x0, oy + secY[0], ui::alpha(ui::TEXT, a));
        gfx::text(g, ui::F_BODY, tr(K::ProgEffect), x0, oy + secY[1], ui::alpha(ui::TEXT, a));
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
            const bool isAccent = tl.id < prog::ACCENT_COUNT;
            const int idx = isAccent ? tl.id : tl.id - prog::ACCENT_COUNT;
            const int need = isAccent ? prog::accentInfo(idx).level : prog::effectInfo(idx).level;
            const bool unlocked = level >= need, used = isAccent ? p->accent == idx : p->effect == idx;
            const float icx = x + 32, icy = y + h / 2;
            if (isAccent) {
                const auto& ac = prog::accentInfo(idx);
                gfx::hgrad(g, icx - 18, icy - 18, 36, 36, ui::alpha(rgb(ac.c1), unlocked ? a : 0.35f * a), ui::alpha(rgb(ac.c2), unlocked ? a : 0.35f * a), 18);
            } else {
                const prog::Fx fx = prog::effectInfo(idx).fx;
                const Color c = ui::alpha(unlocked ? ui::A2 : ui::FAINT, a);
                circle(g, icx, icy, 18, ui::alpha(ui::BG, a));
                if (fx == prog::FX_NONE) gfx::rect(g, icx - 10, icy - 1.5f, 20, 3, c, 1.5f);
                else if (fx == prog::FX_BUBBLES) { circle(g, icx - 4, icy + 3, 7, ui::alpha(c, 0.5f)); circle(g, icx + 6, icy - 6, 4, ui::alpha(c, 0.7f)); }
                else if (fx == prog::FX_STARS) { star(g, icx - 4, icy + 2, 9, c); star(g, icx + 8, icy - 7, 5, c); }
                else if (fx == prog::FX_FIREFLIES) { circle(g, icx, icy, 9, ui::alpha(rgb(0xfde047), unlocked ? 0.35f * a : 0.1f * a), 8); circle(g, icx, icy, 3, ui::alpha(unlocked ? rgb(0xfef9c3) : ui::FAINT, a)); }
                else if (fx == prog::FX_SNOW) { circle(g, icx - 6, icy - 4, 3.5f, c); circle(g, icx + 5, icy + 1, 4.5f, c); circle(g, icx - 1, icy + 8, 2.5f, c); }
                else if (fx == prog::FX_PETALS) { gfx::rect(g, icx - 10, icy - 6, 14, 8, c, 4); gfx::rect(g, icx, icy + 2, 11, 7, ui::alpha(c, 0.7f), 3.5f); }
                else if (fx == prog::FX_CONFETTI) { gfx::rect(g, icx - 10, icy - 8, 6, 4, c, 1); gfx::rect(g, icx + 2, icy - 2, 7, 4, ui::alpha(unlocked ? rgb(0x4ade80) : ui::FAINT, a), 1); gfx::rect(g, icx - 5, icy + 5, 5, 4, ui::alpha(unlocked ? rgb(0x60a5fa) : ui::FAINT, a), 1); }
                else if (fx == prog::FX_HEARTS) heart(g, icx, icy - 2, 8, c);
                else if (fx == prog::FX_AURORA) gfx::hgrad(g, icx - 14, icy - 6, 28, 12, ui::alpha(ui::A1, unlocked ? a : 0.3f * a), ui::alpha(rgb(0x22d3ee), unlocked ? a : 0.3f * a), 6);
            }
            if (!unlocked) lock(g, icx + 14, icy + 12, 10, ui::alpha(ui::TEXT, a), ui::alpha(ui::SURFACE, a));
            const string name = isAccent ? prog::accentInfo(idx).name.get(lang) : prog::effectInfo(idx).name.get(lang);
            const float tx = x + 62, tw = w - 70;
            const float ty = y + (h - sH - tH - 4) / 2;
            gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, name, tw), tx, ty, ui::alpha(unlocked ? ui::TEXT : ui::MUTED, a));
            string status = used ? tr(K::ProgInUse) : unlocked ? "" : string(tr(K::ProgLevel)) + " " + std::to_string(need);
            if (!status.empty()) gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, status, tw), tx, ty + sH + 4, ui::alpha(used ? rgb(0x4ade80) : ui::FAINT, a));
            if (used) { circle(g, x + w - 14, y + 14, 9, ui::alpha(rgb(0x4ade80), a)); check(g, x + w - 14, y + 14, 7, ui::alpha(ui::INK, a)); }
        }
        (void)t;
    }
};
}  // namespace progui
