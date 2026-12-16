// Avisos: cada sonido en cada estilo y cada modo envolvente, y que cada vibración sea distinta y se note.
// Uso: c++ -std=c++20 -O2 -Iclient/src $(pkg-config --cflags --libs sdl3) bench/notices/test.cpp -o /tmp/notices && /tmp/notices [carpeta para los WAV]
#include <SDL3/SDL.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>
#include "notice_sound.hpp"
#include "haptics.hpp"
static int bad = 0, total = 0;
static void check(bool ok, const std::string& what) { ++total; if (!ok) { ++bad; std::printf("FALLO %s\n", what.c_str()); } }
static const char* names[] = {"xp", "mision", "logro", "pase", "cofre", "nivel", "casi-nivel", "protector", "racha-perdida", "amigo", "amigo-ok", "reaccion", "duelo", "victoria", "te-pasan", "fecha", "telefono", "texto", "error"};
static void wav(const std::string& path, const std::vector<float>& pcm, int ch) {
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return;
    const uint32_t data = uint32_t(pcm.size() * 2), rate = nsound::RATE; auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(uint16_t(ch)); u32(rate); u32(rate * uint32_t(ch) * 2); u16(uint16_t(ch * 2)); u16(16); std::fwrite("data", 1, 4, f); u32(data);
    for (float v : pcm) u16(uint16_t(int16_t(v * 32767)));
    std::fclose(f);
}
int main(int argc, char** argv) {
    using namespace nsound;
    double slow = 0, first = 0, behind = 1e9; size_t big = 0;
    for (int th = CRYSTAL; th < THEMES; ++th) for (int lay = STEREO; lay <= SURROUND; ++lay) for (int id = 0; id < COUNT; ++id) {
        const std::string what = std::string(themeName(th)) + " " + std::to_string(lay) + " " + names[id]; const int ch = channelsOf(lay);
        const auto t0 = std::chrono::steady_clock::now();
        const auto pcm = render(score(Id(id), th, 0, ROLL), lay);
        slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); big = std::max(big, pcm.size() * 4);
        {   // por trozos: cuánto tarda el primero y cuánta ventaja le saca el cálculo al altavoz
            const auto t1 = std::chrono::steady_clock::now(); double played = 0; bool any = false;
            renderTo(score(Id(id), th, 0, ROLL), lay, {}, [&](const float*, size_t n) { const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count(); if (!any) { any = true; first = std::max(first, ms); } else { const double r = played / std::max(.01, ms); if (r < 14) std::printf("  justo: %s %.1fx a los %.0f ms\n", what.c_str(), r, played); behind = std::min(behind, r); } played += 1000.0 * n / RATE; });
        }
        float peak = 0; double e[6] = {}; bool fine = true;
        for (size_t i = 0; i < pcm.size(); ++i) { if (!std::isfinite(pcm[i])) fine = false; peak = std::max(peak, std::fabs(pcm[i])); e[i % size_t(ch)] += pcm[i] * pcm[i]; }
        check(fine, what + ": numeros validos"); check(peak > .05f && peak <= .951f, what + ": volumen " + std::to_string(peak));
        if (lay == SURROUND && id != TICK && id != ERR) { double top = 0; for (double v : e) top = std::max(top, v); for (int c = 0; c < 6; ++c) check(e[c] > top * .004, what + ": suena el altavoz " + std::to_string(c)); }
        if (lay != SURROUND && id != TICK && id != ERR) { double diff = 0; for (size_t i = 0; i + 1 < pcm.size(); i += 2) diff += (pcm[i] - pcm[i + 1]) * (pcm[i] - pcm[i + 1]); check(diff > (e[0] + e[1]) * .01, what + ": izquierda y derecha distintas"); }
        if (argc > 1) wav(std::string(argv[1]) + "/" + themeName(th) + "-" + std::to_string(lay) + "-" + names[id] + ".wav", pcm, ch);
        if (lay == SURROUND && th == BUBBLE) { std::printf("%-14s pico %.2f ", names[id], peak); double sum = 0; for (double v : e) sum += v; static const char* n[] = {"FL", "FR", "C", "SUB", "BL", "BR"}; for (int c = 0; c < 6; ++c) std::printf(" %s %2.0f%%", n[c], 100 * e[c] / sum); std::printf("\n"); }
    }
    std::printf("lo mas lento %.1f ms, primer trozo %.2f ms, va %.0f veces por delante, lo mas grande %zu KB\n", slow, first, behind, big / 1024);
    { const auto a = render(score(XP, BUBBLE, 0, 0), STEREO), b = render(score(XP, BUBBLE, 5, 0), STEREO); auto cross = [](const std::vector<float>& v) { int n = 0; for (size_t i = 2; i < std::min<size_t>(v.size(), 20000); i += 2) n += (v[i] > 0) != (v[i - 2] > 0); return n; };
      check(cross(b) > cross(a) * 1.2, "premios seguidos: cada vez mas agudo"); }
    { Levels quiet; quiet.rear = 0; const auto p = render(score(LEVEL, BUBBLE, 0, 0), SURROUND, quiet); double r = 0; for (size_t i = 4; i < p.size(); i += 6) r += std::fabs(p[i]) + std::fabs(p[i + 1]); check(r == 0, "respeta el nivel de los altavoces traseros"); }
    for (int t = 0; t < THEMES; ++t) check(themeFrom(themeName(t)) == t, "guardar y leer el estilo");
    // Vibración: todas distintas, y cada pulso con fuerza y duración para que el motor llegue a moverse.
    std::set<std::string> seen;
    for (int k = haptics::N_XP; k <= haptics::N_LINK; ++k) {
        const auto p = haptics::pattern(haptics::Kind(k)); std::string key;
        for (int i = 0; i < p.count; ++i) { const auto& b = p.beats[i]; key += std::to_string(b.at) + "," + std::to_string(b.ms) + "," + std::to_string(int(b.low * 100)) + "," + std::to_string(int(b.high * 100)) + ";";
            check(b.ms >= 80 && std::max(b.low, b.high) >= .5f, "aviso " + std::to_string(k) + ": pulso que se nota"); check(i == 0 || b.at - p.beats[i - 1].at >= 120, "aviso " + std::to_string(k) + ": pulsos separados"); }
        check(seen.insert(key).second, "aviso " + std::to_string(k) + ": vibracion propia");
    }
    std::printf("%s notices %d/%d\n", bad ? "FALLO" : "PASS", total - bad, total); return bad != 0;
}
