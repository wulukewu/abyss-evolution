"""Compose the slide-2 Midnight tile (760x311 box) from the game's own textures.

The school slips between a Gulper eel (gold top edge: gang up) and an Angler (ember top edge: flee),
the same relation colours the game draws. Layout is in 760x311 units, rendered at SCALE.
Usage: python3 compose_midnight.py <textures_dir> <out.jpg> [site]

With `site`, the same scene is laid out in a 497x311 box (16:10, like the other zone tiles on the
documentation site): x positions and the large props scale with the box, the predators by KC.
"""
import random
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageOps

TEX = sys.argv[1].rstrip("/") + "/"
OUT = sys.argv[2]
SCALE = 3
SITE = len(sys.argv) > 3 and sys.argv[3] == "site"
BW, BH = (497, 311) if SITE else (760, 311)
KX = BW / 760                  # x positions and large props
KC = 0.77 if SITE else 1.0     # predators
W, H = BW * SCALE, BH * SCALE
rng = random.Random(11)


def s(v):
    return round(v * SCALE)


def load(name):
    return Image.open(TEX + name + ".png").convert("RGBA")


def fit_width(im, width):
    width = s(width)
    return im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)


def tint(im, rgb, amount, alpha=1.0):
    out = Image.blend(im.convert("RGB"), Image.new("RGB", im.size, rgb), amount).convert("RGBA")
    out.putalpha(im.getchannel("A").point(lambda v: round(v * alpha)))
    return out


def flat(im, rgb, alpha=1.0):
    out = Image.new("RGBA", im.size, rgb + (0,))
    out.putalpha(im.getchannel("A").point(lambda v: round(v * alpha)))
    return out


def glow(im, rgb, radius, strength):
    pad = radius * 3
    a = ImageOps.expand(im.getchannel("A"), pad, 0).filter(ImageFilter.GaussianBlur(radius))
    halo = Image.new("RGBA", a.size, rgb + (0,))
    halo.putalpha(a.point(lambda v: min(255, round(v * strength))))
    return halo


def center(canvas, im, cx, cy, dy=0):
    canvas.alpha_composite(im, (round(s(cx) - im.width / 2), round(s(cy) - im.height / 2 + dy)))


def creature(canvas, im, cx, cy, edge=None, halo=None, rim_dark=None):
    """Draw like the game: halo, then a relation-coloured copy shifted up (top edge), then the body."""
    if halo:
        center(canvas, glow(im, halo[0], s(halo[1]), halo[2]), cx, cy)
    if rim_dark:
        dark = flat(im.resize((round(im.width * 1.05), round(im.height * 1.05)), Image.LANCZOS), rim_dark, 0.5)
        center(canvas, dark, cx, cy)
    if edge:
        center(canvas, flat(im, edge), cx, cy, dy=-s(2.2))
    center(canvas, im, cx, cy)


def radial(cx, cy, rx, ry, rgb, power, alpha):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.sqrt(((xx - s(cx)) / s(rx)) ** 2 + ((yy - s(cy)) / s(ry)) ** 2)
    a = (np.clip(1 - d, 0, 1) ** power * 255 * alpha).astype(np.uint8)
    layer = Image.new("RGBA", (W, H), rgb + (0,))
    layer.putalpha(Image.fromarray(a, "L"))
    return layer


# ---------------------------------------------------------------- water: midnight grade, no sun
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
t = (yy / H)[..., None]
img = np.array([10, 28, 40], np.float32) * (1 - t) + np.array([3, 8, 14], np.float32) * t
canvas = Image.fromarray(img.astype(np.uint8), "RGB").convert("RGBA")
canvas.alpha_composite(radial(400 * KX, 130, 380 * KX, 190, (34, 86, 96), 1.5, 0.55))

