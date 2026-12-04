#!/usr/bin/env python3
"""Trace AI-generated creature sprites into the game's vector art file.

Usage:
    python3 tools/art/trace.py SOURCE_DIR assets/art/creatures.bin [PREVIEW.png]

SOURCE_DIR holds <species>.png images (side view, facing right, plain white
background). For each one this script removes the background, cleans the
anti-aliased rim, traces flat-colour shapes with vtracer (MIT), flattens the
curves, triangulates with earcut (ISC) and marks bright saturated shapes
(glowing spots, eyes, lures) as emissive. Output format is documented in
src/creature_art.hpp / creature_art.cpp (version 1).

Requires: pip install pillow numpy scipy vtracer mapbox-earcut svgelements
"""
import colorsys
import io
import json
import struct
import sys
from collections import deque
from pathlib import Path

import mapbox_earcut as earcut
import numpy as np
import vtracer
from PIL import Image, ImageDraw
from scipy import ndimage
from svgelements import SVG, Close, Move, Path as SvgPath

SPECIES = ["player", "shoal", "shrimp", "puffer", "shallow_hunter", "lanternfish", "jellyfish",
           "squid", "barracuda", "angler", "gulper", "octopus", "leviathan"]
# Trace resolution per species: small, numerous fish get fewer triangles.
TRACE_WIDTH = {"player": 280, "shoal": 260, "shrimp": 300, "lanternfish": 300, "puffer": 340,
               "jellyfish": 380, "squid": 420, "shallow_hunter": 420, "barracuda": 460,
               "octopus": 420, "angler": 520, "gulper": 520, "leviathan": 640}


