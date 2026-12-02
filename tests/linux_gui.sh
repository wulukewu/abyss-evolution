#!/usr/bin/env bash
# Drive the normal game through X11 in an isolated Xvfb display.
set -euo pipefail

game=$1
output=$2
mode=$3
shift 3
[[ $mode == normal ]]
mkdir -p "$output"
trace="$output/normal.log"
"$game" --trace "$@" > "$trace" 2>&1 &
app_pid=$!
trap 'kill "$app_pid" 2>/dev/null || true' EXIT
window=$(timeout 10 xdotool search --sync --onlyvisible --name '^Abyss: Evolution$')
xdotool windowfocus --sync "$window"

await() {
    for ((attempt = 0; attempt < 160; ++attempt)); do
        if grep -qE "$1" "$trace"; then return; fi
        sleep 0.05
    done
    cat "$trace" >&2
    echo "Missing trace: $1" >&2
    exit 1
}

await '^state=title tick=0 '
xdotool mousemove --window "$window" 210 372 mousedown 1
sleep 0.2
xdotool mouseup 1
await '^state=start tick=0 '
xdotool mousemove --window "$window" 760 300
await '^meal tick=[1-9][0-9]* .* prey=0 '
await '^state=playing tick=60 '
xdotool keydown Escape
sleep 0.15
xdotool keyup Escape
await '^state=paused tick=[1-9][0-9]* '
if command -v xwd >/dev/null; then
    xwd -silent -id "$window" -out "$output/normal-paused.xwd"
fi
sleep 0.5
xdotool keydown q
wait "$app_pid"
trap - EXIT

awk '
    /^state=start / { split($6, position, "="); start_x = position[2] }
    /^state=playing / { split($6, position, "="); if (position[2] > start_x + 25) moved = 1 }
    /^state=paused / { paused = $2 }
    /^state=exit / { exiting = $2 }
    END { exit !(moved && paused && exiting == paused) }
' "$trace"
grep -m1 '^meal ' "$trace"
grep -E '^state=(start|paused|exit) ' "$trace"
echo "Normal start, feeding, pause and exit: PASS (exit 0)"
