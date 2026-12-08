#pragma once
#include "ui.hpp"
// Janela "¡Gracias por actualizar!": aparece uma vez na primeira abertura depois de uma atualização
// (settings.seenBuild < buildId). Painel com mola, raios girando atrás de um coração que pulsa, check que se
// desenha, confete com gravidade, versão nova num chip, novidades em cascata (salvas quando a atualização
// ficou pronta) e botões: A "¡A disfrutar!", X "Más confeti" (cada toque solta outra rajada com som).
// Com animações reduzidas não há partículas; desligadas, tudo vai direto ao destino.

namespace updates {
struct Thanks {
    using Sp = UI::Sp;
    bool open = false, pending = false;
    string version;
    std::vector<Change> changes;  // versões que este reinício trouxe, da mais nova à mais antiga
    std::vector<string> notes;
    std::vector<char> noteHead;  // 1 = título de versão, 2 = continuação de uma nota
    int notesTop = 0;
    static constexpr int NOTE_ROWS = 6;
    i18n::Lang language = i18n::Lang::EN;
    float width = -1, fontH = -1;
    uisound::Player* sound = nullptr;
    int rewardXp = 0;  // EXP ganha por atualizar (0 = sem sessão: não mostra)
    uint64_t openAt = 0, pressAt = 0, bursts[4] = {}, lastDraw = 0;
    int focus = 0, pressed = -1, burstCount = 0, rowsShown = NOTE_ROWS;
    // Cuadro lento (la consola tarda en el primer cuadro de la ventana): la animación salta al final y sin efectos, para
    // que título, notas y botones se vean aunque los cuadros sigan lentos.
    bool snap = false;
    Sp panel, focusX, focusW;

    static uint64_t clock() { return SDL_GetTicks(); }
    void play(uisound::Kind k, float pitch = 1) { if (sound) sound->play(k, pitch); }
    static string file(const string& dir) { return dir + "update-notes.txt"; }

    // Guarda versão e novidades quando a atualização fica pronta: depois do reinício o manifesto não está à mão.
    // Pulando versões, guarda as novidades de cada uma (v= abre uma versão; en/pt/es seguem).
    static void save(const string& dir, const Manifest& app) {
        FILE* f = std::fopen(file(dir).c_str(), "w");
        if (!f) return;
        auto line = [&](const char* key, string v) {
            for (auto& c : v) if (c == '\n' || c == '\r') c = ' ';
            std::fprintf(f, "%s=%s\n", key, v.c_str());
        };
        line("version", app.version);
        std::vector<Change> list = app.history;
        if (list.empty()) list.push_back(Change{app.build, app.version, app.notesEn, app.notesPt, app.notesEs});
        for (const auto& c : list) { line("v", c.version); line("en", c.notesEn); line("pt", c.notesPt); line("es", c.notesEs); }
        std::fclose(f);
    }
    // Prepara a janela; abre quando a Home estiver livre (depois da intro).
    void begin(const string& dir, const char* current) {
        pending = true; version = current;
        if (FILE* f = std::fopen(file(dir).c_str(), "r")) {
            char buf[4096];
            string saved;
            while (std::fgets(buf, sizeof buf, f)) {
                string s = buf;
                while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
                size_t eq = s.find('=');
                if (eq == string::npos) continue;
                string k = s.substr(0, eq), v = s.substr(eq + 1);
                if (k == "version") saved = v;
                else if (k == "v") { changes.push_back({}); changes.back().version = v; }
                else if (changes.empty()) changes.push_back({});  // formato da 4.5.2: uma versão, sem "v="
                else if (k == "en") changes.back().notesEn = v;
                else if (k == "pt") changes.back().notesPt = v;
                else if (k == "es") changes.back().notesEs = v;
            }
            std::fclose(f);
            // Novidades de outra versão (atualização aplicada por fora) não valem para esta.
            for (auto& c : changes) if (c.version.empty()) c.version = saved;
            if (saved != version) changes.clear();
            std::remove(file(dir).c_str());
        }
    }
    void show() {
        pending = false; open = true; openAt = clock(); focus = 0; pressed = -1; burstCount = 0; lastDraw = 0; snap = false;
        burst(); play(uisound::UPD_READY);
    }
    void burst() { bursts[burstCount % 4] = clock(); ++burstCount; }
    void close() { open = false; play(uisound::BACK); }
    bool showing() const { return open || panel.x > 0.02f; }

