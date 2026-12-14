"""Draws the Aurora / FSD artwork for Replay 360 Ultra: box cover (900x600, back + spine + front), background (1280x720)
and banner (420x96). Usage: make-aurora-assets.py <inter-700.ttf> <inter-400.ttf> <out-dir> <screenshot>..."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

bold_path, regular_path, out = sys.argv[1], sys.argv[2], Path(sys.argv[3])
shots = [Image.open(p).convert("RGB") for p in sys.argv[4:]]
out.mkdir(parents=True, exist_ok=True)
RED = (255, 0, 51)
GOLD = (232, 178, 46)
GREEN = (16, 124, 16)


def font(size, bold=True):
    return ImageFont.truetype(bold_path if bold else regular_path, size)


def gradient(w, h, top, bottom):
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)))
    return img


def glow(img, box, color, blur, alpha=170):
    layer = Image.new("RGBA", img.size)
    ImageDraw.Draw(layer).ellipse(box, fill=color + (alpha,))
    img.paste(layer.filter(ImageFilter.GaussianBlur(blur)), (0, 0), layer.filter(ImageFilter.GaussianBlur(blur)))


def logo(size):
    """Play button with the grey-to-red ring, as in the app, on a transparent square."""
    S = size * 4
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    c, R, W = S / 2, S * 0.47, S * 0.045
    for i in range(360):
        k = max(0.0, min(1.0, (i / 360 - 0.15) / 0.7))
        d.arc([c - R, c - R, c + R, c + R], 90 + i, 91.6 + i,
              fill=(int(150 + 105 * k), int(150 - 110 * k), int(160 - 100 * k), 255), width=int(W))
    r = S * 0.34
    for i in range(int(r), 0, -1):
        t = i / r
        d.ellipse([c - i, c - i, c + i, c + i], fill=(int(235 + 20 * (1 - t)), int(20 + 40 * (1 - t)), int(50 + 30 * (1 - t)), 255))
    h = S * 0.165
    d.polygon([(c - h * 0.55 + S * 0.025, c - h), (c - h * 0.55 + S * 0.025, c + h), (c + h + S * 0.025, c)], fill="white")
    return img.resize((size, size), Image.LANCZOS)


def pill(d, x, y, text, size, fill=RED, color=(255, 255, 255), spacing=None, outline=None):
    f = font(size)
    spacing = size * 0.12 if spacing is None else spacing
    tw = sum(d.textlength(ch, font=f) for ch in text) + spacing * (len(text) - 1)
    pad, h = size * 0.45, size * 1.35
    d.rounded_rectangle([x, y, x + tw + 2 * pad, y + h], radius=h * 0.3, fill=fill,
                        outline=outline, width=max(1, int(size * 0.08)) if outline else 0)
    cx = x + pad
    for ch in text:
        d.text((cx, y + h / 2 + size * 0.04), ch, font=f, fill=color, anchor="lm")
        cx += d.textlength(ch, font=f) + spacing
    return tw + 2 * pad


def wordmark(img, x, y, size, ultra=True):
    """'Replay 360' + ULTRA badge; returns the width used."""
    d = ImageDraw.Draw(img)
    d.text((x, y), "Replay", font=font(size), fill="white", anchor="lm")
    x2 = x + d.textlength("Replay", font=font(size)) + size * 0.18
    d.text((x2, y), "360", font=font(size, False), fill=(215, 215, 220), anchor="lm")
    x3 = x2 + d.textlength("360", font=font(size, False)) + size * 0.3
    if ultra:
        x3 += pill(d, x3, y - size * 0.42, "ULTRA", int(size * 0.55))
    return x3 - x


def star(d, cx, cy, r, color):
    import math
    pts = [(cx + (r if i % 2 == 0 else r * 0.45) * math.sin(i * math.pi / 5),
            cy - (r if i % 2 == 0 else r * 0.45) * math.cos(i * math.pi / 5)) for i in range(10)]
    d.polygon(pts, fill=color)


def framed(img, shot, box, radius=14, border=RED):
    x0, y0, x1, y1 = box
    s = shot.resize((x1 - x0, y1 - y0), Image.LANCZOS)
    mask = Image.new("L", s.size)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, s.size[0] - 1, s.size[1] - 1], radius=radius, fill=255)
    shadow = Image.new("RGBA", img.size)
    ImageDraw.Draw(shadow).rounded_rectangle([x0 + 6, y0 + 10, x1 + 6, y1 + 10], radius=radius, fill=(0, 0, 0, 200))
    shadow = shadow.filter(ImageFilter.GaussianBlur(10))
    img.paste(shadow, (0, 0), shadow)
    img.paste(s, (x0, y0), mask)
    ImageDraw.Draw(img).rounded_rectangle(box, radius=radius, outline=border, width=3)


# ---------- Carátula 900x600: contraportada (0-420) | lomo (420-480) | portada (480-900) ----------
W, H = 900, 600
cover = gradient(W, H, (22, 22, 28), (8, 8, 11))
d = ImageDraw.Draw(cover)

# Portada.
FX = 480
glow(cover, [FX + 40, 110, FX + 380, 450], (255, 20, 60), 70)
d = ImageDraw.Draw(cover)
d.rectangle([FX, 0, W, 46], fill=GREEN)
d.rectangle([FX, 46, W, 50], fill=(70, 200, 70))
d.text((FX + 18, 24), "XBOX 360  ·  HOMEBREW", font=font(17), fill="white", anchor="lm")
lg = logo(250)
cover.paste(lg, (FX + 85, 110), lg)
wm = wordmark(Image.new("RGB", (900, 100)), 0, 50, 34)
wordmark(cover, int(FX + 210 - wm / 2), 420, 34)
d = ImageDraw.Draw(cover)
d.text((FX + 210, 478), "Videos · Música · Shorts · En vivo", font=font(17, False), fill=(200, 200, 205), anchor="mm")
# Franja inferior con logros.
d.rectangle([FX, 532, W, H], fill=(14, 14, 18))
d.line([(FX, 532), (W, 532)], fill=GOLD, width=2)
for i, (label, col) in enumerate((("NIVELES", GOLD), ("LOGROS", GOLD), ("RANKING", GOLD))):
    cx = FX + 40 + i * 133
    d.ellipse([cx - 12, 554, cx + 12, 578], outline=col, width=3)
    star(d, cx, 566, 7, col)
    d.text((cx + 19, 566), label, font=font(13), fill=(230, 230, 235), anchor="lm")

# Lomo.
spine = gradient(60, H, (30, 30, 36), (12, 12, 15))
cover.paste(spine, (420, 0))
d = ImageDraw.Draw(cover)
d.rectangle([420, 0, 480, 46], fill=GREEN)
small = logo(40)
cover.paste(small, (430, 58), small)
txt = Image.new("RGBA", (420, 60))
td = ImageDraw.Draw(txt)
td.text((10, 30), "Replay", font=font(30), fill="white", anchor="lm")
x = 10 + td.textlength("Replay", font=font(30)) + 6
td.text((x, 30), "360", font=font(30, False), fill=(215, 215, 220), anchor="lm")
x += td.textlength("360", font=font(30, False)) + 12
pill(td, x, 12, "ULTRA", 20)
txt = txt.rotate(-90, expand=True)
cover.paste(txt, (420, 120), txt)
d.line([(420, 0), (420, H)], fill=(0, 0, 0), width=2)
d.line([(480, 0), (480, H)], fill=(0, 0, 0), width=2)

# Contraportada.
d.rectangle([0, 0, 420, 46], fill=GREEN)
d.text((210, 24), "Replay 360 Ultra para Xbox 360", font=font(17), fill="white", anchor="mm")
if shots:
    framed(cover, shots[0], (30, 70, 390, 272))
if len(shots) > 1:
    framed(cover, shots[1], (30, 290, 200, 386), 10, GOLD)
if len(shots) > 2:
    framed(cover, shots[2], (220, 290, 390, 386), 10, GOLD)
d = ImageDraw.Draw(cover)
feats = ["Hasta 1080p y 60 fps", "Mini reproductor mientras navegas",
         "Niveles, logros y misiones semanales", "Ranking global y semanal",
         "Actualizaciones desde la consola"]
for i, line in enumerate(feats):
    y = 412 + i * 26
    d.ellipse([34, y - 5, 44, y + 5], fill=RED)
    d.text((54, y), line, font=font(16, False), fill=(225, 225, 230), anchor="lm")
d.line([(30, 548), (390, 548)], fill=(60, 60, 66), width=1)
d.text((30, 562), "Gratis y no oficial", font=font(13, False), fill=(150, 150, 158), anchor="lm")
d.text((30, 582), "Basado en Tube360 de Pedro Henrique Quadro", font=font(13, False), fill=(155, 229, 155), anchor="lm")
pill(d, 330, 550, "ULTRA", 13, fill=(40, 40, 46), color=GOLD, outline=GOLD)
cover.save(out / "boxart-900x600.png")

# ---------- Fondo 1280x720 ----------
if shots:
    bg = shots[0].resize((1280, 720), Image.LANCZOS).filter(ImageFilter.GaussianBlur(14))
else:
    bg = gradient(1280, 720, (22, 22, 28), (8, 8, 11))
dark = gradient(1280, 720, (10, 10, 14), (4, 4, 6))
bg = Image.blend(bg, dark, 0.78)
glow(bg, [780, 120, 1240, 580], (255, 20, 60), 120, 150)
big = logo(380)
bg.paste(big, (820, 170), big)
wordmark(bg, 90, 330, 72)
d = ImageDraw.Draw(bg)
d.text((92, 410), "Videos, música y más en tu Xbox 360", font=font(30, False), fill=(205, 205, 212), anchor="lm")
d.text((92, 460), "Basado en Tube360 de Pedro Henrique Quadro", font=font(22, False), fill=(155, 229, 155), anchor="lm")
bg.save(out / "background-1280x720.png")

# ---------- Banner 420x96 ----------
ban = gradient(420, 96, (26, 26, 32), (10, 10, 13))
glow(ban, [-30, -20, 110, 116], (255, 20, 60), 25, 140)
lg = logo(76)
ban.paste(lg, (10, 10), lg)
wordmark(ban, 100, 48, 27)
d = ImageDraw.Draw(ban)
d.rectangle([0, 92, 420, 96], fill=RED)
ban.save(out / "banner-420x96.png")
print(out)
