#pragma once
// Avisos de arranque e de manutenção, desenhados por cima da Home:
//  - UsbNotice: o app está rodando de um pendrive (\Device\Mass0, Usb0...). Uma animação leva arquivos do USB ao
//    disco rígido e o texto pede para copiar a pasta Tube360 para o HD. Aparece em toda abertura pelo USB; só A/B
//    fecham (não há "não mostrar mais").
//  - CacheNotice: o cache em disco (miniaturas 200 MB + mídia 480 MB) passou de 90 %. Mostra o uso numa barra e oferece A "Vaciar
//    caché" ou B "Ahora no"; uma vez por sessão.
// Com animações reduzidas não há arquivos voando; desligadas, tudo vai direto ao destino.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#ifdef __XSDK__
#include <xsdk/kernel.h>
#endif

namespace notices {
using std::string;

// Unidade de onde o executável foi carregado: "USB0", "USB1"... ou "" (disco rígido / PC). XT_USB=1 simula no PC.
inline string usbDrive() {
#ifdef __XSDK__
    const char* image = ExLoadedImageName ? ExLoadedImageName : "";
    for (const char* key : {"Mass", "mass", "Usb", "usb", "USB"}) {
        if (const char* at = std::strstr(image, key)) {
            const char* d = at + std::strlen(key);
            return string("USB") + (*d >= '0' && *d <= '9' ? string(1, *d) : string("0"));
        }
    }
    return "";
#else
    const char* fake = std::getenv("XT_USB");
    return fake && *fake ? string("USB0") : string();
#endif
}

inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float easeOut(float k) { k = clamp01(k); return 1 - (1 - k) * (1 - k) * (1 - k); }

// Botão grande com o glifo do controle (o focado leva o gradiente vermelho do app).
inline float bigButton(gfx::Gfx& g, float x, float y, const char* glyph, Color gc, const char* label, bool focus, float a) {
    const float h = 52, w = gfx::textWidth(g, ui::F_SMALL, label) + 92;
    if (focus) {
        if (!ui::reduced()) gfx::rect(g, x - 6, y - 6, w + 12, h + 12, ui::alpha(ui::A1, 0.22f * a), h / 2 + 6, 14);
        gfx::hgrad(g, x, y, w, h, ui::alpha(ui::A1, a), ui::alpha(ui::A2, a), h / 2);
    } else gfx::rect(g, x, y, w, h, ui::alpha(ui::SURFACE2, a), h / 2);
    float gw = buttonGlyph(g, x + 22, y + 13, glyph, ui::alpha(gc, a));
    gfx::text(g, ui::F_SMALL, label, x + 22 + gw + 12, y + 14, ui::alpha(focus ? ui::TEXT : ui::MUTED, a));
    return w;
}

struct UsbNotice {
    bool open = false, pending = false;
    string drive;
    uint64_t openAt = 0;
    uisound::Player* sound = nullptr;
    void play(uisound::Kind k) { if (sound) sound->play(k); }
    void begin() { drive = usbDrive(); pending = !drive.empty(); if (pending) LOG("usb: app aberto de %s, aviso para copiar ao disco", drive.c_str()); }
    void show() { pending = false; open = true; openAt = SDL_GetTicks(); play(uisound::UPD_FOUND); }
    bool showing() const { return open; }
    bool input(Input& in) {
        if (!open) return false;
        if (in.hit(Input::A) || in.hit(Input::B) || in.hit(Input::START)) { open = false; play(uisound::SELECT); }
        in.clear();
        return true;
    }

