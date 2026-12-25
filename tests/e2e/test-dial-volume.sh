#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Milestone M3's exit check for tick-tock-controls, end to end in a headless
# nested KWin (kwin_wayland --virtual):
#   the dial turns output volume from the mouse wheel, a touchpad and the
#   keyboard; flip slices toggle; the reel replaces the engine's list for long
#   menus.
# PipeWire and WirePlumber run inside the session with a null audio sink as the
# default output; wpctl reads its volume. The controls demo opens its menu at
# the centre of a 1280x800 screen, and KWin's fake-input protocol drives it.
# The touchpad's own gestures (a two-finger twist) cannot be faked: a touchpad
# here is its pointer, so "touchpad" means a finger circling the rim with the
# button held, plus a two-finger twist on the touch screen.
#
# Usage: test-dial-volume.sh <tick-tock-controls-demo> <qml import path>
#                            <input matrix> <ticktock-fake-input>
# TICKTOCK_TEST_KEEP=<dir> keeps the logs there.
set -u
APP="$1"; QMLPATH="$2"; MATRIX="$3"; FAKE="$4"
for tool in pipewire wireplumber wpctl pw-cli; do
    command -v "$tool" >/dev/null 2>&1 || { echo "SKIP: $tool is not installed"; exit 77; }
done

if [ -n "${TICKTOCK_TEST_KEEP:-}" ]; then
    home="$TICKTOCK_TEST_KEEP"; rm -rf "$home"; mkdir -p "$home"
else
    home=$(mktemp -d); trap 'rm -rf "$home"' EXIT
fi
mkdir -p "$home/config" "$home/runtime" "$home/data"
chmod 700 "$home/runtime"

cat >"$home/session.sh" <<'SESSION'
#!/bin/sh
export QT_QPA_PLATFORM=wayland
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_RUNTIME_DIR XDG_CONFIG_HOME XDG_DATA_HOME 2>/dev/null
h="$TT_HOME"; r="$h/result"; log="$h/app.log"
# The PIDs this session starts, killed on every way out: dash keeps no job
# list for a kill of the shell's jobs to read (input IN-18).
pids=""
trap 'kill $pids 2>/dev/null' EXIT
# One fake input device for the whole session, as a computer keeps its
# mouse: the nested KWin has none of its own, and each $TT_FAKE call adds one
# and takes it away again, so the seat would gain and lose its pointer with
# every call (tick-tock-table#141, tick-tock-home-search#130).
"$TT_FAKE" sleep 600000 &
pids="$pids $!"
vol() { wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null; }
note() { echo "$1=$(vol)" >>"$r"; }
waitlog() { # waitlog <pattern> <tenths>
    for i in $(seq 1 "$2"); do grep -q "$1" "$log" 2>/dev/null && return 0; sleep 0.1; done; return 1
}

# Sound: PipeWire, WirePlumber and a null sink as the default output.
pipewire >"$h/pipewire.log" 2>&1 &
pids="$pids $!"
sleep 0.5
wireplumber >"$h/wireplumber.log" 2>&1 &
pids="$pids $!"
sleep 1
pw-cli create-node adapter '{ factory.name=support.null-audio-sink node.name=tt-test-sink node.description="Test speakers" media.class=Audio/Sink audio.position=[ FL FR ] object.linger=true monitor.channel-volumes=true }' >"$h/pwcli.log" 2>&1
for i in $(seq 1 50); do vol | grep -q Volume && break; sleep 0.2; done
wpctl set-volume @DEFAULT_AUDIO_SINK@ 0.5
note start

QML_IMPORT_PATH="$TT_QMLPATH" TICKTOCK_INPUT_MATRIX="$TT_MATRIX" QT_FORCE_STDERR_LOGGING=1 \
    QT_LOGGING_RULES="org.ticktock.input.debug=true;org.ticktock.controls.debug=true;org.ticktock.controls.volume.debug=true" \
    "$TT_APP" >"$log" 2>&1 &
pids="$pids $!"
waitlog "TT ready" 100 || { echo "ready=no" >>"$r"; exit 0; }
waitlog "TT volume 0.50" 50
sleep 0.5

# Open the dial: click the Volume slice at 12 o'clock (pie at 640,400).
"$TT_FAKE" move 640 301 sleep 150 click left sleep 600
waitlog "TT control dial" 30 && echo "dial=open" >>"$r"

# The mouse wheel: three notches up. KWin's fake axis carries no value120, and
# Qt then reads 15 units as 4/3 of a notch; 11.25 is one notch, as a real
# wheel's value120 of 120 is.
"$TT_FAKE" move 640 330 sleep 100 scroll -11.25 sleep 150 scroll -11.25 sleep 150 scroll -11.25 sleep 600
note wheel

# The keyboard: Up, then Page Up (evdev 103, 104).
"$TT_FAKE" key 103 sleep 200 key 104 sleep 600
note keys

