# Uso: python tools/make-pad-image.py bench/pistas-mando/mando-original.jpg bench/pistas-mando/mando.png 256 client/src/pad_image.hpp
# Converte o mando (JPG preto sobre branco) num PNG transparente para o tema escuro e acha os centros dos botões.
import sys
from collections import deque
from PIL import Image, ImageFilter
src, out = sys.argv[1], sys.argv[2]
im = Image.open(src).convert("L")
w, h = im.size; px = im.load()
dark = [[px[x, y] < 128 for x in range(w)] for y in range(h)]
# fundo = branco ligado à borda
outside = [[False] * w for _ in range(h)]
q = deque()
for x in range(w):
    for y in (0, h - 1):
        if not dark[y][x] and not outside[y][x]: outside[y][x] = True; q.append((x, y))
for y in range(h):
    for x in (0, w - 1):
        if not dark[y][x] and not outside[y][x]: outside[y][x] = True; q.append((x, y))
while q:
    x, y = q.popleft()
    for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
        if 0 <= nx < w and 0 <= ny < h and not outside[ny][nx] and not dark[ny][nx]:
            outside[ny][nx] = True; q.append((nx, ny))
# componentes brancas internas (anéis dos botões, logo)
seen = [[False] * w for _ in range(h)]
comps = []
for y in range(h):
    for x in range(w):
        if not dark[y][x] and not outside[y][x] and not seen[y][x]:
            pts = []; q.append((x, y)); seen[y][x] = True
            while q:
                a, b = q.popleft(); pts.append((a, b))
                for nx, ny in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                    if 0 <= nx < w and 0 <= ny < h and not seen[ny][nx] and not dark[ny][nx] and not outside[ny][nx]:
                        seen[ny][nx] = True; q.append((nx, ny))
            if len(pts) > 40:
                xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
                comps.append((len(pts), (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, (max(xs) - min(xs)) / 2))
body = [(x, y) for y in range(h) for x in range(w) if not outside[y][x]]
bx0 = min(p[0] for p in body); bx1 = max(p[0] for p in body); by0 = min(p[1] for p in body); by1 = max(p[1] for p in body)
print("caixa", bx0, bx1, by0, by1)
for c in sorted(comps, key=lambda c: c[1]): print("comp n=%d c=(%.1f,%.1f) r=%.1f" % c)
# imagem final: corpo escuro, detalhes cinza-claro, borda clara, fundo transparente
pad = 6
cw, ch = bx1 - bx0 + 1 + 2 * pad, by1 - by0 + 1 + 2 * pad
mask = Image.new("L", (cw, ch), 0); mp = mask.load()
for y in range(by0, by1 + 1):
    for x in range(bx0, bx1 + 1):
        if not outside[y][x]: mp[x - bx0 + pad, y - by0 + pad] = 255
edge = mask.filter(ImageFilter.MaxFilter(5))
res = Image.new("RGBA", (cw, ch), (0, 0, 0, 0)); rp = res.load(); ep = edge.load()
BODY, DETAIL, EDGE = (36, 36, 42), (150, 150, 162), (110, 110, 122)
for y in range(ch):
    for x in range(cw):
        sx, sy = x + bx0 - pad, y + by0 - pad
        if mp[x, y]:
            L = px[sx, sy] / 255.0
            rp[x, y] = tuple(int(BODY[i] + (DETAIL[i] - BODY[i]) * L) for i in range(3)) + (255,)
        elif ep[x, y]:
            rp[x, y] = EDGE + (255,)
scale = float(sys.argv[3]) if len(sys.argv) > 3 else 256
k = scale / cw
res = res.resize((int(scale), int(round(ch * k))), Image.LANCZOS)
res.save(out)
print("png", res.size, "escala", k, "deslocamento", bx0 - pad, by0 - pad)

if len(sys.argv) > 4:  # cabeçalho com o PNG embutido (não precisa de arquivo novo no pacote da Xbox)
    data = open(out, "rb").read()
    with open(sys.argv[4], "w", encoding="utf-8", newline="\n") as f:
        f.write("#pragma once\n// Gerado por tools/make-pad-image.py a partir de bench/pistas-mando/mando-original.jpg. Não editar à mão.\n")
        f.write("namespace padimg {\ninline constexpr int W = %d, H = %d;\ninline constexpr unsigned char PNG[] = {\n" % res.size)
        for i in range(0, len(data), 24):
            f.write("  " + ",".join(str(b) for b in data[i:i + 24]) + ",\n")
        f.write("};\n}  // namespace padimg\n")
    print("cabecalho", sys.argv[4], len(data), "bytes")
