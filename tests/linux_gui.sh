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
    midnight|extinction|school|danger) args+=("--demo=$mode") ;;
    school-bite) args+=(--demo=school) ;;
    combat|orders|commands) args+=(--demo=combat) ;;
    demo-mode) args+=(--demo-mode) ;;
    normal|grow|explore|resize|fullscreen) ;;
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
    local sample tick
    sample=$(grep '^prey ' "$trace" | tail -1)
    read -r _ tick prey_x prey_y _ <<< "$sample"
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
if [[ $mode == normal || $mode == grow || $mode == explore || $mode == resize || $mode == fullscreen ]]; then
    await '^menu 5 tick=0 '
    sleep 0.25
    [[ $(grep -c '^state ' "$trace" || true) == 0 ]]
    capture title
    if [[ $mode == resize ]]; then
        xdotool mousemove --window "$window" 240 12 click 1
        sleep 0.12
        if expect '^ui 11 '; then exit 1; fi
    fi
    if [[ $mode == fullscreen ]]; then
        click 187 428
        expect '^ui 12 tick=0 '
        read -r width height <<< "$(xdotool getwindowgeometry --shell "$window" |
            awk -F= '/^WIDTH=/{w=$2} /^HEIGHT=/{print w, $2}')"
        [[ $width -gt 960 && $height -gt 600 ]]
        capture fullscreen-title
        click 187 428
        [[ $(grep -c '^ui 12 tick=0 ' "$trace") == 2 ]]
        read -r width height <<< "$(xdotool getwindowgeometry --shell "$window" |
            awk -F= '/^WIDTH=/{w=$2} /^HEIGHT=/{print w, $2}')"
        [[ $width == 960 && $height == 600 ]]
        click 187 428
        read -r width height <<< "$(xdotool getwindowgeometry --shell "$window" |
            awk -F= '/^WIDTH=/{w=$2} /^HEIGHT=/{print w, $2}')"
    fi
    click 214 371
    await '^ui 11 tick=0 target=0 '
fi
move 480 300
if [[ $mode == school || $mode == school-bite ]]; then
    await '^menu 1 tick=0 '
    key Escape
    await '^ui 3 tick=0 '