# far ridge and rock
ridge = load("far_ridge")
r = tint(fit_width(ridge, 1000 * KX), (16, 40, 52), 0.93, 0.7).filter(ImageFilter.GaussianBlur(s(1.6)))
center(canvas, r, 380 * KX, 232)
p = tint(fit_width(load("pillar_b"), 300), (10, 28, 38), 0.85, 0.9).filter(ImageFilter.GaussianBlur(s(1.2)))
center(canvas, p, 120 * KX, 290)
pc = tint(fit_width(load("pillar_c"), 150), (11, 30, 40), 0.82, 0.9).filter(ImageFilter.GaussianBlur(s(0.8)))
center(canvas, ImageOps.mirror(pc), 740 * KX, 250)

seabed = tint(fit_width(load("seabed"), 820), (10, 28, 36), 0.62, 1.0)
center(canvas, seabed, 380 * KX, 311 - seabed.height / SCALE / 2 + 16)

# a vent with violet light, the midnight floor's landmark, standing on the seabed
canvas.alpha_composite(radial(520 * KX, 250, 110, 70, (150, 90, 210), 1.8, 0.32))
vent = tint(fit_width(load("vent"), 92), (16, 38, 50), 0.6, 1.0)
center(canvas, vent, 520 * KX, 311 - vent.height / SCALE / 2 - 10)

# bioluminescent specks
snow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
ds = ImageDraw.Draw(snow)
for _ in range(round(110 * KX)):
    x, y = rng.uniform(0, W), rng.uniform(0, H * 0.85)
    rad = rng.choice([1.2, 1.6, 2.2, 3.0]) * SCALE / 2
    col = rng.choice([(120, 230, 220), (120, 230, 220), (180, 150, 240)])
    ds.ellipse([x - rad, y - rad, x + rad, y + rad], fill=col + (rng.randint(40, 140),))
canvas.alpha_composite(snow.filter(ImageFilter.GaussianBlur(0.8)))

# ---------------------------------------------------------------- predators
gulper = fit_width(load("gulper"), 250 * KC).rotate(4, resample=Image.BICUBIC, expand=True)
creature(canvas, gulper, 175 * KX, 205, edge=(184, 146, 66), halo=((140, 100, 200), 10, 0.35))

AW, AX = 215 * KC, (400 if SITE else 638)
angler = ImageOps.mirror(fit_width(load("angler"), AW))
lure_x, lure_y = AX - AW / 2 + AW * 0.12, 120 - angler.height / SCALE / 2 + angler.height / SCALE * 0.1
canvas.alpha_composite(radial(lure_x, lure_y, 70, 70, (255, 214, 110), 1.8, 0.45))
creature(canvas, angler, AX, 120, edge=(190, 66, 48), halo=((50, 150, 150), 8, 0.35))

# ---------------------------------------------------------------- the school, between them
fish_src = ImageOps.mirror(load("player"))
CX, CY, RX, RY = 380 * KX, 118, 120 * KX, 64
COUNT = 10 if SITE else 12
placed = []
tries = 0
while len(placed) < COUNT and tries < 20000:
    tries += 1
    u, v = rng.uniform(-1, 1), rng.uniform(-1, 1)
    if u * u + v * v > 1:
        continue
    x, y = CX + u * RX, CY + v * RY
    w = rng.uniform(34, 42)
    hw, hh = w / 2 + 4, w * 0.46 / 2 + 4
    if all(abs(x - px) > hw + q or abs(y - py) > hh + r for px, py, q, r in placed):
        placed.append((x, y, hw, hh))

for x, y, hw, hh in sorted(placed, key=lambda q: q[1]):
    w = (hw - 4) * 2
    f = fit_width(fish_src, w).rotate(rng.uniform(-6, 8), resample=Image.BICUBIC, expand=True)
    creature(canvas, f, x, y, halo=((70, 230, 160), 3, 0.35), rim_dark=(6, 14, 22))

# ---------------------------------------------------------------- finish
v = np.clip(np.sqrt(((xx - W * 0.5) / (W * 0.62)) ** 2 + ((yy - H * 0.45) / (H * 0.75)) ** 2), 0, 1) ** 2.4
dark = Image.new("RGBA", (W, H), (2, 6, 10, 0))
dark.putalpha(Image.fromarray((v * 170).astype(np.uint8), "L"))
canvas.alpha_composite(dark)

canvas.convert("RGB").save(OUT, quality=92)
print(OUT, canvas.size, len(placed), "fish")
