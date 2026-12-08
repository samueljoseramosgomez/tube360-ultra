#pragma once
#include "service.hpp"
// Menu de atualização animado (mockups/actualizaciones-animadas.html): painel que entra com mola, borda de luz
// girando e aura na cor do estado, ilustração por estado (radar, presente, anel de progresso, escudo, check com
// confete, wifi cortado, X que treme), notas em cascata, passos, barra listrada com velocidade e tempo restante,
// botões grandes com foco (←/→) e sons que se movem no espaço conforme o modo de som (estéreo, amplo, 3D, 5.1).
// Com animações reduzidas não há partículas nem brilho; desligadas, tudo vai direto ao destino.

namespace updates {
struct UI {
    // Mola simples em passos de 60 Hz (o mesmo tempo a qualquer taxa de quadros).
    struct Sp {
        float x = 0, v = 0;
        void step(float target, float k = 0.16f, float damp = 0.74f) {
            if (ui::fxOff()) { x = target; v = 0; return; }
            float n = ui::dt60;
            while (n > 0) { float s = std::min(1.f, n); v = (v + (target - x) * k * s) * std::pow(damp, s); x += v * s; n -= s; }
        }
    };
    enum Action { DOWNLOAD, NOTES, CLOSE, CHECK, ASK_CANCEL, CANCEL, KEEP, RESTART, QUIT };
    // Depois de baixar, os passos ficam visíveis: Verificar assinatura 5 s, Guardar 4 s, e só então "pronto".
    static constexpr uint64_t VERIFY_MS = 5000, SAVE_MS = 4000;
    static constexpr uint64_t BANNER_MS = 20000;
    static constexpr int NOTE_ROWS = 6;  // linhas com as novidades expandidas (Y); ↑/↓ rolam o resto  // o aviso do Início some sozinho depois de 15 s
    struct Button { const char* glyph; Color color; K label; Action action; };

    Status status;
    unsigned revision = 0;
    bool open = false, large = false;
    string title, banner, installed, size;
    float width = 0;
    std::vector<string> messages, notes;
    std::vector<char> noteHead;  // 1 = título de versão (novidades acumuladas de várias versões)
    int notesTop = 0, versions = 0;
    i18n::Lang language = i18n::Lang::EN;
    uisound::Player* sound = nullptr;
    int rewardXp = 0;  // EXP por atualizar (Progresso); 0 = o aviso não fala de EXP

    State last = State::IDLE;
    bool seen = false, confirm = false, expanded = false, bannerSeen = false, restartRequested = false, closeRequested = false;
    uint64_t readyAt = 0; bool staged = false; int saveStage = 0;  // 1 verificando, 2 guardando (status mostrado como DOWNLOADING a 100%)
    uint64_t openAt = 0, stateAt = 0, pressAt = 0, bannerAt = 0;
    int focus = 0, pressed = -1, tickBucket = -1;
    Sp panel, focusX, focusW, shown, notesH, bannerK;
    float speed = 0, lastBytes = 0; uint64_t lastSample = 0;

    static uint64_t clock() { return SDL_GetTicks(); }
    void play(uisound::Kind k, float pitch = 1) { if (sound) sound->play(k, pitch); }
    bool verifying() const { return status.state == State::DOWNLOADING && status.progress >= 100; }

