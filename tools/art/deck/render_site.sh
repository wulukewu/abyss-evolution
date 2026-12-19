#!/bin/sh
# Render the documentation site's illustrations (docs/site/img) from the game's textures.
# Usage: tools/art/deck/render_site.sh   (run from anywhere; needs python3 with Pillow and NumPy)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../.." && pwd)
tex="$repo/assets/art/textures"
img="$repo/docs/site/img"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

cd "$here"
python3 compose.py "$tex" "$tmp/cover.jpg"
python3 compose_zones.py "$tex" "$tmp"
python3 compose_midnight.py "$tex" "$tmp/midnight.jpg" site

python3 - "$tmp" "$img" <<'PY'
import sys
from PIL import Image

tmp, img = sys.argv[1], sys.argv[2]
save = dict(quality=86, optimize=True, progressive=True)
Image.open(f"{tmp}/cover.jpg").save(f"{img}/hero.jpg", **save)
# The deck tiles are 368x262; the site cards are 16:10, so trim 80 px above and 48 px below.
for zone in ("sunlight", "twilight"):
    Image.open(f"{tmp}/zone-{zone}-art.jpg").crop((0, 80, 1472, 1000)).save(f"{img}/shot-{zone}.jpg", **save)
Image.open(f"{tmp}/midnight.jpg").save(f"{img}/shot-midnight.jpg", **save)
PY
echo "wrote hero.jpg and shot-{sunlight,twilight,midnight}.jpg in $img"
