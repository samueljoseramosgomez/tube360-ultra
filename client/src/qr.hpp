#pragma once
// Codificador QR mínimo (ISO/IEC 18004): modo byte, corrección L, versiones 1 a 5 (hasta 106 bytes).
// Suficiente para la URL local de la búsqueda desde el móvil; sin dependencias ni memoria dinámica grande.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace qr {
struct Code {
    int size = 0;
    std::vector<uint8_t> dark;  // size*size, fila a fila
    bool at(int x, int y) const { return dark[size_t(y) * size + x] != 0; }
};

namespace detail {
inline uint8_t mul(uint8_t a, uint8_t b) {  // GF(256) con polinomio 0x11D
    int z = 0;
    for (int i = 7; i >= 0; --i) { z = (z << 1) ^ ((z >> 7) * 0x11D); z ^= ((b >> i) & 1) * a; }
    return uint8_t(z);
}
inline std::vector<uint8_t> divisor(int degree) {
    std::vector<uint8_t> r(size_t(degree), 0); r[size_t(degree - 1)] = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (size_t j = 0; j < r.size(); ++j) { r[j] = mul(r[j], root); if (j + 1 < r.size()) r[j] ^= r[j + 1]; }
        root = mul(root, 0x02);
    }
    return r;
}
inline std::vector<uint8_t> remainder(const std::vector<uint8_t>& data, const std::vector<uint8_t>& div) {
    std::vector<uint8_t> r(div.size(), 0);
    for (uint8_t b : data) {
        uint8_t factor = b ^ r[0];
        r.erase(r.begin()); r.push_back(0);
        for (size_t i = 0; i < r.size(); ++i) r[i] ^= mul(div[i], factor);
    }
    return r;
}
struct Grid {
    int size;
    std::vector<uint8_t> m, fn;  // módulos y marca de "patrón de función"
    explicit Grid(int s) : size(s), m(size_t(s * s), 0), fn(size_t(s * s), 0) {}
    void set(int x, int y, bool dark) { m[size_t(y) * size + x] = dark; fn[size_t(y) * size + x] = 1; }
    bool get(int x, int y) const { return m[size_t(y) * size + x] != 0; }
    bool isFn(int x, int y) const { return fn[size_t(y) * size + x] != 0; }
};
inline void finder(Grid& g, int cx, int cy) {
    for (int dy = -4; dy <= 4; ++dy) for (int dx = -4; dx <= 4; ++dx) {
        int x = cx + dx, y = cy + dy;
        if (x < 0 || y < 0 || x >= g.size || y >= g.size) continue;
        int d = std::max(std::abs(dx), std::abs(dy));
        g.set(x, y, d != 2 && d != 4);
    }
}
inline void alignment(Grid& g, int cx, int cy) {
    for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx)
        g.set(cx + dx, cy + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
}
inline void format(Grid& g, int mask) {
    int data = (1 << 3) | mask;  // nivel L = 01
    int rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = ((data << 10) | rem) ^ 0x5412;
    auto bit = [&](int i) { return ((bits >> i) & 1) != 0; };
    for (int i = 0; i <= 5; ++i) g.set(8, i, bit(i));
    g.set(8, 7, bit(6)); g.set(8, 8, bit(7)); g.set(7, 8, bit(8));
    for (int i = 9; i < 15; ++i) g.set(14 - i, 8, bit(i));
    for (int i = 0; i < 8; ++i) g.set(g.size - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i) g.set(8, g.size - 15 + i, bit(i));
    g.set(8, g.size - 8, true);  // módulo oscuro fijo
}
inline bool maskBit(int mask, int x, int y) {
    switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return x * y % 2 + x * y % 3 == 0;
        case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
        default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}
