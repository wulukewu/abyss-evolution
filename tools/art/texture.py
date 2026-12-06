#!/usr/bin/env python3
"""Cut the AI-generated source images into the game's texture files.

Usage:
    python3 tools/art/texture.py CREATURE_SOURCE_DIR PROP_SOURCE_DIR OUTPUT_DIR

For every creature (tools/art/trace.py SPECIES) and prop (tools/art/trace_props.py PROPS) this writes
OUTPUT_DIR/<name>.png: an RGBA image of the cut-out cropped to exactly the same bounding box as the vector
trace, so a normalized sprite coordinate (x, y) of creatures.bin / props.bin maps to the texel
    u = x,   v = y / aspect + 0.5      (creatures: y centred on the sprite, in sprite widths)
    u = x,   v = (y + aspect / 2) / aspect   (props: identical, written in the other form)
with aspect = height / width of the texture. The background is removed by the very same flood fill as the
trace (trace.cut_out), the rim colours are pulled in from the inside so no white fringe survives, and the
hard matte is feathered with a small Gaussian so silhouettes anti-alias when the texture is magnified.
Colours outside the matte are the nearest inside colours, so bilinear filtering with straight alpha has no
dark or white halo. The long side is capped (MAX_SIDE, per-name overrides below) and the image is
downscaled with Lanczos. The white-RGB "mask" copy used for tinting is derived at load time by the game.

Requires: pip install pillow numpy scipy (plus trace.py's own requirements, which are imported).
"""
import importlib.util
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image
from scipy import ndimage


def _load(name, filename):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).resolve().parent / filename)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


creature = _load("creature_trace", "trace.py")
props = _load("prop_trace", "trace_props.py")

MAX_SIDE = 1024
# Long side in pixels where 1024 would be wasted: creatures that are never drawn large on screen.
SIDE = {"player": 640, "shoal": 512, "lanternfish": 640, "shrimp": 640, "puffer": 768, "shallow_hunter": 768}
FEATHER_SIGMA = 0.8  # Gaussian sigma of the matte at source resolution (about 1254 px)


def soft_cut(rgba):
    """Soften the hard matte of a trace cut-out; returns a float RGBA array in 0..255."""
    a = np.asarray(rgba).astype(np.float64)
    alpha = ndimage.gaussian_filter(a[:, :, 3] / 255.0, FEATHER_SIGMA, mode="nearest")
    # Never let the feather bleed outside the hard mask by more than a pixel or so, and keep full inside.
    hard = a[:, :, 3] > 127
    alpha = np.where(hard, np.maximum(alpha, 0.0), alpha * 0.9)
    a[:, :, 3] = np.clip(alpha, 0, 1) * 255
    return a


def adjust_colors(rgba, tweak):
    """Apply creatures.json "adjust" (saturation / value multipliers) to the cut-out, sparing light organs.

    The vector trace applies the same multipliers to every non-emissive shape, so the textured look keeps the
    reviewed palette. Glowing pixels use trace.py's emissive hue test and are blended out with a small blur.
    """
    rgb = Image.fromarray(np.asarray(rgba)[:, :, :3], "RGB").convert("HSV")
    h, s, v = (np.asarray(rgb).astype(np.float64)[:, :, i] / 255 for i in range(3))
    hue = h
    glow = (v > .7) & (((hue > .45) & (hue < .56) & (s > .6)) | (((hue < .03) | (hue > .97)) & (s > .72))
                       | ((hue > .86) & (hue < .96) & (s > .45)))
    keep = ndimage.gaussian_filter(glow.astype(np.float64), 1.2)
    s2 = np.clip(s * (1 - (1 - tweak.get("saturation", 1)) * (1 - keep)), 0, 1)
    v2 = np.clip(v * (1 - (1 - tweak.get("value", 1)) * (1 - keep)), 0, 1)
    out = np.dstack([h, s2, v2]) * 255
    adjusted = Image.fromarray(out.round().astype(np.uint8), "HSV").convert("RGB")
    result = np.asarray(rgba).copy()
    result[:, :, :3] = np.asarray(adjusted)
    return Image.fromarray(result, "RGBA")


def to_texture(rgba, side):
    a = soft_cut(rgba)
    h, w = a.shape[:2]
    scale = min(1.0, side / max(w, h))
    nw, nh = max(1, round(w * scale)), max(1, round(h * scale))
    rgb = Image.fromarray(a[:, :, :3].astype(np.uint8), "RGB")
    alpha = Image.fromarray(a[:, :, 3].astype(np.uint8), "L")
    if (nw, nh) != (w, h):
        rgb = rgb.resize((nw, nh), Image.LANCZOS)
        alpha = alpha.resize((nw, nh), Image.BICUBIC)
    out = rgb.convert("RGBA")
    out.putalpha(alpha)
    return out


def main():
    creatures_dir, props_dir, output = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    output.mkdir(parents=True, exist_ok=True)
    tweaks = json.loads((Path(__file__).resolve().parent / "creatures.json").read_text()).get("adjust", {})
    total = 0
    jobs = [(name, creatures_dir / f"{name}.png", creature.cut_out) for name in creature.SPECIES]
    jobs += [(name, props_dir / f"{name}.png", props.cut_out_holes) for name in props.PROPS]
    for name, path, cutter in jobs:
        if not path.exists():
            continue
        cut = cutter(path)
        if name in tweaks:
            cut = adjust_colors(cut, tweaks[name])
        texture = to_texture(cut, SIDE.get(name, MAX_SIDE))
        target = output / f"{name}.png"
        texture.save(target, optimize=True)
        total += target.stat().st_size
        print(f"{name:15s} cut-out {cut.width}x{cut.height} -> texture {texture.width}x{texture.height} "
              f"aspect {texture.height / texture.width:.4f}  {target.stat().st_size // 1024} KB")
    print(f"total {total / 1048576:.2f} MB in {output}")


if __name__ == "__main__":
    main()
