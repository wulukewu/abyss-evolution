#!/usr/bin/env bash
# Run inside a private Xvfb display; captures are actual frames from the game.
set -euo pipefail

game=$1
output=$2
mode=$3
shift 3
mkdir -p "$output"
trace="$output/$mode.log"
args=(--trace)
case "$mode" in
    midnight|extinction) args+=("--demo=$mode") ;;
    combat|orders|commands) args+=(--demo=combat) ;;
    normal|grow|explore|resize) ;;
    quick) args+=(--quick-start) ;;
    *) exit 2 ;;
esac

xdotool mousemove 600 400
"$game" "${args[@]}" "$@" > "$trace" 2>&1 &
app_pid=$!
trap 'kill "$app_pid" 2>/dev/null || true' EXIT
window=$(timeout 5 xdotool search --sync --onlyvisible --name '^Abyss: Evolution$')
xdotool windowfocus --sync "$window"
width=960 height=600
move() {
    local x=$1 y=$2
    if [[ $width != 960 || $height != 600 ]]; then
        read -r x y <<< "$(awk -v w="$width" -v h="$height" -v x="$x" -v y="$y" 'BEGIN {
            s=w/960 < h/600 ? w/960 : h/600
            print int((w-960*s)/2+x*s+0.5), int((h-600*s)/2+y*s+0.5)
        }')"
    fi
    xdotool mousemove --window "$window" "$x" "$y"
}
capture() { xwd -silent -id "$window" -out "$output/$1.xwd"; }
click() {
    move "$1" "$2"
    xdotool mousedown 1
    sleep 0.075
    xdotool mouseup 1
    sleep 0.055
}
key() {
    xdotool keydown "$1"
    sleep 0.075
    xdotool keyup "$1"
}
expect() { grep -E "$1" "$trace" >/dev/null; }
await() {
    for ((retry = 0; retry < 100; ++retry)); do
        if expect "$1"; then return; fi
        sleep 0.05
    done
    echo "Missing trace event: $1" >&2
    return 1
}
prey_position() {
    local sample tick hp
    sample=$(grep '^prey ' "$trace" | tail -1)
    read -r _ tick prey_x prey_y hp <<< "$sample"
}
frozen() {
    local count
    count=$(grep -c '^state ' "$trace" || true)
    sleep 0.45
    [[ $(grep -c '^state ' "$trace" || true) == "$count" ]]
}

aim_at_plankton() {
    local x y
    read -r _ x y <<< "$(grep '^plankton ' "$trace" | tail -1)"
    move "$x" "$y"
}

if [[ $mode == resize || $mode == commands ]]; then
    width=740 height=540
    xdotool windowsize --sync "$window" "$width" "$height"
fi
if [[ $mode == normal || $mode == grow || $mode == explore || $mode == resize ]]; then
    await '^menu 5 tick=0 '
    sleep 0.25
    [[ $(grep -c '^state ' "$trace" || true) == 0 ]]
    capture title
    if [[ $mode == resize ]]; then
        xdotool mousemove --window "$window" 240 12 click 1
        sleep 0.12
        if expect '^ui 11 '; then exit 1; fi
    fi
    click 214 371
    await '^ui 11 tick=0 target=0 '