def cut_out(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(int)
    h, w, _ = a.shape
    white = a.min(axis=2) > 228
    bg = np.zeros((h, w), bool)
    queue = deque()
    for x in range(w):
        for y in (0, h - 1):
            if white[y, x]:
                bg[y, x] = True
                queue.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if white[y, x] and not bg[y, x]:
                bg[y, x] = True
                queue.append((y, x))
    while queue:
        y, x = queue.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = y + dy, x + dx
            if 0 <= ny < h and 0 <= nx < w and white[ny, nx] and not bg[ny, nx]:
                bg[ny, nx] = True
                queue.append((ny, nx))
    # Pull rim colours from inside the shape so white fringes do not become shapes.
    inside = ndimage.binary_erosion(~bg, iterations=3)
    _, (iy, ix) = ndimage.distance_transform_edt(~inside, return_indices=True)
    a = a[iy, ix]
    keep = ndimage.binary_erosion(~bg, iterations=1)
    keep = ndimage.binary_opening(keep, iterations=1)
    ys, xs = np.where(keep)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    rgba = np.dstack([a, np.where(keep, 255, 0)]).astype(np.uint8)[y0:y1, x0:x1]
    return Image.fromarray(rgba, "RGBA")


def area(points):
    x, y = points[:, 0], points[:, 1]
    return abs(np.dot(x, np.roll(y, -1)) - np.dot(y, np.roll(x, -1))) / 2


def rings_of(svg_text):
    for element in SVG.parse(io.StringIO(svg_text), reify=True).elements():
        if not isinstance(element, SvgPath) or element.fill is None or element.fill.value is None:
            continue
        rings, current = [], []
        for segment in element:
            if isinstance(segment, Move):
                if len(current) > 2:
                    rings.append(current)
                current = [(segment.end.x, segment.end.y)]
            elif isinstance(segment, Close):
                if len(current) > 2:
                    rings.append(current)
                current = []
            elif segment.end is not None:
                steps = 1 if type(segment).__name__ == "Line" else 3
                current += [(segment.point(k / steps).x, segment.point(k / steps).y) for k in range(1, steps + 1)]
        if len(current) > 2:
            rings.append(current)
        yield (element.fill.red, element.fill.green, element.fill.blue), rings


def triangulate(ring):
    points = np.array(ring, dtype=np.float64)
    if len(points) > 65535:
        return points, np.zeros(0, np.uint16)
    return points, earcut.triangulate_float64(points, np.array([len(points)], dtype=np.uint32)).astype(np.uint16)


def silhouette(image):
    """One clean outer outline (no overlapping layers) for flat rim and outline copies."""
    mask = np.asarray(image)[:, :, 3] > 127
    mono = Image.fromarray(np.where(mask, 0, 255).astype(np.uint8)).convert("RGB")
    cfg = vtracer.Config(mode="spline", filter_speckle=6)
    cfg.clustering = "bw"
    cfg.simplify = 2.0
    shapes = []
    for color, rings in rings_of(cfg.convert_pixels(mono.convert("RGBA").tobytes(), mono.width, mono.height)):
        if sum(color) > 380:
            continue
        for ring in rings:
            points, triangles = triangulate(ring)
            if len(triangles) and area(points) > .002 * image.width * image.height:
                shapes.append(((40, 40, 40), 2, points, triangles))
    return shapes


def trace(image, width, lights=True):
    image = image.resize((width, max(1, round(image.height * width / image.width))), Image.LANCZOS)
    cfg = vtracer.Config(mode="spline", filter_speckle=3, color_precision=6, layer_difference=24)
    cfg.max_colors = 10
    cfg.simplify = 2.0
    svg_text = cfg.convert_pixels(image.tobytes(), image.width, image.height)
    shapes = []
    for color, rings in rings_of(svg_text):
        h, s, v = colorsys.rgb_to_hsv(*(c / 255 for c in color))
        # Light organs: vivid cyan spots, deep red eyes, hot pink tips (not salmon or mint bodies).
        glowing_hue = v > .7 and ((.45 < h < .56 and s > .6) or ((h < .03 or h > .97) and s > .72)
                                  or (.86 < h < .96 and s > .45))
        for ring in rings:
            points, triangles = triangulate(ring)
            if not len(triangles):
                continue
            # Light organs are small: large shapes in a bright hue are body colour, not lights.
            emissive = lights and glowing_hue and area(points) < .012 * image.width * image.height
            shapes.append((color, 1 if emissive else 0, points, triangles))
    shapes += silhouette(image)
    return image, shapes


def eye_of(shapes, width, height):
    best = None
    for color, emissive, points, _ in shapes:
        h, s, v = colorsys.rgb_to_hsv(*(c / 255 for c in color))
        if emissive == 1 and (h < .06 or h > .94):
            size = area(points)
            if best is None or size > best[0]:
                best = (size, points.mean(axis=0))
    if best is None:
        return None
    return best[1][0] / width, (best[1][1] - height / 2) / width


def adjusted(shapes, tweak):
    if not tweak:
        return shapes
    result = []
    for color, flag, points, triangles in shapes:
        if flag == 0:
            h, s, v = colorsys.rgb_to_hsv(*(c / 255 for c in color))
            r, g, b = colorsys.hsv_to_rgb(h, min(1, s * tweak.get("saturation", 1)), min(1, v * tweak.get("value", 1)))
            color = (round(r * 255), round(g * 255), round(b * 255))
        result.append((color, flag, points, triangles))
    return result


def main():
    source, output = Path(sys.argv[1]), Path(sys.argv[2])
    tweaks = json.loads((Path(__file__).parent / "creatures.json").read_text()).get("adjust", {})
    preview_path = Path(sys.argv[3]) if len(sys.argv) > 3 else None
    blobs, previews = [], []
    for index, species in enumerate(SPECIES):
        path = source / f"{species}.png"
        if not path.exists():
            continue
        # The player's light comes from the light layer, not traced organs.
        image, shapes = trace(cut_out(path), TRACE_WIDTH[species], lights=species != "player")
        shapes = adjusted(shapes, tweaks.get(species))
        w, h = image.width, image.height
        eye = eye_of(shapes, w, h)
        vertices = sum(len(p) for _, _, p, _ in shapes)
        indices = sum(len(t) for _, _, _, t in shapes)
        blob = struct.pack("<IfBffIII", index, h / w, 1 if eye else 0, *(eye or (0, 0)), len(shapes), vertices, indices)
        for color, emissive, points, triangles in shapes:
            blob += struct.pack("<4BII", *color, emissive, len(points), len(triangles))
        for _, _, points, _ in shapes:
            normalized = np.column_stack([points[:, 0] / w, (points[:, 1] - h / 2) / w]).astype("<f4")
            blob += normalized.tobytes()
        for _, _, _, triangles in shapes:
            blob += triangles.astype("<u2").tobytes()
        blobs.append(blob)
        print(f"{species:15s} {len(shapes):4d} shapes {indices // 3:5d} triangles "
              f"{sum(e == 1 for _, e, _, _ in shapes):3d} emissive "
              f"{sum(e == 2 for _, e, _, _ in shapes)} outline eye={'yes' if eye else 'no'}")
        if preview_path:
            tile = Image.new("RGB", (w, h), (12, 22, 34))
            draw = ImageDraw.Draw(tile)
            for color, flag, points, triangles in shapes:
                if flag == 2:
                    continue
                for i in range(0, len(triangles), 3):
                    draw.polygon([tuple(points[triangles[i + k]]) for k in range(3)], fill=tuple(color))
            previews.append(tile)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(b"ABSP" + struct.pack("<II", 1, len(blobs)) + b"".join(blobs))
    print(f"wrote {output} ({output.stat().st_size // 1024} KB)")
    if preview_path and previews:
        cell = 320
        sheet = Image.new("RGB", (cell * 4, cell * ((len(previews) + 3) // 4)), (12, 22, 34))
        for i, tile in enumerate(previews):
            tile.thumbnail((cell - 10, cell - 10))
            sheet.paste(tile, ((i % 4) * cell + 5, (i // 4) * cell + 5))
        sheet.save(preview_path)


if __name__ == "__main__":
    main()
