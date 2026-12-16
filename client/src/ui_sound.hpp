#pragma once
// Sonidos de navegación sintetizados: sin archivos ni dependencias.
// Pensado para la Xbox 360: cada tema se calcula una vez al arrancar (~200 KB en mono) y cada
// pulsación solo copia un búfer ya hecho; el cambio de tono lo hace el remuestreador de SDL.
// Usan su propio stream de SDL, mezclado por SDL con el audio del reproductor.
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "haptics.hpp"

namespace uisound {
enum Kind { MOVE, BUMP, WRAP, SELECT, BACK, ON, OFF, KEY, SPACE, ERASE, SUBMIT,
            // Menu de atualização: sons com posição no espaço (veja Note e place()).
            UPD_OPEN, UPD_FOUND, UPD_TICK, UPD_READY, UPD_ERROR, UPD_CURRENT, UPD_CANCEL, KIND_COUNT };
// Igual a audio::Mode (Configurações → Sonido envolvente), repetido aqui para não depender do player.
enum Layout { LAYOUT_STEREO, LAYOUT_WIDE, LAYOUT_3D, LAYOUT_51 };
enum Theme { THEME_OFF, CLASSIC, BUBBLE, THEME_COUNT };

inline const char* themeName(int theme) { return theme == THEME_OFF ? "off" : theme == BUBBLE ? "bubble" : "classic"; }
inline int themeFromName(const char* name, int fallback) {
    std::string n = name;
    if (n == "off") return THEME_OFF;
    if (n == "bubble") return BUBBLE;
    if (n == "classic" || n == "on") return CLASSIC;  // "on" = valor antigo
    return fallback;
}

struct Player {
    static constexpr int rate = 44100;
    static constexpr double tau = 6.283185307179586;
    SDL_AudioStream* stream = nullptr;
    int theme = CLASSIC;
    float volume = 0.22f;
    uint32_t jitter = 0x2545F491u;
    std::array<std::array<std::vector<float>, KIND_COUNT>, THEME_COUNT> bank;  // mono (sons de navegação)
    // Biblioteca pronta no formato do modo de som atual (2 ou 6 canais intercalados).
    std::array<std::array<std::vector<float>, KIND_COUNT>, THEME_COUNT> out;
    int layout = LAYOUT_STEREO, channels = 2;
    bool surround = false;

    // Nota com posição: az em graus (0 à frente, + direita, ±180 atrás). sub = também vai ao subwoofer no 5.1.
    struct Note { float f0, f1, ms, gain, start, az; bool sub = false; };
    std::array<std::vector<Note>, KIND_COUNT> notes;

