#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The night light binding against a real KWin: a nested kwin_wayland
# --virtual on a private session bus and config folder runs the test's
# againstARealKWin case (TICKTOCK_REAL_NIGHTLIGHT=1). Exit 77 skips.
#   nightlight-real.sh <nightlight test program>
set -u
TEST="$1"
command -v kwin_wayland >/dev/null 2>&1 || { echo "SKIP: kwin_wayland is not installed"; exit 77; }
home=$(mktemp -d); trap 'rm -rf "$home"' EXIT
mkdir -p "$home/config" "$home/runtime" "$home/data"
chmod 700 "$home/runtime"
cat >"$home/session.sh" <<SESSION
#!/bin/sh
TICKTOCK_REAL_NIGHTLIGHT=1 QT_QPA_PLATFORM=offscreen "$TEST" againstARealKWin >"$home/test.log" 2>&1
echo \$? >"$home/status"
SESSION
chmod +x "$home/session.sh"
XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_RUNTIME_DIR="$home/runtime" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 LIBGL_ALWAYS_SOFTWARE=1 \
    timeout 90 dbus-run-session -- kwin_wayland --virtual --width 800 --height 600 --no-lockscreen \
    --exit-with-session "$home/session.sh" >"$home/kwin.log" 2>&1
cat "$home/test.log" 2>/dev/null
status=$(cat "$home/status" 2>/dev/null || echo 1)
[ "$status" = 0 ] || { echo "--- kwin.log"; tail -20 "$home/kwin.log"; }
exit "$status"