    void poll(Service& service, gfx::Gfx& g, i18n::Lang lang) {
        unsigned next = service.poll(status, revision);
        const uint64_t now = clock();
        // Teste visual no PC: XT_UPDATE_STATE=checking|available|downloading:42|verifying|ready|staged|current|offline|error abre o menu nesse estado.
        if (static const char* fake = std::getenv("XT_UPDATE_STATE"); fake) {
            string f = fake;
            Status s; s.app.build = buildId + 1; s.app.version = "4.5.0"; s.app.size = 12582912;
            s.app.notesEn = s.app.notesPt = s.app.notesEs = "Animated update menu with a gift, progress ring and confetti. Sounds that move around you in stereo, wide, 3D and 5.1. Big buttons with focus and ripple. Cancel asks before stopping the download. Home notice with a ringing bell.";
            s.state = f == "checking" ? State::CHECKING : f == "available" ? State::AVAILABLE : f.rfind("downloading", 0) == 0 || f == "verifying" ? State::DOWNLOADING
                    : f == "ready" || f == "staged" ? State::READY : f == "current" ? State::IDLE : f == "offline" ? State::CHECK_FAILED : State::ERROR;
            s.progress = f == "verifying" ? 100 : f.size() > 12 ? std::atoi(f.c_str() + 12) : 0;
            if (std::getenv("XT_UPDATE_HISTORY")) {  // pulando versões: 4.5.0 → 4.5.3
                s.app.version = "4.5.3";
                s.app.history = {{buildId + 3, "4.5.3", "x", "x", "SponsorBlock salta automáticamente por defecto. Al actualizar desde una versión antigua ves los cambios de todas las versiones."},
                                 {buildId + 2, "4.5.2", "x", "x", "Arreglado: A en Actualizaciones de la app vuelve a abrir el menú. RB va al grupo siguiente. Botón Reiniciar ahora."},
                                 {buildId + 1, "4.5.1", "x", "x", "Elige 30, 45 o 60 FPS en Configuración, Pantalla."}};
                s.app.build = buildId + 3;
            }
            if (f == "staged" && !seen) last = State::DOWNLOADING;  // staged: acabou de baixar (passos Verificar 5 s, Guardar 4 s)
            if (s.state == State::IDLE || s.state == State::CHECKING || s.state == State::CHECK_FAILED) s.app.build = 0;
            if (!std::getenv("XT_UPDATE_BANNER") && !open && !seen) openPanel();
            if (s.state != status.state || s.progress != status.progress || !status.app.build != !s.app.build) { status = s; next = revision + 1; }
            else next = revision;
        }
        // Pronto logo depois de baixar: segura a tela em Verificar e depois em Guardar antes de mostrar o fim. Só no
        // momento da passagem DOWNLOADING → READY; um "pronto" que já vinha de antes aparece direto.
        bool dirty = false;
        if (status.state == State::READY && !readyAt) { readyAt = now; staged = last == State::DOWNLOADING; }
        if (readyAt && staged) {
            const uint64_t el = now - readyAt;
            const int want = el < VERIFY_MS ? 1 : el < VERIFY_MS + SAVE_MS ? 2 : 0;
            if (want) {
                if (status.state != State::DOWNLOADING || status.progress != 100 || saveStage != want) {
                    status.state = State::DOWNLOADING; status.progress = 100; saveStage = want; dirty = true;
                }
            } else { if (saveStage) { status.state = State::READY; saveStage = 0; dirty = true; } staged = false; }
        }
        if (!saveStage && status.state != State::READY) readyAt = 0;
        if (next != revision || dirty || lang != language || width != ui::W || large != ui::large) {
            revision = next; language = lang; width = ui::W; large = ui::large;
            float content = std::min(712.f, ui::W - 160);
            installed = gfx::ellipsize(g, ui::F_SMALL, string(i18n::get(lang, K::UpdateInstalled)) + appVersion + " · #" + std::to_string(buildId), content);
            char bytes[48]; std::snprintf(bytes, sizeof(bytes), "%.1f MiB", status.app.size / 1048576.);
            size = bytes;
            auto full = status.app.build ? string(i18n::get(lang, K::UpdateAvailable)) + status.app.version : string(i18n::get(lang, K::Updates));
            title = full;
            auto notice = status.state == State::READY ? string(i18n::get(lang, K::UpdateReady)) : full;
            banner = gfx::ellipsize(g, ui::F_SMALL, notice, 360);
            auto pick = [&](const string& en, const string& pt, const string& es) -> const string& {
                return lang == i18n::Lang::PT && !pt.empty() ? pt : lang == i18n::Lang::ES && !es.empty() ? es : en;
            };
            // Cada frase (ou linha) vira um item da lista de novidades.
            const auto before = notes;  // a rolagem só volta ao topo se as novidades mudarem
            notes.clear(); noteHead.clear();
            float noteW = std::min(860.f, ui::W - 80) - 128;
            auto add = [&](const string& text, size_t cap) {
                size_t at = 0;
                while (at < text.size() && notes.size() < cap) {
                    size_t end = text.find_first_of("\n", at), dot = text.find(". ", at);
                    if (dot != string::npos && (end == string::npos || dot < end)) end = dot + 1;
                    if (end == string::npos) end = text.size();
                    string item = text.substr(at, end - at);
                    while (!item.empty() && (item[0] == ' ' || item[0] == '-')) item.erase(0, 1);
                    if (!item.empty()) for (auto& line : gfx::wrap(g, ui::F_SMALL, item, noteW, 3)) { notes.push_back(line); noteHead.push_back(0); }
                    at = end + 1;
                }
            };
            // Pulando versões: as novidades de cada uma, da mais nova à mais antiga, com o número da versão como título.
            versions = int(status.app.history.size());
            if (versions > 1) for (const auto& c : status.app.history) {
                if (notes.size() >= 120) break;
                notes.push_back(c.version); noteHead.push_back(1);
                add(pick(c.notesEn, c.notesPt, c.notesEs), 120);
            }
            else add(pick(status.app.notesEn, status.app.notesPt, status.app.notesEs), 12);
            if (notes != before) notesTop = 0;
            K key = status.state == State::IDLE ? K::UpdateCurrent : status.state == State::CHECK_FAILED ? K::UpdateCheckFailed : status.state == State::CHECKING ? K::UpdateChecking
                  : status.state == State::READY ? K::UpdateReopenNote : status.state == State::ERROR ? (status.error == "setup" ? K::UpdateSetup : K::UpdateFailed)
                  : status.state == State::DOWNLOADING ? (saveStage == 2 ? K::UpdateSaving : status.progress >= 100 ? K::UpdateVerifying : K::UpdateDownloading) : K::UpdateNextStart;
            messages = gfx::wrap(g, ui::F_SMALL, i18n::get(lang, key), std::min(860.f, ui::W - 80) - 330, 3);
        }
        // Mudança de estado: reinicia as entradas da ilustração e toca o som do novo estado (só com o menu aberto).
        if (!seen || status.state != last) {
            const State was = last;
            last = status.state; stateAt = now; seen = true; confirm = false;
            focus = 0;
            if (open) {
                if (status.state == State::AVAILABLE && was == State::CHECKING) play(uisound::UPD_FOUND);
                else if (status.state == State::IDLE && was == State::CHECKING) play(uisound::UPD_CURRENT);
                else if (status.state == State::READY) play(uisound::UPD_READY);
                else if (status.state == State::ERROR || status.state == State::CHECK_FAILED) play(uisound::UPD_ERROR);
            }
            tickBucket = -1; speed = 0; lastSample = 0;
        }
        if (status.state == State::DOWNLOADING) {
            int bucket = std::min(status.progress, 100) / 10;
            if (bucket != tickBucket) { if (tickBucket >= 0 && open) play(uisound::UPD_TICK, 0.9f + 0.006f * float(status.progress)); tickBucket = bucket; }
            float bytes = float(status.app.size) * float(std::min(status.progress, 100)) / 100.f;
            if (!lastSample) { lastSample = now; lastBytes = bytes; }
            else if (now - lastSample >= 500) {
                float inst = (bytes - lastBytes) * 1000.f / float(now - lastSample);
                speed = speed <= 0 ? inst : speed * 0.7f + inst * 0.3f;
                lastSample = now; lastBytes = bytes;
            }
        }
        // Aviso no Início: aparece uma vez com o sino e o som de "encontrada".
        if (status.app.build && !bannerSeen) { bannerSeen = true; bannerAt = now; if (!open) play(uisound::UPD_FOUND); }
    }
    string settingsValue(i18n::Lang) const { return status.app.build ? status.app.version : string(appVersion); }
    bool showing() const { return open || panel.x > 0.02f; }
    bool bannerVisible() const { return status.app.build && bannerSeen && clock() - bannerAt < BANNER_MS; }
    void openPanel() { open = true; openAt = clock(); focus = 0; confirm = false; expanded = false; pressed = -1; play(uisound::UPD_OPEN); }
    void show(Service& service) { openPanel(); service.requestCheck(); }
    void close(bool sound = true) { open = false; confirm = false; if (sound) play(uisound::BACK); }