    void init(int mode = LAYOUT_STEREO) {
        build();
        SDL_AudioSpec spec{SDL_AUDIO_F32, 2, rate};
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (!stream) { SDL_Log("sons da interface: %s", SDL_GetError()); return; }
        SDL_ResumeAudioStreamDevice(stream);
        setMode(mode);
    }
    // Põe um som mono no espaço conforme o modo:
    //  estéreo: panorama suave (±60 %); amplo: panorama total + eco de Haas de 14 ms no lado oposto;
    //  fones 3D: atraso entre ouvidos (até 0,66 ms) e sombra da cabeça no ouvido oposto, de trás mais escuro;
    //  5.1: entre os dois alto-falantes vizinhos (C 0°, FR 30°, BR 110°, BL -110°, FL -30°), graves ao LFE.
    void place(std::vector<float>& dst, const std::vector<float>& in, size_t at, float az, bool sub) const {
        const float rad = az * 3.14159265f / 180, side = std::sin(rad), front = std::cos(rad);
        const size_t frames = in.size() + size_t(rate * 0.03);
        if (dst.size() < (at + frames) * size_t(channels)) dst.resize((at + frames) * size_t(channels), 0.f);
        auto put = [&](size_t i, int ch, float v) { if (i < frames) dst[(at + i) * size_t(channels) + size_t(ch)] += v; };
        auto pan = [](float p, float& l, float& r) { float a = (p + 1) * 0.78539816f; l = std::cos(a) * 1.41421356f; r = std::sin(a) * 1.41421356f; };
        if (layout == LAYOUT_51) {
            const float spk[5] = {0, 30, 110, 250, 330};  // C, FR, BR, BL, FL (graus no círculo)
            const int chan[5] = {2, 1, 5, 4, 0};
            float a = std::fmod(az + 360.f, 360.f);
            int k = 0; while (k < 4 && a >= spk[k + 1]) ++k;
            float a0 = spk[k], a1 = k == 4 ? 360.f : spk[k + 1], t = (a - a0) / (a1 - a0);
            float g0 = std::cos(t * 1.5707963f), g1 = std::sin(t * 1.5707963f);
            int c0 = chan[k], c1 = chan[k == 4 ? 0 : k + 1];
            float lp1 = 0, lp2 = 0;
            for (size_t i = 0; i < in.size(); ++i) {
                put(i, c0, g0 * in[i]); put(i, c1, g1 * in[i]);
                if (sub) { lp1 += 0.01695f * (in[i] - lp1); lp2 += 0.01695f * (lp1 - lp2); put(i, 3, std::clamp(1.8f * lp2, -1.f, 1.f)); }
            }
            return;
        }
        float l, r;
        if (layout == LAYOUT_3D) {
            // Ouvido perto: som direto. Ouvido longe: atrasado e com menos agudo (filtro de 1ª ordem).
            const size_t itd = size_t(std::fabs(side) * 0.00066f * rate);
            const float fc = 9000 - 6500 * std::fabs(side), aFar = 1 - std::exp(-6.2831853f * fc / rate);
            const float gFar = 0.5f + 0.5f * (1 - std::fabs(side));
            const float aBack = front < 0 ? 1 - std::exp(-6.2831853f * 5000.f / rate) : 1.f;  // de trás: mais escuro
            const int nearCh = side >= 0 ? 1 : 0, farCh = 1 - nearCh;
            float lpN = 0, lpF = 0;
            for (size_t i = 0; i < in.size() + itd; ++i) {
                const float s = i < in.size() ? in[i] : 0.f, d = i >= itd && i - itd < in.size() ? in[i - itd] : 0.f;
                lpN += aBack * (s - lpN); lpF += aFar * aBack * (d - lpF);
                put(i, nearCh, lpN); put(i, farCh, gFar * lpF);
            }
            // reflexão curta de sala (9 ms, lados trocados): tira o som de "dentro da cabeça"
            const size_t refl = size_t(rate * 0.009);
            for (size_t i = 0; i < in.size(); ++i) { put(i + refl, farCh, 0.14f * in[i]); put(i + refl, nearCh, 0.08f * in[i]); }
            return;
        }
        const bool wide = layout == LAYOUT_WIDE;
        pan(std::clamp(side * (wide ? 1.f : 0.6f), -1.f, 1.f), l, r);
        for (size_t i = 0; i < in.size(); ++i) { put(i, 0, l * in[i]); put(i, 1, r * in[i]); }
        if (wide && std::fabs(side) > 0.05f) {
            const size_t haas = size_t(rate * 0.014);
            const int opp = side > 0 ? 0 : 1;
            for (size_t i = 0; i < in.size(); ++i) put(i + haas, opp, 0.3f * std::fabs(side) * in[i]);
        }
    }
    // Recalcula a biblioteca para o modo de som (0 estéreo, 1 amplo, 2 fones 3D, 3 5.1) e troca o stream.
    void setMode(int mode) {
        layout = std::clamp(mode, 0, 3);
        channels = layout == LAYOUT_51 ? 6 : 2;
        surround = layout == LAYOUT_51;
        render();
        if (!stream) return;
        SDL_AudioSpec spec{SDL_AUDIO_F32, channels, rate};
        SDL_ClearAudioStream(stream);
        if (!SDL_SetAudioStreamFormat(stream, &spec, nullptr)) SDL_Log("sons da interface %d ch: %s", channels, SDL_GetError());
    }
    void render() {
        constexpr size_t delay = size_t(rate * 0.012);
        for (int t = 0; t < THEME_COUNT; ++t) for (int k = 0; k < KIND_COUNT; ++k) {
            auto& dst = out[size_t(t)][size_t(k)]; dst.clear();
            if (t == THEME_OFF) continue;
            if (!notes[size_t(k)].empty()) {
                for (const Note& n : notes[size_t(k)]) {
                    std::vector<float> one;
                    if (t == BUBBLE && !n.sub) bubble(one, n.f0 * 0.6f, n.f1 * 1.15f, n.ms, n.gain);
                    else tone(one, n.f0, n.f1, n.ms, n.gain);
                    for (auto& v : one) v *= volume;
                    place(dst, one, size_t(n.start * rate / 1000), n.az, n.sub);
                }
                for (auto& v : dst) v = std::clamp(v, -1.f, 1.f);
                continue;
            }
            const auto& in = bank[size_t(t)][size_t(k)];
            if (in.empty()) continue;
            if (layout != LAYOUT_51) {  // navegação: no centro, igual nos dois lados
                dst.resize(in.size() * 2);
                for (size_t i = 0; i < in.size(); ++i) dst[i * 2] = dst[i * 2 + 1] = in[i];
                continue;
            }
            // 5.1: centro e frontais na hora, traseiros 12 ms depois (a sala "responde"), subwoofer só com os graves.
            constexpr float aSub = 0.01695f;  // 1 - exp(-2*pi*120/44100)
            dst.assign((in.size() + delay) * 6, 0.f);
            float lp1 = 0, lp2 = 0;
            for (size_t i = 0; i < dst.size() / 6; ++i) {
                const float s = i < in.size() ? in[i] : 0.f, d = i >= delay && i - delay < in.size() ? in[i - delay] : 0.f;
                lp1 += aSub * (s - lp1); lp2 += aSub * (lp1 - lp2);
                float* o = &dst[i * 6];
                o[0] = 0.75f * s; o[1] = 0.75f * s; o[2] = 0.8f * s;
                o[3] = std::clamp(2.f * lp2, -1.f, 1.f);
                o[4] = 0.6f * d; o[5] = 0.6f * d;
            }
        }
    }
    void close() { if (stream) SDL_DestroyAudioStream(stream); stream = nullptr; }
    ~Player() { close(); }

