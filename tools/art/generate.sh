#!/usr/bin/env bash
# Generate creature concept sprites with the Antigravity CLI (agy, owner's Google login).
# Usage: tools/art/generate.sh OUTPUT_DIR REFERENCE.png SPECIES...
# Each species runs in its own empty sandboxed directory; only the PNG is copied back.
# Output is AI-generated source art: it is traced by tools/art/trace.py and recorded in docs/REFERENCES.md.
set -euo pipefail

out=$1
reference=$2
shift 2
mkdir -p "$out"
spec="$(dirname "$0")/creatures.json"

for species in "$@"; do
    work=$(mktemp -d)
    cp "$reference" "$work/reference.png"
    prompt=$(python3 -c '
import json, sys
data = json.load(open(sys.argv[1]))
print("Use your image generation tool to create exactly one image and save it in the current directory as sprite.png. "
      "Use ./reference.png only as the style reference. " + data["style"] + " Subject: " + data["species"][sys.argv[2]] +
      ". Do not do anything else. Reply with the saved file path only.")' "$spec" "$species")
    (cd "$work" && timeout 400 agy --sandbox --dangerously-skip-permissions --print-timeout 380s -p "$prompt" > agy.log 2>&1) || true
    if [[ -f "$work/sprite.png" ]]; then
        cp "$work/sprite.png" "$out/$species.png"
        echo "$species ok"
    else
        echo "$species FAILED (see $work/agy.log)" >&2
    fi
done
