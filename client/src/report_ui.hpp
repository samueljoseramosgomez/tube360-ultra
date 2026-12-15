#pragma once
// Configuração → Conta e app → Enviar informe: o usuário manda um informe limpo mesmo sem queda e recebe o código T360.
// A leitura dos logs, a limpeza e a rede ficam num worker; a tela só consulta `phase`.
#include "update/launcher_reports.hpp"
#include "yt/thread.hpp"

struct ReportUI {
    enum Phase { ASK, SENDING, SENT, FAILED };
    static constexpr int REASONS = 5;
    bool open = false;
    int sel = 0;
    std::atomic<int> phase{ASK};
    uint64_t openAt = 0;
    std::string dir, code;
    SDL_Thread* thread = nullptr;
    std::atomic_bool stop{false};

    static K label(int i) {
        const K names[REASONS] = {K::ReportPicture, K::ReportSound, K::ReportVideo, K::ReportFreeze, K::ReportOther};
        return names[std::clamp(i, 0, REASONS - 1)];
    }
    static const char* reason(int i) {  // texto fixo em inglês: é o que chega ao servidor
        const char* const names[REASONS] = {"picture", "sound", "videos", "freeze or Xbox button", "other"};
        return names[std::clamp(i, 0, REASONS - 1)];
    }
    void show(const std::string& folder, uint64_t now) { join(); dir = folder; code.clear(); sel = 0; phase = ASK; openAt = now; open = true; }
    void join() { if (thread) { SDL_WaitThread(thread, nullptr); thread = nullptr; } }
    void close() { stop = true; join(); }
    static bool randomBytes(unsigned char* out, size_t size) {
        prog::Rng r(uint64_t(SDL_GetPerformanceCounter()) ^ (uint64_t(std::time(nullptr)) * 0x9e3779b97f4a7c15ull) ^ uint64_t(uintptr_t(out)));
        const std::string hex = r.hex(int(size) * 2);
        for (size_t i = 0; i < size; ++i) out[i] = (unsigned char)std::strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16);
        return true;
    }
    static int run(void* self) { auto& me = *static_cast<ReportUI*>(self); me.send(); return 0; }
    void send() {
        namespace rep = updates::reports;
        std::string got; int status = 0; size_t bytes = 0;
        try {
            const std::string id = rep::installation(dir, randomBytes);
            yt::Request r; r.url = rep::endpoint; r.agent = "Tube360/1.0"; r.publicCa = true;
            r.timeoutMs = 20000; r.connectTimeoutMs = 10000; r.maxBytes = 1024;
            if (!id.empty()) r.body = rep::make(dir, id, reason(sel));
            bytes = r.body.size();
#ifndef __XSDK__
            if (const char* path = std::getenv("XT_REPORT_DUMP")) updates::write(path, r.body);
            if (std::getenv("XT_REPORT_BREAK")) r.body = "{";  // o servidor recusa sem gravar: prova só o transporte
            if (const char* fake = std::getenv("XT_REPORT_CODE")) { SDL_Delay(1200); got = std::strcmp(fake, "fail") ? fake : ""; } else
#endif
            if (!r.body.empty()) if (auto net = yt::https(&stop)) { auto answer = net->send(r); status = int(answer.status); got = rep::code(answer); }
        } catch (...) {}
        LOG("informe manual: %s bytes=%u status=%d", got.empty() ? "sem codigo" : got.c_str(), unsigned(bytes), status);
        code = got; phase = got.empty() ? FAILED : SENT;
    }
    // Devolve o som do quadro: 0 nada, 1 mover, 2 escolher, 3 fechar.
    int input(Input& in) {
        const int p = phase;
        if (p == SENDING) { in.clear(); return 0; }
        if (in.hit(Input::B)) { open = false; return 3; }
        if (p == SENT) { if (in.hit(Input::A)) { open = false; return 3; } return 0; }
        if (p == ASK) {
            if (in.hit(Input::UP) && sel > 0) { --sel; return 1; }
            if (in.hit(Input::DOWN) && sel + 1 < REASONS) { ++sel; return 1; }
        }
        if (in.hit(Input::A)) {
            join(); stop = false; phase = SENDING;
            thread = yt::worker(run, "informe", this);
            if (!thread) phase = FAILED;
            return 2;
        }
        return 0;
    }
    void draw(gfx::Gfx& g, i18n::Lang lang, uint64_t now, double t) {
        auto tr = [&](K key) { return i18n::get(lang, key); };
        const float in = ui::fxOff() ? 1.f : std::clamp(float(now - openAt) / 180.f, 0.f, 1.f), a = 1 - (1 - in) * (1 - in);
        const int p = phase;
        const float pw = std::min(760.f, ui::W - 80), tw = pw - 88, rowH = 52;
        const auto note = gfx::wrap(g, ui::F_SMALL, tr(p == SENT ? K::ReportCodeHelp : p == FAILED ? K::ReportFailed : K::ReportPrivacy), tw, 3);
        const float lh = g.fonts[ui::F_SMALL].lineH, ph = 112 + (p == ASK ? REASONS * rowH + 14 : 130) + note.size() * lh + 84;
        const float px = (ui::W - pw) / 2, py = (720 - ph) / 2 + (1 - a) * 20;
        gfx::rect(g, 0, 0, ui::W, 720, {0, 0, 0, 0.8f * a});
        gfx::shadow(g, px, py + 12, pw, ph, 28, 40, 0.7f * a);
        gfx::rect(g, px, py, pw, ph, ui::SURFACE, 28);
        gfx::hgrad(g, px + 44, py + 24, 56, 4, ui::A1, ui::A2, 2);
        gfx::textBox(g, ui::F_BIG, gfx::ellipsize(g, ui::F_BIG, tr(p == SENT ? K::ReportSent : p == ASK ? K::ReportTitle : K::SettingReport), tw), px + 44, py + 42, tw, ui::TEXT);
        float y = py + 112;
        if (p == ASK) {
            for (int i = 0; i < REASONS; ++i, y += rowH) {
                const bool focus = i == sel;
                gfx::rect(g, px + 36, y, pw - 72, rowH - 6, focus ? ui::TEXT : ui::SURFACE2, 14);
                gfx::textBox(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, tr(label(i)), tw - 24), px + 56, y + (rowH - 6 - g.fonts[ui::F_BODY].lineH) / 2, tw - 24, focus ? ui::INK : ui::TEXT);
            }
            y += 14;
        } else {
            const float cx = px + pw / 2;
            if (p == SENDING) { spinner(g, cx, y + 40, 22, t); gfx::text(g, ui::F_BODY, tr(K::ReportSending), cx, y + 82, ui::MUTED, 1); }
            else if (p == SENT) {
                const int font = gfx::textWidth(g, ui::F_CODE, code) <= tw ? ui::F_CODE : ui::F_BIG;
                gfx::textGrad(g, font, code, cx - gfx::textWidth(g, font, code) / 2, y + (110 - g.fonts[font].lineH) / 2, ui::A1, ui::A2);
            } else { gfx::rect(g, cx - 30, y + 20, 60, 60, ui::SURFACE2, 30); gfx::text(g, ui::F_BIG, "!", cx, y + 50 - g.fonts[ui::F_BIG].lineH / 2, ui::TEXT, 1); }
            y += 130;
        }
        for (const auto& line : note) { gfx::textBox(g, ui::F_SMALL, line, px + 44, y, tw, ui::MUTED); y += lh; }
        if (p == SENDING) return;
        float hx = px + 44; const float hy = py + ph - 42;
        if (p != SENT) hx = hint(g, hx, hy, "A", XA, tr(p == FAILED ? K::ReportRetry : K::ReportSendNow));
        hint(g, hx, hy, "B", XB, tr(K::Back));
    }
};
