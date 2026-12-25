#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Plan task 7.1 for the controls, end to end: the controls demo in a headless
# nested KWin with its own accessibility bus. Opens the volume dial, then the
# reel (the Apps slice), and walks each one's AT-SPI tree (atspi-controls.py).
#
# Usage: test-atspi.sh <tick-tock-controls-demo> <qml import path> <input matrix>
#                      <ticktock-fake-input> <atspi-controls.py>
set -u
APP="$1"; QMLPATH="$2"; MATRIX="$3"; FAKE="$4"; WALK=$(realpath "$5")
command -v python3 >/dev/null 2>&1 && python3 -c 'import gi; gi.require_version("Atspi", "2.0")' 2>/dev/null \
    || { echo "SKIP: python3-gobject with Atspi is not installed"; exit 77; }
launcher=
for l in /usr/lib/at-spi-bus-launcher /usr/libexec/at-spi-bus-launcher /usr/lib/at-spi2-core/at-spi-bus-launcher; do
    [ -x "$l" ] && { launcher=$l; break; }
done
[ -n "$launcher" ] || { echo "SKIP: at-spi-bus-launcher is not installed"; exit 77; }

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
waitlog() { for i in $(seq 1 "$2"); do grep -q "$1" "$log" 2>/dev/null && return 0; sleep 0.1; done; return 1; }
"$TT_LAUNCHER" --launch-immediately >"$h/atspi.log" 2>&1 &
pids="$pids $!"
sleep 1
QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 QML_IMPORT_PATH="$TT_QMLPATH" TICKTOCK_INPUT_MATRIX="$TT_MATRIX" \
    QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES="org.ticktock.controls.debug=true" \
    "$TT_APP" >"$log" 2>&1 &
pids="$pids $!"
waitlog "TT ready" 100 || { echo "ready=no" >>"$r"; exit 0; }
sleep 1

# The volume dial (the slice at 12 o'clock; the pie is at 640,400).
"$TT_FAKE" move 640 301 sleep 150 click left sleep 800
waitlog "TT control dial" 30 && echo "dial=open" >>"$r"
python3 "$TT_WALK" --app controls --expect "dial:Volume" --expect "button:Back" --expect "button:Mute" \
    >"$h/dial.walk" 2>&1
echo "dialwalk=$?" >>"$r"

# Back to the pie (Esc), then the reel: Apps, the fifth slice at 8 o'clock.
"$TT_FAKE" key 1 sleep 600
"$TT_FAKE" move 554 450 sleep 150 click left sleep 900
waitlog "TT control reel" 30 && echo "reel=open" >>"$r"
python3 "$TT_WALK" --app controls --expect "list:*" --expect "list item:*" --selected "list item:*" \
    --expect "button:Open *" --expect "button:Back" --expect "button:More" --absent "label:?" \
    >"$h/reel.walk" 2>&1
echo "reelwalk=$?" >>"$r"
exit 0
SESSION
chmod +x "$home/session.sh"

# The nested session runs in a process group of its own, killed whole when
# it ends: nothing it started may outlive the test.
TT_HOME="$home" TT_APP="$APP" TT_QMLPATH="$QMLPATH" TT_MATRIX="$MATRIX" TT_FAKE="$FAKE" TT_WALK="$WALK" TT_LAUNCHER="$launcher" \
XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_RUNTIME_DIR="$home/runtime" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 LIBGL_ALWAYS_SOFTWARE=1 \
    setsid timeout 120 dbus-run-session -- kwin_wayland --virtual --width 1280 --height 800 --no-lockscreen \
    --exit-with-session "$home/session.sh" >"$home/kwin.log" 2>&1 &
session=$!
trap 'kill -TERM -- -"$session" 2>/dev/null' INT TERM
wait "$session"
kill -TERM -- -"$session" 2>/dev/null

echo "--- result"; cat "$home/result" 2>/dev/null
echo "--- dial"; cat "$home/dial.walk" 2>/dev/null
echo "--- reel"; cat "$home/reel.walk" 2>/dev/null
ok=1
check() { grep -q "$1" "$home/result" 2>/dev/null || { echo "FAIL: $2"; ok=0; }; }
check '^dial=open' "clicking Volume did not open the dial"
check '^dialwalk=0' "the dial's AT-SPI tree is not as the convention asks"
check '^reel=open' "the Apps menu did not open as a reel"
check '^reelwalk=0' "the reel's AT-SPI tree is not as the convention asks"
[ "$ok" = 1 ] && { echo "ok: the dial and the reel are what a screen reader expects"; exit 0; }
echo "--- app log"; tail -15 "$home/app.log" 2>/dev/null
exit 1
