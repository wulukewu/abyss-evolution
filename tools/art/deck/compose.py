"""Compose the deck cover from the game's own creature and prop textures.

Layout is in 1920x1080 units and rendered at SCALE for a sharp upload.
Usage: python3 compose.py <textures_dir> <out.png>
"""
import math
import random
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps

TEX = sys.argv[1].rstrip("/") + "/"
OUT = sys.argv[2]
SCALE = 4 / 3
W, H = round(1920 * SCALE), round(1080 * SCALE)
rng = random.Random(7)


def s(v):
    return round(v * SCALE)


def load(name):
    return Image.open(TEX + name + ".png").convert("RGBA")


def fit_width(im, width):
    width = s(width)
    return im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)


def tint(im, rgb, amount, alpha=1.0):
    """Blend the sprite colour toward rgb, keep its alpha (scaled by alpha)."""
    base = im.convert("RGB")
    flat = Image.new("RGB", im.size, rgb)
    out = Image.blend(base, flat, amount).convert("RGBA")
    a = im.getchannel("A").point(lambda v: round(v * alpha))
    out.putalpha(a)
    return out


def glow(im, rgb, radius, strength):
    """A soft halo the shape of the sprite, drawn behind it."""
    pad = radius * 3
    a = ImageOps.expand(im.getchannel("A"), pad, 0).filter(ImageFilter.GaussianBlur(radius))
    a = a.point(lambda v: min(255, round(v * strength)))
    halo = Image.new("RGBA", a.size, rgb + (0,))
    halo.putalpha(a)
    return halo, pad


def rim(im, rgb, width):
    """Dark outline like the game's rim pass: dilate the alpha, put it behind."""
    pad = width + 2
    a = ImageOps.expand(im.getchannel("A"), pad, 0)
    a = a.filter(ImageFilter.MaxFilter(width * 2 + 1)).filter(ImageFilter.GaussianBlur(0.8))
    ring = Image.new("RGBA", a.size, rgb + (255,))
    ring.putalpha(a)
    ring.alpha_composite(ImageOps.expand(im, pad, (0, 0, 0, 0)))
    return ring, pad


def paste_center(canvas, im, cx, cy, pad=0):
    canvas.alpha_composite(im, (round(s(cx) - im.width / 2), round(s(cy) - im.height / 2)))


def paste_at(canvas, im, x, y):
    canvas.alpha_composite(im, (s(x), s(y)))


# ---------------------------------------------------------------- water
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
t = yy / H
top = np.array([20, 52, 66], np.float32)
bottom = np.array([5, 12, 20], np.float32)
img = top * (1 - t[..., None]) ** 1.2 + bottom * (1 - (1 - t[..., None]) ** 1.2)
# light pool behind the subjects
gx, gy = s(1360), s(520)
d = np.sqrt(((xx - gx) / s(760)) ** 2 + ((yy - gy) / s(520)) ** 2)
img += np.array([26, 74, 80], np.float32) * np.clip(1 - d, 0, 1)[..., None] ** 1.6
canvas = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").convert("RGBA")

# light shafts from the surface
shafts = Image.new("L", (W, H), 0)
dr = ImageDraw.Draw(shafts)
for x0, wdt, a in [(980, 90, 34), (1180, 150, 26), (1430, 70, 30), (1600, 120, 22), (1820, 90, 18)]:
    x1 = x0 - 360
    dr.polygon([(s(x0), 0), (s(x0 + wdt), 0), (s(x1 + wdt * 2.2), H), (s(x1), H)], fill=a)
shafts = shafts.filter(ImageFilter.GaussianBlur(s(26)))
fade = Image.linear_gradient("L").resize((W, H)).point(lambda v: round(255 - v * 0.85))
shafts = ImageChops.multiply(shafts, fade)
light = Image.new("RGBA", (W, H), (150, 220, 215, 0))
light.putalpha(shafts)
canvas.alpha_composite(light)

# ---------------------------------------------------------------- far scenery
ridge = load("far_ridge")
for width, y, col, alpha, blur in [(2300, 690, (22, 58, 68), 0.55, 6), (2000, 760, (14, 38, 48), 0.8, 3)]:
    r = tint(fit_width(ridge, width), col, 0.92, alpha).filter(ImageFilter.GaussianBlur(s(blur)))
    paste_at(canvas, r, -120, y)