fi
move 480 300
case "$mode" in
    normal)
        await '^state '
        run=$(grep -m1 '^run backend=' "$trace")
        capture normal-start
        key F3
        await '^developer_info=1$'
        capture developer-info
        key F3
        await '^developer_info=0$'
        click 76 237
        expect '^ui 1 .*target=0 breeding=0'
        click 76 237
        expect '^ui 1 .*target=0 breeding=1'
        await '^plankton '
        aim_at_plankton
        key space
        await '^boost '
        for ((step = 0; step < 90; ++step)); do
            if expect '^state .*fed=[1-9]'; then break; fi
            aim_at_plankton
            sleep 0.06
        done
        expect '^state .*fed=[1-9]'
        capture normal-feeding
        click 205 237
        expect '^ui 2 '
        frozen
        capture paused
        click 291 348
        expect '^ui 3 '
        [[ $(sed -nE 's/^ui [23] tick=([0-9]+) .*/\1/p' "$trace" | sort -u | wc -l) == 1 ]]
        click 205 237
        click 481 346
        expect '^ui 4 '
        capture restart-confirm
        click 504 346
        expect '^ui 6 '
        click 481 346
        click 315 346
        expect '^ui 5 tick=0 target=0 breeding=1 points=0'
        [[ $(grep -Fxc "$run" "$trace") == 2 ]]
        capture normal-restarted
        click 205 237
        click 620 346
        expect '^ui 7 '
        ;;
    grow)
        await '^plankton '
        for ((step = 0; step < 240; ++step)); do
            if expect '^menu 2 '; then break; fi
            aim_at_plankton
            sleep 0.06
        done
        expect '^state .*colony=[2-9].*fed=[1-9]'
        await '^menu 2 '
        sleep 0.12 # The trace is written before the corresponding frame is presented.
        capture normal-evolution
        click 440 328
        expect '^ui 9 '
        for ((step = 0; step < 240; ++step)); do
            if expect '^state .*food_orders=([2-9]|1[0-2])\b'; then break; fi
            if [[ $(grep '^menu ' "$trace" | tail -1) == "menu 2 "* ]]; then
                click 425 400
            else
                aim_at_plankton
                sleep 0.06
            fi
        done
        expect '^state .*food_orders=([2-9]|1[0-2])\b'
        capture normal-colony
        key q
        ;;
    explore)
        await '^state .*zone=0'
        move 480 541
        await '^state .*zone=1'
        capture twilight
        for ((step = 0; step < 180; ++step)); do
            if expect '^state .*zone=2'; then break; fi
            if [[ $(grep '^menu ' "$trace" | tail -1) == "menu 2 "* ]]; then
                if expect '^ui 9 '; then click 425 400; else click 440 328; fi
                move 480 541
            fi
            sleep 0.06
        done
        expect '^state .*zone=2'
        capture normal-midnight
        key q
        ;;
    quick)
        await '^state '
        if expect '^menu 5 '; then exit 1; fi
        key q
        ;;
    resize)
        await '^state '
        click 78 237
        expect '^ui 1 .*target=0 breeding=0'
        click 205 237
        await '^menu 1 '
        frozen
        capture resized-pause
        click 291 348
        expect '^ui 3 .*target=0'
        key q
        ;;
    midnight)
        await '^successor .*leader=2'
        await '^menu 2 tick=1 survival=1'
        frozen
        capture evolution-one
        click 440 328
        expect '^ui 9 tick=1 '
        frozen
        capture evolution-two
        click 425 400
        expect '^ui 10 tick=1 '
        move 480 300
        xdotool mousedown 3
        timeout 24 bash -c 'until grep -Eq "^state .*survival=720" "$1"; do sleep 0.2; done' _ "$trace"
        capture midnight-victory
        xdotool mouseup 3
        move 615 300
        sleep 0.65
        capture midnight-exploring
        key q
        ;;
    extinction)
        sleep 0.45
        capture game-over
        click 315 346
        expect '^ui 5 tick=0 target=0 breeding=1 points=0'
        capture extinction-restarted
        key q
        ;;
    commands)
        await '^prey '
        click 145 201
        await '^state .*target=0 intent=0 .*picking=1'
        capture picking
        prey_position
        click "$prey_x" "$prey_y"
        await '^order attack target=90 '
        await '^state .*target=90 intent=1 .*picking=0'
        click 229 201
        await '^state .*target=0 intent=2'
        move 615 304
        xdotool mousedown 3
        click 60 201
        # Forage clears the latched command, not a still-held right gesture.
        expect '^ui 13 .*target=0'
        [[ $(grep '^state ' "$trace" | tail -1) == *"target=0 intent=2 "* ]]
        xdotool mouseup 3
        await '^state .*target=0 intent=0 .*picking=0'
        [[ $(grep -c '^order attack ' "$trace") == 1 ]]
        capture commands-released
        key q
        ;;
    combat|orders)
        await '^prey (2[0-9]|[3-9][0-9]) '
        prey_position
        click "$prey_x" "$prey_y"
        await '^order attack target=90 .*zoom=0\.'
        if [[ "$mode" == orders ]]; then
            # Interacting with the HUD must not replace or clear the hunt.
            click 76 237
            expect '^ui 1 .*target=90 breeding=1'
            move 600 300
            xdotool mousedown 3
            await '^order withdraw '
            await '^state .*target=0 intent=2'
            capture regroup
            xdotool mouseup 3
            await '^state .*target=0 intent=0'
            prey_position
            click "$prey_x" "$prey_y"
            [[ $(grep -c '^order attack ' "$trace") == 2 ]]
            click 610 175
            expect '^order clear '
            prey_position
            click "$prey_x" "$prey_y"
            [[ $(grep -c '^order attack ' "$trace") == 3 ]]
            xdotool windowfocus --sync "$(xwininfo -root | awk '/Window id:/ {print $4}')"
            await '^focus lost .*target=0'
            frozen
            capture focus-paused
            xdotool windowfocus --sync "$window"
            click 291 348
            expect '^ui 3 .*target=0'
            click 205 237
            click 622 345
        else
            sleep 0.10
            capture combat-hunt
            key f
            capture combat-target
            for ((step = 0; step < 90; ++step)); do
                if expect '^meal .*source=90 '; then break; fi
                prey_position
                move "$prey_x" "$prey_y"
                if ! expect '^bite .*attacker=[1-5] victim=90 '; then
                    sleep 0.06
                    continue
                fi
                if [[ ! -f "$output/combat-bites.xwd" ]]; then capture combat-bites; fi
                sleep 0.06
            done
            await '^meal .*source=90 '
            [[ $(sed -nE 's/^bite .*attacker=([1-5]) victim=90 .*/\1/p' "$trace" | sort -u | wc -l) -ge 2 ]]
            [[ $(sed -nE 's/^meal .*eater=([1-5]) source=90 .*/\1/p' "$trace" | sort -u | wc -l) -ge 2 ]] ||
                timeout 5 bash -c 'until [[ $(sed -nE "s/^meal .*eater=([1-5]) source=90 .*/\1/p" "$1" | sort -u | wc -l) -ge 2 ]]; do sleep 0.1; done' _ "$trace"
            sleep 0.04
            capture combat-feeding
            key q
        fi
        ;;
esac
wait "$app_pid"
trap - EXIT
expect 'Window closed successfully'
if [[ "$mode" != normal ]] && grep -q '^boost ' "$trace"; then
    echo "Unexpected boost without a Space key press" >&2
    exit 1
fi
printf '%s: PASS\n' "$mode"