inline long penalty(const Grid& g) {
    long p = 0; int n = g.size;
    for (int pass = 0; pass < 2; ++pass)  // regla 1: tramos de 5 o más del mismo color
        for (int a = 0; a < n; ++a) {
            int run = 1;
            for (int b = 1; b < n; ++b) {
                bool cur = pass ? g.get(a, b) : g.get(b, a), prev = pass ? g.get(a, b - 1) : g.get(b - 1, a);
                if (cur == prev) { if (++run == 5) p += 3; else if (run > 5) ++p; } else run = 1;
            }
        }
    for (int y = 0; y + 1 < n; ++y) for (int x = 0; x + 1 < n; ++x) {  // regla 2: bloques 2x2
        bool c = g.get(x, y);
        if (c == g.get(x + 1, y) && c == g.get(x, y + 1) && c == g.get(x + 1, y + 1)) p += 3;
    }
    static const bool pat[11] = {1,0,1,1,1,0,1,0,0,0,0};  // regla 3: patrón parecido a un localizador
    for (int pass = 0; pass < 2; ++pass)
        for (int a = 0; a < n; ++a) for (int b = 0; b + 11 <= n; ++b) {
            bool fwd = true, rev = true;
            for (int k = 0; k < 11; ++k) {
                bool v = pass ? g.get(a, b + k) : g.get(b + k, a);
                fwd = fwd && v == pat[k]; rev = rev && v == pat[10 - k];
            }
            p += (fwd ? 40 : 0) + (rev ? 40 : 0);
        }
    long darkCount = 0;  // regla 4: equilibrio claro/oscuro
    for (uint8_t v : g.m) darkCount += v;
    long total = long(n) * n, k = (std::labs(darkCount * 20 - total * 10) + total - 1) / total - 1;
    return p + k * 10;
}
}

// Devuelve un código vacío (size 0) si el texto no cabe en la versión 5-L.
inline Code encode(const std::string& text) {
    using namespace detail;
    static const int totalCw[] = {0, 26, 44, 70, 100, 134}, eccCw[] = {0, 7, 10, 15, 20, 26};
    int version = 1;
    while (version <= 5 && int(text.size()) + 2 > totalCw[version] - eccCw[version]) ++version;
    if (version > 5) return {};
    int dataCw = totalCw[version] - eccCw[version];
    // Flujo de bits: modo byte (0100), longitud de 8 bits, datos, terminador y relleno.
    std::vector<bool> bits;
    auto put = [&](unsigned v, int n) { for (int i = n - 1; i >= 0; --i) bits.push_back(((v >> i) & 1) != 0); };
    put(4, 4); put(unsigned(text.size()), 8);
    for (unsigned char c : text) put(c, 8);
    put(0, std::min(4, dataCw * 8 - int(bits.size())));
    while (bits.size() % 8) bits.push_back(false);
    std::vector<uint8_t> data;
    for (size_t i = 0; i < bits.size(); i += 8) { uint8_t b = 0; for (int k = 0; k < 8; ++k) b = uint8_t(b << 1 | bits[i + k]); data.push_back(b); }
    for (uint8_t pad = 0xEC; int(data.size()) < dataCw; pad ^= 0xEC ^ 0x11) data.push_back(pad);
    auto ecc = remainder(data, divisor(eccCw[version]));
    data.insert(data.end(), ecc.begin(), ecc.end());  // un solo bloque en las versiones 1-5 con nivel L

    int size = version * 4 + 17;
    Grid base(size);
    for (int i = 0; i < size; ++i) { base.set(6, i, i % 2 == 0); base.set(i, 6, i % 2 == 0); }
    finder(base, 3, 3); finder(base, size - 4, 3); finder(base, 3, size - 4);
    if (version >= 2) alignment(base, size - 7, size - 7);
    format(base, 0);  // reserva las zonas de formato
    // Colocación en zigzag desde la esquina inferior derecha, saltando la columna de sincronismo.
    size_t i = 0;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < size; ++vert)
            for (int j = 0; j < 2; ++j) {
                int x = right - j; bool upward = ((right + 1) & 2) == 0;
                int y = upward ? size - 1 - vert : vert;
                if (!base.isFn(x, y) && i < data.size() * 8) {
                    base.m[size_t(y) * size + x] = (data[i >> 3] >> (7 - (i & 7))) & 1; ++i;
                }
            }
    }
    // Elige la máscara con menor penalización.
    Grid best(size); long bestScore = -1;
    for (int mask = 0; mask < 8; ++mask) {
        Grid g = base;
        for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x)
            if (!g.isFn(x, y) && maskBit(mask, x, y)) g.m[size_t(y) * size + x] ^= 1;
        format(g, mask);
        long score = penalty(g);
        if (bestScore < 0 || score < bestScore) { bestScore = score; best = g; }
    }
    Code out; out.size = size; out.dark = best.m;
    return out;
}
}
