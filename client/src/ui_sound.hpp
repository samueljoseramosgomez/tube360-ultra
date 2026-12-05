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

namespace uisound {
enum Kind { MOVE, BUMP, WRAP, SELECT, BACK, ON, OFF, KEY, SPACE, ERASE, SUBMIT, KIND_COUNT };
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
    std::array<std::array<std::vector<float>, KIND_COUNT>, THEME_COUNT> bank;
    // Som envolvente: a mesma biblioteca aberta em 5.1 (FL, FR, C, LFE, BL, BR), feita só quando a opção é ligada.
    std::array<std::array<std::vector<float>, KIND_COUNT>, THEME_COUNT> bank6;
    bool surround = false;

    void init() {
        build();
        SDL_AudioSpec spec{SDL_AUDIO_F32, 1, rate};  // mono: SDL duplica para os canais do dispositivo
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (!stream) { SDL_Log("sons da interface: %s", SDL_GetError()); return; }
        SDL_ResumeAudioStreamDevice(stream);
    }
    // Abre cada som nos 6 alto-falantes: centro e frontais na hora, traseiros 12 ms depois (a sala "responde"),
    // e o subwoofer só com os graves (o "toc" do espaço, o fim de lista, as bolhas grandes).
    void buildSurround() {
        constexpr size_t delay = size_t(rate * 0.012);
        constexpr float aSub = 0.01695f;  // 1 - exp(-2*pi*120/44100)
        for (int t = 0; t < THEME_COUNT; ++t) for (int k = 0; k < KIND_COUNT; ++k) {
            const auto& in = bank[size_t(t)][size_t(k)];
            auto& out = bank6[size_t(t)][size_t(k)];
            out.assign(in.empty() ? 0 : (in.size() + delay) * 6, 0.f);
            float lp1 = 0, lp2 = 0;
            for (size_t i = 0; i < out.size() / 6; ++i) {
                const float s = i < in.size() ? in[i] : 0.f, d = i >= delay && i - delay < in.size() ? in[i - delay] : 0.f;
                lp1 += aSub * (s - lp1); lp2 += aSub * (lp1 - lp2);
                float* o = &out[i * 6];
                o[0] = 0.75f * s; o[1] = 0.75f * s; o[2] = 0.8f * s;
                o[3] = std::clamp(2.f * lp2, -1.f, 1.f);
                o[4] = 0.6f * d; o[5] = 0.6f * d;
            }
        }
    }
    // Troca o stream entre mono e 6 canais na hora (mesma ideia do player).
    void setSurround(bool on) {
        if (!stream) return;
        if (on && bank6[CLASSIC][MOVE].empty()) buildSurround();
        SDL_AudioSpec spec{SDL_AUDIO_F32, on ? 6 : 1, rate};
        SDL_ClearAudioStream(stream);
        if (SDL_SetAudioStreamFormat(stream, &spec, nullptr)) surround = on;
        else SDL_Log("sons da interface %s: %s", on ? "5.1" : "mono", SDL_GetError());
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
    }

    // pitch > 1 sobe o tom (p. ej. segundo a posição no menu); SDL reamostra o búfer pronto.
    void play(Kind kind, float pitch = 1) {
        if (theme == THEME_OFF || !stream) return;
        const auto& buf = surround ? bank6[theme][kind] : bank[theme][kind];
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
