#!/bin/bash
# Prueba del codificador QR: codifica textos de varias longitudes (versiones 1-5) y los
# decodifica con zbarimg. Uso: bench/phone-search/qr_test.sh   (necesita g++ y zbar)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(mktemp -d)
g++ -std=c++20 -O2 -I"$ROOT/client/src" "$ROOT/bench/phone-search/qr_test.cpp" -o "$OUT/qr-test" || exit 1
fail=0
for text in "hola" "http://192.168.1.50:8135/?k=ab12cd" "http://192.168.100.200:8135/?k=Zx9Qw2" \
            "$(printf 'x%.0s' {1..53})" "$(printf 'y%.0s' {1..78})" "$(printf 'z%.0s' {1..106})"; do
  info=$("$OUT/qr-test" "$text" "$OUT/code.pgm") || { echo "FALLO codificar: $text"; fail=1; continue; }
  got=$(zbarimg --quiet --raw "$OUT/code.pgm" 2>/dev/null)
  if [ "$got" == "$text" ]; then echo "OK   $info  (${#text} bytes)"; else echo "FALLO $info: esperado '$text' leído '$got'"; fail=1; fi
done
if "$OUT/qr-test" "$(printf 'w%.0s' {1..107})" "$OUT/x.pgm" >/dev/null 2>&1; then echo "FALLO: 107 bytes no debería caber"; fail=1; else echo "OK   107 bytes rechazado"; fi
rm -rf "$OUT"
exit $fail