    // Nota clássica: senoide com leve harmônico, glide linear de f0 a f1 e queda exponencial.
    static void tone(std::vector<float>& out, float f0, float f1, float ms, float gain, float startMs = 0) {
        size_t start = size_t(startMs * rate / 1000), count = size_t(ms * rate / 1000);
        if (out.size() < start + count) out.resize(start + count, 0.f);
        double phase = 0;
        for (size_t i = 0; i < count; ++i) {
            float t = float(i) / float(count);
            phase += tau * (f0 + (f1 - f0) * t) / rate;
            float env = std::min(1.f, float(i) / (rate * 0.003f)) * std::exp(-5.5f * t);
            float s = float(std::sin(phase) * 0.85 + std::sin(phase * 2) * 0.15) * env * gain;
            out[start + i] += s;
        }
    }
    // Bolha: senoide pura cuja frequência sobe depressa no começo (curva t^0,45), como uma bolha
    // que se solta na água; ataque de 1 ms e queda rápida dão o "plop".
    static void bubble(std::vector<float>& out, float f0, float f1, float ms, float gain, float startMs = 0) {
        size_t start = size_t(startMs * rate / 1000), count = size_t(ms * rate / 1000);
        if (out.size() < start + count) out.resize(start + count, 0.f);
        double phase = 0;
        for (size_t i = 0; i < count; ++i) {
            float t = float(i) / float(count);
            float f = f0 * std::pow(f1 / f0, std::pow(t, 0.45f));
            phase += tau * f / rate;
            float env = std::min(1.f, float(i) / (rate * 0.001f)) * std::exp(-6.5f * t) * (1 - t * t);
            float s = float(std::sin(phase)) * env * gain;
            out[start + i] += s;
        }
    }

