#!/usr/bin/env python3
"""Trace AI-generated creature sprites into the game's vector art file.

Usage:
    python3 tools/art/trace.py SOURCE_DIR assets/art/creatures.bin [PREVIEW.png]

SOURCE_DIR holds <species>.png images (side view, facing right, plain white
background). For each one this script removes the background, cleans the
anti-aliased rim, traces flat-colour shapes with vtracer (MIT), flattens the
curves, triangulates with earcut (ISC) and marks bright saturated shapes
(glowing spots, eyes, lures) as emissive. Output format is documented in
src/creature_art.hpp (version 2: a full and a lite level per species).

Binary layout (little endian), version 2:
    "ABSP", u32 version = 2, u32 species_count, then per species
    u32 species_index, f32 aspect (height / width), u8 has_eye, f32 eye_x, f32 eye_y,
    then two levels in this order: full (0), lite (1). Each level is
        u32 polygons, u32 vertices, u32 indices,
        polygons x { u8 r, g, b, flags (1 emissive, 2 outline), u32 vertex_count, u32 index_count },
        vertices x { f32 x, f32 y } (x 0..1 tail to nose, y centred, same scale),
        indices x u16 (local to each polygon's vertex range).
    The eye position is shared by both levels. The lite level is a bold silhouette
    of a few flat tones meant for creatures that cover few screen pixels.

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
# The lite level takes its light organs, pupil and teeth from a coarse trace of the species, exactly as before
# the v3 retrace (which only raised the detail of the full level): old widths, speckle 3, no adaptive flattening.
LITE_SOURCE_WIDTH = {"player": 280, "shoal": 260, "shrimp": 300, "lanternfish": 300, "puffer": 340,
                     "jellyfish": 260, "squid": 420, "shallow_hunter": 420, "barracuda": 460,
                     "octopus": 420, "angler": 520, "gulper": 520, "leviathan": 640}
LITE_SOURCE_DEFAULTS = {"warm_glow": False, "speckle": 3, "color_precision": 6, "layer_difference": 24, "max_colors": 10,
                        "simplify": 2.0}
LITE_SOURCE_OVERRIDES = {"jellyfish": {"width": 300, "speckle": 5, "pre_tones": 12, "pre_blur": 1.0},
                         "angler": {"warm_glow": True}}

# Defaults for the two levels; creatures.json "trace" / "lite" entries override them per species.
# Full level (v3 retrace): the cut-out (about 700 px wide in the 800 px sources) is upsampled to `width`
# before tracing so vtracer fits smooth splines; `flatten` is the largest distance in trace pixels between a
# curve and its straight pieces (curve_steps), about 0.45 px at 960 px wide, i.e. sub-pixel for a sprite drawn
# 900 px long. `speckle` is vtracer's minimum patch size in trace pixels (area scales with width squared).
FULL_DEFAULTS = {"width": 960, "warm_glow": False, "speckle": 8, "color_precision": 6, "layer_difference": 28,
                 "max_colors": 10, "simplify": 1.5, "flatten": 0.45}
LITE_DEFAULTS = {"width": 200, "tones": 5, "blur": 1.6, "speckle": 6, "simplify": 3.0, "teeth": False}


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


def curve_steps(segment, error):
    """Number of line pieces so a bezier segment deviates at most `error` pixels from its chord pieces.

    error None keeps the legacy fixed 3 pieces (used by the lite level). For a cubic the flattening
    bound is steps = sqrt(3/4 * dd / error) with dd the largest second difference of the control polygon.
    """
    if type(segment).__name__ == "Line":
        return 1
    if error is None:
        return 3
    controls = [segment.start] + [getattr(segment, n) for n in ("control", "control1", "control2") if hasattr(segment, n)] + [segment.end]
    pts = np.array([[p.x, p.y] for p in controls if p is not None], dtype=float)
    if len(pts) < 3:
        return 3
    dd = np.abs(pts[:-2] - 2 * pts[1:-1] + pts[2:]).max() * (len(pts) - 1) / 3 if len(pts) == 4 else np.abs(pts[0] - 2 * pts[1] + pts[2]).max()
    return int(min(64, max(1, np.ceil(np.sqrt(.75 * dd / error)))))


def rings_of(svg_text, error=None):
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
                steps = curve_steps(segment, error)
                current += [(segment.point(k / steps).x, segment.point(k / steps).y) for k in range(1, steps + 1)]
        if len(current) > 2:
            rings.append(current)
        yield (element.fill.red, element.fill.green, element.fill.blue), rings


def triangulate(ring):
    points = np.array(ring, dtype=np.float64)
    if len(points) > 65535:
        return points, np.zeros(0, np.uint16)
    return points, earcut.triangulate_float64(points, np.array([len(points)], dtype=np.uint32)).astype(np.uint16)


def silhouette(image, error=None):
    """One clean outer outline (no overlapping layers) for flat rim and outline copies."""
    mask = np.asarray(image)[:, :, 3] > 127
    mono = Image.fromarray(np.where(mask, 0, 255).astype(np.uint8)).convert("RGB")
    cfg = vtracer.Config(mode="spline", filter_speckle=6)
    cfg.clustering = "bw"
    cfg.simplify = 2.0
    shapes = []
    for color, rings in rings_of(cfg.convert_pixels(mono.convert("RGBA").tobytes(), mono.width, mono.height), error):
        if sum(color) > 380:
            continue
        for ring in rings:
            points, triangles = triangulate(ring)
            if len(triangles) and area(points) > .002 * image.width * image.height:
                shapes.append(((40, 40, 40), 2, points, triangles))
    return shapes


def posterize(image, tones, sigma):
    """Reduce an RGBA cut-out to a few flat, smooth-edged tones (k-means + label blur)."""
    from scipy.cluster.vq import kmeans2
    rgb = np.asarray(image)[:, :, :3].astype(np.float64)
    alpha = np.asarray(image)[:, :, 3] > 127
    pixels = rgb[alpha]
    # Fixed seed and a fixed subsample keep the output reproducible.
    sample = pixels[:: max(1, len(pixels) // 20000)]
    centers, _ = kmeans2(sample, tones, minit="++", seed=7, iter=30)
    distance = ((rgb[:, :, None, :] - centers[None, None]) ** 2).sum(axis=3)
    labels = np.where(alpha, distance.argmin(axis=2), -1)
    votes = np.stack([ndimage.gaussian_filter((labels == k).astype(np.float64), sigma) for k in range(tones)])
    labels = np.where(alpha, votes.argmax(axis=0), -1)
    # Re-use the mean colour of each region as its tone so tones match the original art.
    out = np.zeros_like(rgb)
    for k in range(tones):
        if (labels == k).any():
            out[labels == k] = rgb[labels == k].mean(axis=0)
    return Image.fromarray(np.dstack([out, np.where(alpha, 255, 0)]).astype(np.uint8), "RGBA")


def trace(image, width, lights=True, level="full", params=None):
    """Trace one level. `params` overrides FULL_DEFAULTS / LITE_DEFAULTS (see creatures.json)."""
    image = image.resize((width, max(1, round(image.height * width / image.width))), Image.LANCZOS)
    if level == "lite":
        tones, blur = params["tones"], params["blur"]
        image = posterize(image, tones, blur)
        cfg = vtracer.Config(mode="spline", filter_speckle=params["speckle"], color_precision=8, layer_difference=8)
        cfg.max_colors = tones + 1
        cfg.simplify = params["simplify"]
    else:
        if params.get("pre_tones"):
            # Optional smoothing before tracing: fewer sliver shapes on thin, busy parts such as tentacles.
            image = posterize(image, params["pre_tones"], params.get("pre_blur", 1.0))
        cfg = vtracer.Config(mode="spline", filter_speckle=params["speckle"], color_precision=params["color_precision"],
                             layer_difference=params["layer_difference"])
        cfg.max_colors = params["max_colors"]
        cfg.simplify = params["simplify"]
    for name in ("path_precision", "corner_threshold", "length_threshold", "splice_threshold"):
        if level == "full" and name in params:
            setattr(cfg, name, params[name])
    flatten = params.get("flatten") if level == "full" else None
    svg_text = cfg.convert_pixels(image.tobytes(), image.width, image.height)
    shapes = []
    for color, rings in rings_of(svg_text, flatten):
        h, s, v = colorsys.rgb_to_hsv(*(c / 255 for c in color))
        # Light organs: vivid cyan spots, deep red eyes, hot pink tips (not salmon or mint bodies).
        glowing_hue = v > .7 and ((.45 < h < .56 and s > .6) or ((h < .03 or h > .97) and s > .72)
                                  or (.86 < h < .96 and s > .45))
        # Warm yellow-orange glow (anglerfish lure bulb); off by default because ochre bodies share the hue.
        glowing_hue = glowing_hue or (params.get("warm_glow", False) and v > .85 and .07 < h < .17 and s > .45)
        for ring in rings:
            points, triangles = triangulate(ring)
            if not len(triangles):
                continue
            # Light organs are small: large shapes in a bright hue are body colour, not lights.
            emissive = lights and glowing_hue and area(points) < .012 * image.width * image.height
            if not emissive and area(points) < params.get("min_area", 0) * image.width * image.height:
                continue
            shapes.append((color, 1 if emissive else 0, points, triangles))
    shapes += silhouette(image, flatten)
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


def rescaled(shapes, factor):
    return [(color, flag, points * factor, triangles) for color, flag, points, triangles in shapes]


def lum(color):
    return (0.299 * color[0] + 0.587 * color[1] + 0.114 * color[2]) / 255


def bold_eye(full, lite_image, w, h, lw):
    """A dark pupil that contrasts with the lite body tone, enlarged so it survives at small size.

    Returns [] when the species has no such eye (glowing or ringed eyes are kept elsewhere).
    """
    best = None
    for color, flag, points, _ in full:
        centre = points.mean(axis=0)
        size = area(points) / (w * h)
        extent = points.max(axis=0) - points.min(axis=0)
        if flag != 0 or lum(color) > .35 or not (.0004 < size < .006) or extent.max() > 1.5 * extent.min():
            continue
        if not (.6 * w < centre[0] < .95 * w and .15 * h < centre[1] < .7 * h):
            continue
        # Body tone of the posterized lite image under the candidate's centre.
        cx, cy = (centre * lw / w).astype(int)
        under = lite_image.getpixel((int(cx), int(cy)))[:3] if lite_image.getpixel((int(cx), int(cy)))[3] else None
        if under is None or lum(under) - lum(color) < .15:
            continue
        if best is None or lum(color) < best[0]:
            best = (lum(color), color, (points - centre) * 1.7 + centre)
    if best is None:
        return []
    points = best[2] * lw / w
    return [(best[1], 0, points, earcut.triangulate_float64(points, np.array([len(points)], dtype=np.uint32)).astype(np.uint16))]


def sat_of(color):
    return colorsys.rgb_to_hsv(*(c / 255 for c in color))[1]


def tooth_shapes(full, lite_image, w, h, lw):
    """Pale, small shapes in the mouth zone that contrast with the lite body tone beneath them.

    Teeth are thin and light: posterizing blurs them into the body tone or into the lure colour. They are
    taken from the detailed trace and drawn on top of the lite silhouette, slightly enlarged.
    """
    picked = []
    for color, flag, points, _ in full:
        size = area(points) / (w * h)
        if flag != 0 or lum(color) < .72 or sat_of(color) > .5 or not (.00004 < size < .006):
            continue
        centre = points.mean(axis=0)
        if not (.55 * w < centre[0] < w and .25 * h < centre[1] < .95 * h):
            continue
        cx, cy = (centre * lw / w).astype(int)
        pixel = lite_image.getpixel((int(min(cx, lite_image.width - 1)), int(min(cy, lite_image.height - 1))))
        if not pixel[3] or lum(pixel[:3]) > lum(color) - .3:
            continue
        points = (points - centre) * 1.25 + centre
        points = points * lw / w
        picked.append((color, 0, points, earcut.triangulate_float64(points, np.array([len(points)], dtype=np.uint32)).astype(np.uint16)))
    return picked


def pack_level(shapes, w, h):
    vertices = sum(len(p) for _, _, p, _ in shapes)
    indices = sum(len(t) for _, _, _, t in shapes)
    blob = struct.pack("<III", len(shapes), vertices, indices)
    for color, flag, points, triangles in shapes:
        blob += struct.pack("<4BII", *color, flag, len(points), len(triangles))
    for _, _, points, _ in shapes:
        normalized = np.column_stack([points[:, 0] / w, (points[:, 1] - h / 2) / w]).astype("<f4")
        blob += normalized.tobytes()
    for _, _, _, triangles in shapes:
        blob += triangles.astype("<u2").tobytes()
    return blob


def render(shapes, w, h, length, supersample=1):
    """Rasterise shapes (no outline) at `length` pixels long on the preview background."""
    k = length / w
    tile = Image.new("RGB", (length, max(1, round(h * k))), (12, 22, 34))
    draw = ImageDraw.Draw(tile)
    for color, flag, points, triangles in shapes:
        if flag == 2:
            continue
        for i in range(0, len(triangles), 3):
            draw.polygon([tuple(points[triangles[i + m]] * k) for m in range(3)], fill=tuple(color))
    return tile


def main():
    source, output = Path(sys.argv[1]), Path(sys.argv[2])
    config = json.loads((Path(__file__).parent / "creatures.json").read_text())
    tweaks = config.get("adjust", {})
    preview_path = Path(sys.argv[3]) if len(sys.argv) > 3 else None
    blobs, rows = [], []
    for index, species in enumerate(SPECIES):
        path = source / f"{species}.png"
        if not path.exists():
            continue
        cut = cut_out(path)
        lights = species != "player"  # The player's light comes from the light layer, not traced organs.
        full_params = {**FULL_DEFAULTS, **config.get("trace", {}).get(species, {})}
        lite_params = {**LITE_DEFAULTS, **config.get("lite", {}).get(species, {})}
        image, full = trace(cut, full_params["width"], lights, "full", full_params)
        full = adjusted(full, tweaks.get(species))
        w, h = image.width, image.height
        eye = eye_of(full, w, h)
        source_params = {**LITE_SOURCE_DEFAULTS, **LITE_SOURCE_OVERRIDES.get(species, {})}
        coarse_image, coarse = trace(cut, source_params.get("width", LITE_SOURCE_WIDTH[species]), lights, "full", source_params)
        coarse = adjusted(coarse, tweaks.get(species))
        cw, ch = coarse_image.width, coarse_image.height
        lite_image, lite = trace(cut, lite_params["width"], lights, "lite", lite_params)
        lite = adjusted(lite, tweaks.get(species))
        lw, lh = lite_image.width, lite_image.height
        # Light organs and glowing eyes come from the detailed trace so they stay crisp.
        teeth = tooth_shapes(coarse, lite_image, cw, ch, lw) if lite_params["teeth"] else []
        lite = ([s for s in lite if s[1] == 0] + bold_eye(coarse, lite_image, cw, ch, lw) + teeth
                + rescaled([s for s in coarse if s[1] == 1], lw / cw) + [s for s in lite if s[1] == 2])
        blob = struct.pack("<IfBff", index, h / w, 1 if eye else 0, *(eye or (0, 0)))
        blob += pack_level(full, w, h) + pack_level(lite, lw, lh)
        blobs.append(blob)
        for name, shapes in (("full", full), ("lite", lite)):
            print(f"{species:15s} {name} {len(shapes):4d} shapes {sum(len(t) for _, _, _, t in shapes) // 3:5d} triangles "
                  f"{sum(f == 1 for _, f, _, _ in shapes):3d} emissive "
                  f"{sum(f == 2 for _, f, _, _ in shapes)} outline eye={'yes' if eye else 'no'}")
        if preview_path:
            rows.append((species, [(full, w, h), (lite, lw, lh)]))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(b"ABSP" + struct.pack("<II", 2, len(blobs)) + b"".join(blobs))
    print(f"wrote {output} ({output.stat().st_size // 1024} KB)")
    if preview_path and rows:
        write_preview(preview_path, rows)


def write_preview(path, rows):
    """Per species: full | lite at about 200 px high, then 80 px and 30 px wide versions enlarged (nearest).

    The small tiles are full on the left and lite on the right so the level-of-detail switch is visible.
    """
    big, gap = 360, 6
    heights = []
    for _, levels in rows:
        _, w, h = levels[0]
        heights.append(max(200, round(80 * h / w) * 2) + 20)
    width = big * 2 + gap * 3 + (80 * 2 * 2 + 30 * 3 * 2 + 3 * gap)
    sheet = Image.new("RGB", (width, sum(heights)), (12, 22, 34))
    draw = ImageDraw.Draw(sheet)
    y = 0
    for (species, levels), height in zip(rows, heights):
        draw.text((4, y + 2), f"{species}: full | lite | 80 px x2 (full, lite) | 30 px x3 (full, lite)", fill=(200, 200, 200))
        x = gap
        for shapes, w, h in levels:
            length = min(big, round(190 * w / h))
            sheet.paste(render(shapes, w, h, length), (x, y + 16))
            x += big + gap
        for length, zoom in ((80, 2), (30, 3)):
            for shapes, w, h in levels:
                tile = render(shapes, w, h, length)
                tile = tile.resize((tile.width * zoom, tile.height * zoom), Image.NEAREST)
                sheet.paste(tile, (x, y + 16))
                x += length * zoom + gap
        y += height
    sheet.save(path)


if __name__ == "__main__":
    main()