    // Botões: 0 = A "¡A disfrutar!" (fecha), 1 = X "Más confeti".
    bool input(Input& in) {
        if (!open) return false;
        auto fire = [&](int i) {
            pressed = i; pressAt = clock();
            if (i == 0) close();
            else { burst(); play(uisound::UPD_READY, 0.9f + 0.05f * float(burstCount % 5)); }
        };
        const int maxTop = std::max(0, int(notes.size()) - rowsShown);
        if (in.hit(Input::UP)) { if (notesTop > 0) { --notesTop; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::DOWN)) { if (notesTop < maxTop) { ++notesTop; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::LEFT)) { if (focus > 0) { --focus; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::RIGHT)) { if (focus < 1) { ++focus; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::A)) fire(focus);
        else if (in.hit(Input::X)) { focus = 1; fire(1); }
        else if (in.hit(Input::B) || in.hit(Input::START)) close();
        in.clear();
        return true;
    }

    void layout(gfx::Gfx& g, i18n::Lang lang) {
        if (lang == language && width == ui::W && fontH == g.fonts[ui::F_SMALL].lineH) return;
        language = lang; width = ui::W; fontH = g.fonts[ui::F_SMALL].lineH;
        notes.clear(); noteHead.clear(); notesTop = 0;
        const float noteW = std::min(780.f, ui::W - 80) - 120;
        for (const auto& c : changes) {
            if (notes.size() >= 120) break;
            const string& text = lang == i18n::Lang::PT && !c.notesPt.empty() ? c.notesPt : lang == i18n::Lang::ES && !c.notesEs.empty() ? c.notesEs : c.notesEn;
            if (changes.size() > 1) { notes.push_back(c.version); noteHead.push_back(1); }  // várias versões: título de cada uma
            size_t at = 0;
            while (at < text.size() && notes.size() < 120) {
                size_t end = text.find(". ", at);
                end = end == string::npos ? text.size() : end + 1;
                string item = text.substr(at, end - at);
                while (!item.empty() && (item[0] == ' ' || item[0] == '-')) item.erase(0, 1);
                if (!item.empty()) {  // 0 = início da nota (com marcador), 2 = continuação da mesma nota
                    int part = 0;
                    for (auto& l : gfx::wrap(g, ui::F_SMALL, item, noteW, 2)) { notes.push_back(l); noteHead.push_back(part++ ? 2 : 0); }
                }
                at = end + 1;
            }
        }
    }

    // Coração desenhado com dois círculos e um triângulo.
    static void heart(gfx::Gfx& g, float cx, float cy, float s, Color c) {
        float r = s * 0.3f;
        gfx::rect(g, cx - 2 * r, cy - 1.6f * r, 2 * r, 2 * r, c, r);
        gfx::rect(g, cx, cy - 1.6f * r, 2 * r, 2 * r, c, r);
        gfx::triangle(g, cx - 1.93f * r, cy - 0.25f * r, cx + 1.93f * r, cy - 0.25f * r, cx, cy + 1.9f * r, c);
    }

