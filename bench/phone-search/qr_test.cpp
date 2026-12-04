// Genera códigos QR de prueba en PGM; qr_test.sh los decodifica con zbarimg y compara el texto.
#include "qr.hpp"
#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    if (argc != 3) { std::fprintf(stderr, "uso: qr-test <texto> <salida.pgm>\n"); return 2; }
    auto code = qr::encode(argv[1]);
    if (!code.size) { std::fprintf(stderr, "no cabe\n"); return 1; }
    const int quiet = 4, scale = 6, n = (code.size + 2 * quiet) * scale;
    FILE* f = std::fopen(argv[2], "wb");
    std::fprintf(f, "P5\n%d %d\n255\n", n, n);
    for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
        int mx = x / scale - quiet, my = y / scale - quiet;
        bool dark = mx >= 0 && my >= 0 && mx < code.size && my < code.size && code.at(mx, my);
        std::fputc(dark ? 0 : 255, f);
    }
    std::fclose(f);
    std::printf("version=%d size=%d\n", (code.size - 17) / 4, code.size);
}
