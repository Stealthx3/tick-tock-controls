#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The destructive pull's feel, end to end under the active look (Ember), in
# a headless nested KWin (kwin_wayland --virtual) at 3440x1440 (maintainer,
# 2026-12-10 and 2026-12-13): before the notch the drawn pull lags the
# pointer more and more (resistance), hardly giving way, and the red highlight
# shakes harder; at the notch it snaps hard (the maintainer, 2026-12-20), and snapped it is drawn at the notch, however far out
# the pointer goes, with no shake (the maintainer, 2026-12-16); brought back
# in it comes with the pointer, and let go there nothing happens; let go
# snapped, the action runs. The demo logs every frame of the pull
# (TICKTOCK_PULL_LOG): the pointer's stretch, the drawn stretch, snapped,
# and the highlight's sideways offset as shown.
#
# Usage: test-pull-feel.sh <tick-tock-controls-demo> <qml import path>
#                          <input matrix> <ticktock-fake-input> <menu.json>
# TICKTOCK_TEST_KEEP=<dir> keeps the logs there.
set -u
APP="$1"; QMLPATH="$2"; MATRIX="$3"; FAKE="$4"; MENU="$5"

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
TICKTOCK_PULL_LOG=1 QML_IMPORT_PATH="$TT_QMLPATH" TICKTOCK_INPUT_MATRIX="$TT_MATRIX" QT_FORCE_STDERR_LOGGING=1 \
    QT_LOGGING_RULES="org.ticktock.controls.debug=true" \
    "$TT_APP" "$TT_MENU" >"$log" 2>&1 &
pids="$pids $!"
waitlog "TT ready" 150 || { echo "ready=no" >>"$r"; exit 0; }
sleep 0.5
# The pie's centre and radius; Delete is the second of six slices, at 2 o'clock.
set -- $(grep "TT ready" "$log" | tail -n 1 | sed 's/^.*TT ready //')
cx=${3%,*}; cy=${3#*,}; R=$(printf '%.0f' "$4")
# path <from> <to> <step px> <ms a step>: along the slice, 60 degrees.
path() {
    awk -v cx="$cx" -v cy="$cy" -v a=60 -v from="$1" -v to="$2" -v step="$3" -v ms="$4" 'BEGIN {
        t = a * 3.14159265 / 180; s = (to >= from) ? step : -step
        for (d = from; (s > 0 ? d <= to : d >= to); d += s)
            printf " move %.1f %.1f sleep %d", cx + d * sin(t), cy - d * cos(t), ms
    }'
}
at() { path "$1" "$1" 1 0; }
# One: out past the notch (150 px) slowly (60 px a second), held snapped, then
# nearly twice as far out, brought back in to 30 px, out again to 110 and let go
# there: nothing.
"$TT_FAKE" $(at $((R * 6 / 10))) sleep 200 down left sleep 150 \
    $(path $((R * 6 / 10)) $((R + 190)) 1 16) sleep 400 $(path $((R + 190)) $((R + 270)) 1 16) \
    $(path $((R + 270)) $((R + 30)) 2 16) $(path $((R + 30)) $((R + 110)) 1 16) sleep 300 up left sleep 1200
grep -c "TT activated" "$log" | sed 's/^/activated_after_backing_out=/' >>"$r"
# Two: out past the notch and let go snapped: the action runs.
"$TT_FAKE" $(at $((R * 6 / 10))) sleep 200 down left sleep 150 \
    $(path $((R * 6 / 10)) $((R + 190)) 3 16) sleep 200 up left sleep 800
grep -c "TT activated" "$log" | sed 's/^/activated_after_snapped_release=/' >>"$r"
exit 0
SESSION
chmod +x "$home/session.sh"

# The nested session runs in a process group of its own, killed whole when
# it ends: nothing it started may outlive the test.
TT_HOME="$home" TT_APP="$APP" TT_QMLPATH="$QMLPATH" TT_MATRIX="$MATRIX" TT_FAKE="$FAKE" TT_MENU="$MENU" \
XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_RUNTIME_DIR="$home/runtime" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 LIBGL_ALWAYS_SOFTWARE=1 \
    setsid timeout 150 dbus-run-session -- kwin_wayland --virtual --width 2752 --height 1152 --scale 1.25 --no-lockscreen \
    --exit-with-session "$home/session.sh" >"$home/kwin.log" 2>&1 &
session=$!
trap 'kill -TERM -- -"$session" 2>/dev/null' INT TERM
wait "$session"
kill -TERM -- -"$session" 2>/dev/null

