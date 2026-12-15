#!/usr/bin/env python3
"""Convierte los iconos SVG de mockups/barra-android-interactiva.html en polilíneas para C++.

Genera client/src/android_icons.hpp: cada icono es una lista de trazos (en el espacio 24x24 del
SVG) con el grupo de animación al que pertenecen, más puntos rellenos. La app los dibuja con
cápsulas antialias (gfx::capsule) y aplica las mismas animaciones que la maqueta.
Uso: python3 tools/gen-android-icons.py
"""
import math, re, pathlib

# Grupos de animación (los mismos nombres que las clases CSS de la maqueta).
G = {"static": 0, "spin": 1, "wave1": 2, "wave2": 3, "star1": 4, "star2": 5, "star3": 6, "thumbup": 7,
     "thumbdn": 8, "tdot1": 9, "tdot2": 10, "tdot3": 11, "needle": 12, "ccblink": 13, "ring": 14, "rep": 15}

# Copia literal de los iconos de la maqueta, separados por grupo. "fill" = se rellena cuando está marcado.
ICONS = [
  ("cc", [("rect", "static", (3, 6, 18, 12, 2)), ("path", "ccblink", "M10 10.5a2 2 0 1 0 0 3M16 10.5a2 2 0 1 0 0 3")]),
  ("gear", [("circle", "spin", (12, 12, 3)),
            ("path", "spin", "M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1")]),
  ("sound", [("path", "static", "M4 9h4l5-4v14l-5-4H4z", "fill"), ("path", "wave1", "M16 9a4 4 0 0 1 0 6"),
             ("path", "wave2", "M18.5 6.5a7.5 7.5 0 0 1 0 11")]),
  ("moon", [("path", "static", "M20 14A8 8 0 1 1 10 4a6 6 0 0 0 10 10z"), ("path", "star1", "M18 3v2M17 4h2"),
            ("path", "star2", "M21 7v1.6M20.2 7.8h1.6"), ("path", "star3", "M15 7v1.4M14.3 7.7h1.4")]),
  ("like", [("path", "thumbup", "M7 11v9H4v-9zM7 11l4-7a2 2 0 0 1 3 2l-1 4h6a2 2 0 0 1 2 2l-2 7a2 2 0 0 1-2 1H7", "fill")]),
  ("dislike", [("path", "thumbdn", "M7 13V4H4v9zM7 13l4 7a2 2 0 0 0 3-2l-1-4h6a2 2 0 0 0 2-2l-2-7a2 2 0 0 0-2-1H7", "fill")]),
  ("chat", [("path", "static", "M4 18l1.5-3.5A8 8 0 1 1 8 19z"), ("dot", "tdot1", (8.5, 12, .9)),
            ("dot", "tdot2", (12, 12, .9)), ("dot", "tdot3", (15.5, 12, .9))]),
  ("gauge", [("path", "static", "M4 17a8 8 0 1 1 16 0"), ("path", "needle", "M12 17V10")]),
  ("repeat", [("path", "rep", "M4 11V9a3 3 0 0 1 3-3h12l-3-3M20 13v2a3 3 0 0 1-3 3H5l3 3")]),
  ("user", [("circle", "ring", (12, 12, 9)), ("circle", "static", (12, 10, 3)), ("path", "static", "M6.5 18a6 6 0 0 1 11 0")]),
  ("send", [("path", "static", "M21 3L14.2 21L10.4 13.6L3 9.8Z"), ("path", "static", "M21 3L10.4 13.6")]),
]

