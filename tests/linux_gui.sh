#!/usr/bin/env bash
# Drive the normal game through X11 in an isolated Xvfb display.
set -euo pipefail

game=$1
output=$2
mode=$3
shift 3
[[ $mode == normal || $mode == hunter ]]
mkdir -p "$output"
trace="$output/$mode.log"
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
xdotool mousemove --window "$window" 480 300
sleep 0.5
xdotool keydown Return
sleep 0.2
xdotool keyup Return
await '^state=start tick=0 '
if [[ $mode == hunter ]]; then
    # Follow the screen coordinates of the nearest shallow hunter, using only real X11 mouse input.
    encounter=0
    for ((attempt = 0; attempt < 240; ++attempt)); do
        if read -r tick hunter gap x y sated <<< "$(awk '
            /^hunter / { for (i=2; i<=7; i++) { split($i, v, "="); a[i]=v[2] } }
            END { if (a[2]) print a[2], a[3], a[4], a[5], a[6], a[7] }
        ' "$trace")"; then
            read -r x y <<< "$(awk -v x="$x" -v y="$y" 'BEGIN {
                x = x < 40 ? 40 : (x > 920 ? 920 : x)
                y = y < 30 ? 30 : (y > 520 ? 520 : y)
                if ((x < 280 && y < 185) || (x > 660 && y > 77 && y < 122)) y = 195
                printf "%d %d\n", x, y
            }')"
            xdotool mousemove --window "$window" "$x" "$y"
            if [[ $sated == 0 ]] && awk -v gap="$gap" 'BEGIN { exit !(gap <= 50) }'; then
                encounter=$tick
                break
            fi
        fi
        sleep 0.15
    done
    [[ $encounter -gt 0 ]]
    target=$((encounter + 72))
    await "^hunter tick=$target "
    xdotool keydown q
    wait "$app_pid"
    trap - EXIT
    awk -v start="$encounter" -v end="$target" -v id="$hunter" '
        /^hunter / {
            split($2, tick, "="); split($8, population, "=")
            if (tick[2] + 0 >= start && tick[2] + 0 <= end) {
                print $0
                if (tick[2] + 0 == start) first = population[2]
                if (tick[2] + 0 == end) last = population[2]
            }
        }
        /^predation / {
            split($2, tick, "="); split($3, predator, "=")
            if (tick[2] + 0 >= start && tick[2] + 0 <= end && predator[2] == id) print $0
        }
        END { exit !(first > 0 && last > 0 && last >= first - 1) }
    ' "$trace"
    echo "Shallow hunter encounter: PASS (exit 0)"
    exit 0
fi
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