    std::vector<Button> buttons() const {
        std::vector<Button> b;
        const bool more = notes.size() > 3;
        switch (status.state) {
        case State::AVAILABLE:
            b.push_back({"A", XA, K::UpdateDownload, DOWNLOAD});
            if (more) b.push_back({"Y", XY, expanded ? K::UpdateSeeLess : K::UpdateSeeAll, NOTES});
            b.push_back({"B", XB, K::UpdateLater, CLOSE});
            break;
        case State::DOWNLOADING:
            if (saveStage) { b.push_back({"B", XB, K::Back, CLOSE}); break; }  // já baixou: nada a cancelar
            if (confirm) { b.push_back({"A", XA, K::UpdateKeep, KEEP}); b.push_back({"B", XB, K::UpdateCancelYes, CANCEL}); }
            else b.push_back({"B", XB, K::Cancel, ASK_CANCEL});
            break;
        case State::READY:
            b.push_back({"A", XA, K::UpdateCloseApp, QUIT});  // fecha; o usuário abre de novo e a versão nova se instala
            if (more) b.push_back({"Y", XY, expanded ? K::UpdateSeeLess : K::UpdateSeeAll, NOTES});
            b.push_back({"B", XB, K::UpdateLater, CLOSE});
            break;
        case State::ERROR:
            b.push_back({"A", XA, K::UpdateRetry, DOWNLOAD});
            b.push_back({"X", XX, K::UpdateCheckAgain, CHECK});
            b.push_back({"B", XB, K::Back, CLOSE});
            break;
        case State::IDLE: case State::CHECK_FAILED:
            b.push_back({"X", XX, K::UpdateCheckAgain, CHECK});
            b.push_back({"B", XB, K::Back, CLOSE});
            break;
        default:
            b.push_back({"B", XB, K::Back, CLOSE});
        }
        return b;
    }
    void run(Service& service, Action a) {
        switch (a) {
        case DOWNLOAD: service.requestDownload(); play(uisound::SELECT); break;
        case NOTES: expanded = !expanded; notesTop = 0; play(expanded ? uisound::ON : uisound::OFF); break;
        case CLOSE: close(); break;
        case CHECK: service.requestCheck(); play(uisound::SELECT); break;
        case ASK_CANCEL: confirm = true; focus = 0; play(uisound::BUMP); break;
        case CANCEL: service.cancelDownload(); confirm = false; play(uisound::UPD_CANCEL); break;
        case KEEP: confirm = false; focus = 0; play(uisound::SELECT); break;
        case RESTART: restartRequested = true; play(uisound::UPD_READY); break;  // o laço principal fecha e relança default.xex
        case QUIT: closeRequested = true; play(uisound::UPD_READY); break;  // o laço principal fecha sem relançar
        }
    }
    bool input(Service& service, Input& in, bool onHome, bool inSettings = false) {
        if (!onHome && !inSettings) { open = false; return false; }
        if (!open && onHome && bannerVisible() && in.hit(Input::LB)) { openPanel(); return true; }
        if (!open) return false;
        auto list = buttons();
        int n = int(list.size());
        focus = std::clamp(focus, 0, n - 1);
        auto fire = [&](int i) { pressed = i; pressAt = clock(); run(service, list[size_t(i)].action); };
        const int maxTop = std::max(0, int(notes.size()) - NOTE_ROWS);
        if (expanded && in.hit(Input::UP)) { if (notesTop > 0) { --notesTop; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (expanded && in.hit(Input::DOWN)) { if (notesTop < maxTop) { ++notesTop; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::LEFT)) { if (focus > 0) { --focus; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::RIGHT)) { if (focus < n - 1) { ++focus; play(uisound::MOVE); } else play(uisound::BUMP); }
        else if (in.hit(Input::A)) fire(focus);
        else {
            for (int k : {int(Input::B), int(Input::X), int(Input::Y)}) {
                if (!in.hit(k)) continue;
                const char* glyph = k == Input::B ? "B" : k == Input::X ? "X" : "Y";
                for (int i = 0; i < n; ++i) if (!std::strcmp(list[size_t(i)].glyph, glyph)) { focus = i; fire(i); break; }
                break;
            }
        }
        in.clear();
        return true;
    }

    // ---- desenho ----
    static Color stateColor(const Status& s) {
        switch (s.state) {
        case State::CHECKING: return rgb(0x3ea6ff);
        case State::AVAILABLE: return ui::A1;
        case State::DOWNLOADING: return s.progress >= 100 ? rgb(0xa78bfa) : rgb(0xff4d5e);
        case State::READY: case State::IDLE: return rgb(0x22c55e);
        case State::CHECK_FAILED: return rgb(0xf59e0b);
        default: return rgb(0xef4444);
        }
    }
    // Arco por segmentos (graus, 0 = topo, horário), para o que o arc() do gfx não faz: começo em qualquer ângulo.
    static void arcLine(gfx::Gfx& g, float cx, float cy, float r, float a0, float a1, float w, Color c) {
        int n = std::max(3, int(std::fabs(a1 - a0) / 9));
        float px = 0, py = 0;
        for (int i = 0; i <= n; ++i) {
            float a = (a0 + (a1 - a0) * float(i) / float(n)) * 3.14159265f / 180;
            float x = cx + std::sin(a) * r, y = cy - std::cos(a) * r;
            if (i) gfx::strokeSegment(g, px, py, x, y, w, c);
            px = x; py = y;
        }
    }
    static float clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
    static float outBack(float k) { k = clamp01(k); float c = 1.7f; return 1 + (c + 1) * std::pow(k - 1, 3.f) + c * std::pow(k - 1, 2.f); }
    // Check que se desenha (0..1).
    static void check(gfx::Gfx& g, float cx, float cy, float s, float k, float w, Color c) {
        float x0 = cx - 0.42f * s, y0 = cy + 0.02f * s, x1 = cx - 0.12f * s, y1 = cy + 0.3f * s, x2 = cx + 0.45f * s, y2 = cy - 0.3f * s;
        float a = clamp01(k * 2.2f), b = clamp01(k * 2.2f - 1);
        if (a > 0) gfx::strokeSegment(g, x0, y0, x0 + (x1 - x0) * a, y0 + (y1 - y0) * a, w, c);
        if (b > 0) gfx::strokeSegment(g, x1, y1, x1 + (x2 - x1) * b, y1 + (y2 - y1) * b, w, c);
    }

    void hero(gfx::Gfx& g, float cx, float cy, float t, float st, Color col) {
        const bool calm = ui::reduced(), still = ui::fxOff();
        const float R = 78;
        if (still) t = st = 10;
        switch (status.state) {
        case State::CHECKING: {
            gfx::rect(g, cx - R, cy - R, 2 * R, 2 * R, ui::alpha(col, 0.08f), R);
            for (int i = 0; i < 3; ++i) {
                float p = std::fmod(t * 0.7f + i / 3.f, 1.f);
                gfx::arc(g, cx, cy, 20 + p * (R - 14), 2.5f, 1, ui::alpha(col, 0.7f * (1 - p)), ui::alpha(col, 0.7f * (1 - p)));
            }
            float sweep = std::fmod(t * 200.f, 360.f);
            for (int i = 0; i < 8; ++i) arcLine(g, cx, cy, R - 10 - i * 7, sweep - 50, sweep, 3, ui::alpha(col, 0.05f + 0.02f * i));
            float a = sweep * 3.14159265f / 180;
            gfx::strokeSegment(g, cx, cy, cx + std::sin(a) * (R - 6), cy - std::cos(a) * (R - 6), 3, ui::alpha(col, 0.9f));
            gfx::rect(g, cx - 24, cy - 24, 48, 48, ui::A1, 24);
            gfx::triangle(g, cx - 7, cy - 11, cx - 7, cy + 11, cx + 12, cy, ui::TEXT);
            break;
        }
        case State::AVAILABLE: {
            float pop = outBack(st / 0.55f), fy = calm ? 0 : std::sin(t * 2.2f) * 6;
            float s = 0.6f + 0.4f * pop, y = cy + fy;
            if (!calm) gfx::rect(g, cx - 70, cy + 58, 140, 14, {0, 0, 0, 0.25f - fy * 0.01f}, 7, 10);
            float bw = 92 * s, bh = 66 * s, bx = cx - bw / 2, by = y - bh * 0.25f;
            gfx::vgrad(g, bx, by, bw, bh, ui::A1, rgb(0xb3001f), 8 * s);
            gfx::rect(g, cx - 8 * s, by, 16 * s, bh, rgb(0xffd23f), 2);
            float lid = calm ? 0 : std::max(0.f, std::sin(t * 2.2f + 0.6f)) * 12 * pop;
            float lw = 104 * s, lh = 24 * s, ly = by - lh - lid + 2;
            gfx::vgrad(g, cx - lw / 2, ly, lw, lh, rgb(0xff3355), ui::A1, 6 * s);
            gfx::rect(g, cx - 8 * s, ly, 16 * s, lh, rgb(0xffd23f), 2);
            gfx::rect(g, cx - 26 * s, ly - 18 * s, 22 * s, 18 * s, rgb(0xffd23f), 9 * s);
            gfx::rect(g, cx + 4 * s, ly - 18 * s, 22 * s, 18 * s, rgb(0xffd23f), 9 * s);
            if (lid > 2 && !calm) for (int i = 0; i < 5; ++i) {
                float a = (i - 2) * 0.45f, d = 20 + lid * 3 + i * 3;
                float x = cx + std::sin(a) * d, yy = ly - 10 - std::cos(a) * d * 0.7f, z = 3 + 2 * std::sin(t * 6 + i);
                gfx::rect(g, x - z, yy - z, 2 * z, 2 * z, ui::alpha(rgb(0xffe27a), 0.9f), z);
            }
            break;
        }
        case State::DOWNLOADING: {
            if (!verifying()) {
                gfx::arc(g, cx, cy, R - 6, 10, 1, ui::SURFACE2, ui::SURFACE2);
                gfx::arc(g, cx, cy, R - 6, 10, clamp01(shown.x / 100.f), ui::A1, rgb(0xff8a3d));
                if (!calm) { float a = clamp01(shown.x / 100.f) * 360 * 3.14159265f / 180; gfx::rect(g, cx + std::sin(a) * (R - 6) - 9, cy - std::cos(a) * (R - 6) - 9, 18, 18, ui::alpha(rgb(0xffb27a), 0.6f), 9, 8); }
                char pct[16]; std::snprintf(pct, sizeof pct, "%d%%", int(shown.x + 0.5f));
                gfx::text(g, ui::F_H2, pct, cx, cy - 22, ui::TEXT, 1);
                float bob = calm ? 0 : std::fmod(t * 1.4f, 1.f) * 10;
                gfx::strokeSegment(g, cx, cy + 20 + bob, cx, cy + 34 + bob, 3, ui::alpha(ui::MUTED, 1 - bob / 12));
                gfx::strokeSegment(g, cx - 6, cy + 28 + bob, cx, cy + 34 + bob, 3, ui::alpha(ui::MUTED, 1 - bob / 12));
                gfx::strokeSegment(g, cx + 6, cy + 28 + bob, cx, cy + 34 + bob, 3, ui::alpha(ui::MUTED, 1 - bob / 12));
            } else {
                float pop = outBack(st / 0.5f), sw = 104 * pop, sh = 70 * pop, top = cy - 58 * pop;
                gfx::vgrad(g, cx - sw / 2, top, sw, sh, rgb(0xb79dff), col, 14 * pop);
                gfx::triangle(g, cx - sw / 2, top + sh - 1, cx + sw / 2, top + sh - 1, cx, top + sh + 50 * pop, col);
                if (!calm) {
                    float scan = std::fmod(t * 0.9f, 1.f), yy = top + 6 + scan * (sh + 34 * pop);
                    float half = sw / 2 * (yy > top + sh ? 1 - (yy - top - sh) / (50 * pop) : 1);
                    gfx::rect(g, cx - half + 4, yy - 2, std::max(0.f, half * 2 - 8), 4, ui::alpha(ui::TEXT, 0.55f), 2, 4);
                }
                check(g, cx, cy - 6, 52 * pop, st / 0.9f, 7, ui::TEXT);
            }
            break;
        }
        case State::READY: case State::IDLE: {
            float pop = outBack(st / 0.5f);
            gfx::rect(g, cx - R * pop, cy - R * pop, 2 * R * pop, 2 * R * pop, ui::alpha(col, 0.16f), R * pop);
            float r2 = (R - 16) * pop;
            gfx::vgrad(g, cx - r2, cy - r2, 2 * r2, 2 * r2, rgb(0x4ade80), rgb(0x16a34a), r2);
            check(g, cx, cy, 70 * pop, (st - 0.15f) / 0.6f, 9, ui::TEXT);
            if (status.state == State::READY && !calm && st < 2.4f) {
                // Confete: partículas com velocidade e cor fixas por índice, gravidade e queda de opacidade.
                const unsigned colors[6] = {0xff0f3c, 0xffd23f, 0x3ea6ff, 0x22c55e, 0xa78bfa, 0xff8a3d};
                for (int i = 0; i < 28; ++i) {
                    float a = float(i) * 2.399963f, sp = 120 + float((i * 37) % 90);
                    float x = cx + std::cos(a) * sp * st, y = cy + std::sin(a) * sp * st * 0.8f - 120 * st + 260 * st * st;
                    float fade = clamp01(1 - (st - 1.4f)), z = 3.5f + float(i % 3);
                    gfx::rect(g, x - z, y - z * 0.6f, 2 * z, 1.2f * z, ui::alpha(rgb(colors[i % 6]), fade), 1.5f);
                }
            }
            if (status.state == State::IDLE && !calm) {
                float p = std::fmod(t * 0.5f, 1.f);
                gfx::arc(g, cx, cy, R - 4 + p * 14, 2, 1, ui::alpha(col, 0.35f * (1 - p)), ui::alpha(col, 0.35f * (1 - p)));
            }
            break;
        }
        case State::CHECK_FAILED: {
            float fy = calm ? 0 : std::sin(t * 1.8f) * 5, y = cy + 22 + fy;
            gfx::rect(g, cx - R, cy - R, 2 * R, 2 * R, ui::alpha(col, 0.08f), R);
            for (int i = 0; i < 3; ++i) arcLine(g, cx, y, 22.f + i * 20, -48, 48, 7, ui::alpha(ui::MUTED, 0.85f));
            gfx::rect(g, cx - 7, y - 7, 14, 14, ui::MUTED, 7);
            float k = clamp01((st - 0.2f) / 0.4f);
            gfx::strokeSegment(g, cx - 52, cy - 44 + fy, cx - 52 + 104 * k, cy - 44 + fy + 96 * k, 8, col);
            break;
        }
        default: {
            float shake = calm ? 0 : std::sin(st * 42) * 10 * std::exp(-st * 3.2f), x = cx + shake;
            float pop = outBack(st / 0.45f), r2 = (R - 16) * pop;
            gfx::rect(g, x - R, cy - R, 2 * R, 2 * R, ui::alpha(col, 0.12f), R);
            gfx::vgrad(g, x - r2, cy - r2, 2 * r2, 2 * r2, rgb(0xf87171), rgb(0xdc2626), r2);
            float d = 22 * pop;
            gfx::strokeSegment(g, x - d, cy - d, x + d, cy + d, 9, ui::TEXT);
            gfx::strokeSegment(g, x + d, cy - d, x - d, cy + d, 9, ui::TEXT);
        }
        }
    }

    // Aviso do Início: cartão com borda dourada girando, presente que pulsa, destellos e a recompensa em EXP.
    static void starShape(gfx::Gfx& g, float cx, float cy, float r, Color c) {
        gfx::triangle(g, cx, cy - r, cx - r * 0.28f, cy, cx + r * 0.28f, cy, c);
        gfx::triangle(g, cx, cy + r, cx - r * 0.28f, cy, cx + r * 0.28f, cy, c);
        gfx::triangle(g, cx - r, cy, cx, cy - r * 0.28f, cx, cy + r * 0.28f, c);
        gfx::triangle(g, cx + r, cy, cx, cy - r * 0.28f, cx, cy + r * 0.28f, c);
    }
    void drawBanner(gfx::Gfx& g, i18n::Lang lang, double t) {
        bannerK.step(bannerVisible() ? 1.f : 0.f, 0.12f, 0.7f);
        if (bannerK.x < 0.01f) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const bool calm = ui::reduced();
        const Color gold = rgb(0xffd23f), ink = rgb(0x1a1300);
        const float w = std::min(560.f, ui::W - 160), h = 104, y = 560;
        const float x = ui::W - 40 - w + (1 - bannerK.x) * (w + 60);
        const float since = float(clock() - bannerAt) / 1000.f;
        if (!calm) {
            gfx::shadow(g, x, y + 8, w, h, 26, 26, 0.5f);
            gfx::rect(g, x - 10, y - 10, w + 20, h + 20, ui::alpha(gold, 0.07f + 0.04f * std::sin(float(t) * 2.5f)), 32, 14);
        }
        // Borda: dourado → vermelho, com um cometa que dá a volta.
        gfx::hgrad(g, x - 2, y - 2, w + 4, h + 4, ui::alpha(gold, 0.9f), ui::alpha(ui::A1, 0.9f), 28);
        if (!calm) {
            const float per = 2 * (w + h);
            for (int i = 0; i < 9; ++i) {
                float d = std::fmod(float(t) * 360.f - i * 14.f + per * 4, per), px, py;
                if (d < w) { px = x + d; py = y; } else if (d < w + h) { px = x + w; py = y + d - w; }
                else if (d < 2 * w + h) { px = x + w - (d - w - h); py = y + h; } else { px = x; py = y + h - (d - 2 * w - h); }
                float z = 7 - i * 0.6f;
                gfx::rect(g, px - z, py - z, 2 * z, 2 * z, ui::alpha(rgb(0xfff3b0), (1 - i / 9.f) * 0.9f), z, z);
            }
        }
        gfx::rect(g, x, y, w, h, ui::SURFACE, 26);
        // Presente com anel que pulsa.
        const float gx = x + 54, gy = y + h / 2;
        gfx::rect(g, gx - 34, gy - 34, 68, 68, rgb(0x2a2210), 34);
        if (!calm) { float k = std::fmod(since, 1.8f) / 1.8f; float r = 36 + 16 * k; gfx::rect(g, gx - r, gy - r, 2 * r, 2 * r, ui::alpha(gold, 0.35f * (1 - k)), r, 4); }
        const float bob = calm ? 0 : std::sin(float(t) * 3) * 2, s = 15;
        gfx::rect(g, gx - s, gy - s * 0.35f + bob, 2 * s, s * 1.25f, ui::A1, s * 0.12f);
        gfx::rect(g, gx - s * 1.12f, gy - s * 0.7f + bob, 2.24f * s, s * 0.45f, ui::A1, s * 0.1f);
        gfx::rect(g, gx - s * 0.16f, gy - s * 0.7f + bob, s * 0.32f, s * 1.6f, gold, 0);
        gfx::rect(g, gx - s * 0.66f, gy - s * 1.18f + bob, s * 0.6f, s * 0.6f, gold, s * 0.3f);
        gfx::rect(g, gx + s * 0.06f, gy - s * 1.18f + bob, s * 0.6f, s * 0.6f, gold, s * 0.3f);
        // Destellos.
        if (!calm) {
            const float sp[4][3] = {{18, 6, 0}, {w - 150, 4, 0.6f}, {22, h - 8, 1.1f}, {w * 0.5f, h - 4, 1.6f}};
            for (auto& q : sp) { float k = 0.5f + 0.5f * std::sin(float(t) * 3.5f + q[2] * 3); starShape(g, x + q[0], y + q[1], 3 + 4 * k, ui::alpha(gold, 0.4f + 0.6f * k)); }
        }
        // Textos: versão, título e a recompensa.
        const float tx = x + 104, tw = w - 104 - 100;
        gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, banner, tw), tx, y + 14, ui::MUTED);
        const string head = rewardXp > 0 && status.state != State::READY ? tr(K::UpdateEarnTitle) : tr(status.state == State::READY ? K::UpdateReadyTitle : K::UpdateNewTitle);
        gfx::text(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, head, tw), tx, y + 14 + g.fonts[ui::F_TINY].lineH + 2, ui::TEXT);
        if (rewardXp > 0) {
            char chip[96]; std::snprintf(chip, sizeof chip, tr(K::UpdateEarnChip), rewardXp);
            const float cw = gfx::textWidth(g, ui::F_TINY, chip) + 46, ch = g.fonts[ui::F_TINY].lineH + 10, cy = y + h - ch - 14;
            gfx::hgrad(g, tx, cy, std::min(cw, tw), ch, rgb(0xffe58a), gold, ch / 2);
            starShape(g, tx + 16, cy + ch / 2, 7, ink);
            gfx::text(g, ui::F_TINY, gfx::ellipsize(g, ui::F_TINY, chip, tw - 46), tx + 30, cy + 5, ink);
        }
        // Botão: LB que pisca e "Actualizar".
        float blink = calm ? 1 : 0.55f + 0.45f * std::sin(float(t) * 4);
        const float bx = x + w - 56;
        const float lw = gfx::textWidth(g, ui::F_TINY, tr(K::UpdateDownload));
        buttonGlyph(g, bx - 18, y + 26, "LB", ui::alpha(XG, blink));
        gfx::text(g, ui::F_TINY, tr(K::UpdateDownload), bx + 2, y + 62, ui::MUTED, 1);
        (void)lw;
        // Cuenta atrás: a barra embaixo encolhe até o aviso sair.
        const float left = 1.f - std::clamp(since * 1000.f / float(BANNER_MS), 0.f, 1.f);
        gfx::rect(g, x + 26, y + h - 5, (w - 52) * left, 3, ui::alpha(gold, 0.75f), 1.5f);
    }