    void build() {
        auto& c = bank[CLASSIC];
        tone(c[MOVE], 1250, 1150, 38, 0.55f);
        tone(c[BUMP], 240, 180, 55, 0.6f);
        tone(c[WRAP], 880, 1320, 60, 0.45f); tone(c[WRAP], 1320, 1760, 50, 0.3f, 35);
        tone(c[SELECT], 660, 660, 45, 0.5f); tone(c[SELECT], 990, 990, 70, 0.45f, 40);
        tone(c[BACK], 740, 520, 70, 0.5f);
        tone(c[ON], 700, 1050, 60, 0.5f);
        tone(c[OFF], 1050, 700, 60, 0.45f);
        tone(c[KEY], 1900, 1700, 22, 0.5f);                              // clique de tecla
        tone(c[SPACE], 430, 380, 55, 0.65f);                             // barra de espaço: "toc" grave
        tone(c[ERASE], 950, 480, 60, 0.5f);                              // apagar: desce
        tone(c[SUBMIT], 660, 660, 45, 0.45f); tone(c[SUBMIT], 880, 880, 45, 0.45f, 45); tone(c[SUBMIT], 1320, 1320, 90, 0.45f, 90);

        auto& b = bank[BUBBLE];
        bubble(b[MOVE], 520, 1250, 48, 0.7f);
        bubble(b[BUMP], 170, 330, 75, 0.75f);                       // bolha grande e grave
        bubble(b[WRAP], 480, 1100, 45, 0.6f); bubble(b[WRAP], 700, 1600, 45, 0.55f, 45); bubble(b[WRAP], 950, 2100, 50, 0.45f, 90);
        bubble(b[SELECT], 380, 900, 55, 0.65f); bubble(b[SELECT], 760, 1800, 60, 0.6f, 55);  // "pop-pop"
        bubble(b[BACK], 900, 1300, 35, 0.45f); bubble(b[BACK], 330, 700, 70, 0.65f, 40);    // bolha que afunda
        bubble(b[ON], 600, 1300, 40, 0.55f); bubble(b[ON], 900, 1900, 45, 0.5f, 40);
        bubble(b[OFF], 820, 1500, 40, 0.5f); bubble(b[OFF], 420, 850, 55, 0.55f, 40);
        bubble(b[KEY], 750, 1700, 30, 0.6f);                             // bolhinha
        bubble(b[SPACE], 240, 520, 80, 0.75f);                           // bolha grande e redonda
        bubble(b[ERASE], 1300, 1700, 25, 0.4f); bubble(b[ERASE], 500, 380, 60, 0.6f, 25);  // "pop" que murcha
        bubble(b[SUBMIT], 400, 900, 45, 0.6f); bubble(b[SUBMIT], 600, 1400, 45, 0.55f, 50); bubble(b[SUBMIT], 900, 2100, 70, 0.5f, 100);

        for (auto& set : bank) for (auto& buf : set) for (auto& s : buf) s = std::clamp(s * volume, -1.f, 1.f);

        // Menu de atualização. As notas andam pelo espaço: no estéreo de um lado ao outro, no 3D e no 5.1 também por trás.
        notes[UPD_OPEN] = {{523, 540, 70, 0.4f, 0, -55}, {659, 680, 70, 0.4f, 55, 0}, {784, 820, 120, 0.42f, 110, 55}};
        notes[UPD_FOUND] = {{1047, 1047, 120, 0.4f, 0, -70}, {1319, 1319, 120, 0.4f, 90, -25}, {1568, 1568, 130, 0.4f, 180, 25},
                            {2093, 2093, 240, 0.42f, 270, 70}, {2637, 2700, 260, 0.18f, 380, 180}, {110, 82, 160, 0.55f, 0, 0, true}};
        notes[UPD_TICK] = {{1760, 1700, 32, 0.3f, 0, -35}, {1760, 1700, 32, 0.14f, 70, 35}};
        notes[UPD_READY] = {{523, 523, 420, 0.32f, 0, -30}, {659, 659, 420, 0.32f, 0, 30}, {784, 784, 440, 0.32f, 0, 0},
                            {98, 70, 280, 0.6f, 0, 0, true}};
        {
            const float f[6] = {2093, 2349, 2637, 3136, 2637, 3520}, az[6] = {0, 60, 120, 180, -120, -60};
            for (int i = 0; i < 6; ++i) notes[UPD_READY].push_back({f[i], f[i] * 1.02f, 110, 0.2f, 140.f + 75.f * float(i), az[i]});
        }
        notes[UPD_ERROR] = {{220, 196, 140, 0.5f, 0, 0, true}, {207, 180, 200, 0.5f, 170, 0, true}};
        notes[UPD_CURRENT] = {{880, 880, 90, 0.4f, 0, -20}, {1175, 1175, 160, 0.4f, 85, 20}};
        notes[UPD_CANCEL] = {{784, 700, 90, 0.4f, 0, 40}, {523, 466, 160, 0.42f, 85, -40}};
    }

