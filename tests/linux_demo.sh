#!/usr/bin/env bash
# Exercise the Release game through real X11 input in an isolated Xvfb session.
set -euo pipefail

game=$1
output=$2
mkdir -p "$output"

await() {
    local pattern=$1
    local first_line=${2:-1}
    for ((attempt = 0; attempt < 360; ++attempt)); do
        if awk -v first="$first_line" -v pattern="$pattern" '
            NR >= first && $0 ~ pattern { found = 1 }
            END { exit !found }
        ' "$trace"; then return; fi
        sleep 0.05
    done
    tail -45 "$trace" >&2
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

mouse() { xdotool mousemove --window "$window" "$1" "$2"; }
capture() { xwd -silent -id "$window" -out "$output/$1.xwd"; }
open_scenes() { press_until F2 '^state=demo_menu '; }
launch() {
    "$game" --trace --seed=73 "$@" > "$trace" 2>&1 &
    app=$!
    trap 'kill "$app" 2>/dev/null || true' EXIT
    window=$(timeout 10 xdotool search --sync --onlyvisible --name '^Abyss: Evolution$')
    xdotool windowraise "$window" windowfocus --sync "$window"
    mouse 480 300
    sleep 1
}
# Every call happens during a run, so Q asks first and Enter confirms.
stop() {
    press_until q '^state=quit_confirm '
    xdotool keydown Return
    wait "$app"
    xdotool keyup Return
    trap - EXIT
}

trace="$output/demo.log"
launch --demo-mode
await '^state=title tick=0'
open_scenes
capture demo-scenes
mouse 477 221
xdotool mousedown 1
await '^state=Opening tick=0'
xdotool mouseup 1
mouse 480 300
press_until F4 '^backend=parallel workers=[1-8] tick=[1-9]'
sleep 0.55
capture demo-parallel
press_until F4 '^backend=brute workers=0 tick=[1-9]'
sleep 1
press_until F4 '^backend=grid workers=0 tick=[1-9]'
sleep 0.30
open_scenes
press_until 1 '^state=Opening tick=0'
mapfile -t opening_digests < <(grep '^demo_digest=' "$trace")
[[ ${#opening_digests[@]} == 2 && ${opening_digests[0]} == "${opening_digests[1]}" ]]
press_until F6 '^state=demo_fish .*population=8 '
press_until F7 '^state=demo_depth .*y=6720 '
press_until F5 '^state=demo_growth .*level=2 '
open_scenes
press_until 2 '^state=Twilight swarm tick=0 .*level=3 '
capture demo-twilight
open_scenes
first_line=$(( $(wc -l < "$trace") + 1 ))
press_until 3 '^state=About to evolve tick=0 .*level=1 '
mouse 690 300
await '^meal .*prey=0 ' "$first_line"
sleep 1
capture demo-evolution
open_scenes
press_until 5 '^state=Extinction tick=0 population=0 '
capture demo-extinction
press_until r '^state=restart tick=0 population=3 '
stop

trace="$output/boss.log"
launch --demo-mode
open_scenes
mouse 480 145
press_until 4 '^state=Leviathan battle tick=0 .*level=7 '
await '^leviathan_tick=[0-9]+ phase=1 remaining_ticks=60 appetite=6'
sleep 0.12
capture leviathan-warning
xdotool mousedown 1
await '^leviathan_tick=[0-9]+ phase=3 remaining_ticks=72'
sleep 0.15
capture leviathan-missed
xdotool mouseup 1
open_scenes
mouse 480 300
press_until 4 '^state=Leviathan battle tick=0 .*level=7 '
mouse 600 300
xdotool mousedown 1
await '^state=victory'
xdotool mouseup 1
sleep 0.35
capture victory
mouse 180 282
xdotool mousedown 1
await '^state=resumed'
xdotool mouseup 1
mouse 720 350
sleep 2
capture continued
stop
awk '
    /^state=victory / { split($2, tick, "="); victory = tick[2] + 0 }
    /^state=resumed / { split($2, tick, "="); resumed = tick[2] + 0 }
    /^state=exit / { split($2, tick, "="); exit_tick = tick[2] + 0 }
    END { exit !(victory > 0 && resumed == victory && exit_tick > victory) }
' "$trace"

trace="$output/formal.log"
launch --quick-start --no-audio
await '^state=start tick=0'
for shortcut in F2 F4 F5 F6 F7; do
    xdotool keydown "$shortcut"
    sleep 0.25
    xdotool keyup "$shortcut"
    sleep 0.15
done
await '^state=playing tick=60 population=3 level=1 '
capture formal
stop
if grep -qE '^demo_digest=|^backend=|^state=demo_' "$trace"; then exit 1; fi
