#pragma once
// Música (5.7.7): o áudio que vai para a saída passa por aqui antes do SDL.
//  - Analyzer: guarda o último pedaço tocado (mono) para o visualizador ler na thread de desenho e tirar as bandas (FFT).
//  - Leveler: "Volume igualado": um controle automático de ganho lento, com limitador suave, para que todas as faixas
//    soem parecidas. Não mexe no que já está na fila do SDL; zera a cada faixa nova.
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <vector>

namespace musicdsp {

struct Analyzer {
  static constexpr int N = 1 << 18;  // ~6 s a 44,1 kHz: a Música deixa ~2 s na fila do SDL; a leitura pega 1024 amostras perto do que sai da caixa
  std::vector<float> ring = std::vector<float>(N, 0.f);
  std::atomic<uint64_t> written{0};
  std::atomic<bool> enabled{false};  // só trabalha com a tela da música aberta
  void reset() { written.store(0, std::memory_order_relaxed); }
  void push(const float* stereo, int frames) {
    if (!enabled.load(std::memory_order_relaxed) || frames <= 0) return;
    uint64_t w = written.load(std::memory_order_relaxed);
    for (int i = 0; i < frames; ++i) ring[(w + uint64_t(i)) & (N - 1)] = 0.5f * (stereo[2 * i] + stereo[2 * i + 1]);
    written.store(w + uint64_t(frames), std::memory_order_release);
  }
  // Copia n amostras que terminam em `end` (contador de quadros). false se ainda não há o bastante.
  bool snapshot(uint64_t end, float* out, int n) const {
    const uint64_t w = written.load(std::memory_order_acquire);
    if (end > w) end = w;
    if (end < uint64_t(n) || w - end + uint64_t(n) > uint64_t(N) - 512) return false;
    for (int i = 0; i < n; ++i) out[i] = ring[(end - uint64_t(n) + uint64_t(i)) & (N - 1)];
    return true;
  }
};
inline Analyzer& analyzer() { static Analyzer a; return a; }

// FFT radix-2 in-place (n potência de 2).
inline void fft(float* re, float* im, int n) {
  for (int i = 1, j = 0; i < n; ++i) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (int len = 2; len <= n; len <<= 1) {
    const float a = -2.f * 3.14159265f / float(len), wr = std::cos(a), wi = std::sin(a);
    for (int i = 0; i < n; i += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; ++k) {
        const int u = i + k, v = i + k + len / 2;
        const float tr = re[v] * cr - im[v] * ci, ti = re[v] * ci + im[v] * cr;
        re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti;
        const float nr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = nr;
      }
    }
  }
}

// 1024 amostras → BANDS bandas em escala logarítmica (40 Hz a 16 kHz), 0..1.
inline constexpr int BANDS = 32, FFT_N = 1024;
inline void bands(const float* samples, float* out) {
  static float re[FFT_N], im[FFT_N], win[FFT_N]; static bool ready = false;
  if (!ready) { for (int i = 0; i < FFT_N; ++i) win[i] = 0.5f - 0.5f * std::cos(2 * 3.14159265f * float(i) / float(FFT_N - 1)); ready = true; }
  for (int i = 0; i < FFT_N; ++i) { re[i] = samples[i] * win[i]; im[i] = 0; }
  fft(re, im, FFT_N);
  const float hz = 44100.f / FFT_N;
  for (int b = 0; b < BANDS; ++b) {
    const float f0 = 40.f * std::pow(400.f, float(b) / BANDS), f1 = 40.f * std::pow(400.f, float(b + 1) / BANDS);
    int k0 = std::max(1, int(f0 / hz)), k1 = std::max(k0 + 1, int(f1 / hz));
    k1 = std::min(k1, FFT_N / 2);
    float peak = 0;
    for (int k = k0; k < k1; ++k) peak = std::max(peak, re[k] * re[k] + im[k] * im[k]);
    const float db = 10.f * std::log10(peak / (FFT_N * FFT_N / 16.f) + 1e-12f);
    // agudos têm menos energia: compensa ~3 dB por oitava para as barras ficarem parelhas
    const float tilt = 3.f * std::log2(std::max(1.f, (f0 + f1) * .5f / 100.f));
    const float v = std::clamp((db + tilt + 54.f) / 50.f, 0.f, 1.f);
    out[b] = v * std::sqrt(v);  // mais contraste: as bandas fracas ficam baixas e as fortes saltam
  }
}

struct Leveler {
  std::atomic<bool> on{true};
  float gain = 1, ms = 0;
  int warm = 0;
  void reset() { gain = 1; ms = 0; warm = 0; }
  // Processa no lugar (estéreo intercalado).
  void run(float* pcm, int frames) {
    if (!on.load(std::memory_order_relaxed)) { gain = 1; return; }
    constexpr float target = 0.105f;  // ~-19,5 dBFS RMS
    for (int at = 0; at < frames; at += 256) {
      const int n = std::min(256, frames - at);
      float sum = 0;
      for (int i = 0; i < n; ++i) { const float l = pcm[2 * (at + i)], r = pcm[2 * (at + i) + 1]; sum += 0.5f * (l * l + r * r); }
      const float blk = sum / float(n);
      if (blk > 1e-6f) {  // silêncio não conta (senão aumentaria entre as faixas)
        const float k = warm < 40 ? 0.08f : 0.006f;  // começo rápido, depois só ajusta devagar
        ms = ms <= 0 ? blk : ms + (blk - ms) * k; ++warm;
      }
      const float want = ms > 0 ? std::clamp(target / std::sqrt(ms), 0.4f, 2.6f) : 1.f;
      const float step = 0.08f;  // por bloco de 256 (~6 ms)
      const float from = gain; gain += (want - gain) * step;
      for (int i = 0; i < n; ++i) {
        const float gi = from + (gain - from) * float(i) / float(n);
        for (int c = 0; c < 2; ++c) {
          float& x = pcm[2 * (at + i) + c];
          float y = x * gi, a = std::fabs(y);
          if (a > 0.85f) y = std::copysign(0.85f + 0.15f * std::tanh((a - 0.85f) / 0.15f), y);  // limitador suave
          x = y;
        }
      }
    }
  }
};

}  // namespace musicdsp
