<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-22: the AT-SPI walk compares roles, not role names (branch fix/atspi-role-match)

`tick-tock-controls.e2e.atspi` has failed in the nightly (KDE neon unstable) since at least 2026-12-16: Back, Mute, Open … and More were "missing" from the dial's and the reel's trees, although the printed trees showed them.

## Cause

The walk (`tests/e2e/atspi-controls.py`) compared `get_role_name()` with the role a check names. That text is at-spi2-core's, not ours, and it changed: for the push-button role, at-spi2-core 2.52 (Ubuntu 24.04, which KDE neon's images are built on) says "push button", 2.60 and later (Ubuntu 26.04, Arch) say "button". The controls are push buttons on both. Nothing in the controls was wrong: an environment difference (neon's old base), which the test should not have depended on.

## Done

- The walk compares `get_role()` (the `Atspi.Role` value) with the role a check names. A ROLE is the role's own name ("list item", "dial", "panel") or "button" for `PUSH_BUTTON`; an unknown name exits 2. The printed tree still shows at-spi2-core's names.

## Tests

- In the whole shell with this branch: `e2e.atspi` passes on KDE neon unstable (KWin of 2026-12-21, at-spi2-core 2.52) and on Arch (Plasma 6.8.4, Qt 6.12.1, at-spi2-core 2.62), headless KWin in local containers.
- Still fails when the product is broken: with the Back control's role made `Accessible.StaticText`, "present: button:Back" (and the reel's More, the same control) fail on both.

## Open points

- The same comparison by name is in tick-tock-pie-engine (`atspi-walk.py`), tick-tock-notifications (`atspi-notifications.py`) and tick-tock-table (`test-atspi.sh`). They pass on neon today because the roles they check have the same name in both versions; an `--absent`-style check by name would pass whatever the tree held.