    void draw(gfx::Gfx& g, i18n::Lang lang) {
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = clock();
        const double t = double(now) / 1000.0;
        panel.step(open ? 1.f : 0.f, 0.14f, 0.7f);
        if (!showing()) { drawBanner(g, lang, t); return; }
        const float k = std::clamp(panel.x, 0.f, 1.2f), vis = clamp01(panel.x);
        const float st = float(now - stateAt) / 1000.f, sinceOpen = float(now - openAt) / 1000.f;
        const Color col = stateColor(status);
        const bool calm = ui::reduced();
        shown.step(status.state == State::DOWNLOADING ? float(std::min(status.progress, 100)) : 0.f, 0.12f, 0.7f);

        gfx::rect(g, 0, 0, ui::W, 720, {0, 0, 0, 0.78f * vis});
        const float P = std::min(860.f, ui::W - 80), PH = 568;
        const float L = (ui::W - P) / 2, T = 76 + (1 - k) * 60;
        // Aura na cor do estado, respirando.
        if (!calm) gfx::rect(g, L - 30, T - 30, P + 60, PH + 60, ui::alpha(col, (0.12f + 0.05f * std::sin(float(t) * 2)) * vis), 60, 60);
        gfx::shadow(g, L, T + 12, P, PH, 26, 34, 0.6f * vis);
        // Borda de luz girando: um cometa percorre o contorno do painel.
        gfx::rect(g, L - 2, T - 2, P + 4, PH + 4, ui::alpha(ui::mix(col, ui::SURFACE, 0.55f), vis), 26);
        if (!calm) {
            const float per = 2 * (P + PH);
            for (int i = 0; i < 10; ++i) {
                float d = std::fmod(float(t) * 420.f - i * 16.f + per * 4, per), x, y;
                if (d < P) { x = L + d; y = T; } else if (d < P + PH) { x = L + P; y = T + d - P; }
                else if (d < 2 * P + PH) { x = L + P - (d - P - PH); y = T + PH; } else { x = L; y = T + PH - (d - 2 * P - PH); }
                float z = 10 - i * 0.7f;
                gfx::rect(g, x - z, y - z, 2 * z, 2 * z, ui::alpha(ui::mix(col, ui::TEXT, 0.3f), (1 - i / 10.f) * 0.8f * vis), z, z);
            }
        }
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, vis), 24);
        if (vis < 0.05f) return;
        auto in = [&](float delay) { return ui::fxOff() ? 1.f : clamp01((sinceOpen - delay) / 0.35f); };
        auto inState = [&](float delay) { return ui::fxOff() ? 1.f : clamp01((st - delay) / 0.35f); };

        // Cabeçalho: pílula de estado e versão "atual → nova".
        {
            const K pill = status.state == State::CHECKING ? K::UpdateCheckingTitle : status.state == State::AVAILABLE ? K::UpdateNewTitle
                         : status.state == State::DOWNLOADING ? (saveStage == 2 ? K::UpdateStepSave : verifying() ? K::UpdateStepVerify : K::UpdateDownloadingTitle)
                         : status.state == State::READY ? K::UpdateReadyTitle : status.state == State::IDLE ? K::UpdateUpToDate
                         : status.state == State::CHECK_FAILED ? K::UpdateOfflineTitle : K::UpdateErrorTitle;
            float a = in(0.05f);
            float pw = gfx::textWidth(g, ui::F_TINY, tr(pill)) + 40;
            gfx::rect(g, L + 32, T + 26, pw, 30, ui::alpha(col, 0.18f * a), 15);
            float pulse = calm ? 1 : 0.6f + 0.4f * std::sin(float(t) * 5);
            gfx::rect(g, L + 46, T + 37, 8, 8, ui::alpha(col, pulse * a), 4);
            gfx::text(g, ui::F_TINY, tr(pill), L + 62, T + 32, ui::alpha(ui::mix(col, ui::TEXT, 0.35f), a));
            string from = appVersion;
            float rx = L + P - 32;
            if (status.app.build && status.state != State::IDLE) {
                float w2 = gfx::text(g, ui::F_SMALL, status.app.version, rx, T + 30, ui::alpha(col, a), 2);
                float nudge = calm ? 0 : std::max(0.f, std::sin(float(t) * 3)) * 5;
                float ax = rx - w2 - 30 + nudge;
                gfx::strokeSegment(g, ax, T + 42, ax + 16, T + 42, 2.5f, ui::alpha(ui::MUTED, a));
                gfx::strokeSegment(g, ax + 10, T + 36, ax + 16, T + 42, 2.5f, ui::alpha(ui::MUTED, a));
                gfx::strokeSegment(g, ax + 10, T + 48, ax + 16, T + 42, 2.5f, ui::alpha(ui::MUTED, a));
                gfx::text(g, ui::F_SMALL, from, rx - w2 - 40, T + 30, ui::alpha(ui::MUTED, a), 2);
            } else gfx::text(g, ui::F_SMALL, installed, rx, T + 30, ui::alpha(ui::MUTED, a), 2);
        }

        // Ilustração e textos.
        const float heroX = L + 150, heroY = T + 180;
        hero(g, heroX, heroY, float(t), st, col);
        const float tx = L + 290, tw = P - 290 - 40;
        {
            float a = inState(0.05f), off = (1 - a) * 18;
            const K head = status.state == State::CHECKING ? K::UpdateCheckingTitle : status.state == State::AVAILABLE ? K::UpdateNewTitle
                         : status.state == State::DOWNLOADING ? (saveStage == 2 ? K::UpdateStepSave : verifying() ? K::UpdateStepVerify : K::UpdateDownloadingTitle) : status.state == State::READY ? K::UpdateReadyTitle
                         : status.state == State::IDLE ? K::UpdateUpToDate : status.state == State::CHECK_FAILED ? K::UpdateOfflineTitle : K::UpdateErrorTitle;
            string h = tr(head);
            gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, h, tw), tx + off, T + 92, ui::alpha(ui::TEXT, a));
            float y = T + 146;
            float b = inState(0.15f);
            for (const auto& m : messages) { gfx::textBox(g, ui::F_SMALL, m, tx + (1 - b) * 18, y, tw, ui::alpha(ui::MUTED, b)); y += std::max(24.f, g.fonts[ui::F_SMALL].lineH); }
            // Chips: tamanho e assinatura.
            if (status.app.build && status.state != State::IDLE && status.state != State::CHECKING) {
                float cy = std::max(y + 12, T + 224), cx = tx;
                float c1 = inState(0.25f), c2 = inState(0.35f);
                float w1 = gfx::textWidth(g, ui::F_TINY, size) + 28;
                gfx::rect(g, cx, cy + (1 - c1) * 10, w1, 30, ui::alpha(ui::SURFACE2, c1), 15);
                gfx::text(g, ui::F_TINY, size, cx + 14, cy + 6 + (1 - c1) * 10, ui::alpha(ui::TEXT, c1));
                cx += w1 + 10;
                float w2 = gfx::textWidth(g, ui::F_TINY, tr(K::UpdateSigned)) + 52;
                gfx::rect(g, cx, cy + (1 - c2) * 10, w2, 30, ui::alpha(rgb(0x22c55e), 0.16f * c2), 15);
                check(g, cx + 20, cy + 15 + (1 - c2) * 10, 16, c2, 3, ui::alpha(rgb(0x4ade80), c2));
                gfx::text(g, ui::F_TINY, tr(K::UpdateSigned), cx + 36, cy + 6 + (1 - c2) * 10, ui::alpha(rgb(0x86efac), c2));
                cx += w2 + 10;
                string ver = "v" + status.app.version;
                float w3 = gfx::textWidth(g, ui::F_TINY, ver) + 28;
                float c3 = inState(0.45f);
                gfx::rect(g, cx, cy + (1 - c3) * 10, w3, 30, ui::alpha(col, 0.16f * c3), 15);
                gfx::text(g, ui::F_TINY, ver, cx + 14, cy + 6 + (1 - c3) * 10, ui::alpha(ui::mix(col, ui::TEXT, 0.4f), c3));
                cx += w3 + 10;
                // Recompensa: +100 EXP ao atualizar (dourado, com brilho que respira).
                if (rewardXp > 0 && (status.state == State::AVAILABLE || status.state == State::DOWNLOADING || status.state == State::READY)) {
                    char chip[96]; std::snprintf(chip, sizeof chip, tr(K::UpdateEarnChip), rewardXp);
                    const Color gold = rgb(0xffd23f);
                    float c4 = inState(0.55f), w4 = gfx::textWidth(g, ui::F_TINY, chip) + 44, oy = cy + (1 - c4) * 10;
                    if (!calm) gfx::rect(g, cx - 5, oy - 5, w4 + 10, 40, ui::alpha(gold, (0.12f + 0.08f * std::sin(float(t) * 3)) * c4), 20, 8);
                    gfx::hgrad(g, cx, oy, w4, 30, ui::alpha(rgb(0xffe58a), c4), ui::alpha(gold, c4), 15);
                    starShape(g, cx + 16, oy + 15, 7, ui::alpha(rgb(0x1a1300), c4));
                    gfx::text(g, ui::F_TINY, chip, cx + 30, oy + 6, ui::alpha(rgb(0x1a1300), c4));
                }
            }
        }

        // Novidades (lista em cascata; Y expande).
        float y = T + 300;
        const bool hasNotes = status.app.build && !notes.empty() && status.state != State::IDLE && status.state != State::CHECKING && status.state != State::DOWNLOADING;
        const bool steps = status.state == State::AVAILABLE || status.state == State::DOWNLOADING || status.state == State::READY;
        const float lineH = std::max(26.f, g.fonts[ui::F_SMALL].lineH + 2);
        if (hasNotes) {
            int rows = expanded ? std::min<int>(int(notes.size()), NOTE_ROWS) : std::min<int>(int(notes.size()), steps ? 2 : 4);
            const int top = expanded ? std::clamp(notesTop, 0, std::max(0, int(notes.size()) - rows)) : 0;
            notesH.step(46 + rows * lineH, 0.18f, 0.7f);
            float a = in(0.2f), bh = notesH.x;
            gfx::rect(g, L + 32, y, P - 64, bh, ui::alpha(ui::SURFACE2, 0.7f * a), 16);
            string head = tr(K::UpdateNews);
            if (versions > 1) head += " · " + std::to_string(versions) + " " + tr(K::UpdateVersionsWord);
            gfx::text(g, ui::F_TINY, head, L + 52, y + 12, ui::alpha(col, a));
            if (int(notes.size()) > top + rows) {
                char more[16]; std::snprintf(more, sizeof more, "+%d", int(notes.size()) - top - rows);
                gfx::text(g, ui::F_TINY, more, L + P - 52, y + 12, ui::alpha(ui::FAINT, a), 2);
            }
            if (expanded && int(notes.size()) > rows) {  // barra de rolagem fina à direita
                float trackY = y + 40, trackH = rows * lineH - 8, thumb = trackH * float(rows) / float(notes.size());
                float off = (trackH - thumb) * float(top) / float(std::max(1, int(notes.size()) - rows));
                gfx::rect(g, L + P - 46, trackY, 4, trackH, ui::alpha(ui::TEXT, 0.08f * a), 2);
                gfx::rect(g, L + P - 46, trackY + off, 4, thumb, ui::alpha(col, a), 2);
            }
            for (int i = 0; i < rows && 40 + (i + 1) * lineH <= bh + 4; ++i) {
                float c = ui::fxOff() ? 1 : clamp01((std::min(sinceOpen, st) - 0.3f - 0.08f * i) / 0.3f);
                float ly = y + 40 + i * lineH;
                const size_t idx = size_t(top + i);
                if (idx < noteHead.size() && noteHead[idx]) {  // título da versão: chip na cor do estado
                    float tw = gfx::textWidth(g, ui::F_BADGE, notes[idx]) + 20;
                    gfx::rect(g, L + 50 + (1 - c) * 20, ly + 2, tw, 22, ui::alpha(col, 0.22f * c), 11);
                    gfx::text(g, ui::F_BADGE, notes[idx], L + 60 + (1 - c) * 20, ly + 6, ui::alpha(ui::mix(col, ui::TEXT, 0.4f), c));
                    continue;
                }
                gfx::rect(g, L + 54, ly + 9, 6, 6, ui::alpha(col, c), 3);
                gfx::text(g, ui::F_SMALL, notes[idx], L + 72 + (1 - c) * 20, ly, ui::alpha(ui::TEXT, 0.9f * c));
            }
            y += bh + 18;
        } else y = T + 330;

        // Passos: baixar → verificar assinatura → guardar → instalar ao reiniciar.
        if (steps && !(expanded && hasNotes)) {
            const K names[4] = {K::UpdateStepDownload, K::UpdateStepVerify, K::UpdateStepSave, K::UpdateStepInstall};
            int active = status.state == State::AVAILABLE ? -1 : status.state == State::READY ? 3 : saveStage == 2 ? 2 : verifying() ? 1 : 0;
            float sx = L + 70, sw = (P - 140) / 3;
            for (int i = 0; i < 4; ++i) {
                float x = sx + sw * i, c = in(0.35f + 0.07f * i);
                bool done = i < active, now2 = i == active;
                if (i < 3) {
                    gfx::rect(g, x + 14, y + 13, sw - 28, 3, ui::alpha(ui::SURFACE2, c), 1.5f);
                    float fill = done ? 1.f : now2 && i == 0 ? clamp01(shown.x / 100.f) : 0.f;
                    // Pausas depois de baixar: a linha do passo ativo enche no tempo dele (Verificar 5 s, Guardar 4 s).
                    if (now2 && readyAt && saveStage == i) {
                        const float el = float(clock() - readyAt);
                        fill = i == 1 ? clamp01(el / float(VERIFY_MS)) : clamp01((el - float(VERIFY_MS)) / float(SAVE_MS));
                    }
                    if (fill > 0) gfx::hgrad(g, x + 14, y + 13, (sw - 28) * fill, 3, col, ui::mix(col, ui::TEXT, 0.3f), 1.5f);
                }
                Color dot = done ? rgb(0x22c55e) : now2 ? col : ui::SURFACE2;
                float pr = now2 && !calm ? 2 + 2 * std::sin(float(t) * 5) : 0;
                if (now2) gfx::rect(g, x - 14 - pr, y - pr, 28 + 2 * pr, 28 + 2 * pr, ui::alpha(col, 0.25f * c), 14 + pr);
                gfx::rect(g, x - 12, y + 2, 24, 24, ui::alpha(dot, c), 12);
                if (done) check(g, x, y + 14, 14, 1, 2.5f, ui::alpha(ui::TEXT, c));
                else { char num[4]; std::snprintf(num, sizeof num, "%d", i + 1); gfx::text(g, ui::F_TINY, num, x, y + 5, ui::alpha(now2 ? ui::TEXT : ui::MUTED, c), 1); }
                gfx::text(g, ui::F_TINY, tr(names[i]), x, y + 34, ui::alpha(now2 ? ui::TEXT : done ? ui::MUTED : ui::FAINT, c), 1);
            }
            y += 72;
        }

        // Barra listrada com MiB, velocidade e tempo restante.
        if (status.state == State::DOWNLOADING) {
            float bx = L + 32, bw = P - 64, by = std::min(y, T + PH - 112);
            float fill = bw * clamp01(shown.x / 100.f);
            gfx::rect(g, bx, by, bw, 10, ui::SURFACE2, 5);
            gfx::hgrad(g, bx, by, std::max(10.f, fill), 10, ui::A1, rgb(0xff8a3d), 5);
            if (!calm) for (float sx2 = bx - 24 + std::fmod(float(t) * 40, 24.f); sx2 < bx + fill - 8; sx2 += 24)
                if (sx2 > bx) gfx::triangle(g, sx2, by + 10, sx2 + 8, by, sx2 + 14, by, ui::alpha(ui::TEXT, 0.18f));
            char info[96];
            float total = float(status.app.size) / 1048576.f, got = total * clamp01(shown.x / 100.f);
            if (speed > 1024) {
                float eta = (float(status.app.size) - got * 1048576.f) / speed;
                std::snprintf(info, sizeof info, "%.1f / %.1f MiB  ·  %.1f MiB/s  ·  %d s", got, total, speed / 1048576.f, int(eta + 0.5f));
            } else std::snprintf(info, sizeof info, "%.1f / %.1f MiB", got, total);
            gfx::text(g, ui::F_TINY, info, bx, by + 18, ui::MUTED);
            char pct[8]; std::snprintf(pct, sizeof pct, "%d%%", int(shown.x + 0.5f));
            gfx::text(g, ui::F_TINY, pct, bx + bw, by + 18, ui::TEXT, 2);
        }
        if (status.state == State::DOWNLOADING && confirm) {
            float a = inState(0);
            gfx::text(g, ui::F_SMALL, tr(K::UpdateCancelAsk), L + 32, T + PH - 116, ui::alpha(rgb(0xfca5a5), a));
        }

        // Botões grandes: foco com mola, respiração e onda ao apertar.
        auto list = buttons();
        focus = std::clamp(focus, 0, int(list.size()) - 1);
        const float bh = 52, byy = T + PH - 76;
        float bx = L + 32;
        std::vector<float> xs, ws;
        for (const auto& b : list) {
            float w = gfx::textWidth(g, ui::F_SMALL, tr(b.label)) + 92;
            xs.push_back(bx); ws.push_back(w); bx += w + 14;
        }
        if (open) { focusX.step(xs[size_t(focus)], 0.2f, 0.68f); focusW.step(ws[size_t(focus)], 0.2f, 0.68f); }
        if (focusW.x < 1) { focusX.x = xs[size_t(focus)]; focusW.x = ws[size_t(focus)]; }
        float breathe = calm ? 0 : 2 * std::sin(float(t) * 3.2f);
        float pressK = pressed >= 0 ? clamp01(float(now - pressAt) / 450.f) : 1;
        for (size_t i = 0; i < list.size(); ++i) {
            float a = in(0.4f + 0.06f * float(i)), off = (1 - a) * 20;
            gfx::rect(g, xs[i], byy + off, ws[i], bh, ui::alpha(ui::SURFACE2, a), bh / 2);
        }
        {
            float fx = focusX.x - breathe / 2, fw = focusW.x + breathe;
            if (!calm) gfx::rect(g, fx - 6, byy - 6, fw + 12, bh + 12, ui::alpha(col, 0.22f), bh / 2 + 6, 14);
            gfx::hgrad(g, fx, byy, fw, bh, col, ui::mix(col, rgb(0xffffff), 0.18f), bh / 2);
            if (!calm) { float sh = std::fmod(float(t) * 0.6f, 1.f); float shx = fx + sh * (fw + 80) - 60; if (shx > fx && shx + 30 < fx + fw) gfx::rect(g, shx, byy + 4, 30, bh - 8, {1, 1, 1, 0.12f}, 12, 8); }
        }
        if (pressed >= 0 && pressed < int(list.size()) && pressK < 1 && !calm) {
            float cx = xs[size_t(pressed)] + ws[size_t(pressed)] / 2, r = 20 + pressK * ws[size_t(pressed)] * 0.6f;
            gfx::rect(g, cx - r, byy + bh / 2 - r, 2 * r, 2 * r, {1, 1, 1, 0.3f * (1 - pressK)}, r);
        }
        for (size_t i = 0; i < list.size(); ++i) {
            float a = in(0.4f + 0.06f * float(i)), off = (1 - a) * 20;
            bool f = int(i) == focus;
            float gw = buttonGlyph(g, xs[i] + 22, byy + 13 + off, list[i].glyph, ui::alpha(list[i].color, a));
            gfx::text(g, ui::F_SMALL, tr(list[i].label), xs[i] + 22 + gw + 12, byy + 14 + off, ui::alpha(f ? ui::TEXT : ui::MUTED, a));
        }
        // Dica de navegação à direita.
        if (list.size() > 1) gfx::text(g, ui::F_TINY, "< >", L + P - 36, byy + 16, ui::alpha(ui::FAINT, in(0.6f)), 2);
    }
};
}
