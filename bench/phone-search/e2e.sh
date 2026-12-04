#!/bin/bash
# Prueba de punta a punta de la búsqueda desde el móvil (PC, offscreen):
# QR leído de la captura -> página -> POST del texto -> la app abre los resultados.
# Uso: bench/phone-search/e2e.sh   (necesita client/build/tube360, curl, zbarimg y python3-pillow)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(mktemp -d)
cp "$ROOT"/client/assets/*.ttf "$OUT"/
printf 'lang=es\nserver=off\nsound=tv\nui_sounds=off\n' > "$OUT/settings.txt"
fail=0
check() { if [ "$1" == "$2" ]; then echo "OK   $3"; else echo "FALLO $3: esperado '$2', obtenido '$1'"; fail=1; fi; }

HOME="$OUT" XDG_CACHE_HOME="$OUT/.cache" SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2 \
  XT_CAST_DISABLE=1 XT_ASSETS="$OUT/" XT_SCREEN=rail XT_KEYS=DA XT_KEYS_MS=300 \
  XT_SHOT="$OUT/search.ppm" XT_SHOT_FRAME=2147483647 XT_SHOT_MS=3500 \
  timeout 40 "$ROOT/client/build/tube360" > "$OUT/first.log" 2>&1
python3 -c "from PIL import Image; Image.open('$OUT/search.ppm').save('$OUT/search.png')"
url=$(zbarimg --quiet --raw "$OUT/search.png" 2>/dev/null)
logged=$(grep -o 'busca-celular: http://[^ ]*' "$OUT/first.log" | tail -1 | cut -d' ' -f2)
check "$url" "$logged" "el QR de la pantalla contiene la URL que sirve la app"
[ -n "$url" ] || { echo "sin URL; abortando"; rm -rf "$OUT"; exit 1; }

# Segunda ejecución: la app queda en Buscar mientras el "móvil" pide la página y envía la búsqueda.
HOME="$OUT" XDG_CACHE_HOME="$OUT/.cache" SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2 \
  XT_CAST_DISABLE=1 XT_ASSETS="$OUT/" XT_SCREEN=rail XT_KEYS=DA XT_KEYS_MS=300 \
  XT_SHOT="$OUT/after.ppm" XT_SHOT_FRAME=2147483647 XT_SHOT_MS=12000 \
  timeout 60 "$ROOT/client/build/tube360" > "$OUT/run.log" 2>&1 &
pid=$!
for i in $(seq 1 50); do grep -q 'busca-celular: http://' "$OUT/run.log" 2>/dev/null && break; sleep 0.2; done
url=$(grep -o 'busca-celular: http://[^ ]*' "$OUT/run.log" | tail -1 | cut -d' ' -f2)
base=${url%%/\?*}; key=${url##*k=}
sleep 2
page=$(curl -s "$url")
case "$page" in *"Buscar en la TV"*"post('/q'"*) echo "OK   la página del móvil se sirve en español";; *) echo "FALLO página: ${page:0:200}"; fail=1;; esac
check "$(curl -s -o /dev/null -w '%{http_code}' -X POST --data-binary 'gatos' "$base/q?k=zzzzzz")" 403 "un código falso se rechaza"
check "$(curl -s -o /dev/null -w '%{http_code}' -X POST --data-binary '   ' "$base/q?k=$key")" 400 "un texto vacío se rechaza"
# Mini controle: tecla inválida, código falso y una secuencia real (a la app llega como el mando).
check "$(curl -s -o /dev/null -w '%{http_code}' -X POST --data-binary 'jump' "$base/k?k=$key")" 400 "una tecla desconocida se rechaza"
check "$(curl -s -o /dev/null -w '%{http_code}' -X POST --data-binary 'ok' "$base/k?k=zzzzzz")" 403 "el mando con código falso se rechaza"
case "$page" in *'data-k="ok"'*'data-k="back"'*) echo "OK   la página trae la rueda con OK y Atrás";; *) echo "FALLO la página no trae el mando"; fail=1;; esac
for k in back left down down down ok; do curl -s -o /dev/null -X POST --data-binary "$k" "$base/k?k=$key"; sleep 0.4; done
sleep 1
check "$(curl -s -X POST -H 'Content-Type: text/plain;charset=utf-8' --data-binary 'música relajante' "$base/q?k=$key")" ok "el texto válido se acepta"
wait $pid
grep -q 'busca-celular: abrindo busca' "$OUT/run.log" && echo "OK   la app recibió la búsqueda" || { echo "FALLO la app no abrió la búsqueda"; fail=1; }
grep -q 'navegacao: Busca -> Home' "$OUT/run.log" && echo "OK   Atrás del móvil salió de Buscar" || { echo "FALLO Atrás del móvil"; fail=1; }
grep -q 'navegacao: Home -> Navegacao' "$OUT/run.log" && echo "OK   flechas + OK del móvil abrieron Biblioteca desde el menú" || { echo "FALLO flechas/OK del móvil"; fail=1; }
grep -E 'navegação search|navegacao: .*Navegacao' "$OUT/run.log" | tail -2
python3 -c "from PIL import Image; Image.open('$OUT/after.ppm').save('$OUT/after.png')"
[ -n "${SHOTS:-}" ] && cp "$OUT/search.png" "$SHOTS/phone-search-panel.png" && cp "$OUT/after.png" "$SHOTS/phone-search-results.png"
rm -rf "$OUT"
exit $fail