pillar = tint(fit_width(load("pillar_a"), 300), (16, 44, 54), 0.78, 0.9).filter(ImageFilter.GaussianBlur(s(2.5)))
paste_at(canvas, pillar, 1690, 470)
pillar_c = tint(fit_width(load("pillar_c"), 260), (12, 34, 44), 0.82, 0.85).filter(ImageFilter.GaussianBlur(s(3.5)))
paste_at(canvas, ImageOps.mirror(pillar_c), 1060, 760)

seabed = tint(fit_width(load("seabed"), 1500), (12, 34, 42), 0.6, 1.0)
paste_at(canvas, seabed, 640, 1080 - seabed.height / SCALE + 40)
seabed2 = tint(fit_width(ImageOps.mirror(load("seabed")), 1300), (10, 28, 36), 0.6, 1.0)
paste_at(canvas, seabed2, -200, 1080 - seabed2.height / SCALE + 40)

kelp = tint(fit_width(load("kelp"), 120), (20, 70, 62), 0.45, 0.95)
paste_at(canvas, kelp, 1560, 1080 - kelp.height / SCALE + 30)
kelp2 = tint(fit_width(ImageOps.mirror(load("kelp")), 90), (16, 56, 52), 0.55, 0.9)
paste_at(canvas, kelp2, 1460, 1080 - kelp2.height / SCALE + 40)

# marine snow
snow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
ds = ImageDraw.Draw(snow)
for _ in range(260):
    x, y = rng.uniform(0, W), rng.uniform(0, H)
    r = rng.choice([1, 1, 1.5, 2, 2.5]) * SCALE
    a = rng.randint(30, 110)
    ds.ellipse([x - r, y - r, x + r, y + r], fill=(200, 235, 230, a))
canvas.alpha_composite(snow.filter(ImageFilter.GaussianBlur(0.6)))

# ---------------------------------------------------------------- leviathan
lev = ImageOps.mirror(fit_width(load("leviathan"), 700)).rotate(-7, resample=Image.BICUBIC, expand=True)
halo, pad = glow(lev, (60, 170, 170), s(22), 0.55)
LX, LY = 1520, 600
paste_center(canvas, halo, LX, LY)
outlined, _ = rim(lev, (47, 111, 115), s(2))
paste_center(canvas, outlined, LX, LY)

# ---------------------------------------------------------------- the school
fish_src = ImageOps.mirror(load("player"))
CX, CY, RX, RY = 1390, 255, 240, 125
placed = []  # (cx, cy, half_w, half_h)
attempts = 0
while len(placed) < 19 and attempts < 20000:
    attempts += 1
    u, v = rng.uniform(-1, 1), rng.uniform(-1, 1)
    if u * u + v * v > 1:
        continue
    x, y = CX + u * RX, CY + v * RY
    w = rng.uniform(74, 98)
    if x - w / 2 < 1170 or (x > 1330 and y > 345):
        continue  # keep clear of the jaws: no contact, no hit flash
    hw, hh = w / 2 + 10, w * 0.46 / 2 + 10
    if all(abs(x - px) > hw + phw or abs(y - py) > hh + phh for px, py, phw, phh in placed):
        placed.append((x, y, hw, hh))

for x, y, hw, hh in sorted(placed, key=lambda p: p[1]):
    w = (hw - 10) * 2
    heading = 14 + rng.uniform(-6, 6)  # nose up-left, away from the jaws
    f = fit_width(fish_src, w).rotate(-heading, resample=Image.BICUBIC, expand=True)
    f_glow, _ = glow(f, (70, 230, 160), s(8), 0.35)
    paste_center(canvas, f_glow, x, y)
    f_rim, _ = rim(f, (16, 64, 48), s(1.5))
    paste_center(canvas, f_rim, x, y)

# ---------------------------------------------------------------- finish
vign = np.clip(np.sqrt(((xx - W * 0.62) / (W * 0.75)) ** 2 + ((yy - H * 0.48) / (H * 0.8)) ** 2), 0, 1) ** 2.2
v = Image.fromarray((vign * 150).astype(np.uint8), "L")
dark = Image.new("RGBA", (W, H), (3, 8, 14, 0))
dark.putalpha(v)
canvas.alpha_composite(dark)

canvas.convert("RGB").save(OUT, quality=92)
print(OUT, canvas.size, len(placed), "fish")
