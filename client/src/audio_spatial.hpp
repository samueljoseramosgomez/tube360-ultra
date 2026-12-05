#pragma once
// Modos de som para quem tem só dois canais (TV, soundbar estéreo, fones), além do 5.1 de audio_upmix.hpp.
//  - Wide: estéreo amplo. Reforça a diferença entre os lados (ambiente, instrumentos abertos) acima de 200 Hz;
//    o meio (voz) e os graves ficam como estão. Sem atraso.
//  - Binaural: 3D para fones. Recebe o 5.1 do Upmix e põe cada alto-falante virtual em volta da cabeça
//    (centro 0°, frontais ±30°, traseiros ±110°) com o modelo de cabeça esférica de Brown e Duda (1998):
//    atraso entre os ouvidos (até ~0,66 ms) e sombra da cabeça (filtro de 1ª ordem que tira agudos do ouvido
//    do outro lado). Os traseiros perdem um pouco de agudo, como acontece com sons que vêm de trás,
//    e reflexões curtas de sala tiram o som de "dentro da cabeça".
// Memória fixa; roda no worker de áudio com a fila do SDL travada, como o Upmix.
#include <algorithm>
#include <array>
#include <cmath>

namespace audio {
enum Mode { STEREO, WIDE, HEADPHONES, SURROUND51, MODE_COUNT };

// Limitador de pico estéreo: em vez de cortar em ±1 (distorce), baixa o volume na hora do pico e volta em ~50 ms.
class Limiter {
  float env = 0;
public:
  void reset() { env = 0; }
  void run(float& l, float& r) {
    constexpr float ceil = 0.95f, rel = 0.99955f;  // ~50 ms de volta
    const float p = std::fmax(std::fabs(l), std::fabs(r));
    env = p > env ? p : env * rel + p * (1 - rel);
    if (env < 1e-20f) env = 0;
    if (env > ceil) { const float g = ceil / env; l *= g; r *= g; }
    l = std::clamp(l, -1.f, 1.f); r = std::clamp(r, -1.f, 1.f);
  }
};

class Wide {
  float lp = 0;
  Limiter lim;
public:
  void reset() { lp = 0; lim.reset(); }
  void run(const float* in, int frames, float* out) {
    constexpr float aLp = 0.02809f;  // 1 - exp(-2*pi*200/44100)
    for (int i = 0; i < frames; ++i) {
      const float l = in[i * 2], r = in[i * 2 + 1], m = 0.5f * (l + r), s = 0.5f * (l - r);
      lp += aLp * (s - lp); if (std::fabs(lp) < 1e-20f) lp = 0;
      const float sw = s + 0.5f * (s - lp);  // lados com 50 % a mais acima de 200 Hz
      float l2 = 0.9f * (m + sw), r2 = 0.9f * (m - sw);
      lim.run(l2, r2);
      out[i * 2] = l2; out[i * 2 + 1] = r2;
    }
  }
};

class Binaural {
  static constexpr int SRC = 5, HIST = 64, ROOM = 1024;
  static constexpr int chan[SRC] = {0, 1, 2, 4, 5};             // FL, FR, C, BL, BR no quadro 5.1
  static constexpr float az[SRC] = {-30, 30, 0, -110, 110};      // graus, positivo à direita
  static constexpr float gain[SRC] = {1.f, 1.f, 0.85f, 0.95f, 0.95f};
  struct Ear { float b0, b1, a1; int delay; float x1 = 0, y1 = 0; };
  std::array<std::array<Ear, 2>, SRC> ear{};
  std::array<std::array<float, HIST>, SRC> hist{};
  std::array<float, SRC> rearLp{};
  std::array<float, ROOM * 2> room{};
  int hpos = 0, rpos = 0;
  Limiter lim;
  static float clean(float v) { return std::fabs(v) < 1e-20f ? 0.f : v; }
public:
  Binaural() {
    const double pi = 3.14159265358979323846, a = 0.0875, c = 343.0, fs = 44100.0;
    const double w0 = c / a, K = 2 * fs;
    for (int s = 0; s < SRC; ++s)
      for (int e = 0; e < 2; ++e) {
        // ângulo entre a fonte e o eixo do ouvido (ouvido esquerdo a -90°, direito a +90°)
        double th = std::fabs(double(az[s]) - (e ? 90.0 : -90.0)); if (th > 180) th = 360 - th;
        const double thr = th * pi / 180;
        const double alpha = 1.05 + 0.95 * std::cos(th / 150.0 * pi);      // sombra: 2 de frente para o ouvido, ~0,1 atrás
        const double tau = th < 90 ? a / c * (1 - std::cos(thr)) : a / c * (1 + (thr - pi / 2));
        Ear& E = ear[size_t(s)][size_t(e)];
        // H(s) = (2w0 + alpha*s) / (2w0 + s), transformada bilinear
        E.b0 = float((2 * w0 + alpha * K) / (2 * w0 + K));
        E.b1 = float((2 * w0 - alpha * K) / (2 * w0 + K));
        E.a1 = float((2 * w0 - K) / (2 * w0 + K));
        E.delay = int(std::lround(tau * fs));
      }
  }
  void reset() {
    for (auto& h : hist) h.fill(0);
    for (auto& s : ear) for (auto& e : s) e.x1 = e.y1 = 0;
    rearLp.fill(0); room.fill(0); hpos = rpos = 0; lim.reset();
  }
  // in: frames * 6 (FL, FR, C, LFE, BL, BR); out: frames * 2 para fones.
  void run(const float* in, int frames, float* out) {
    constexpr float aRear = 0.5034f;  // 1 - exp(-2*pi*5000/44100): sons de trás chegam mais abafados
    for (int i = 0; i < frames; ++i) {
      const float* f = in + size_t(i) * 6;
      float o[2] = {0, 0};
      for (int s = 0; s < SRC; ++s) {
        float x = f[chan[s]] * gain[s];
        if (s >= 3) { rearLp[size_t(s)] = clean(rearLp[size_t(s)] + aRear * (x - rearLp[size_t(s)])); x = rearLp[size_t(s)]; }
        hist[size_t(s)][size_t(hpos)] = x;
        for (int e = 0; e < 2; ++e) {
          Ear& E = ear[size_t(s)][size_t(e)];
          const float xd = hist[size_t(s)][size_t((hpos - E.delay + HIST) % HIST)];
          const float y = E.b0 * xd + E.b1 * E.x1 - E.a1 * E.y1;
          E.x1 = xd; E.y1 = clean(y);
          o[e] += y;
        }
      }
      hpos = (hpos + 1) % HIST;
      const float lfe = 0.3f * f[3];
      o[0] += lfe; o[1] += lfe;
      // sala pequena: duas reflexões por ouvido, uma do mesmo lado e uma cruzada
      auto tap = [&](int ms10, int e) { return room[size_t(((rpos - ms10 * 441 / 100 + ROOM) % ROOM) * 2 + e)]; };
      const float l = o[0] + 0.14f * tap(70, 0) + 0.09f * tap(130, 1);
      const float r = o[1] + 0.14f * tap(80, 1) + 0.09f * tap(140, 0);
      room[size_t(rpos) * 2] = o[0]; room[size_t(rpos) * 2 + 1] = o[1];
      rpos = (rpos + 1) % ROOM;
      float l2 = 0.8f * l, r2 = 0.8f * r;
      lim.run(l2, r2);
      out[i * 2] = l2; out[i * 2 + 1] = r2;
    }
  }
};
}  // namespace audio
