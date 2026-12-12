#pragma once
// Estéreo -> 5.1 para a saída de 6 canais do Xbox. O driver do console sempre mistura em 5.1 a 48 kHz
// (xsdk/audio.h), mas o SDL converte estéreo em 5.1 só pelos dois frontais: centro, subwoofer e traseiros ficavam mudos.
// Ordem do SDL e do xsdk: FL, FR, C, LFE, BL, BR. Memória fixa; roda no worker de áudio com a fila do SDL travada.
//
// Separação por frequência (STFT de 2048 pontos, 21,5 Hz por faixa, salto de 1024): em cada faixa compara L e R.
//  - Igual nos dois lados e coerente (voz, solo no meio): vai para o CENTRO e sai dos frontais.
//  - Só de um lado (instrumento aberto): fica no frontal desse lado.
//  - Pouco coerente entre os lados (reverberação, público, ambiente): vai também para os TRASEIROS,
//    atrasados 10 ms e sem agudos, para não puxar a imagem para trás.
//  - SUBWOOFER: graves da soma abaixo de ~120 Hz.
// Faixas finas separam a voz da música mesmo tocando juntas (com 512 pontos metade da voz ainda vazava nos frontais).
// Atraso próprio: 2048 amostras (46 ms), descontado no relógio do player (latency()), então a imagem acompanha.
// Aritmética complexa à mão: std::complex sem -ffast-math chama __mulsc3 a cada produto e ficava 10× mais lento.
//
// 6.6 — Envolvente (Configurações → Som): 0 Clássico = exatamente o de antes (cópia de segurança dentro do app),
// 1 Normal e 2 Intenso: traseiros com atrasos diferentes (10 e 14 ms) e um passa-tudo diferente em cada lado,
// para não soarem como dois alto-falantes iguais; parte do que está aberto num lado também vai atrás (como o
// Pro Logic II). Níveis por canal (centro, traseiros, subwoofer, ±6 dB) só valem na saída 5.1 de verdade.
#include <array>
#include <atomic>
#include <cmath>

namespace audio {
class Upmix {
  static constexpr int N = 2048, H = N / 2, K = N / 2 + 1, BITS = 11;
  static constexpr int rearDelay = 441;  // 10 ms
  static constexpr int rearDelayR = 617;  // 14 ms (Normal e Intenso)
  static constexpr int apL = 113, apR = 151;  // passa-tudo de cada traseiro
  using buf = std::array<float, N>;
  using bins = std::array<float, K>;

  buf win{};                         // raiz de Hann: análise × síntese = Hann, soma 1 com salto N/2
  std::array<float, N / 2> twr{}, twi{};
  std::array<int, N> rev{};
  buf inL{}, inR{};                  // última janela de entrada
  std::array<buf, 5> acc{};          // sobreposição: FL, FR, C, AL, AR
  std::array<std::array<float, H>, 5> ready{};
  bins pll{}, prr{}, plrR{}, plrI{}; // energias e correlação suavizadas por faixa
  bins band{};                       // quanto cada faixa pode ir ao centro
  buf zr{}, zi{}, ar1{}, ai1{}, ar2{}, ai2{};
  bins flr{}, fli{}, frr{}, fri{}, cr{}, ci{}, alr{}, ali{}, arr{}, ari{};
  std::array<float, rearDelay * 2> ring{};
  std::array<float, rearDelayR> ringR{};
  std::array<float, apL> bufL{};
  std::array<float, apR> bufR{};
  int fill = 0, rpos = 0, rposR = 0, apPosL = 0, apPosR = 0;
  int lv = 1;  // nível em uso neste bloco
  float lp1 = 0, lp2 = 0, rl = 0, rr = 0;

