#pragma once
// Sonidos de los avisos (EXP, misión, amigos, liga...): tres estilos sintetizados, sin archivos.
// Cada aviso es una lista de notas con sitio en la sala (az: grados, 0 delante, + derecha, ±180 detrás) que además pueden
// moverse (az -> az1). El reparto depende de Configuración -> Sonido envolvente:
//   estéreo: panorama y cancelación cruzada, que saca el sonido más allá de los dos altavoces;
//   amplio: panorama total y eco de Haas en el lado contrario;
//   auriculares 3D: retardo entre oídos y sombra de la cabeza, más oscuro por detrás;
//   5.1: entre los dos altavoces vecinos, graves al subwoofer y eco en los traseros.
// Se calcula en un hilo propio (una nota larga cuesta más de un cuadro en la Xbox) y sale por su propio canal: mover el
// mando por los menús no corta un aviso.
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace nsound {
enum Id { XP, MISSION, ACHIEVE, PASS, CHEST, LEVEL, NEAR, SHIELD, LOST, FRIEND, FRIEND_OK, REACT, DUEL, WIN, PASSED, SEASON, LINK, TICK, ERR, COUNT };
enum Theme { OFF, CRYSTAL, BUBBLE, ARCADE, THEMES };
enum Layout { STEREO, WIDE, PHONES, SURROUND };  // el mismo orden que audio::Mode
inline const char* themeName(int t) { static const char* n[] = {"off", "crystal", "bubble", "arcade"}; return n[std::clamp(t, 0, THEMES - 1)]; }
inline int themeFrom(const char* s) { const std::string v = s; for (int i = 0; i < THEMES; ++i) if (v == themeName(i)) return i; return BUBBLE; }

inline constexpr int RATE = 32000;   // SDL lo lleva a 48 kHz; un cuarto menos de cálculo en la Xbox
inline constexpr float ROLL = .36f;   // la medalla tarda esto en rodar hasta su sitio
inline constexpr float BOOM = .78f;   // golpe de la subida de nivel
inline constexpr float VOLUME = .46f;
enum Wave : uint8_t { SINE, TRI, SQUARE, NOISE };
struct Ev { Wave wave; float t, dur, f0, f1, glide, gain, az, az1, lp; bool sub; };

// ---------- Partituras ----------
struct Score {
    int theme; std::vector<Ev> ev;
    explicit Score(int th) : theme(th) { ev.reserve(160); }
    static float hz(float m) { return 440 * std::pow(2.f, (m - 69) / 12); }
    void osc(Wave w, float f0, float f1, float t, float dur, float g, float az, float az1, float glide = 0, float lp = 0, bool sub = false) {
        ev.push_back({w, t, dur, f0, f1, glide > 0 ? glide : dur, g, az, az1, lp, sub});
    }
    void nt(float m, float t, float dur, float g, float az = 0, float az1 = 1e3f) {  // una nota con el timbre del estilo
        const float f = hz(m); if (az1 > 999) az1 = az;
        if (theme == BUBBLE) { osc(SINE, f * .55f, f * 1.02f, t, std::min(dur, .32f), g * 1.5f, az, az1, .05f); osc(SINE, f * 2, f * 2, t + .03f, dur * .4f, g * .14f, az, az1); }
        else if (theme == ARCADE) { g *= 1.6f; osc(SQUARE, f, f, t, dur * .75f, g * .36f, az, az1, 0, 4200); osc(TRI, f / 2, f / 2, t, dur * .75f, g * .6f, az, az1); }
        else { osc(SINE, f, f, t, dur * 1.5f, g, az, az1); osc(SINE, f * 2.756f, f * 2.756f, t, dur * .45f, g * .3f, az, az1);
               osc(SINE, f * 5.404f, f * 5.404f, t, dur * .16f, g * .14f, az, az1); osc(TRI, f * 2, f * 2, t, dur * .5f, g * .1f, az, az1); }
    }
    void thump(float t, float g, float f = 120) { osc(SINE, f, 42, t, .26f, g, 0, 0, 0, 0, true); }
    void noise(float t, float dur, float f0, float f1, float g, float az, float az1) { ev.push_back({NOISE, t, dur, f0, f1, dur, g, az, az1, 0, false}); }
    void tap(float t, float g, float f, float az = 0) { osc(TRI, f, f * .55f, t, .05f, g, az, az); noise(t, .03f, 2600, 1800, g * .5f, az, az); }
    // La medalla entra por detrás a la derecha y rueda hasta su sitio.
    void roll(float t, float d) { noise(t, d, 500, 2600, .11f, 150, 35); for (int i = 0; i < 4; ++i) tap(t + d * i / 4, .05f + .02f * i, 700.f + 170 * i, 140.f - 30 * i); }
    // Destellos que dan la vuelta a la sala.
    void glit(float t, float base, int n, float from = 60, float step = 72) { static const int k[] = {0, 3, 7, 12, 10, 15}; for (int i = 0; i < std::min(n, 6); ++i) nt(base + k[i], t + i * .055f, .22f, .075f, from + step * i); }
};

// land: segundos hasta que aterriza la medalla; combo: premios seguidos (cada uno suena un grado más agudo).
inline std::vector<Ev> score(Id id, int theme, int combo, float land) {
    static const int penta[] = {0, 2, 4, 7, 9, 12, 14, 16, 19};
    Score s(theme); const float L = land; const int k = std::clamp(combo, 0, 8);
    if (L > .1f && id != LEVEL && id != TICK && id != ERR) s.roll(0, L);
    switch (id) {
    case XP: { const float b = 76 + penta[k]; s.nt(b, L, .16f, .2f, 60); s.nt(b + 7, L + .075f, .42f, .24f, -30, -120); if (k > 2) s.glit(L + .16f, b + 12, std::min(5, k)); s.thump(L, .18f + .05f * k, 150); break; }
    case MISSION: s.thump(L, .6f); s.tap(L, .3f, 900); s.nt(67, L, .2f, .2f, -50); s.nt(72, L + .11f, .2f, .2f, 50); s.nt(79, L + .22f, .55f, .26f, 0); s.glit(L + .3f, 84, 4, 110, 70); break;
    case ACHIEVE: s.thump(L, .35f); { const int m[] = {69, 73, 76, 81}; for (int i = 0; i < 4; ++i) s.nt(m[i], L + i * .075f, .5f, .21f, -110.f + 73 * i); } s.glit(L + .36f, 88, 5, 150, 60); break;
    case PASS: { const int m[] = {72, 74, 76, 79}; for (int i = 0; i < 4; ++i) { s.nt(m[i], L + i * .09f, .24f, .2f, -75.f + 50 * i); s.tap(L + i * .09f, .1f, 600.f + 90 * i, -75.f + 50 * i); } s.thump(L + .27f, .35f); s.glit(L + .36f, 91, 2, 140, 80); break; }
    case CHEST: for (int i = 0; i < 3; ++i) { const float at = L + .13f * i; s.thump(at, .4f, 170.f + i * 20); s.tap(at, .28f, 420.f + 80 * i, i == 0 ? -45.f : i == 1 ? 45.f : 0.f); }
        s.noise(L + .36f, .22f, 700, 5200, .14f, 0, 180); { const int m[] = {74, 78, 81, 86}; for (int i = 0; i < 4; ++i) s.nt(m[i], L + .5f + i * .05f, .6f, .18f, -135.f + 90 * i); } s.glit(L + .68f, 90, 5); break;
    case LEVEL: {
        s.noise(0, BOOM - .03f, 300, 6000, .18f, -180, 180); { const int m[] = {60, 64, 67, 72, 76}; for (int i = 0; i < 5; ++i) s.nt(m[i], .18f + i * .1f, .2f, .15f, 180.f - 72 * i); }
        s.thump(BOOM, 1, 140); s.noise(BOOM, .25f, 5200, 1500, .07f, -40, -130); s.noise(BOOM, .25f, 5200, 1500, .07f, 40, 130);
        { const int m[] = {60, 67, 72, 76, 79}; const float az[] = {0, -30, 30, -110, 110}; for (int i = 0; i < 5; ++i) s.nt(m[i], BOOM + i * .012f, 1.3f, .16f, az[i]); }
        s.glit(BOOM + .22f, 84, 6, 0, 60); s.glit(BOOM + .6f, 91, 5, 180, -72); break; }
    case NEAR: s.thump(L, .15f, 130); for (int i = 0; i < 3; ++i) s.nt(72.f + (i == 0 ? 0 : i == 1 ? 4 : 7), L + i * .14f, .3f, .24f, -120.f + 60 * i); break;  // sin la nota final: suena al subir
    case SHIELD: s.thump(L, .45f, 200); s.nt(74, L, .9f, .22f, 0); s.nt(81, L + .03f, .8f, .14f, -110); s.nt(81, L + .03f, .8f, .1f, 110); s.nt(86, L + .16f, .6f, .1f, 180); break;
    case LOST: s.thump(L + .17f, .25f, 90); s.nt(64, L, .3f, .28f, -20, -60); s.nt(59, L + .17f, .55f, .28f, 20, 150); s.noise(L + .12f, .5f, 1400, 300, .09f, 0, -170); break;
    case FRIEND: case FRIEND_OK: case REACT:
        s.thump(L, .3f, 180); s.thump(L + .12f, .24f, 230); s.nt(79, L, .16f, .34f, -60); s.nt(84, L + .12f, id == FRIEND ? .5f : .3f, .37f, 60);
        if (id == FRIEND_OK) { s.nt(88, L + .27f, .2f, .2f, 120); s.nt(91, L + .36f, .5f, .22f, -120); }
        if (id == REACT) for (int i = 0; i < 6; ++i) s.osc(SINE, 420.f + i * 130, 900.f + i * 190, L + .26f + i * .07f, .08f, .22f, 60.f + i * 60, 60.f + i * 60, .04f);
        break;
    case DUEL: { const float h = L + .2f; s.noise(L, .2f, 600, 3800, .11f, -120, -10); s.noise(L, .2f, 600, 3800, .11f, 120, 10); s.thump(h, .8f, 160);
        const float f[] = {2093, 3140, 4710}; for (int i = 0; i < 3; ++i) s.osc(SQUARE, f[i], f[i] * .99f, h, .28f, .06f, (i - 1) * 35.f, (i - 1) * 130.f, 0, 9000);
        s.nt(62, h + .1f, .2f, .22f, -60); s.nt(62, h + .24f, .12f, .2f, 60); s.nt(69, h + .34f, .5f, .26f, 0); break; }
    case WIN: s.thump(L, .5f); for (int i = 0; i < 3; ++i) s.nt(72, L + i * .085f, .12f, .19f, -50.f + 50 * i); s.nt(76, L + .27f, .16f, .2f, 0);
        s.nt(79, L + .41f, .8f, .22f, -30); s.nt(84, L + .41f, .8f, .17f, 30); s.nt(72, L + .41f, .8f, .1f, -115); s.nt(76, L + .41f, .8f, .1f, 115); s.thump(L + .41f, .55f); s.glit(L + .55f, 88, 6, 0, 60); break;
    case PASSED: s.thump(L + .1f, .3f, 150); s.nt(76, L, .16f, .3f, 60, 20); s.nt(71, L + .1f, .4f, .3f, -20, -130); break;  // pasa de un lado al otro
    case SEASON: { const int m[] = {84, 79, 81, 76, 79, 84}; s.thump(L, .2f, 130); for (int i = 0; i < 6; ++i) s.nt(m[i], L + i * .12f, .5f, .2f, 60.f * i); for (int i = 0; i < 7; ++i) s.noise(L + i * .12f, .05f, 7200, 8200, .2f, -52.f * i, -52.f * i); break; }
    case LINK: s.tap(L, .35f, 520, -60); s.thump(L, .25f, 170); s.nt(72, L, .12f, .22f, -90, -30); s.tap(L + .13f, .35f, 900, 0); s.nt(79, L + .13f, .5f, .26f, 0); s.nt(79, L + .16f, .4f, .07f, 140); break;
    case TICK: s.tap(.02f, .2f, 1100, 0); s.nt(84, .03f, .12f, .11f, 0); break;
    default: s.osc(TRI, 196, 185, .02f, .16f, .4f, 0, 0); s.osc(TRI, 156, 147, .18f, .26f, .42f, 0, 0); s.thump(.18f, .35f, 110); break;
    }
    return std::move(s.ev);
}

// ---------- Reparto en la sala ----------
struct Ear { float g = 0, d = 0, a = 1, tg = 0, td = 0; };  // directo: ganancia, retardo, filtro; rebote: ganancia, retardo
inline void ears(int layout, float az, Ear& l, Ear& r) {
    const float rad = az * .01745329f, side = std::sin(rad), front = std::cos(rad), back = front < 0 ? -front : 0.f, w = std::fabs(side);
    auto lp = [](float fc) { return 1 - std::exp(-6.2831853f * fc / RATE); };
    if (layout == PHONES) {
        const float aBack = back > 0 ? lp(9000 - 4500 * back) : 1.f, far = lp(9000 - 6500 * w);
        Ear& nr = side >= 0 ? r : l; Ear& fr = side >= 0 ? l : r;
        nr = {1, 0, aBack, .08f, RATE * .009f}; fr = {1 - .5f * w, w * .00066f * RATE, aBack * far, .14f, RATE * .009f};
        return;
    }
    const float p = std::clamp(side * (layout == WIDE ? 1.f : .85f), -1.f, 1.f), ang = (p + 1) * .78539816f, dark = back > 0 ? lp(11000 - 5000 * back) : 1.f;
    l = {std::cos(ang) * 1.4142f, 0, dark, 0, 0}; r = {std::sin(ang) * 1.4142f, 0, dark, 0, 0};
    if (layout == WIDE) { l.td = r.td = RATE * .014f; (side > 0 ? l : r).tg = .3f * w; }
    else { l.td = r.td = RATE * .00025f; (side > 0 ? l : r).tg = -.32f * w * (1 - .3f * back); }  // 0,25 ms: anula lo que el oído lejano oiría del altavoz cercano
}
inline void speakers(float az, float g[6]) {  // FL FR C LFE BL BR
    static const float spk[6] = {0, 30, 110, 250, 330, 360}; static const int chan[6] = {2, 1, 5, 4, 0, 2};
    for (int i = 0; i < 6; ++i) g[i] = 0;
    const float a = std::fmod(std::fmod(az, 360.f) + 360.f, 360.f);
    int k = 0; while (k < 4 && a >= spk[k + 1]) ++k;
    const float t = (a - spk[k]) / (spk[k + 1] - spk[k]) * 1.5707963f;
    g[chan[k]] += std::cos(t); g[chan[k + 1]] += std::sin(t);
}

// Una nota en mono. Los senos giran un vector en vez de llamar a sin() en cada muestra.
inline void voice(const Ev& e, std::vector<float>& s, uint32_t& seed) {
    const size_t n = size_t(e.dur * RATE); s.assign(n, 0.f); if (!n) return;
    if (e.wave == NOISE) {  // ruido por un filtro de banda que se desliza
        float lo = 0, band = 0, f = 0; const float peak = .3f * n;
        for (size_t i = 0; i < n; ++i) {
            if (!(i & 31)) f = 2 * std::sin(3.14159265f * std::min(.16f, e.f0 * std::pow(e.f1 / e.f0, float(i) / n) / RATE));
            seed = seed * 1664525u + 1013904223u; const float w = float(int32_t(seed)) / 2147483648.f;
            lo += f * band; const float hi = w - lo - band; band += f * hi;
            s[i] = band * e.gain * (i < peak ? i / peak : (n - i) / (n - peak));
        }
        return;
    }
    const float atk = RATE * .003f, fall = std::exp(std::log(.0001f / e.gain) / n), step = 6.2831853f / RATE;
    float env = e.gain, c = 1, q = 0, cw = 1, sw = 0, ph = 0, inc = 0, low = 0; const float glideN = e.glide * RATE, al = e.lp > 0 ? 1 - std::exp(-6.2831853f * e.lp / RATE) : 1;
    for (size_t i = 0; i < n; ++i) {
        if (!(i & 31) && (i == 0 || (e.f1 != e.f0 && i < glideN + 32))) {
            const float f = e.f0 * std::pow(e.f1 / e.f0, std::min(1.f, i / glideN));
            if (e.wave == SINE) { cw = std::cos(step * f); sw = std::sin(step * f); } else inc = f / RATE;
        }
        float v;
        if (e.wave == SINE) { v = q; const float c2 = c * cw - q * sw; q = q * cw + c * sw; c = c2; if (!(i & 255)) { const float m = 1.5f - .5f * (c * c + q * q); c *= m; q *= m; } }
        else { v = e.wave == SQUARE ? (ph < .5f ? 1.f : -1.f) : 4 * std::fabs(ph - .5f) - 1; ph += inc; if (ph >= 1) ph -= 1; }
        v *= env * (i < atk ? i / atk : 1.f); env *= fall;
        if (al < 1) { low += al * (v - low); v = low; }
        s[i] = v;
    }
}
struct Levels { float center = 1, rear = 1, sub = 1; };  // ajustes de los altavoces (solo 5.1)
inline int channelsOf(int layout) { return layout == SURROUND ? 6 : 2; }
// sink(datos, cuadros) recibe el sonido por trozos en cuanto son definitivos: el principio sale mientras el final se calcula.
template <class Sink> inline void renderTo(std::vector<Ev> ev, int layout, Levels lv, Sink&& sink) {
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
    const int ch = channelsOf(layout); float end = 0; for (const Ev& e : ev) end = std::max(end, e.t + e.dur);
    const size_t total = size_t((end + .42f) * RATE);
    std::vector<float> out(total * size_t(ch), 0.f), wet(total, 0.f), s; uint32_t seed = 0x2545F491u;
    constexpr size_t B = 64;
    auto mix = [&](const std::vector<float>& in, size_t at, float az, float az1, float gain) {
        const size_t n = in.size(); if (!n || at >= total) return;
        if (layout == SURROUND) {
            float a[6], b[6]; speakers(az, a);
            for (size_t i0 = 0; i0 < n; i0 += B) {
                const size_t m = std::min({B, n - i0, total > at + i0 ? total - at - i0 : size_t(0)}); if (!m) break;
                speakers(az + (az1 - az) * std::min(1.f, float(i0 + B) / n), b);
                for (int c = 0; c < 6; ++c) { if (a[c] <= 0 && b[c] <= 0) continue; const float d = (b[c] - a[c]) / B; float* o = &out[(at + i0) * 6 + size_t(c)]; for (size_t i = 0; i < m; ++i) o[i * 6] += in[i0 + i] * gain * (a[c] + d * i); }
                std::copy(b, b + 6, a);
            }
            return;
        }
        Ear e0[2], e1[2]; ears(layout, az, e0[0], e0[1]); float low[2] = {0, 0}; const size_t tail = size_t(RATE * .015f);
        auto get = [&](float x) { if (x < 0) return 0.f; const size_t i = size_t(x); const float f = x - i; return i + 1 < n ? in[i] + (in[i + 1] - in[i]) * f : 0.f; };
        for (size_t i0 = 0; i0 < n + tail; i0 += B) {
            const size_t m = std::min({B, n + tail - i0, total > at + i0 ? total - at - i0 : size_t(0)}); if (!m) break;
            ears(layout, az + (az1 - az) * std::min(1.f, float(i0 + B) / n), e1[0], e1[1]);
            for (int c = 0; c < 2; ++c) {
                const Ear &p = e0[c], &q = e1[c]; float* o = &out[(at + i0) * 2 + size_t(c)];
                for (size_t i = 0; i < m; ++i) {
                    const float u = float(i) / B, x = float(i0 + i), d = p.d + (q.d - p.d) * u;
                    low[c] += (p.a + (q.a - p.a) * u) * ((d > 0 ? get(x - d) : i0 + i < n ? in[i0 + i] : 0.f) - low[c]);
                    float v = low[c] * (p.g + (q.g - p.g) * u);
                    if (p.tg != 0 || q.tg != 0) v += (p.tg + (q.tg - p.tg) * u) * get(x - p.td);
                    o[i * 2] += v * gain;
                }
            }
            e0[0] = e1[0]; e0[1] = e1[1];
        }
    };
    // Eco de la sala: vuelve desde atrás, una vez por cada lado.
    struct Tap { size_t at; float az, g; Ear e[2]; float spk[6]; float low[2]; };
    const bool rears = layout == SURROUND;
    Tap taps[3] = {{size_t(.13f * RATE), -120, rears ? .3f : .24f, {}, {}, {}}, {size_t(.19f * RATE), 120, rears ? .26f : .18f, {}, {}, {}}, {size_t(.31f * RATE), 180, .08f, {}, {}, {}}};
    for (Tap& t : taps) { if (rears) speakers(t.az, t.spk); else ears(layout, t.az, t.e[0], t.e[1]); }
    float damp = 0; size_t damped = 0, done = 0; const float da = 1 - std::exp(-6.2831853f * 3200 / RATE);
    const size_t fade = std::min<size_t>(size_t(RATE * .03f), total);
    auto finish = [&](size_t to) {  // lo anterior a "to" ya no cambia: eco, niveles y a sonar
        to = std::min(to, total); if (to <= done) return;
        for (; damped < to; ++damped) { damp += da * (wet[damped] - damp); wet[damped] = damp; }
        for (Tap& t : taps) for (size_t i = std::max(done, t.at); i < to; ++i) {
            if (rears) { const float v = wet[i - t.at] * t.g; for (int c = 4; c < 6; ++c) out[i * 6 + size_t(c)] += v * t.spk[c]; if (t.spk[0] > 0) out[i * 6] += v * t.spk[0]; if (t.spk[1] > 0) out[i * 6 + 1] += v * t.spk[1]; continue; }
            for (int c = 0; c < 2; ++c) {
                const Ear& e = t.e[c]; const size_t d = t.at + size_t(e.d), td = t.at + size_t(e.td);
                t.low[c] += e.a * ((i >= d ? wet[i - d] : 0.f) - t.low[c]);
                out[i * 2 + size_t(c)] += t.g * (t.low[c] * e.g + (i >= td ? wet[i - td] * e.tg : 0.f));
            }
        }
        for (size_t i = done; i < to; ++i) {
            const float f = VOLUME * (total - i < fade ? float(total - 1 - i) / fade : 1.f); float* o = &out[i * size_t(ch)];
            for (int c = 0; c < ch; ++c) o[c] = std::clamp(o[c] * f * (!rears || c < 2 ? 1.f : c == 2 ? lv.center : c == 3 ? lv.sub : lv.rear), -.95f, .95f);
        }
        sink(&out[done * size_t(ch)], to - done); done = to;
    };
    for (const Ev& e : ev) {
        const size_t at = size_t(e.t * RATE); if (at >= done + RATE / 25) finish(at);
        voice(e, s, seed);
        if (!e.sub) for (size_t i = 0; i < s.size() && at + i < total; ++i) wet[at + i] += s[i];
        if (e.sub && rears) {  // el golpe: subwoofer, y la sala entera por debajo
            for (size_t i = 0; i < s.size() && at + i < total; ++i) { float* o = &out[(at + i) * 6]; o[3] += .95f * s[i]; o[0] += .5f * s[i]; o[1] += .5f * s[i]; o[2] += .35f * s[i]; o[4] += .3f * s[i]; o[5] += .3f * s[i]; }
        } else mix(s, at, e.az, e.az1, 1);
    }
    finish(total);
}
inline std::vector<float> render(const std::vector<Ev>& ev, int layout, Levels lv = {}) {
    std::vector<float> all; renderTo(ev, layout, lv, [&](const float* p, size_t n) { all.insert(all.end(), p, p + n * size_t(channelsOf(layout))); }); return all;
}

struct Player {
    int theme = BUBBLE, layout = STEREO; Levels levels;
    struct Job { Id id; int theme, layout, combo; float land; Levels lv; };
    SDL_AudioStream* stream[2] = {}; int chans[2] = {2, 2}; int turn = 0;  // dos canales: el premio siguiente no corta la cola del anterior
    SDL_Thread* thread = nullptr; SDL_Mutex* m = nullptr; SDL_Condition* cv = nullptr; bool quit = false, has = false; Job job{};
    void init(int mode) {
        layout = std::clamp(mode, 0, 3);
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, RATE};
        for (auto& s : stream) { s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr); if (!s) { SDL_Log("sonidos de avisos: %s", SDL_GetError()); return; } SDL_ResumeAudioStreamDevice(s); }
        m = SDL_CreateMutex(); cv = SDL_CreateCondition();
        if (m && cv) thread = SDL_CreateThread(run, "avisos", this);
    }
    void play(Id id, int combo = 0, float land = ROLL) {
#ifndef __XSDK__
        static const bool trace = std::getenv("XT_TRACE_HAPTICS") != nullptr;
        if (trace) std::fprintf(stderr, "aviso: sonido %d combo %d %s modo %d\n", int(id), combo, themeName(theme), layout);
#endif
        if (theme == OFF || !thread) return;
        SDL_LockMutex(m); job = {id, theme, layout, combo, land, levels}; has = true; SDL_SignalCondition(cv); SDL_UnlockMutex(m);
    }
    static int run(void* self) {
        auto& p = *static_cast<Player*>(self);
        for (;;) {
            SDL_LockMutex(p.m); while (!p.has && !p.quit) SDL_WaitCondition(p.cv, p.m);
            if (p.quit) { SDL_UnlockMutex(p.m); return 0; }
            const Job j = p.job; p.has = false; SDL_UnlockMutex(p.m);
            const int i = p.turn; p.turn ^= 1; const int ch = channelsOf(j.layout);
            SDL_ClearAudioStream(p.stream[i]);
            if (p.chans[i] != ch) { const SDL_AudioSpec spec{SDL_AUDIO_F32, ch, RATE}; if (!SDL_SetAudioStreamFormat(p.stream[i], &spec, nullptr)) { SDL_Log("sonidos de avisos %d ch: %s", ch, SDL_GetError()); continue; } p.chans[i] = ch; }
            renderTo(score(j.id, j.theme, j.combo, j.land), j.layout, j.lv, [&](const float* d, size_t n) { SDL_PutAudioStreamData(p.stream[i], d, int(n * size_t(ch) * sizeof(float))); });
        }
    }
    void close() {
        if (thread) { SDL_LockMutex(m); quit = true; SDL_SignalCondition(cv); SDL_UnlockMutex(m); SDL_WaitThread(thread, nullptr); thread = nullptr; }
        for (auto& s : stream) { if (s) SDL_DestroyAudioStream(s); s = nullptr; }
        if (cv) SDL_DestroyCondition(cv);
        if (m) SDL_DestroyMutex(m);
        cv = nullptr; m = nullptr;
    }
    ~Player() { close(); }
};
}  // namespace nsound