echo "--- result"; cat "$home/result" 2>/dev/null
# The frames of the first pull (up to its release).
awk '/TT pullframe/ { sub(/^.*TT pullframe /, ""); print } /TT activated|TT pull off/ { exit }' "$home/app.log" >"$home/frames"
awk '
    # d: the stretch the view draws (its `shown`).
    # p: the offset the last pulse set (its peak), which a frame may miss.
    { t = $1; s = $2; n = $4; k = $5; o = $6; d = $7; p = $8 }
    NR == 1 { n0 = n }
    # Before the first snap: the resistance and the shake.
    !snapped && k == 0 && s >= 0.5 * n && s < n { lagged += (d < 0.75 * s); half++ }
    # Short of the notch it has hardly given way: the snap is nearly all of it.
    !snapped && k == 0 && d > given { given = d }
    # Near the notch and far from it: the peak each pulse set (at least
    # 4 px x 0.6 near the notch), the largest offset shown and the mean. A
    # slow software-rendered session draws a pulse in one or two frames and
    # often misses its peak (CI showed 2.00 px); at 120 Hz each shows for
    # about seven frames. The shown offsets must still shake clearly harder
    # near the notch than far from it.
    !snapped && k == 0 && s >= 0.6 * n && s < n { nearN++; nearSum += o; if (o > nearMax) nearMax = o; if (p > nearPeak) nearPeak = p }
    !snapped && k == 0 && s > 0 && s < 0.3 * n { farN++; farSum += o; if (o > farMax) farMax = o; if (p > farPeak) farPeak = p }
    k == 1 && !snapped { snapped = 1; snapAt = t }
    # Snapped: no shake (once the last pulse has settled). The stretch ends
    # at the notch: no frame is drawn past it, and once there it stays, however
    # far out the pointer is (no clock: a slow runner plays the snap late).
    snapped && k == 1 && t - snapAt > 120 { held++; still += (o < 0.05) }
    snapped && d > most { most = d }
    snapped && k == 1 && s >= n { if (d > n - 0.05) there = 1; if (there) { past++; clamped += (d > n - 0.05 && d < n + 0.05); if (s > far) far = s } }
    # Brought back inside the notch, it is at the pointer on every frame.
    snapped && !out && s < ps { if (s < n) { back++; with += (d - s < 0.5 && s - d < 0.5) } }
    # Out again from part way: it goes on from there, moving no further than
    # the pointer does from one frame to the next, and falls behind it.
    snapped && k == 0 && s > ps + 0.01 { out = 1 }
    out && k == 0 && s > ps { again++; leaps += (d - pd > s - ps + 0.1 || d < pd - 0.1); behind = s - d }
    { ps = s; pd = d }
    END {
        printf "notch=%s frames=%d\n", n0, NR
        printf "lagged=%d/%d, gave way %.1f of %.0f px before the snap\n", lagged, half, given, n
        nearMean = nearN ? nearSum / nearN : 0; farMean = farN ? farSum / farN : 0
        printf "shake: near max=%.2f mean=%.2f peak=%.2f (%d frames), far max=%.2f mean=%.2f peak=%.2f (%d frames)\n", nearMax, nearMean, nearPeak, nearN, farMax, farMean, farPeak, farN
        printf "snapped frames=%d still=%d; at the notch=%d/%d (pointer to %.0f), furthest drawn=%.2f\n", held, still, clamped, past, far, most
        printf "brought back: with the pointer=%d/%d; out again: frames=%d leaps=%d, %.1f px behind at the end\n", with, back, again, leaps, behind
        ok = half > 5 && lagged == half && given > 5 && given < 0.2 * n && nearPeak >= 2.2 && nearPeak > farPeak && nearMax > 0.5 && nearMean > 2 * farMean && held > 5 && still == held && past > 5 && clamped == past && far > 1.7 * n && most < n + 0.05 && back > 5 && with == back && again > 3 && leaps == 0 && behind > 10
        print (ok ? "feel=ok" : "feel=bad")
    }' "$home/frames" | tee "$home/feel"

ok=1
check() { grep -q "$1" "$2" 2>/dev/null || { echo "FAIL: $3"; ok=0; }; }
check '^feel=ok' "$home/feel" "the pull's resistance, shake or snap is not as designed (see above)"
check '^activated_after_backing_out=0' "$home/result" "let go after coming back out of the snap, the action ran"
check '^activated_after_snapped_release=1' "$home/result" "let go snapped, the action did not run"
if [ "$ok" = 1 ]; then
    echo "ok: under the active look the pull lags the pointer, shakes harder toward the notch, snaps and stops at the notch without shaking, comes back in with the pointer, and runs only when let go snapped"
    exit 0
fi
echo "--- app"; grep -v "TT pullframe\|QSoundEffect" "$home/app.log" 2>/dev/null | tail -n 30
echo "--- kwin"; grep -v '^dbus-daemon' "$home/kwin.log" | tail -n 10
exit 1