    // Pendrive: conector cinza em cima, corpo vermelho com a marca de USB.
    static void stick(gfx::Gfx& g, float cx, float cy, float s, float a) {
        gfx::rect(g, cx - 12 * s, cy - 34 * s, 24 * s, 16 * s, ui::alpha(rgb(0xa1a1aa), a), 3 * s);
        gfx::rect(g, cx - 6 * s, cy - 30 * s, 4 * s, 4 * s, ui::alpha(rgb(0x3f3f46), a), 1);
        gfx::rect(g, cx + 2 * s, cy - 30 * s, 4 * s, 4 * s, ui::alpha(rgb(0x3f3f46), a), 1);
        gfx::vgrad(g, cx - 18 * s, cy - 19 * s, 36 * s, 50 * s, ui::alpha(rgb(0xff5b6e), a), ui::alpha(rgb(0xc8102e), a), 8 * s);
        gfx::rect(g, cx - 2 * s, cy - 8 * s, 4 * s, 26 * s, ui::alpha(ui::TEXT, 0.9f * a), 2 * s);
        gfx::rect(g, cx - 9 * s, cy + 2 * s, 18 * s, 3.5f * s, ui::alpha(ui::TEXT, 0.9f * a), 1.5f * s);
    }
    // Disco rígido: caixa verde com o prato e o braço de leitura.
    static void hdd(gfx::Gfx& g, float cx, float cy, float s, float a) {
        gfx::vgrad(g, cx - 26 * s, cy - 30 * s, 52 * s, 60 * s, ui::alpha(rgb(0x4ade80), a), ui::alpha(rgb(0x15803d), a), 9 * s);
        gfx::rect(g, cx - 16 * s, cy - 22 * s, 32 * s, 32 * s, ui::alpha(rgb(0xeafff1), 0.9f * a), 16 * s);
        gfx::rect(g, cx - 4 * s, cy - 10 * s, 8 * s, 8 * s, ui::alpha(rgb(0x15803d), a), 4 * s);
        gfx::rect(g, cx - 18 * s, cy + 18 * s, 36 * s, 4 * s, ui::alpha(rgb(0xeafff1), 0.6f * a), 2 * s);
    }
    // Arquivo (folha com canto dobrado) ou pasta (aba + corpo), em amarelo.
    static void item(gfx::Gfx& g, float x, float y, bool folder, float s, float a) {
        const Color c = ui::alpha(rgb(0xffd23f), a), d = ui::alpha(rgb(0xc99700), a);
        if (folder) {
            gfx::rect(g, x - 11 * s, y - 9 * s, 10 * s, 5 * s, d, 2 * s);
            gfx::rect(g, x - 11 * s, y - 6 * s, 22 * s, 15 * s, c, 3 * s);
        } else {
            gfx::rect(g, x - 8 * s, y - 10 * s, 16 * s, 20 * s, c, 2.5f * s);
            gfx::triangle(g, x + 2 * s, y - 10 * s, x + 8 * s, y - 10 * s, x + 8 * s, y - 4 * s, d);
            gfx::rect(g, x - 4 * s, y - 2 * s, 8 * s, 2 * s, d, 1);
            gfx::rect(g, x - 4 * s, y + 3 * s, 8 * s, 2 * s, d, 1);
        }
    }

    void draw(gfx::Gfx& g, i18n::Lang lang) {
        if (!open) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const bool still = ui::fxOff(), calm = ui::reduced();
        const float st = still ? 10.f : float(now - openAt) / 1000.f, t = float(now) / 1000.f, k = easeOut(st / 0.45f);
        const Color red = rgb(0xff4d5e), green = rgb(0x4ade80);

        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.78f * k}, 0);
        const float P = std::min(1000.f, ui::W - 80), L = (ui::W - P) / 2;
        const float aw = P * 0.42f, tx = L + 40 + aw + 24, tw = L + P - 40 - tx;
        auto titleLines = gfx::wrap(g, ui::F_H2, tr(K::UsbTitle), tw, 2);
        auto bodyLines = gfx::wrap(g, ui::F_SMALL, tr(K::UsbBody), tw, 6);
        const float titleH = float(titleLines.size()) * (g.fonts[ui::F_H2].lineH + 2);
        const float bodyH = float(bodyLines.size()) * (g.fonts[ui::F_SMALL].lineH + 3);
        const float rowH = std::max(170.f, titleH + 10 + bodyH), stepsH = std::max(46.f, g.fonts[ui::F_SMALL].lineH + 22);
        const float PH = std::min(720.f - 32, 84 + rowH + 18 + stepsH + 22 + 52 + 32);
        const float T = std::max(16.f, (720 - PH) / 2) + (1 - k) * 40;

