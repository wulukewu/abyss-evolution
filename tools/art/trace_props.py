#!/usr/bin/env python3
"""Trace AI-generated scenery props (coral, kelp, vents, rocks) into the game's prop art file.

Usage:
    python3 tools/art/trace_props.py SOURCE_DIR assets/art/props.bin [PREVIEW.png]

SOURCE_DIR holds <prop>.png images (side view, plain white background). Reuses the
creature pipeline in trace.py (background removal, vtracer, earcut, outline).
Props are large on screen, so only one (full) level is stored.

Format (little-endian): "ABPR", u32 version=1, u32 count, then per prop:
u32 prop index (order of PROPS below, matching enum Prop in src/prop_art.hpp),
f32 aspect (height / width), and one level exactly as trace.py's pack_level
(u32 polygons, u32 vertices, u32 indices, polygon table, f32 x/y normalized by
width with y relative to the vertical centre, u16 indices per polygon).
"""
import struct
import sys
from pathlib import Path

import importlib.util

# Load the sibling trace.py by path (the name would otherwise collide with the stdlib module).
_spec = importlib.util.spec_from_file_location("creature_trace", Path(__file__).resolve().parent / "trace.py")
creature = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(creature)

PROPS = ["coral_a", "coral_b", "kelp", "vent", "pillar_a", "pillar_b", "pillar_c", "seabed", "far_ridge"]
# v3 retrace: props are drawn large, so they use the creature defaults (trace.FULL_DEFAULTS: fine curve
# flattening, 1.5 simplify) at their own widths, with coarser speckle where the art is busy. Budget about
# 4000 triangles each.
TRACE_WIDTH = {"coral_a": 800, "coral_b": 800, "kelp": 600, "vent": 700, "pillar_a": 700, "pillar_b": 900,
               "pillar_c": 700, "seabed": 1100, "far_ridge": 1000}
_COARSE = {"speckle": 16, "simplify": 2.0, "flatten": 0.6}
# Coral and kelp are posterized first (pre_tones): it removes the dither noise of the AI source along
# their edges and merges slivers, which cuts triangles by more than half without losing the flat tones.
OVERRIDES = {
    "coral_a": {**_COARSE, "pre_tones": 9, "pre_blur": 2.0},
    "coral_b": {**_COARSE, "pre_tones": 9, "pre_blur": 2.0},
    "kelp": {**_COARSE, "pre_tones": 8, "pre_blur": 2.0},
    "vent": {"speckle": 16, "layer_difference": 32, "simplify": 2.0, "flatten": 0.6},
    "pillar_a": {"speckle": 12, "layer_difference": 32, "simplify": 2.0, "flatten": 0.6},
    "pillar_c": {"speckle": 14, "layer_difference": 32, "simplify": 2.0, "flatten": 0.6},
}


def cut_out_holes(path):
    """Like trace.cut_out, but white gaps enclosed by branches (coral, kelp) are background too."""
    import numpy as np
    from PIL import Image
    from scipy import ndimage

    image = creature.cut_out(path)
    rgba = np.asarray(image).copy()
    white = (rgba[:, :, :3].min(axis=2) > 225) & (rgba[:, :, 3] > 0)
    labels, count = ndimage.label(white)
    if count:
        sizes = ndimage.sum(white, labels, range(1, count + 1))
        holes = np.isin(labels, [i + 1 for i, size in enumerate(sizes) if size > 40])
        holes = ndimage.binary_dilation(holes, iterations=2)
        rgba[holes, 3] = 0
    return Image.fromarray(rgba, "RGBA")


def main():
    source, output = Path(sys.argv[1]), Path(sys.argv[2])
    preview = Path(sys.argv[3]) if len(sys.argv) > 3 else None
    blobs, tiles = [], []
    for index, name in enumerate(PROPS):
        path = source / f"{name}.png"
        if not path.exists():
            continue
        image, shapes = creature.trace(cut_out_holes(path), TRACE_WIDTH[name], lights=False,
                                       params={**creature.FULL_DEFAULTS, **OVERRIDES.get(name, {})})
        w, h = image.width, image.height
        blobs.append(struct.pack("<If", index, h / w) + creature.pack_level(shapes, w, h))
        triangles = sum(len(t) for _, _, _, t in shapes) // 3
        print(f"{name:10s} {len(shapes):4d} shapes {triangles:5d} triangles aspect {h / w:.2f}")
        if preview:
            tiles.append(creature.render([s for s in shapes if s[1] != 2], w, h, 300))
    output.write_bytes(b"ABPR" + struct.pack("<II", 1, len(blobs)) + b"".join(blobs))
    print(f"wrote {output} ({output.stat().st_size // 1024} KB)")
    if preview and tiles:
        from PIL import Image
        cell = 320
        sheet = Image.new("RGB", (cell * 5, cell * 2), (12, 22, 34))
        for i, tile in enumerate(tiles):
            tile.thumbnail((cell - 10, cell - 10))
            sheet.paste(tile, ((i % 5) * cell + 5, (i // 5) * cell + 5))
        sheet.save(preview)


if __name__ == "__main__":
    main()