fi
case "$mode" in
    normal)
        await '^state '
        key F2
        key 4
        if expect '^menu 6 |^scene '; then exit 1; fi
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
    resize|fullscreen)
        await '^state '
        click 78 237
        expect '^ui 1 .*target=0 breeding=0'
        click 205 237
        await '^menu 1 '
        frozen
        if [[ $mode == resize ]]; then capture resized-pause; else capture fullscreen-pause; fi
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
        await '^death tick=1 agent=1 colony=1 cause=starvation'
        await '^menu 3 tick=1 '
        sleep 0.10
        capture game-over
        click 315 346
        expect '^ui 5 tick=0 target=0 breeding=1 points=0'
        capture extinction-restarted
        key q
        ;;
    school)
        await '^prey .*pursuing=0'
        prey_position
        move "$prey_x" "$prey_y"
        sleep 0.07
        capture school-hover
        await '^state .*colony=1 .*target=0 intent=0 .*bite_status=0 .*energy=[012]\.'
        if expect '^bite |^order attack '; then exit 1; fi
        prey_position
        click "$prey_x" "$prey_y"
        await '^order attack target=90 '
        await '^state .*target=90 intent=1 .*bite_status=5'
        capture school-low-energy
        await '^death .*agent=1 colony=1 cause=starvation'
        if expect '^bite '; then exit 1; fi
        key q
        ;;
    school-bite)
        await '^prey .*pursuing=0'
        prey_position
        click "$prey_x" "$prey_y"
        await '^order attack target=90 '
        for ((step = 0; step < 50; ++step)); do
            if expect '^bite .*attacker=1 victim=90 '; then break; fi
            prey_position
            # Lead the moving fish; aiming at its current center applies the normal braking zone.
            move "$((prey_x + 95))" "$prey_y"
            sleep 0.055
        done
        await '^bite .*attacker=1 victim=90 '
        await '^state .*target=90 intent=1 .*bite_status=4'
        capture school-cooldown
        key f
        await '^hitboxes=1$'
        capture school-debug
        key f
        await '^hitboxes=0$'
        sleep 0.35
        awk '/^bite / { split($2, t, "="); if (last && t[2]-last < 31) exit 1; last=t[2] }' "$trace"
        key q
        ;;
    demo-mode)
        local_run=$(grep -m1 '^run backend=' "$trace")
        await '^menu 6 tick=0 '
        frozen
        capture scene-picker
        click 613 255
        await '^scene combat tick=0 colony=5 points=0 target=0 intent=0 survival=0 cues=0'
        await '^prey (2[0-9]|[3-9][0-9]) '
        prey_position
        click "$prey_x" "$prey_y"
        await '^order attack target=90 '
        for ((step = 0; step < 55; ++step)); do
            if expect '^bite .*attacker=[1-5] victim=90 '; then break; fi
            prey_position
            move "$prey_x" "$prey_y"
            sleep 0.06
        done
        await '^bite .*attacker=[1-5] victim=90 '
        key F2
        frozen
        key 2
        await '^scene colony tick=0 colony=4 points=0 target=0 intent=0 survival=0 cues=0'
        await '^plankton '
        for ((step = 0; step < 40; ++step)); do
            if expect '^state .*colony=([5-9]|1[0-2]) '; then break; fi
            aim_at_plankton
            sleep 0.05
        done
        await '^plankton_eat .*eater=[1-4] '
        await '^state .*colony=([5-9]|1[0-2]) '
        key F2
        key 3
        await '^scene evolution tick=0 colony=4 points=0 target=0 intent=0 survival=0 cues=0'
        await '^plankton_eat tick=1 eater=1 portions=4 '
        await '^menu 2 tick=1 '
        capture scene-evolution
        key 2
        await '^ui 9 tick=1 .*points=0'
        key F2
        key 5
        await '^scene midnight tick=0 colony=4 points=0 target=0 intent=0 survival=0 cues=0'
        await '^successor tick=1 leader=2'
        key F2
        key 7
        await '^scene extinction tick=0 colony=1 points=0 target=0 intent=0 survival=0 cues=0'
        await '^menu 3 tick=1 '
        key F2
        key 1
        [[ $(grep -c '^scene normal tick=0 colony=1 points=0 target=0 intent=0 survival=0 cues=0' "$trace") == 2 ]]
        key F2
        frozen
        key Escape
        [[ $(grep -c '^scene ' "$trace") == 7 ]]
        [[ $(grep -Fxc "$local_run" "$trace") == 7 ]]
        key F3
        await '^developer_info=1$'
        capture scene-normal-overlay
        key q
        ;;
    danger)
        await '^prey .*pursuing=1'
        prey_position
        move "$prey_x" "$prey_y"
        sleep 0.10
        capture danger-pursuit
        await '^bite .*attacker=90 victim=1 '
        await '^death .*agent=1 colony=1 cause=injuries'
        await '^successor .*leader=2'
        sleep 0.07
        capture danger-succession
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
        await '^order hold-regroup '
        click 60 201
        # Forage clears the latched command, not a still-held right gesture.
        expect '^ui 13 .*target=0'
        [[ $(grep '^state ' "$trace" | tail -1) == *"target=0 intent=2 "* ]]
        xdotool mouseup 3
        cleared_at=$(sed -nE 's/^ui 13 tick=([0-9]+) .*/\1/p' "$trace" | tail -1)
        timeout 5 bash -c 'until awk -v tick="$2" \
          '"'"'/^state / && /target=0 intent=0 / && /picking=0 / {
            split($2, time, "="); if (time[2] > tick) found=1
          } END {exit !found}'"'"' "$1"; do sleep 0.05; done' _ "$trace" "$cleared_at"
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
            await '^state .*target=90 intent=1 .*bite_status=2'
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
            expect '^death .*agent=90 .*cause=injuries'
            [[ $(sed -nE 's/^bite .*attacker=([1-5]) victim=90 .*/\1/p' "$trace" | sort -u | wc -l) -ge 2 ]]
            [[ $(sed -nE 's/^meal .*eater=([1-5]) source=90 .*/\1/p' "$trace" | sort -u | wc -l) -ge 2 ]] ||
                timeout 5 bash -c 'until [[ $(sed -nE "s/^meal .*eater=([1-5]) source=90 .*/\1/p" "$1" | sort -u | wc -l) -ge 2 ]]; do sleep 0.1; done' _ "$trace"
            sleep 0.04
            read -r _ _ remains_x remains_y _ <<< "$(grep '^remains ' "$trace" | tail -1)"
            move "$remains_x" "$remains_y"
            sleep 0.06
            capture combat-feeding
            # A stationary cursor holds the leader at these remains; payout cannot outlast their budget.
            timeout 7 bash -c 'until [[ $(grep -c "^meal .*source=90 " "$1") -ge 3 ]]; do sleep 0.08; done' _ "$trace"
            sleep 0.10
            awk '/^remains / { if (!initial) initial=$5; last=$5; next }
                 /^meal / && /source=90 / { split($5, share, "="); paid+=share[2] }
                 END { exit !(last < initial && paid <= 108 && paid > 28) }' "$trace"
            key q
        fi
        ;;
esac
wait "$app_pid"
trap - EXIT
expect 'Window closed successfully'
expect 'Unloaded framebuffer from VRAM'
if [[ "$mode" != normal ]] && grep -q '^boost ' "$trace"; then
    echo "Unexpected boost without a Space key press" >&2
    exit 1
fi
printf '%s: PASS\n' "$mode"