        gfx::shadow(g, L, T + 12, P, PH, 28, 40, 0.7f * k);
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, k), 24);
        gfx::hgrad(g, L + 32, T, P - 64, 4, ui::alpha(red, k), ui::alpha(ui::A2, k), 2);

        // Cabeçalho: chip vermelho pulsando + a unidade detectada.
        {
            string pill = tr(K::UsbPill);
            const float ph = std::max(28.f, g.fonts[ui::F_TINY].lineH + 12), ty = (ph - g.fonts[ui::F_TINY].lineH) / 2;
            float pw = gfx::textWidth(g, ui::F_TINY, pill) + 40, px = L + 32, py = T + 26;
            gfx::rect(g, px, py, pw, ph, ui::alpha(red, 0.16f * k), ph / 2);
            float pulse = calm ? 1.f : 0.6f + 0.4f * std::sin(t * 4);
            gfx::rect(g, px + 13, py + ph / 2 - 4, 8, 8, ui::alpha(red, pulse * k), 4);
            gfx::text(g, ui::F_TINY, pill, px + 28, py + ty, ui::alpha(rgb(0xff9aa5), k));
            gfx::text(g, ui::F_TINY, "\\Device · " + drive, L + P - 32, py + ty, ui::alpha(ui::FAINT, k), 2);
        }

        // Animação: arquivos e pastas voam em arco do pendrive ao HD enquanto a linha entre eles enche.
        const float rowY = T + 84, cy = rowY + rowH / 2, ux = L + 40 + 44, hx = L + 40 + aw - 44;
        {
            float bump = calm ? 1.f : 1 + 0.06f * std::max(0.f, std::sin(t * 5.2f));
            gfx::rect(g, ux - 42, cy - 52, 84, 84, ui::alpha(red, 0.14f * k), 20);
            stick(g, ux, cy - 6, 1.1f * bump, k);
            gfx::rect(g, hx - 42, cy - 52, 84, 84, ui::alpha(green, 0.14f * k), 20);
            hdd(g, hx, cy - 10, 1.05f, k);
            gfx::text(g, ui::F_TINY, "USB", ux, cy + 42, ui::alpha(ui::MUTED, k), 1);
            gfx::text(g, ui::F_TINY, tr(K::UsbHardDrive), hx, cy + 42, ui::alpha(ui::MUTED, k), 1);
            const float lx = ux + 52, lw = (hx - 52) - lx, ly = cy - 12;
            gfx::rect(g, lx, ly, lw, 4, ui::alpha(ui::SURFACE2, k), 2);
            const float cycle = 2.4f, p = still ? 1.f : std::fmod(t, cycle) / cycle;
            gfx::hgrad(g, lx, ly, lw * p, 4, ui::alpha(red, k), ui::alpha(green, k), 2);
            if (!calm) for (int i = 0; i < 4; ++i) {
                float q = std::fmod(t / cycle + float(i) * 0.25f, 1.f);
                float x = lx + lw * q, y = ly - std::sin(q * 3.14159265f) * 34, a = clamp01(std::min(q, 1 - q) * 6) * k;
                item(g, x, y, i % 2 == 1, 0.6f + 0.4f * std::sin(q * 3.14159265f), a);
            }
        }

        // Texto à direita.
        {
            float y = cy - (titleH + 10 + bodyH) / 2;
            for (const auto& l : titleLines) { gfx::text(g, ui::F_H2, l, tx, y, ui::alpha(ui::TEXT, k)); y += g.fonts[ui::F_H2].lineH + 2; }
            y += 10;
            for (const auto& l : bodyLines) { gfx::text(g, ui::F_SMALL, l, tx, y, ui::alpha(ui::MUTED, k)); y += g.fonts[ui::F_SMALL].lineH + 3; }
        }

        // Os três passos numa faixa.
        {
            const float sy = rowY + rowH + 18, sx = L + 32, sw = P - 64;
            gfx::rect(g, sx, sy, sw, stepsH, ui::alpha(ui::SURFACE2, 0.8f * k), 14);
            const K steps[3] = {K::UsbStep1, K::UsbStep2, K::UsbStep3};
            const float cw = (sw - 24) / 3;
            for (int i = 0; i < 3; ++i) {
                float x = sx + 12 + cw * float(i), a = still ? k : clamp01((st - 0.3f - 0.12f * float(i)) / 0.3f) * k;
                char n[4]; std::snprintf(n, sizeof n, "%d", i + 1);
                gfx::rect(g, x + 4, sy + (stepsH - 24) / 2, 24, 24, ui::alpha(red, 0.2f * a), 12);
                gfx::text(g, ui::F_TINY, n, x + 16, sy + (stepsH - 24) / 2 + 4, ui::alpha(rgb(0xff9aa5), a), 1);
                gfx::text(g, ui::F_SMALL, gfx::ellipsize(g, ui::F_SMALL, tr(steps[i]), cw - 44), x + 36, sy + (stepsH - g.fonts[ui::F_SMALL].lineH) / 2, ui::alpha(ui::TEXT, 0.9f * a));
            }
        }
        bigButton(g, L + 32, T + PH - 52 - 28, "A", XA, tr(K::UsbOk), true, k);
    }
};