def arc_points(x1, y1, rx, ry, phi, large, sweep, x2, y2):
    """Arco elíptico SVG (endpoint) → puntos, según la nota de implementación del SVG 1.1 (F.6.5)."""
    if rx == 0 or ry == 0: return [(x2, y2)]
    cp, sp = math.cos(math.radians(phi)), math.sin(math.radians(phi))
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    x1p, y1p = cp * dx + sp * dy, -sp * dx + cp * dy
    lam = x1p ** 2 / rx ** 2 + y1p ** 2 / ry ** 2
    if lam > 1: rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num = rx ** 2 * ry ** 2 - rx ** 2 * y1p ** 2 - ry ** 2 * x1p ** 2
    den = rx ** 2 * y1p ** 2 + ry ** 2 * x1p ** 2
    co = math.sqrt(max(0, num / den)) * (-1 if large == sweep else 1)
    cxp, cyp = co * rx * y1p / ry, -co * ry * x1p / rx
    cx, cy = cp * cxp - sp * cyp + (x1 + x2) / 2, sp * cxp + cp * cyp + (y1 + y2) / 2
    ang = lambda ux, uy, vx, vy: math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
    t1 = ang(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dt = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not sweep and dt > 0: dt -= 2 * math.pi
    if sweep and dt < 0: dt += 2 * math.pi
    n = max(3, int(abs(dt) / math.radians(12)) + 1)
    pts = []
    for i in range(1, n + 1):
        t = t1 + dt * i / n
        x, y = rx * math.cos(t), ry * math.sin(t)
        pts.append((cp * x - sp * y + cx, sp * x + cp * y + cy))
    return pts

def parse_path(d):
    """Subconjunto de comandos usado por los iconos: M L H V A Z (mayúsculas y minúsculas)."""
    toks = re.findall(r"[MLHVAZmlhvaz]|-?\d*\.?\d+(?:e-?\d+)?", d)
    i, cmd, x, y, sx, sy = 0, None, 0.0, 0.0, 0.0, 0.0
    subpaths, cur = [], None
    def num():
        nonlocal i
        v = float(toks[i]); i += 1; return v
    while i < len(toks):
        if re.match(r"[A-Za-z]", toks[i]): cmd = toks[i]; i += 1
        rel = cmd.islower(); c = cmd.upper()
        if c == "M":
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            sx, sy = x, y; cur = [(x, y)]; subpaths.append([cur, False])
            cmd = "l" if rel else "L"
        elif c == "L":
            nx, ny = num(), num(); x, y = (x + nx, y + ny) if rel else (nx, ny); cur.append((x, y))
        elif c == "H":
            nx = num(); x = x + nx if rel else nx; cur.append((x, y))
        elif c == "V":
            ny = num(); y = y + ny if rel else ny; cur.append((x, y))
        elif c == "A":
            rx, ry, phi, large, sweep, nx, ny = num(), num(), num(), num(), num(), num(), num()
            ex, ey = (x + nx, y + ny) if rel else (nx, ny)
            cur.extend(arc_points(x, y, rx, ry, phi, int(large), int(sweep), ex, ey)); x, y = ex, ey
        elif c == "Z":
            subpaths[-1][1] = True; x, y = sx, sy
    return subpaths

def circle(cx, cy, r, n=28):
    return [[[(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n)], True]]

def rrect(x, y, w, h, r):
    d = f"M{x+r} {y}H{x+w-r}A{r} {r} 0 0 1 {x+w} {y+r}V{y+h-r}A{r} {r} 0 0 1 {x+w-r} {y+h}H{x+r}A{r} {r} 0 0 1 {x} {y+h-r}V{y+r}A{r} {r} 0 0 1 {x+r} {y}Z"
    return parse_path(d)

out = ["#pragma once", "// Generado por tools/gen-android-icons.py a partir de mockups/barra-android-interactiva.html. No editar a mano.",
       "namespace aicons {",
       "// Grupos de animación (iguales a las clases CSS de la maqueta).",
       "enum Group { " + ", ".join(f"{k.upper()} = {v}" for k, v in G.items()) + " };",
       "struct Stroke { int group; bool closed, fill; int count; const float* xy; };",
       "struct Dot { int group; float x, y, r; };",
       "struct Icon { const Stroke* strokes; int strokeCount; const Dot* dots; int dotCount; };"]
icons = []
for name, parts in ICONS:
    strokes, dots, arrays = [], [], []
    for part in parts:
        kind, group = part[0], G[part[1]]
        fill = len(part) > 3 and part[3] == "fill"
        if kind == "dot": dots.append((group, *part[2])); continue
        subs = parse_path(part[2]) if kind == "path" else circle(*part[2]) if kind == "circle" else rrect(*part[2])
        for pts, closed in subs:
            if len(pts) < 2: continue
            an = f"{name}_{len(arrays)}"
            arrays.append(f"inline constexpr float {an}[] = {{{', '.join(f'{v:.3f}f' for p in pts for v in p)}}};")
            strokes.append(f"{{{group}, {str(closed).lower()}, {str(fill).lower()}, {len(pts)}, {an}}}")
    out += arrays
    out.append(f"inline constexpr Stroke {name}_strokes[] = {{{', '.join(strokes)}}};")
    if dots: out.append(f"inline constexpr Dot {name}_dots[] = {{{', '.join('{%d, %.3ff, %.3ff, %.3ff}' % d for d in dots)}}};")
    icons.append(f"{{{name}_strokes, {len(strokes)}, {name + '_dots' if dots else 'nullptr'}, {len(dots)}}}")
out.append("// Orden: cc, gear, sound, moon, like, dislike, chat, gauge, repeat, user, send")
out.append(f"inline constexpr Icon icons[] = {{{', '.join(icons)}}};")
out.append("}")
dest = pathlib.Path(__file__).resolve().parents[1] / "client/src/android_icons.hpp"
dest.write_text("\n".join(out) + "\n", encoding="utf-8")
print("escrito", dest, sum(len(p[1]) for p in ICONS), "partes")
