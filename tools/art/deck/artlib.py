"""Shared helpers for composing deck and report art from the game's textures.

A Canvas works in layout units (the slide box size) and renders at `scale` pixels per unit.
"""
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageOps


class Canvas:
    def __init__(self, tex_dir, width, height, scale, seed):
        self.tex = tex_dir.rstrip("/") + "/"
        self.bw, self.bh, self.scale = width, height, scale
        self.W, self.H = round(width * scale), round(height * scale)
        self.rng = random.Random(seed)
        self.im = Image.new("RGBA", (self.W, self.H), (0, 0, 0, 255))
        yy, xx = np.mgrid[0:self.H, 0:self.W].astype(np.float32)
        self.xx, self.yy = xx, yy

    # ------------------------------------------------------------ units and sprites
    def s(self, v):
        return round(v * self.scale)

    def load(self, name):
        return Image.open(self.tex + name + ".png").convert("RGBA")

    def fit(self, im, width):
        w = self.s(width)
        return im.resize((w, max(1, round(im.height * w / im.width))), Image.LANCZOS)

    @staticmethod
    def tint(im, rgb, amount, alpha=1.0):
        out = Image.blend(im.convert("RGB"), Image.new("RGB", im.size, rgb), amount).convert("RGBA")
        out.putalpha(im.getchannel("A").point(lambda v: round(v * alpha)))
        return out

    @staticmethod
    def flat(im, rgb, alpha=1.0):
        out = Image.new("RGBA", im.size, rgb + (0,))
        out.putalpha(im.getchannel("A").point(lambda v: round(v * alpha)))
        return out

    def height_of(self, im):
        return im.height / self.scale

    # ------------------------------------------------------------ drawing
    def gradient(self, top, bottom, power=1.0):
        t = (self.yy / self.H)[..., None] ** power
        img = np.array(top, np.float32) * (1 - t) + np.array(bottom, np.float32) * t
        self.im = Image.fromarray(img.astype(np.uint8), "RGB").convert("RGBA")

    def radial(self, cx, cy, rx, ry, rgb, power, alpha):
        d = np.sqrt(((self.xx - self.s(cx)) / self.s(rx)) ** 2 + ((self.yy - self.s(cy)) / self.s(ry)) ** 2)
        a = (np.clip(1 - d, 0, 1) ** power * 255 * alpha).astype(np.uint8)
        layer = Image.new("RGBA", (self.W, self.H), rgb + (0,))
        layer.putalpha(Image.fromarray(a, "L"))
        self.im.alpha_composite(layer)

    def shafts(self, beams, rgb, blur, fade_to=0.15):
        """beams: (x_top, width, alpha, lean) in units; light fades toward the bottom."""
        mask = Image.new("L", (self.W, self.H), 0)
        dr = ImageDraw.Draw(mask)
        for x0, w, a, lean in beams:
            x1 = x0 + lean
            dr.polygon([(self.s(x0), 0), (self.s(x0 + w), 0), (self.s(x1 + w * 2), self.H), (self.s(x1), self.H)], fill=a)
        mask = mask.filter(ImageFilter.GaussianBlur(self.s(blur)))
        fade = (1 - (self.yy / self.H) * (1 - fade_to))
        a = (np.asarray(mask, np.float32) * fade).astype(np.uint8)
        layer = Image.new("RGBA", (self.W, self.H), rgb + (0,))
        layer.putalpha(Image.fromarray(a, "L"))
        self.im.alpha_composite(layer)

    def center(self, im, cx, cy, dy=0):
        self.im.alpha_composite(im, (round(self.s(cx) - im.width / 2), round(self.s(cy) - im.height / 2 + dy)))

    def on_floor(self, im, cx, sink=0):
        """Stand a sprite on the bottom edge, sunk `sink` units below it."""
        self.center(im, cx, self.bh - self.height_of(im) / 2 + sink)

    def glow(self, im, rgb, radius_units, strength):
        r = self.s(radius_units)
        a = ImageOps.expand(im.getchannel("A"), r * 3, 0).filter(ImageFilter.GaussianBlur(r))
        halo = Image.new("RGBA", a.size, rgb + (0,))
        halo.putalpha(a.point(lambda v: min(255, round(v * strength))))
        return halo

    def creature(self, im, cx, cy, edge=None, halo=None, rim_dark=None):
        """Draw like the game: halo, dark rim (school), relation-coloured copy shifted up, then the body."""
        if halo:
            self.center(self.glow(im, halo[0], halo[1], halo[2]), cx, cy)
        if rim_dark:
            big = im.resize((round(im.width * 1.05), round(im.height * 1.05)), Image.LANCZOS)
            self.center(self.flat(big, rim_dark, 0.5), cx, cy)
        if edge:
            self.center(self.flat(im, edge), cx, cy, dy=-self.s(edge_shift(im, self.scale)))
        self.center(im, cx, cy)

    def scatter(self, n, cx, cy, rx, ry, wmin, wmax, gap, keep=lambda x, y, w: True, aspect=0.46):
        """Non-overlapping positions inside an ellipse: (x, y, w)."""
        placed, tries = [], 0
        while len(placed) < n and tries < 30000:
            tries += 1
            u, v = self.rng.uniform(-1, 1), self.rng.uniform(-1, 1)
            if u * u + v * v > 1:
                continue
            x, y, w = cx + u * rx, cy + v * ry, self.rng.uniform(wmin, wmax)
            if not keep(x, y, w):
                continue
            hw, hh = w / 2 + gap, w * aspect / 2 + gap
            if all(abs(x - px) > hw + pw / 2 + gap or abs(y - py) > hh + pw * aspect / 2 + gap
                   for px, py, pw in placed):
                placed.append((x, y, w))
        return sorted(placed, key=lambda p: p[1])

    def school(self, spots, facing_left, tilt=(-6, 8), halo_units=3):
        src = self.load("player")
        if facing_left:
            src = ImageOps.mirror(src)
        for x, y, w in spots:
            f = self.fit(src, w).rotate(self.rng.uniform(*tilt), resample=Image.BICUBIC, expand=True)
            self.creature(f, x, y, halo=((70, 230, 160), halo_units, 0.35), rim_dark=(6, 14, 22))

    def food(self, x, y, size, rgb=(249, 218, 144), halo=0.38):
        """The game's food: a gold diamond in a soft halo."""
        self.radial(x, y, size * 2.6, size * 2.6, rgb, 1.6, halo)
        d = ImageDraw.Draw(self.im)
        r = self.s(size)
        cx, cy = self.s(x), self.s(y)
        d.polygon([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fill=rgb + (255,))

    def dashes(self, x0, y0, dx, dy, count, length, gap, width, rgb, alpha):
        """The game's windup cue: a row of short dashes along the strike heading."""
        layer = Image.new("RGBA", (self.W, self.H), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        n = (dx * dx + dy * dy) ** 0.5
        ux, uy = dx / n, dy / n
        for i in range(count):
            a = i * (length + gap)
            p = (self.s(x0 + ux * a), self.s(y0 + uy * a))
            q = (self.s(x0 + ux * (a + length)), self.s(y0 + uy * (a + length)))
            d.line([p, q], fill=rgb + (round(255 * alpha),), width=self.s(width))
        self.im.alpha_composite(layer.filter(ImageFilter.GaussianBlur(0.6)))

    def specks(self, n, colors, max_y=0.9, sizes=(1.2, 1.6, 2.2), alpha=(40, 140)):
        layer = Image.new("RGBA", (self.W, self.H), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        for _ in range(n):
            x, y = self.rng.uniform(0, self.W), self.rng.uniform(0, self.H * max_y)
            r = self.rng.choice(sizes) * self.scale / 2
            d.ellipse([x - r, y - r, x + r, y + r], fill=self.rng.choice(colors) + (self.rng.randint(*alpha),))
        self.im.alpha_composite(layer.filter(ImageFilter.GaussianBlur(0.8)))

    def vignette(self, rgb, strength, cx=0.5, cy=0.45, rx=0.62, ry=0.75, power=2.4):
        v = np.clip(np.sqrt(((self.xx - self.W * cx) / (self.W * rx)) ** 2 +
                            ((self.yy - self.H * cy) / (self.H * ry)) ** 2), 0, 1) ** power
        dark = Image.new("RGBA", (self.W, self.H), rgb + (0,))
        dark.putalpha(Image.fromarray((v * strength).astype(np.uint8), "L"))
        self.im.alpha_composite(dark)

    def save(self, path):
        self.im.convert("RGB").save(path, quality=92)
        print(path, self.im.size)


def edge_shift(im, scale):
    """The game shifts the relation copy up by about 2% of body size, 2 to 3.5 px."""
    return min(3.5, max(2.0, im.height / scale * 0.04))
