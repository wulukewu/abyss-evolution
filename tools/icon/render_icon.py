"""Render the app icon (assets/icon/abyss-icon.svg) to the PNG and ICO files the game, the
Windows executable and the documentation site use.

Run: python -I tools/icon/render_icon.py  (needs resvg-py and Pillow). Outputs go to
assets/icon/ (PNG sizes and abyss.ico) and docs/site/img/ (favicon and logo).
"""
from io import BytesIO
from pathlib import Path

import resvg_py
from PIL import Image

root = Path(__file__).resolve().parents[2]
svg = (root / "assets/icon/abyss-icon.svg").read_text()
master = Image.open(BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=svg, width=1024, height=1024)))).convert("RGBA")

out = root / "assets/icon"
sizes = [1024, 512, 256, 128, 64, 32, 16]
for size in sizes:
    master.resize((size, size), Image.LANCZOS).save(out / f"abyss-{size}.png", optimize=True)
master.save(out / "abyss.ico", sizes=[(s, s) for s in (256, 128, 64, 48, 32, 16)])

site = root / "docs/site/img"
master.resize((64, 64), Image.LANCZOS).save(site / "favicon.png", optimize=True)
master.resize((256, 256), Image.LANCZOS).save(site / "logo.png", optimize=True)
print("rendered", ", ".join(f"{s}px" for s in sizes), "+ abyss.ico, favicon.png, logo.png")

# GitHub social preview (1280 x 640, uploaded by hand in the repository settings).
from PIL import ImageDraw, ImageFont

preview = Image.new("RGB", (1280, 640), (4, 11, 20))
draw = ImageDraw.Draw(preview)
for y in range(640):
    t = y / 639
    draw.line([(0, y), (1280, y)], fill=(int(15 + (4 - 15) * t), int(51 + (11 - 51) * t), int(70 + (20 - 70) * t)))
icon = master.resize((360, 360), Image.LANCZOS)
preview.paste(icon, (110, 140), icon)
font = root / "assets/fonts/Inter.ttf"
title, sub = ImageFont.truetype(str(font), 92), ImageFont.truetype(str(font), 34)
body = ImageFont.truetype(str(font), 29)
draw.text((540, 222), "ABYSS", font=title, fill=(232, 244, 242))
draw.text((544, 330), "E V O L U T I O N", font=sub, fill=(150, 160, 230))
draw.text((544, 398), "Lead a school of fish from the sunlit shallows", font=body, fill=(170, 200, 205))
draw.text((544, 440), "down to the Leviathan's abyss.", font=body, fill=(170, 200, 205))
preview.save(root / "docs/site/img/social-preview.png", optimize=True)
print("rendered docs/site/img/social-preview.png")
