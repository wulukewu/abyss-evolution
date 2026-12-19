"""Compose the slide-2 Sunlight and Twilight tiles (368x262 boxes) from the game's textures.

Usage: python3 compose_zones.py <textures_dir> <out_dir>
Writes zone-sunlight-art.jpg and zone-twilight-art.jpg. Colours follow the game: food is a gold
diamond, mint/gold/ember edges mean swallow/gang up/flee, windup dashes show a strike heading.
"""
import sys

from PIL import Image, ImageFilter, ImageOps

from artlib import Canvas

TEX, OUT = sys.argv[1], sys.argv[2].rstrip("/")
BW, BH, SCALE = 368, 262, 4
MINT, GOLD_EDGE, EMBER_EDGE = (128, 232, 196), (184, 146, 66), (190, 66, 48)
TAG = (10, 10, 140, 52)  # the slide's zone tag covers this corner


def clear_of_tag(x, y, w):
    return not (x - w / 2 < TAG[2] and y - w / 4 < TAG[3])


def sunlight():
    c = Canvas(TEX, BW, BH, SCALE, seed=3)
    c.gradient((44, 128, 138), (12, 58, 70), power=1.1)
    c.shafts([(40, 26, 60, -60), (120, 40, 46, -70), (210, 22, 54, -50), (270, 46, 40, -60), (340, 24, 36, -40)],
             (210, 245, 225), blur=7, fade_to=0.1)
    c.radial(240, 110, 200, 130, (90, 180, 170), 1.6, 0.35)

    ridge = c.tint(c.fit(c.load("far_ridge"), 520), (40, 104, 110), 0.85, 0.6).filter(ImageFilter.GaussianBlur(c.s(1)))
    c.center(ridge, 180, 205)
    seabed = c.tint(c.fit(c.load("seabed"), 420), (30, 84, 88), 0.5)
    c.on_floor(seabed, 190, sink=8)
    coral = c.fit(c.load("coral_b"), 80)
    c.on_floor(c.tint(coral, (40, 90, 96), 0.2), 330, sink=6)
    kelp = c.tint(c.fit(c.load("kelp"), 44), (30, 90, 80), 0.25)
    c.on_floor(kelp, 22, sink=6)
    c.on_floor(c.tint(c.fit(ImageOps.mirror(c.load("kelp")), 34), (30, 90, 80), 0.35), 52, sink=8)

    c.specks(70, [(230, 250, 235)], sizes=(1.0, 1.4, 1.8), alpha=(40, 120))

    # food trail the school is heading for
    for x, y in [(262, 92), (290, 120), (318, 98), (300, 150), (334, 132), (276, 162)]:
        c.food(x, y, 3.2, halo=0.55)

    # puffer: about the school's size, so a gold edge (gang up)
    puffer = c.fit(c.load("puffer"), 46)
    c.creature(puffer, 70, 196, edge=GOLD_EDGE)

    # sunlight shoal: smaller than the school, mint edge (swallow)
    shoal = ImageOps.mirror(c.load("shoal"))
    for x, y, w in c.scatter(5, 300, 58, 44, 18, 20, 24, 3):
        f = c.fit(shoal, w)
        c.creature(f, x, y, edge=MINT)

    # the school, facing the food
    spots = c.scatter(10, 190, 122, 62, 42, 26, 32, 3, keep=clear_of_tag)
    c.school(spots, facing_left=False, tilt=(-8, 6), halo_units=2.5)

    c.vignette((4, 20, 28), 120, rx=0.75, ry=0.85)
    c.save(f"{OUT}/zone-sunlight-art.jpg")


def twilight():
    c = Canvas(TEX, BW, BH, SCALE, seed=5)
    c.gradient((16, 40, 78), (4, 10, 26), power=1.0)
    c.shafts([(150, 30, 26, -50), (250, 40, 20, -60)], (150, 190, 230), blur=8, fade_to=0.0)
    c.radial(190, 115, 190, 120, (40, 80, 130), 1.6, 0.4)

    p = c.tint(c.fit(c.load("pillar_a"), 90), (14, 30, 56), 0.8, 0.9).filter(ImageFilter.GaussianBlur(c.s(0.6)))
    c.on_floor(p, 330, sink=10)
    ridge = c.tint(c.fit(c.load("far_ridge"), 520), (18, 36, 66), 0.9, 0.8).filter(ImageFilter.GaussianBlur(c.s(1)))
    c.center(ridge, 160, 220)
    seabed = c.tint(c.fit(c.load("seabed"), 420), (12, 26, 46), 0.62)
    c.on_floor(seabed, 170, sink=10)

    c.specks(80, [(150, 200, 255), (120, 230, 220)], sizes=(1.0, 1.4, 2.0), alpha=(40, 130))

    # distant lanternfish shoal, dim
    lantern = c.load("lanternfish")
    for x, y, w in c.scatter(4, 300, 44, 50, 16, 22, 26, 4):
        c.creature(c.tint(c.fit(lantern, w), (20, 40, 70), 0.35, 0.8), x, y)

    # jellyfish drifting at the left, stinger glow
    jelly = c.fit(c.load("jellyfish"), 44)
    c.creature(jelly, 48, 150, halo=((180, 150, 240), 5, 0.4))

    # barracuda winding up toward the school: ember edge (flee) and windup dashes
    cuda = ImageOps.mirror(c.fit(c.load("barracuda"), 128)).rotate(-8, resample=Image.BICUBIC, expand=True)
    bx, by = 292, 190
    c.creature(cuda, bx, by, edge=EMBER_EDGE)
    mouth_x, mouth_y = bx - 64, by - 10
    c.dashes(mouth_x - 4, mouth_y - 2, -1.0, -0.55, 5, 7, 6, 1.6, (255, 87, 107), 0.85)

    # the school, angling away from the strike line
    spots = c.scatter(11, 170, 104, 64, 40, 30, 36, 3, keep=lambda x, y, w: clear_of_tag(x, y, w) and not (x > 205 and y > 130))
    c.school(spots, facing_left=True, tilt=(-14, -2), halo_units=2.5)

    c.vignette((2, 6, 16), 150, rx=0.7, ry=0.8)
    c.save(f"{OUT}/zone-twilight-art.jpg")


sunlight()
twilight()
