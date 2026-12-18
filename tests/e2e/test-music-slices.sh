#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The music control's slices as the GPU draws them (the maintainer,
# 2026-12-18: Volume was garbled by Qt's curve renderer): the music view's
# test slicesKeepTheirShape in a headless nested KWin, with OpenGL (Mesa's
# software one unless TICKTOCK_TEST_SOFTWARE_GL=0), at device pixel ratios
# 1, 1.25 and 2.
#
# Usage: test-music-slices.sh <controls_musicview_test>
# TICKTOCK_TEST_KEEP=<dir> keeps the logs and pictures there.
set -u
TEST="$1"
command -v kwin_wayland >/dev/null 2>&1 || { echo "SKIP: kwin_wayland is not installed"; exit 77; }
command -v dbus-run-session >/dev/null 2>&1 || { echo "SKIP: dbus-run-session is not installed"; exit 77; }

if [ -n "${TICKTOCK_TEST_KEEP:-}" ]; then
    home="$TICKTOCK_TEST_KEEP"; rm -rf "$home"; mkdir -p "$home"
else
    home=$(mktemp -d); trap 'rm -rf "$home"' EXIT
fi
mkdir -p "$home/config" "$home/runtime" "$home/shots"
chmod 700 "$home/runtime"

cat >"$home/session.sh" <<'SESSION'
#!/bin/sh
h="$TT_HOME"
for scale in 1 1.25 2; do
    QT_QPA_PLATFORM=wayland QT_SCALE_FACTOR=$scale TICKTOCK_TEST_NEEDS_GPU_API=1 TICKTOCK_RENDERER_SNAPSHOT="$h/shots" \
        "$TT_TEST" slicesKeepTheirShape >"$h/test-$scale.log" 2>&1
    echo "scale $scale: $?" >>"$h/result"
done
SESSION
chmod +x "$home/session.sh"

[ "${TICKTOCK_TEST_SOFTWARE_GL:-1}" = 0 ] || export LIBGL_ALWAYS_SOFTWARE=1
TT_HOME="$home" TT_TEST="$TEST" XDG_CONFIG_HOME="$home/config" XDG_RUNTIME_DIR="$home/runtime" \
    timeout 150 dbus-run-session -- kwin_wayland --virtual --width 1280 --height 1000 --no-lockscreen \
    --exit-with-session "$home/session.sh" >"$home/kwin.log" 2>&1

cat "$home/result" 2>/dev/null
for scale in 1 1.25 2; do
    grep -E "^(FAIL|PASS)|graphics:|Loc:" "$home/test-$scale.log" 2>/dev/null | sed "s/^/[$scale] /"
done
[ "$(grep -c ': 0$' "$home/result" 2>/dev/null)" = 3 ] && { echo "ok"; exit 0; }
echo "FAIL: a slice is drawn other than its sector (or the test did not run)"
exit 1