    // 6.6: prueba de altavoces (Configurações → Som): ruído rosa de 1 s num canal do 5.1 (ch: 0 FL, 1 FR, 2 C, 3 LFE,
    // 4 BL, 5 BR), como nos receivers. No subwoofer, só graves abaixo de ~90 Hz. gain: o nível escolhido (fator).
    // Toca mesmo com os sons da interface desligados; fora do 5.1 não faz nada.
    void testTone(int mask, float gain) {  // mask: bits dos canais (1 << ch)
        if (!stream || channels != 6 || !(mask & 0x3F)) return;
        const size_t n = size_t(rate * 1.0), fade = size_t(rate * 0.03);
        std::vector<float> buf(n * 6, 0.f);
        uint32_t seed = 0x1234567u; float b0 = 0, b1 = 0, b2 = 0, l1 = 0, l2 = 0;
        const float aSub = 1 - std::exp(-6.2831853f * 90.f / rate);
        for (size_t i = 0; i < n; ++i) {
            seed = seed * 1664525u + 1013904223u;
            const float w = float(int32_t(seed)) / 2147483648.f;
            b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;  // rosa (Kellet)
            float v = (b0 + b1 + b2 + w * 0.1848f) * 0.11f;
            l1 += aSub * (v - l1); l2 += aSub * (l1 - l2);
            const float env = i < fade ? float(i) / fade : i + fade > n ? float(n - i) / fade : 1.f;
            for (int ch = 0; ch < 6; ++ch) if (mask >> ch & 1) buf[i * 6 + size_t(ch)] = std::clamp((ch == 3 ? l2 * 4.f : v) * env * gain, -1.f, 1.f);
        }
        SDL_ClearAudioStream(stream);
        SDL_SetAudioStreamFrequencyRatio(stream, 1.f);
        SDL_PutAudioStreamData(stream, buf.data(), int(buf.size() * sizeof(float)));
    }
    // pitch > 1 sobe o tom (p. ej. segundo a posição no menu); SDL reamostra o búfer pronto.
    // Todo som da interface tem seu toque no controle, também com os sons desligados.
    static haptics::Kind touch(Kind k) {
        switch (k) {
            case MOVE: return haptics::MOVE;
            case KEY: return haptics::TICK;
            case SPACE: return haptics::SPACE;
            case ERASE: return haptics::ERASE;
            case SUBMIT: return haptics::SEND;
            case BUMP: return haptics::WALL;
            case BACK: case OFF: case UPD_CANCEL: return haptics::BACK;
            case WRAP: return haptics::JUMP;
            case UPD_READY: case UPD_FOUND: return haptics::GOOD;
            case UPD_ERROR: return haptics::WALL;
            case UPD_TICK: return haptics::TICK;
            default: return haptics::CLICK;
        }
    }
    void play(Kind kind, float pitch = 1) {
        haptics::ui(touch(kind));
        if (theme == THEME_OFF || !stream) return;
        const auto& buf = out[size_t(theme)][size_t(kind)];
        // Bolhas nunca soam idênticas: ±6 % de tom em cada movimento.
        if (theme == BUBBLE && (kind == MOVE || kind == KEY)) { jitter = jitter * 1664525u + 1013904223u; pitch *= 0.94f + 0.12f * float(jitter >> 8) / float(1u << 24); }
        if (buf.empty()) return;
        // Repetição rápida não acumula atraso: o som novo substitui o que ainda estava na fila.
        SDL_ClearAudioStream(stream);
        SDL_SetAudioStreamFrequencyRatio(stream, std::clamp(pitch, 0.5f, 2.f));
        SDL_PutAudioStreamData(stream, buf.data(), int(buf.size() * sizeof(float)));
    }
};
}
