"""Draws the Tube360 Ultra title image (64x64 PNG) that Aurora and FSD show."""
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

S = 512
font_path, out = sys.argv[1], sys.argv[2]
img = Image.new("RGBA", (S, S))

# Fondo oscuro con un leve degradado vertical.
bg = Image.new("RGBA", (S, S))
d = ImageDraw.Draw(bg)
for y in range(S):
    t = y / S
    c = (int(24 - 10 * t), int(24 - 10 * t), int(30 - 12 * t), 255)
    d.line([(0, y), (S, y)], fill=c)
img.alpha_composite(bg)

cx, cy = S // 2, 200
# Anillo con degradado gris -> rojo (como el logo de la app).
ring = Image.new("RGBA", (S, S))
rd = ImageDraw.Draw(ring)
R, W = 178, 16
steps = 360
for i in range(steps):
    t = i / steps
    a0 = 90 + i
    k = max(0.0, min(1.0, (t - 0.15) / 0.7))
    col = (int(150 + (255 - 150) * k), int(150 - 110 * k), int(160 - 100 * k), 255)
    rd.arc([cx - R, cy - R, cx + R, cy + R], a0, a0 + 1.6, fill=col, width=W)
img.alpha_composite(ring)

# Brillo rojo detrás del botón.
glow = Image.new("RGBA", (S, S))
ImageDraw.Draw(glow).ellipse([cx - 140, cy - 140, cx + 140, cy + 140], fill=(255, 30, 60, 150))
img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(30)))

# Botón rojo con degradado.
btn = Image.new("RGBA", (S, S))
bd = ImageDraw.Draw(btn)
r = 128
for i in range(r, 0, -1):
    t = i / r
    bd.ellipse([cx - i, cy - i, cx + i, cy + i],
               fill=(int(235 + 20 * (1 - t)), int(20 + 40 * (1 - t)), int(50 + 30 * (1 - t)), 255))
img.alpha_composite(btn)

# Triángulo de play.
pd = ImageDraw.Draw(img)
h = 62
pd.polygon([(cx - h * 0.62 + 10, cy - h), (cx - h * 0.62 + 10, cy + h), (cx + h * 1.0 + 10, cy)], fill=(255, 255, 255, 255))

# Píldora roja "ULTRA".
font = ImageFont.truetype(font_path, 92)
text = "ULTRA"
tw = pd.textlength(text, font=font) + 4 * 9
pw, ph = tw + 70, 112
x0, y0 = (S - pw) / 2, 384
pd.rounded_rectangle([x0, y0, x0 + pw, y0 + ph], radius=34, fill=(255, 0, 51, 255),
                     outline=(255, 255, 255, 255), width=8)
x = x0 + 35
for ch in text:
    pd.text((x, y0 + ph / 2 + 3), ch, font=font, fill=(255, 255, 255, 255), anchor="lm")
    x += pd.textlength(ch, font=font) + 9

small = img.resize((64, 64), Image.LANCZOS).convert("RGB")
small.save(out, optimize=True)
img.convert("RGB").resize((256, 256), Image.LANCZOS).save(out.replace(".png", "-256.png"))
print(out)