# A finger circling the rim (a touchpad's pointer with the button held): a
# quarter turn's third, 30 degrees clockwise at 120 px from the hub. The
# finger stops before it lifts: a fling would carry the dial on (momentum,
# maintainer decision 2026-11-30; tests/controlhost_test.cpp covers it).
path=""
for a in 2 4 6 8 10 12 14 16 18 20 22 24 26 28 30; do
    path="$path move $(awk -v a="$a" 'BEGIN { r = a * 3.14159265 / 180; printf "%.1f %.1f", 640 + 120 * sin(r), 400 - 120 * cos(r) }') sleep 20"
done
"$TT_FAKE" move 640 280 sleep 100 down left sleep 50 $path sleep 250 up left sleep 600
note rim

# Two fingers twisting on the touch screen, 30 degrees clockwise. The seat
# offers touch only once this fake-input connection exists: wait for the
# client to take it before the first touch.
twist="sleep 500 touch-down 0 540 400 touch-down 1 740 400 touch-frame sleep 60"
for a in 3 6 9 12 15 18 21 24 27 30; do
    twist="$twist $(awk -v a="$a" 'BEGIN { r = a * 3.14159265 / 180; printf "touch-move 0 %.1f %.1f touch-move 1 %.1f %.1f", 640 - 100 * cos(r), 400 - 100 * sin(r), 640 + 100 * cos(r), 400 + 100 * sin(r) }') touch-frame sleep 30"
done
"$TT_FAKE" $twist touch-up 0 touch-up 1 touch-frame sleep 600
note twist

# Back to the pie (Esc), then flip Mute (the second of six slices, at 2 o'clock) twice.
"$TT_FAKE" key 1 sleep 500
waitlog "TT control none" 20 && echo "back=pie" >>"$r"
"$TT_FAKE" move 725 351 sleep 150 click left sleep 600
note flip1
"$TT_FAKE" move 726 351 sleep 150 click left sleep 600
note flip2
grep -c "TT flip mute" "$log" | sed 's/^/flips=/' >>"$r"

# The reel: Apps (twenty items, the fifth slice, at 8 o'clock), two names down, Enter.
"$TT_FAKE" move 554 450 sleep 150 click left sleep 700
waitlog "TT control reel" 20 && echo "reel=open" >>"$r"
"$TT_FAKE" key 108 sleep 500 key 108 sleep 800 key 28 sleep 800
grep "TT activated" "$log" | tail -n 1 | sed 's/^.*TT activated /activated=/' >>"$r"
grep -c "TT tick dial" "$log" | sed 's/^/dial_ticks=/' >>"$r"
exit 0
SESSION
chmod +x "$home/session.sh"

# The nested session runs in a process group of its own, killed whole when
# it ends: nothing it started may outlive the test.
TT_HOME="$home" TT_APP="$APP" TT_QMLPATH="$QMLPATH" TT_MATRIX="$MATRIX" TT_FAKE="$FAKE" \
XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_RUNTIME_DIR="$home/runtime" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 LIBGL_ALWAYS_SOFTWARE=1 \
    setsid timeout 150 dbus-run-session -- kwin_wayland --virtual --width 1280 --height 800 --no-lockscreen \
    --exit-with-session "$home/session.sh" >"$home/kwin.log" 2>&1 &
session=$!
trap 'kill -TERM -- -"$session" 2>/dev/null' INT TERM
wait "$session"
kill -TERM -- -"$session" 2>/dev/null

echo "--- result"; cat "$home/result" 2>/dev/null
ok=1
check() { grep -q "$1" "$home/result" 2>/dev/null || { echo "FAIL: $2"; ok=0; }; }
check '^start=Volume: 0.50' "the test sink did not start at 50%"
check '^dial=open' "clicking Volume did not open the dial in the pie's place"
check '^wheel=Volume: 0.56' "three wheel notches did not raise the volume by three ticks (2% each)"
check '^keys=Volume: 0.68' "Up and Page Up did not raise the volume by 2% and 10%"
check '^rim=Volume: 0.78' "a finger circling the rim 30 degrees did not turn five ticks"
check '^twist=Volume: 0.88' "a two-finger twist of 30 degrees did not turn five ticks"
check '^back=pie' "Esc did not close the dial and restore the pie"
check '^flip1=Volume: 0.88 \[MUTED\]' "the Mute flip slice did not mute"
check '^flip2=Volume: 0.88$' "the Mute flip slice did not unmute"
check '^flips=2' "the pie did not stay open while flipping"
check '^reel=open' "the long Apps menu did not open as a reel"
check '^activated=apps/a10' "the reel did not pick Discover, two names down from Ark"
check '^dial_ticks=19' "the dial did not tick once per step (3 + 1 + 5 + 5 + 5)"
if [ "$ok" = 1 ]; then
    echo "ok: the dial turned output volume from the wheel, keys, a finger on the rim and a two-finger twist; flip slices toggled with the pie open; the reel replaced the list"
    exit 0
fi
echo "--- app"; grep -v "org.ticktock.input" "$home/app.log" 2>/dev/null | tail -n 25
echo "--- input"; grep "org.ticktock.input\|^.*->" "$home/app.log" 2>/dev/null | tail -n 10
echo "--- kwin"; grep -v '^dbus-daemon' "$home/kwin.log" | tail -n 10
exit 1