  static float clean(float v) { return std::fabs(v) < 1e-20f ? 0.f : v; }  // sem denormais (lentos no PowerPC)
  void fft(buf& re, buf& im, bool inverse) const {
    for (int i = 0; i < N; ++i) { const int j = rev[size_t(i)]; if (i < j) { std::swap(re[size_t(i)], re[size_t(j)]); std::swap(im[size_t(i)], im[size_t(j)]); } }
    const float sg = inverse ? -1.f : 1.f;
    for (int len = 2; len <= N; len <<= 1) {
      const int half = len / 2, step = N / len;
      for (int i = 0; i < N; i += len)
        for (int j = 0; j < half; ++j) {
          const float wr = twr[size_t(j * step)], wi = sg * twi[size_t(j * step)];
          const size_t p = size_t(i + j), q = p + size_t(half);
          const float vr = re[q] * wr - im[q] * wi, vi = re[q] * wi + im[q] * wr;
          re[q] = re[p] - vr; im[q] = im[p] - vi; re[p] += vr; im[p] += vi;
        }
    }
  }
  // Espectro completo de dois sinais reais: x na parte real e y na imaginária do resultado da inversa.
  static void pack(buf& re, buf& im, const bins& xr, const bins& xi, const bins& yr, const bins& yi) {
    for (int k = 0; k < K; ++k) { re[size_t(k)] = xr[size_t(k)] - yi[size_t(k)]; im[size_t(k)] = xi[size_t(k)] + yr[size_t(k)]; }
    for (int k = 1; k < H; ++k) { re[size_t(N - k)] = xr[size_t(k)] + yi[size_t(k)]; im[size_t(N - k)] = yr[size_t(k)] - xi[size_t(k)]; }
  }
  void frame() {
    for (int i = 0; i < N; ++i) { zr[size_t(i)] = inL[size_t(i)] * win[size_t(i)]; zi[size_t(i)] = inR[size_t(i)] * win[size_t(i)]; }
    fft(zr, zi, false);
    constexpr float a = 0.6f;  // suavização por faixa, a cada 23 ms
    for (int k = 0; k < K; ++k) {
      const size_t p = size_t(k), n = size_t((N - k) % N);
      // separa os dois espectros: L = (Z[k] + conj Z[N-k]) / 2, R = (Z[k] - conj Z[N-k]) / 2i
      const float Lr = 0.5f * (zr[p] + zr[n]), Li = 0.5f * (zi[p] - zi[n]);
      const float Rr = 0.5f * (zi[p] + zi[n]), Ri = 0.5f * (zr[n] - zr[p]);
      pll[p] = clean(a * pll[p] + (1 - a) * (Lr * Lr + Li * Li));
      prr[p] = clean(a * prr[p] + (1 - a) * (Rr * Rr + Ri * Ri));
      plrR[p] = clean(a * plrR[p] + (1 - a) * (Lr * Rr + Li * Ri));  // L · conj(R)
      plrI[p] = clean(a * plrI[p] + (1 - a) * (Li * Rr - Lr * Ri));
      const float e = pll[p] + prr[p] + 1e-12f, g = std::sqrt(pll[p] * prr[p]);
      const float cross = std::sqrt(plrR[p] * plrR[p] + plrI[p] * plrI[p]);
      const float coh = std::fmin(1.f, cross / (g + 1e-6f * e + 1e-12f));  // 1 = mesmo som nos dois lados
      const float mid = 2 * g / e;                                         // 1 = mesmo volume nos dois lados
      const float wc = coh * mid * coh * mid * band[p];
      cr[p] = wc * 0.5f * (Lr + Rr); ci[p] = wc * 0.5f * (Li + Ri);
      flr[p] = Lr - cr[p]; fli[p] = Li - ci[p]; frr[p] = Rr - cr[p]; fri[p] = Ri - ci[p];
      float amb = (1 - coh) * std::sqrt(mid);  // difuso e espalhado: ambiente
      if (lv == 1) amb = std::fmin(1.f, 1.15f * amb + 0.18f * (1 - mid));                       // + um pouco do que está aberto num lado
      else if (lv == 2) amb = std::fmin(1.f, std::sqrt(1 - coh) * std::sqrt(mid) + 0.38f * (1 - mid));
      alr[p] = amb * flr[p]; ali[p] = amb * fli[p]; arr[p] = amb * frr[p]; ari[p] = amb * fri[p];
    }
    pack(ar1, ai1, flr, fli, frr, fri); fft(ar1, ai1, true);
    pack(ar2, ai2, cr, ci, alr, ali); fft(ar2, ai2, true);
    static const bins zero{};
    pack(zr, zi, arr, ari, zero, zero); fft(zr, zi, true);
    const float sc = 1.f / N;
    for (int i = 0; i < N; ++i) {
      const size_t s = size_t(i); const float wi = win[s] * sc;
      acc[0][s] += ar1[s] * wi; acc[1][s] += ai1[s] * wi;
      acc[2][s] += ar2[s] * wi; acc[3][s] += ai2[s] * wi;
      acc[4][s] += zr[s] * wi;
    }
    for (int ch = 0; ch < 5; ++ch) {
      auto& A = acc[size_t(ch)]; auto& R = ready[size_t(ch)];
      for (int i = 0; i < H; ++i) { R[size_t(i)] = A[size_t(i)]; A[size_t(i)] = A[size_t(i + H)]; A[size_t(i + H)] = 0; }
    }
    for (int i = 0; i < H; ++i) { inL[size_t(i)] = inL[size_t(i + H)]; inR[size_t(i)] = inR[size_t(i + H)]; }
  }
public:
  static constexpr double latency() { return double(N) / 44100.0; }
  Upmix() {
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < N; ++i) win[size_t(i)] = float(std::sqrt(0.5 - 0.5 * std::cos(2 * pi * i / N)));
    for (int i = 0; i < N / 2; ++i) { twr[size_t(i)] = float(std::cos(-2 * pi * i / N)); twi[size_t(i)] = float(std::sin(-2 * pi * i / N)); }
    for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < BITS; ++b) r |= ((i >> b) & 1) << (BITS - 1 - b); rev[size_t(i)] = r; }
    for (int k = 0; k < K; ++k) {  // faixa da voz: os graves ficam nos frontais/sub, o topo vai só em parte ao centro
      const float f = k * 44100.f / N;
      band[size_t(k)] = f < 90 ? 0.f : f < 180 ? (f - 90) / 90 : f < 9000 ? 1.f : 0.6f;
    }
  }
  void reset() {
    inL.fill(0); inR.fill(0); for (auto& v : acc) v.fill(0); for (auto& v : ready) v.fill(0);
    pll.fill(0); prr.fill(0); plrR.fill(0); plrI.fill(0); ring.fill(0); ringR.fill(0); bufL.fill(0); bufR.fill(0);
    fill = 0; rpos = rposR = apPosL = apPosR = 0; lp1 = lp2 = rl = rr = 0;
  }
  // Ajustes vindos da tela de Configurações (outra thread): nível 0..2 e ganhos já em fator linear.
  std::atomic<int> level{1};
  std::atomic<float> gainC{1.f}, gainR{1.f}, gainS{1.f};
  void tune(int lvl, int dbC, int dbR, int dbS) {
    auto f = [](int db) { return std::pow(10.f, float(db) / 20.f); };
    level = lvl < 0 || lvl > 2 ? 1 : lvl; gainC = f(dbC); gainR = f(dbR); gainS = f(dbS);
  }
  // in: frames intercalados L,R; out: frames * 6 floats. trims: aplica os níveis por canal (só na saída 5.1).
  void run(const float* in, int frames, float* out, bool trims = false) {
    lv = level.load(std::memory_order_relaxed);
    const float gC = trims ? gainC.load(std::memory_order_relaxed) : 1.f, gR = trims ? gainR.load(std::memory_order_relaxed) : 1.f, gS = trims ? gainS.load(std::memory_order_relaxed) : 1.f;
    const float bleed = lv == 0 ? 0.15f : lv == 1 ? 0.2f : 0.28f, rearGain = lv == 0 ? 1.f : lv == 1 ? 1.08f : 1.25f;
    constexpr float aSub = 0.01695f;  // 1 - exp(-2*pi*120/44100)
    constexpr float aR = 0.6305f;     // 1 - exp(-2*pi*7000/44100)
    for (int i = 0; i < frames; ++i) {
      inL[size_t(H + fill)] = in[i * 2]; inR[size_t(H + fill)] = in[i * 2 + 1];
      const float fl = ready[0][size_t(fill)], fr = ready[1][size_t(fill)], c = ready[2][size_t(fill)];
      const float al = ready[3][size_t(fill)], ar = ready[4][size_t(fill)];
      if (++fill == H) { fill = 0; frame(); }
      // traseiros: ambiente atrasado + um pouco do frontal sem a voz, para nunca ficarem mudos
      float dl = ring[size_t(rpos) * 2], dr = ring[size_t(rpos) * 2 + 1];
      ring[size_t(rpos) * 2] = 0.9f * al + bleed * fl; ring[size_t(rpos) * 2 + 1] = 0.9f * ar + bleed * fr;
      if (++rpos == rearDelay) rpos = 0;
      if (lv > 0) {
        // direito: mais 4 ms de atraso; cada lado com seu passa-tudo (mesmo timbre, fase diferente: som que envolve)
        const float r4 = ringR[size_t(rposR)]; ringR[size_t(rposR)] = dr; if (++rposR == rearDelayR - rearDelay) rposR = 0; dr = r4;
        constexpr float ga = 0.5f;
        float d = bufL[size_t(apPosL)], y = -ga * dl + d; bufL[size_t(apPosL)] = clean(dl + ga * y); if (++apPosL == apL) apPosL = 0; dl = y * rearGain;
        d = bufR[size_t(apPosR)]; y = -ga * dr + d; bufR[size_t(apPosR)] = clean(dr + ga * y); if (++apPosR == apR) apPosR = 0; dr = y * rearGain;
      }
      rl = clean(rl + aR * (dl - rl)); rr = clean(rr + aR * (dr - rr));
      const float m = 0.5f * (fl + fr) + c;  // a soma original, já com o mesmo atraso dos outros canais
      lp1 = clean(lp1 + aSub * (m - lp1)); lp2 = clean(lp2 + aSub * (lp1 - lp2));
      float* o = out + size_t(i) * 6;
      o[0] = fl; o[1] = fr;
      o[2] = 1.2f * c * gC;  // um alto-falante no lugar de dois: um pouco mais de ganho
      o[3] = lp2 * gS;
      o[4] = rl * gR; o[5] = rr * gR;
    }
  }
};
}  // namespace audio
