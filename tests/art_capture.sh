#!/usr/bin/env bash
# Capture the same labelled demo scenes for art before/after comparisons.
# Usage (inside Xvfb): art_capture.sh GAME OUTPUT_DIR [WIDTH HEIGHT]
# Frames depend on wall-clock animation, so pairs are comparable, not identical.
set -euo pipefail

game=$1
output=$2
width=${3:-960}
height=${4:-600}
mkdir -p "$output"
trace="$output/capture.log"

await() {
    local pattern=$1 first_line=${2:-1}
    for ((attempt = 0; attempt < 600; ++attempt)); do
        if awk -v first="$first_line" -v pattern="$pattern" \
            'NR >= first && $0 ~ pattern { found = 1 } END { exit !found }' "$trace"; then return; fi
        sleep 0.05
    done
    tail -30 "$trace" >&2
    echo "Missing trace: $pattern" >&2
    exit 1
}

press_until() {
    local first_line=$(( $(wc -l < "$trace") + 1 ))
    xdotool keydown "$1"
    await "$2" "$first_line"
    xdotool keyup "$1"
    sleep 0.15
}

capture() {
    xdotool mousemove --window "$window" $((width / 2 + 60)) $((height / 2 - 20))
    sleep "${2:-1.6}"
    xwd -silent -id "$window" -out "$output/$1.xwd"
}

scene() { press_until F2 '^state=demo_menu '; press_until "$1" "^state=$2 tick=0"; }

"$game" --trace --seed=73 --no-audio --demo-mode > "$trace" 2>&1 &
app=$!
trap 'kill "$app" 2>/dev/null || true' EXIT
window=$(timeout 10 xdotool search --sync --onlyvisible --name '^Abyss: Evolution$')
xdotool windowsize --sync "$window" "$width" "$height"
xdotool windowraise "$window" windowfocus --sync "$window"
sleep 1
await '^state=title tick=0'

scene 1 'Opening'
press_until F6 '^state=demo_fish '
capture sunlight
# Swim toward the coral reef (its edge marker sits bottom-right in this preset).
xdotool mousemove --window "$window" $((width - 30)) $((height - 40))
sleep 5
xwd -silent -id "$window" -out "$output/reef.xwd"
press_until F7 '^state=demo_depth '
capture twilight-depth
press_until F7 '^state=demo_depth '
capture midnight-depth
# Swim toward the nearest thermal vents (the edge marker points right in this preset).
xdotool mousemove --window "$window" $((width - 20)) $((height / 2 + 40))
for step in 1 2 3; do
    sleep 4
    xwd -silent -id "$window" -out "$output/midnight-tour-$step.xwd"
done
scene 2 'Twilight swarm'
capture twilight-swarm
scene 4 'Leviathan battle'
capture leviathan 0.5
scene 6 'Status effects'
capture status

press_until q '^state=quit_confirm '  # a run is in progress: confirm with Enter
xdotool keydown Return
wait "$app" || true
xdotool keyup Return
trap - EXIT
