#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The A to Z reel's letters' band, end to end with the mouse and with a finger
# (the maintainer, 2026-12-18: the slide starts at once, with no hold): in a
# headless nested KWin (kwin_wayland --virtual), the controls demo opens its
# Apps menu as a reel. Pressed on K and moved, with no rest first, the
# pointer slides round the band to D, resting on each letter it crosses, and
# on outward past the rim, where it is let go: the reel lands on D, at
# Discover, and the pie stays open. On the way a wheel notch, a right-click
# and Ctrl and the wheel (mouse), or a second finger on the hub (touch), do
# nothing; after it, the wheel turns the reel again. KWin's fake-input
# protocol drives both; the demo logs where the band's letters lie.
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
# One fake input device for the whole session, as a computer keeps its
# mouse: the nested KWin has none of its own, and each $TT_FAKE call adds one
# and takes it away again, so the seat would gain and lose its pointer with
# every call (tick-tock-table#141, tick-tock-home-search#130).
"$TT_FAKE" sleep 600000 &
pids="$pids $!"
export QT_QPA_PLATFORM=wayland
h="$TT_HOME"; r="$h/result"; log="$h/app.log"
waitlog() { # waitlog <pattern> <tenths>
    for i in $(seq 1 "$2"); do grep -q "$1" "$log" 2>/dev/null && return 0; sleep 0.1; done; return 1
}
# QML_NO_TOUCH_COMPRESSION: Qt Quick merges the touch moves of one frame and
# sends them with the next frame. In shell CI's Arch container the demo drew no
# frames while the finger was down, so every move came at the lift, merged
# into one. With it, each move reaches the controls as KWin sends it, and the
# reel's own timer still has to follow it live; the frames drawn are logged.
QML_NO_TOUCH_COMPRESSION=1 QML_IMPORT_PATH="$TT_QMLPATH" TICKTOCK_INPUT_MATRIX="$TT_MATRIX" QT_FORCE_STDERR_LOGGING=1 \
    QT_LOGGING_RULES="org.ticktock.input.debug=true;org.ticktock.controls.debug=true" \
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
# at <direction> [times the band's radius]
at() { awk -v cx="$cx" -v cy="$cy" -v r="$rad" -v a="$1" -v k="${2:-1}" 'BEGIN { t = a * 3.14159265 / 180; printf "%.1f %.1f", cx + k * r * sin(t), cy - k * r * cos(t) }'; }

# From K round the band to D in 2-degree moves, the first one right after the
# press. The pointer rests 0.3 s on each letter with names it crosses, so each
# step's glide ends there. One fake-input run holds the press throughout: KWin
# lets go of it when the client leaves.
letters=$(grep "TT letter . present " "$log" | awk '{print $NF}' | tr '\n' ' ')
path() { # path <move command> <after each move>
    awk -v k="$ak" -v d="$ad" -v cx="$cx" -v cy="$cy" -v r="$rad" -v l="$letters" -v mv="$1" -v after="$2" 'BEGIN {
        n = split(l, at, " ")
        for (a = k - 2; a > d; a -= 2) {
            t = a * 3.14159265 / 180
            printf " %s %.1f %.1f %s sleep 20", mv, cx + r * sin(t), cy - r * cos(t), after
            for (i = 1; i <= n; ++i) if (at[i] < a + 1 && at[i] >= a - 1 && at[i] > d + 1) printf " sleep 300"
        }
    }'
}
# Outward from D, past the rim and the orbits.
out=$(at "$ad" 3)

round() { # round <name> <fake-input commands...>: the slide, then what it did
    name=$1; shift
    from=$(($(wc -l <"$log") + 1))
    "$TT_FAKE" "$@"
    tail -n "+$from" "$log" >"$h/$name.log"
    l="$h/$name.log"
    grep "TT scrub on" "$l" | head -n 1 | sed "s/^.*TT scrub on /$name.scrubbed=/" >>"$r"
    # Followed live: a name between K and D came to the marker before the
    # release. Every name that passed the marker meanwhile goes in the result.
    passed=$(sed -n '/TT scrub on/,/TT landed/p' "$l" | grep "TT marker " | sed 's/^.*TT marker //' | tr '\n' ' ')
    echo "$name.passed=$passed" >>"$r"
    grep "TT scrubframes" "$l" | tail -n 1 | sed "s/^.*TT scrubframes /$name.frames=/" >>"$r"
    echo " $passed" | grep -q " \(Haruna\|Gwenview\|Filelight\|Elisa\) " && echo "$name.followed=yes" >>"$r"
    echo "$name.landings=$(grep "TT landed" "$l" | sed 's/^.*TT landed //' | tr '\n' ',')" >>"$r"
    grep "TT marker" "$l" | tail -n 1 | sed "s/^.*TT marker /$name.marker=/" >>"$r"
    echo "$name.closed=$(grep -c "TT closed\|TT control none\|TT activated\|TT more" "$l")" >>"$r"
}

# The mouse: at D, a wheel notch, a right-click and Ctrl and the wheel (29 is
# left Ctrl) do nothing.
round mouse move $(at "$ak") sleep 300 down left $(path move "") move $(at "$ad") sleep 300 \
    scroll 15 sleep 100 click right sleep 100 keydown 29 scroll 15 keyup 29 sleep 100 \
    move $out sleep 300 up left sleep 1200
# After it the wheel turns the reel again.
from=$(($(wc -l <"$log") + 1))
"$TT_FAKE" sleep 300 move 900 600 sleep 200 scroll 15 sleep 800
tail -n "+$from" "$log" | grep "TT marker" | tail -n 1 | sed 's/^.*TT marker /after=/' >>"$r"

# A finger: at D, a second one comes down on the hub, moves and lifts. First
# the app gets a moment to hear of the touch screen, new with the client.
round touch sleep 500 touch-down 0 $(at "$ak") touch-frame $(path "touch-move 0" touch-frame) touch-move 0 $(at "$ad") touch-frame sleep 300 \
    touch-down 1 "$cx" "$cy" touch-frame sleep 50 touch-move 1 "$cx" "$(awk -v y="$cy" 'BEGIN { print y - 40 }')" touch-frame sleep 50 \
    touch-up 1 touch-frame sleep 100 touch-move 0 $out touch-frame sleep 300 touch-up 0 touch-frame sleep 1200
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
for how in mouse touch; do
    check "^$how.scrubbed=K" "$how: pressed on K and moved, no slide started there"
    check "^$how.followed=yes" "$how: the reel did not follow live (no name between K and D came to the marker)"
    check "^$how.landings=D scrub,\$" "$how: let go past the rim by D, the reel did not land on D, once"
    check "^$how.marker=Discover" "$how: the reel did not come to rest on Discover, D's first name"
    check "^$how.closed=0" "$how: the slide or its release picked, closed or opened something"
done
check '^after=' "after the slide the wheel did not turn the reel"
if [ "$ok" = 1 ]; then
    echo "ok: the mouse and a finger slid round the letters' band at once and landed the reel on D"
    exit 0
fi
echo "--- app"; grep -v "org.ticktock.input" "$home/app.log" 2>/dev/null | tail -n 30
echo "--- input"; grep "org.ticktock.input" "$home/app.log" 2>/dev/null | tail -n 25
echo "--- kwin"; grep -v '^dbus-daemon' "$home/kwin.log" | tail -n 10
exit 1
