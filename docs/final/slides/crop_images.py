"""Crop the game captures used by build_slides.js.

Usage: python3 crop_images.py <directory with the 1480x900 captures>

The crop boxes remove the top-right debug panel (and with it the top HUD) and
the banner that is cut off at the bottom edge. Framed shots get rounded corners
filled with the slide background so they sit inside the native rounded border.
The full-bleed title shot gets a baked left-hand shade (a smooth gradient that
stacked translucent shapes would render with visible bands).
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

BACKGROUND = (0x0B, 0x16, 0x22)
FRAME_RADIUS_IN = 0.08

# name: (source, crop box, width on the slide in inches or None for full bleed)
SHOTS = {
    "title-leviathan": ("leviathan.png", (212, 155, 1480, 868), None),
    "zone-sunlight": ("sunlight.png", (610, 305, 1330, 817), 2.6),
    "zone-twilight": ("twilight-swarm.png", (700, 325, 1360, 794), 2.6),
    "zone-midnight": ("leviathan.png", (360, 330, 1480, 789), 5.32),
}


def shade_left(image: Image.Image) -> Image.Image:
    """Blend 75% background over the left 40%, fading to nothing at 56%."""
    solid, clear = 0.40 * image.width, 0.56 * image.width
    row = bytes(
        round(0.75 * 255 * min(1.0, max(0.0, (clear - x) / (clear - solid))))
        for x in range(image.width))
    mask = Image.frombytes("L", (image.width, 1), row).resize(image.size)
    return Image.composite(
        Image.new("RGB", image.size, BACKGROUND), image, mask)


def main(source_dir: Path) -> None:
    target_dir = Path(__file__).resolve().parent / "img"
    target_dir.mkdir(exist_ok=True)
    for name, (source, box, slide_width) in SHOTS.items():
        image = Image.open(source_dir / source).convert("RGB").crop(box)
        if slide_width is None:
            image = shade_left(image)
        else:
            radius = round(FRAME_RADIUS_IN / slide_width * image.width)
            mask = Image.new("L", (image.width * 4, image.height * 4), 0)
            ImageDraw.Draw(mask).rounded_rectangle(
                (0, 0, mask.width - 1, mask.height - 1), radius * 4, fill=255)
            mask = mask.resize(image.size, Image.LANCZOS)
            image = Image.composite(
                image, Image.new("RGB", image.size, BACKGROUND), mask)
        image.save(target_dir / f"{name}.jpg", quality=88, optimize=True)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