    void draw(gfx::Gfx& g, i18n::Lang lang) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = clock();
        if (open) {
            if (lastDraw && now - lastDraw > 150 && !snap) { snap = true; LOG("gracias: cuadro de %u ms, ventana sin animacion", unsigned(now - lastDraw)); }
            lastDraw = now;
        }
        const bool calm = ui::reduced() || snap, still = ui::fxOff() || snap;
        float t = float(now) / 1000.f, st = float(now - openAt) / 1000.f;
        panel.step(open ? 1.f : 0.f, 0.13f, 0.68f);
        if (still) panel.x = open ? 1.f : 0.f;
        if (!showing()) return;
        if (still) st = 10;
        layout(g, lang);
        const float k = std::clamp(panel.x, 0.f, 1.2f), vis = UI::clamp01(panel.x);
        auto in = [&](float delay) { return still ? 1.f : UI::clamp01((st - delay) / 0.35f) * vis; };
        const Color A = rgb(0xff0f3c), B = rgb(0xff8a3d), G = rgb(0x22c55e);

        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.74f * vis}, 0);
        // Alto según las fuentes de verdad (texto grande, SD): cabecera + título + versión + notas + botones, y las notas
        // pierden filas hasta que el panel quepa en la pantalla con margen.
        const float lineH = std::max(26.f, g.fonts[ui::F_SMALL].lineH + 2), titleH = g.fonts[ui::F_H2].lineH + 10;
        const float base = 232 + titleH + 46 + (rewardXp > 0 ? 50.f : 0.f), buttonsH = 16 + 52 + 24, room = 720 - 32;
        int fitRows = NOTE_ROWS;
        while (fitRows > 1 && base + 62 + float(fitRows) * lineH + buttonsH > room) --fitRows;
        rowsShown = fitRows;
        const int rows = std::min<int>(int(notes.size()), fitRows), top = std::clamp(notesTop, 0, std::max(0, int(notes.size()) - rows));
        const float notesH = notes.empty() ? 0.f : 62 + float(rows) * lineH;
        const float P = std::min(780.f, ui::W - 80), PH = base + notesH + buttonsH, L = (ui::W - P) / 2, T = std::max(16.f, (720 - PH) / 2) + (1 - k) * 70;
        if (!calm) gfx::rect(g, L - 30, T - 30, P + 60, PH + 60, ui::alpha(A, (0.12f + 0.05f * std::sin(t * 2)) * vis), 60, 60);
        gfx::shadow(g, L, T + 12, P, PH, 26, 34, 0.6f * vis);
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, vis), 24);
        // Faixa de cor que corre no topo.
        {
            float sh = calm ? 0.5f : std::fmod(t * 0.4f, 1.f);
            gfx::hgrad(g, L + 28, T, P - 56, 5, ui::alpha(ui::mix(A, B, sh), vis), ui::alpha(ui::mix(B, G, sh), vis), 2.5f);
        }
        if (vis < 0.05f) return;

        // Herói: raios girando, aro que pulsa, coração que bate e o check verde.
        const float cx = ui::W / 2, cy = T + 128, R = 70;
        if (!calm) for (int i = 0; i < 12; ++i) {
            float a = t * 0.5f + float(i) * 3.14159265f / 6, a2 = a + 0.13f;
            gfx::triangle(g, cx, cy, cx + std::cos(a) * R * 1.75f, cy + std::sin(a) * R * 1.75f, cx + std::cos(a2) * R * 1.75f,
                          cy + std::sin(a2) * R * 1.75f, ui::alpha(i % 2 ? B : A, 0.10f * in(0.1f)));
        }
        float pop = UI::outBack(st / 0.55f) * vis, beat = calm ? 1 : 1 + 0.06f * std::max(0.f, std::sin(t * 6.3f)) * (std::fmod(t, 1.2f) < 0.5f ? 1 : 0);
        if (!calm) { float p = std::fmod(t * 0.6f, 1.f); gfx::arc(g, cx, cy, R + p * 30, 3, 1, ui::alpha(A, 0.35f * (1 - p) * vis), ui::alpha(B, 0.35f * (1 - p) * vis)); }
        float r2 = R * pop * beat;
        gfx::vgrad(g, cx - r2, cy - r2, 2 * r2, 2 * r2, ui::alpha(A, vis), ui::alpha(rgb(0xb3002a), vis), r2);
        heart(g, cx, cy - 4, 96 * pop * beat, ui::alpha(ui::TEXT, vis));
        // Selo verde com o check, no canto do círculo.
        {
            float bp = UI::outBack((st - 0.45f) / 0.4f) * vis, bx = cx + R * 0.72f, by = cy + R * 0.72f, br = 24 * bp;
            if (br > 1) {
                gfx::rect(g, bx - br - 4, by - br - 4, 2 * br + 8, 2 * br + 8, ui::alpha(ui::SURFACE, vis), br + 4);
                gfx::vgrad(g, bx - br, by - br, 2 * br, 2 * br, rgb(0x4ade80), rgb(0x16a34a), br);
                UI::check(g, bx, by, 30 * bp, (st - 0.6f) / 0.5f, 5, ui::TEXT);
            }
        }
        // Estrelinhas orbitando.
        if (!calm) for (int i = 0; i < 5; ++i) {
            float a = t * (0.9f + 0.15f * i) + i * 1.256f, rr = R + 34 + 8 * std::sin(t * 2 + i);
            float sx = cx + std::cos(a) * rr, sy = cy + std::sin(a) * rr * 0.6f, z = 4 + 2 * std::sin(t * 4 + i);
            Color c = ui::alpha(i % 2 ? rgb(0xffd23f) : rgb(0xffffff), 0.8f * in(0.3f));
            gfx::rect(g, sx - z, sy - 1.2f, 2 * z, 2.4f, c, 1.2f);
            gfx::rect(g, sx - 1.2f, sy - z, 2.4f, 2 * z, c, 1.2f);
        }

        // Título, versão e novidades.
        float y = T + 232;
        {
            float a = in(0.35f), off = (1 - a) * 18;
            gfx::text(g, ui::F_H2, tr(K::ThanksTitle), cx, y + off, ui::alpha(ui::TEXT, a), 1);
            y += titleH;
        }
        {
            float a = in(0.5f);
            string label = string(tr(K::ThanksVersion)) + " ";
            float lw = gfx::textWidth(g, ui::F_SMALL, label), vw = gfx::textWidth(g, ui::F_BADGE, version) + 24, total = lw + vw;
            float x = cx - total / 2;
            gfx::text(g, ui::F_SMALL, label, x, y + 2, ui::alpha(ui::MUTED, a));
            float shine = calm ? 0 : std::fmod(t * 0.5f, 1.f);
            gfx::hgrad(g, x + lw, y, vw, 28, ui::alpha(ui::mix(A, B, shine), a), ui::alpha(ui::mix(B, A, shine), a), 14);
            gfx::text(g, ui::F_BADGE, version, x + lw + 12, y + 5, ui::alpha(ui::TEXT, a));
            y += 46;
        }
        if (rewardXp > 0) {  // recompensa por atualizar, em dourado
            float a = in(0.65f), pop = ui::fxOff() ? 1 : 0.8f + 0.2f * a;
            char line[96]; std::snprintf(line, sizeof line, tr(K::ThanksReward), rewardXp);
            const Color gold = rgb(0xffd23f), ink = rgb(0x1a1300);
            float pw = (gfx::textWidth(g, ui::F_SMALL, line) + 56) * pop, ph = 36 * pop, px = cx - pw / 2;
            if (!calm) gfx::rect(g, px - 6, y - 6, pw + 12, ph + 12, ui::alpha(gold, (0.15f + 0.08f * std::sin(t * 3)) * a), ph / 2 + 6, 10);
            gfx::hgrad(g, px, y, pw, ph, ui::alpha(rgb(0xffe58a), a), ui::alpha(gold, a), ph / 2);
            UI::starShape(g, px + 22, y + ph / 2, 8, ui::alpha(ink, a));
            gfx::text(g, ui::F_SMALL, line, px + 38, y + (ph - g.fonts[ui::F_SMALL].lineH) / 2, ui::alpha(ink, a));
            y += ph + 14;
        }
        if (!notes.empty()) {
            const float bh = 44 + float(rows) * lineH;
            float a = in(0.6f);
            gfx::rect(g, L + 32, y, P - 64, bh, ui::alpha(ui::SURFACE2, 0.7f * a), 16);
            string head = tr(K::UpdateNews);
            if (changes.size() > 1) head += " · " + std::to_string(changes.size()) + " " + tr(K::UpdateVersionsWord);
            gfx::text(g, ui::F_TINY, head, L + 52, y + 12, ui::alpha(B, a));
            if (int(notes.size()) > rows) {  // rola com ↑/↓: "+N" e a barra mostram o que falta
                char more[16]; std::snprintf(more, sizeof more, "+%d", int(notes.size()) - top - rows);
                if (int(notes.size()) > top + rows) gfx::text(g, ui::F_TINY, more, L + P - 52, y + 12, ui::alpha(ui::FAINT, a), 2);
                float trackY = y + 40, trackH = rows * lineH - 8, thumb = trackH * float(rows) / float(notes.size());
                float off = (trackH - thumb) * float(top) / float(std::max(1, int(notes.size()) - rows));
                gfx::rect(g, L + P - 46, trackY, 4, trackH, ui::alpha(ui::TEXT, 0.08f * a), 2);
                gfx::rect(g, L + P - 46, trackY + off, 4, thumb, ui::alpha(B, a), 2);
            }
            for (int i = 0; i < rows; ++i) {
                const size_t idx = size_t(top + i);
                float c = still ? 1 : UI::clamp01((st - 0.75f - 0.1f * float(i)) / 0.3f) * vis, ly = y + 38 + float(i) * lineH;
                if (noteHead[idx] == 1) {
                    float tw = gfx::textWidth(g, ui::F_BADGE, notes[idx]) + 20;
                    gfx::rect(g, L + 50 + (1 - c) * 20, ly + 2, tw, 22, ui::alpha(A, 0.25f * c), 11);
                    gfx::text(g, ui::F_BADGE, notes[idx], L + 60 + (1 - c) * 20, ly + 6, ui::alpha(ui::TEXT, c));
                    continue;
                }
                if (!noteHead[idx]) gfx::rect(g, L + 54, ly + 9, 6, 6, ui::alpha(G, c), 3);
                gfx::text(g, ui::F_SMALL, notes[idx], L + 72 + (1 - c) * 20, ly, ui::alpha(ui::TEXT, 0.9f * c));
            }
        }

        // Botões com foco de mola e onda ao apertar.
        const char* glyphs[2] = {"A", "X"};
        Color gcol[2] = {XA, XX};
        const char* labels[2] = {tr(K::ThanksGo), tr(K::ThanksConfetti)};
        const float bh = 52, byy = T + PH - 76;
        float xs[2], ws[2], total = 0;
        float pad = 92;
        for (int pass = 0; pass < 2; ++pass) {
            total = 0;
            for (int i = 0; i < 2; ++i) { ws[i] = gfx::textWidth(g, ui::F_SMALL, labels[i]) + pad; total += ws[i]; }
            if (total + 14 <= P - 48) break;
            pad = 64;
        }
        total += 14;
        xs[0] = cx - total / 2; xs[1] = xs[0] + ws[0] + 14;
        if (open) { focusX.step(xs[focus], 0.2f, 0.68f); focusW.step(ws[focus], 0.2f, 0.68f); }
        if (focusW.x < 1) { focusX.x = xs[focus]; focusW.x = ws[focus]; }
        for (int i = 0; i < 2; ++i) { float a = in(0.8f + 0.06f * i); gfx::rect(g, xs[i], byy + (1 - a) * 20, ws[i], bh, ui::alpha(ui::SURFACE2, a), bh / 2); }
        {
            float breathe = calm ? 0 : 2 * std::sin(t * 3.2f), fx = focusX.x - breathe / 2, fw = focusW.x + breathe, a = in(0.8f);
            if (!calm) gfx::rect(g, fx - 6, byy - 6, fw + 12, bh + 12, ui::alpha(A, 0.22f * a), bh / 2 + 6, 14);
            gfx::hgrad(g, fx, byy, fw, bh, ui::alpha(A, a), ui::alpha(B, a), bh / 2);
        }
        float pressK = pressed >= 0 ? UI::clamp01(float(now - pressAt) / 450.f) : 1;
        if (pressed >= 0 && pressK < 1 && !calm) {
            float bx = xs[pressed] + ws[pressed] / 2, r = 20 + pressK * ws[pressed] * 0.6f;
            gfx::rect(g, bx - r, byy + bh / 2 - r, 2 * r, 2 * r, {1, 1, 1, 0.3f * (1 - pressK)}, r);
        }
        for (int i = 0; i < 2; ++i) {
            float a = in(0.8f + 0.06f * i), off = (1 - a) * 20;
            float gw = buttonGlyph(g, xs[i] + 22, byy + 13 + off, glyphs[i], ui::alpha(gcol[i], a));
            gfx::text(g, ui::F_SMALL, labels[i], xs[i] + 22 + gw + 12, byy + 14 + off, ui::alpha(i == focus ? ui::TEXT : ui::MUTED, a));
        }

        // Confete: cada rajada sai do coração com velocidade e cor fixas por índice, gravidade e queda de opacidade.
        if (!calm) {
            const unsigned colors[6] = {0xff0f3c, 0xffd23f, 0x3ea6ff, 0x22c55e, 0xa78bfa, 0xff8a3d};
            for (int b = 0; b < std::min(burstCount, 4); ++b) {
                float bt = float(now - bursts[b]) / 1000.f;
                if (bt > 3.2f) continue;
                for (int i = 0; i < 44; ++i) {
                    float a = float(i) * 2.399963f + float(b), sp = 160 + float((i * 37 + b * 11) % 140);
                    float x = cx + std::cos(a) * sp * bt, yy = cy + std::sin(a) * sp * bt * 0.8f - 180 * bt + 300 * bt * bt;
                    float fade = UI::clamp01(1 - (bt - 2.2f)) * vis, z = 4 + float(i % 3), spin = std::sin(bt * 9 + i);
                    gfx::rect(g, x - z, yy - z * 0.6f * std::fabs(spin), 2 * z, std::max(1.5f, 1.2f * z * std::fabs(spin)), ui::alpha(rgb(colors[i % 6]), fade), 1.5f);
                }
            }
        }
    }
};
}