struct CacheNotice {
    static constexpr float THRESHOLD = 0.9f;
    bool open = false, done = false, clearRequested = false;
    long long used = 0, capacity = 1;
    int focus = 0;
    uint64_t openAt = 0, checkAt = 0;
    uisound::Player* sound = nullptr;
    void play(uisound::Kind k) { if (sound) sound->play(k); }
    // Confere o uso de tempos em tempos; abre uma vez por sessão ao passar do limite. XT_CACHE_FULL=1 força no PC.
    bool due(uint64_t now) { if (done || open || now < checkAt) return false; checkAt = now + 30000; return true; }
    void check(long long u, long long cap) {
        used = u; capacity = cap > 0 ? cap : 1;
        if (std::getenv("XT_CACHE_FULL")) used = capacity * 93 / 100;
        if (float(used) >= THRESHOLD * float(capacity)) {
            open = true; done = true; focus = 0; openAt = SDL_GetTicks(); play(uisound::UPD_FOUND);
            LOG("cache: %lld de %lld MB, aviso para esvaziar", used >> 20, capacity >> 20);
        }
    }
    bool input(Input& in) {
        if (!open) return false;
        if (in.hit(Input::LEFT) && focus > 0) { --focus; play(uisound::MOVE); }
        else if (in.hit(Input::RIGHT) && focus < 1) { ++focus; play(uisound::MOVE); }
        else if (in.hit(Input::A)) { open = false; if (focus == 0) clearRequested = true; play(uisound::SELECT); }
        else if (in.hit(Input::B)) { open = false; play(uisound::BACK); }
        in.clear();
        return true;
    }
    void draw(gfx::Gfx& g, i18n::Lang lang) {
        if (!open) return;
        auto tr = [&](K k) { return i18n::get(lang, k); };
        const uint64_t now = SDL_GetTicks();
        const bool still = ui::fxOff();
        const float st = still ? 10.f : float(now - openAt) / 1000.f, k = easeOut(st / 0.4f);
        const Color amber = rgb(0xffb020);
        gfx::rect(g, -400, -400, ui::W + 800, ui::H + 800, {0, 0, 0, 0.74f * k}, 0);
        const float P = std::min(780.f, ui::W - 80), L = (ui::W - P) / 2, tx = L + 150, tw = L + P - 40 - tx;
        auto body = gfx::wrap(g, ui::F_SMALL, tr(K::CacheFullBody), tw, 4);
        const float bodyH = float(body.size()) * (g.fonts[ui::F_SMALL].lineH + 3);
        const float textH = g.fonts[ui::F_H2].lineH + 10 + bodyH, headH = std::max(92.f, textH);
        const float PH = 40 + headH + 26 + 44 + 22 + 52 + 30;
        const float T = std::max(16.f, (720 - PH) / 2) + (1 - k) * 40;
        gfx::shadow(g, L, T + 12, P, PH, 28, 40, 0.7f * k);
        gfx::rect(g, L, T, P, PH, ui::alpha(ui::SURFACE, k), 24);
        gfx::hgrad(g, L + 32, T, P - 64, 4, ui::alpha(amber, k), ui::alpha(ui::A2, k), 2);
        // Ícone: cilindro de disco que enche até o uso atual.
        {
            const float ix = L + 40, iy = T + 40, iw = 80, ih = 92, fill = clamp01(float(used) / float(capacity)) * easeOut((st - 0.2f) / 0.8f);
            gfx::rect(g, ix, iy, iw, ih, ui::alpha(ui::SURFACE2, k), 18);
            gfx::vgrad(g, ix, iy + ih * (1 - fill), iw, ih * fill, ui::alpha(amber, k), ui::alpha(rgb(0xd97706), k), 18);
            for (int i = 1; i < 3; ++i) gfx::rect(g, ix + 10, iy + ih * float(i) / 3, iw - 20, 2, ui::alpha(ui::SURFACE, 0.6f * k), 1);
        }
        float y = T + 40;
        gfx::text(g, ui::F_H2, tr(K::CacheFullTitle), tx, y, ui::alpha(ui::TEXT, k));
        y += g.fonts[ui::F_H2].lineH + 10;
        for (const auto& l : body) { gfx::text(g, ui::F_SMALL, l, tx, y, ui::alpha(ui::MUTED, k)); y += g.fonts[ui::F_SMALL].lineH + 3; }
        y = T + 40 + headH + 26;
        // Barra de uso com "632 / 680 MB" (o tamanho real dos dois anéis).
        {
            const float bx = L + 40, bw = P - 80, f = clamp01(float(used) / float(capacity)) * easeOut((st - 0.2f) / 0.8f);
            gfx::rect(g, bx, y, bw, 12, ui::alpha(ui::SURFACE2, k), 6);
            gfx::hgrad(g, bx, y, bw * f, 12, ui::alpha(rgb(0x22c55e), k), ui::alpha(amber, k), 6);
            char mb[48]; std::snprintf(mb, sizeof mb, "%lld / %lld MB", used >> 20, capacity >> 20);
            gfx::text(g, ui::F_TINY, mb, bx + bw, y + 20, ui::alpha(ui::MUTED, k), 2);
            y += 50;
        }
        float bx = L + 32, by = T + PH - 52 - 28;
        bx += bigButton(g, bx, by, "A", XA, tr(K::CacheClearNow), focus == 0, k) + 14;
        bigButton(g, bx, by, "B", XB, tr(K::UpdateLater), focus == 1, k);
    }
};
}  // namespace notices
