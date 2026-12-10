#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The A to Z reel's letters' band, end to end with a finger (maintainer,
# 2026-12-10, the approved mock-up): in a headless nested KWin
# (kwin_wayland --virtual), the controls demo opens its Apps menu as a reel;
# a finger held on K for 0.6 s starts a scrub, drags round the band to D,
# and lifts: the reel lands on D, at Discover. KWin's fake-input protocol
# drives the touch screen; the demo logs where the band's letters lie.
#
# Usage: test-reel-scrub.sh <tick-tock-controls-demo> <qml import path>
#                           <input matrix> <ticktock-fake-input>
# TICKTOCK_TEST_KEEP=<dir> keeps the logs there.
set -u
APP="$1"; QMLPATH="$2"; MATRIX="$3"; FAKE="$4"

if [ -n "${TICKTOCK_TEST_KEEP:-}" ]; then
    home="$TICKTOCK_TEST_KEEP"; rm -rf "$home"; mkdir -p "$home"
else
    home=$(mktemp -d); trap 'rm -rf "$home"' EXIT
fi
mkdir -p "$home/config" "$home/runtime" "$home/data"
chmod 700 "$home/runtime"

cat >"$home/session.sh" <<'SESSION'
#!/bin/sh
# Every process started here is recorded and killed on exit (dash keeps no
# job list).
pids=""
trap 'for p in $pids; do kill "$p" 2>/dev/null; done' EXIT
export QT_QPA_PLATFORM=wayland
h="$TT_HOME"; r="$h/result"; log="$h/app.log"
waitlog() { # waitlog <pattern> <tenths>
    for i in $(seq 1 "$2"); do grep -q "$1" "$log" 2>/dev/null && return 0; sleep 0.1; done; return 1
}
QML_IMPORT_PATH="$TT_QMLPATH" TICKTOCK_INPUT_MATRIX="$TT_MATRIX" QT_FORCE_STDERR_LOGGING=1 \
    QT_LOGGING_RULES="org.ticktock.input.debug=true;org.ticktock.controls.debug=true;org.ticktock.controls.reel.debug=true" \
    "$TT_APP" >"$log" 2>&1 &
pids="$pids $!"
waitlog "TT ready" 100 || { echo "ready=no" >>"$r"; exit 0; }
sleep 0.5

# The reel: Apps, the fifth slice, at 8 o'clock (pie at 640,400).
"$TT_FAKE" move 554 450 sleep 150 click left sleep 700
waitlog "TT reelgeom" 20 && echo "reel=open" >>"$r"
sleep 0.3

# Where the band lies, and the directions of K and D (degrees clockwise from 12).
set -- $(grep "TT reelgeom" "$log" | tail -n 1 | sed 's/^.*TT reelgeom //')
cx=$1; cy=$2; rad=$3
angle() { grep "TT letter $1 " "$log" | tail -n 1 | awk '{print $NF}'; }
ak=$(angle K); ad=$(angle D)
at() { awk -v cx="$cx" -v cy="$cy" -v r="$rad" -v a="$1" 'BEGIN { t = a * 3.14159265 / 180; printf "%.1f %.1f", cx + r * sin(t), cy - r * cos(t) }'; }

# A finger on K, held still 0.6 s (the scrub starts at 0.4 s), then round
# the band to D in 2-degree moves, a rest there, and lift.
path=""
a=$ak
while awk -v a="$a" -v d="$ad" 'BEGIN { exit !(a > d) }'; do
    a=$(awk -v a="$a" 'BEGIN { print a - 2 }')
    path="$path touch-move 0 $(at "$a") touch-frame sleep 20"
done
"$TT_FAKE" sleep 500 touch-down 0 $(at "$ak") touch-frame sleep 600 $path touch-move 0 $(at "$ad") touch-frame sleep 400 touch-up 0 touch-frame sleep 1500
grep "TT scrub on" "$log" | tail -n 1 | sed 's/^.*TT scrub on /scrubbed=/' >>"$r"
# Followed live: a name between K and D came to the marker before the lift.
sed -n '/TT scrub on/,/TT landed/p' "$log" | grep -q "TT marker \(Haruna\|Gwenview\|Filelight\|Elisa\)" && echo "followed=yes" >>"$r"
grep "TT landed" "$log" | tail -n 1 | sed 's/^.*TT landed /landed=/' >>"$r"
grep "TT marker" "$log" | tail -n 1 | sed 's/^.*TT marker /marker=/' >>"$r"
grep -c "TT activated" "$log" | sed 's/^/activated=/' >>"$r"
exit 0
SESSION
chmod +x "$home/session.sh"

# The nested session runs in a process group of its own, killed whole when
# it ends: nothing it started may outlive the test.
TT_HOME="$home" TT_APP="$APP" TT_QMLPATH="$QMLPATH" TT_MATRIX="$MATRIX" TT_FAKE="$FAKE" \
XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_RUNTIME_DIR="$home/runtime" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 LIBGL_ALWAYS_SOFTWARE=1 \
    setsid timeout 120 dbus-run-session -- kwin_wayland --virtual --width 1280 --height 800 --no-lockscreen \
    --exit-with-session "$home/session.sh" >"$home/kwin.log" 2>&1 &
session=$!
trap 'kill -TERM -- -"$session" 2>/dev/null' INT TERM
wait "$session"
kill -TERM -- -"$session" 2>/dev/null

echo "--- result"; cat "$home/result" 2>/dev/null
ok=1
check() { grep -q "$1" "$home/result" 2>/dev/null || { echo "FAIL: $2"; ok=0; }; }
check '^reel=open' "the long Apps menu did not open as a reel"
check '^scrubbed=K' "a finger held 0.6 s on K did not start a scrub there"
check '^followed=yes' "the reel did not follow the scrub live (no name between K and D came to the marker)"
check '^landed=D scrub' "lifting the finger at D did not land the reel on D"
check '^marker=Discover' "the reel did not come to rest on Discover, D's first name"
check '^activated=0' "the scrub picked an entry; it should only land on the letter"
if [ "$ok" = 1 ]; then
    echo "ok: a finger held on the letters' band scrubbed round it and landed the reel on D"
    exit 0
fi
echo "--- app"; grep -v "org.ticktock.input" "$home/app.log" 2>/dev/null | tail -n 30
echo "--- input"; grep "org.ticktock.input" "$home/app.log" 2>/dev/null | tail -n 25
echo "--- kwin"; grep -v '^dbus-daemon' "$home/kwin.log" | tail -n 10
exit 1
