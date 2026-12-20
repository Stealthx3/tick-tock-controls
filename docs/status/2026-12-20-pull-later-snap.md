<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-20: the pull snaps later and harder, and sounds as it slides (branch feat/pull-later-snap)

The maintainer: "The destruct slice snap needs to happen later and be more abrupt, and a sound needs to apply to the sliding action."

## Done

| | Before | Now |
|---|---|---|
| The notch, past the rim at zoom 1 | 110 px | 150 px |
| The slice has given way just before it | 55 px (half) | 25 px (a sixth; `resistance` 5, was 1) |
| The snap's jump | 55 px in 280 ms | 125 px in 75 ms |
| In the frame that clicks | nothing yet; the flash rises over 80 ms | 45 % of the jump, the flash at its brightest |

All PLACEHOLDER for the motion studies.

- **Unsnapping:** the armed fill and the flash end in one frame, and the slice comes back with the pointer, with no leap, as before. The 4 px of hysteresis stay.
- **Reduced motion** keeps its own: at the notch in one frame, with no flash; the pulses are colour.
- **Unchanged:** resistance and shake grow to the snap and stop there, only a release while snapped runs the action, and the stretch ends at the notch.
- **The slide sounds.** `ControlLayer` tells the theme's player where the slice is on every move (`slide()`), and that it is over (`endSlide()`) in the same call as the snap, before the notch's click; also on release, on a cancel, back inside the rim and when the pie closes. Out of the snap again it goes on. It has the Controls volume. With a tick-tock-themes that has no `slide()` there is no sound, and nothing else changes.
- **A cancelled pull is let go at once.** After Esc, another gesture or coming back inside the rim, the slice stayed held for the 360 ms of its spring back: it stood still, went on shaking and then vanished. It now springs back, and a pull out again at once starts from the rim.
- **Screen readers** hear the pointer's way to the notch, not the tension, which would now stop at 17 % before the snap.

## Still within reach

With the real engine on a 1280x800 screen, a pie at the middle, at each edge, in a corner and near them, at zoom 0.5 to 3: every pull snaps. The whole 150 px fits up to zoom 2. At zoom 3 `PullModel` brings the notch in to the farthest corner, as before: 101 px at zoom 1 (303 on screen) from the middle, 149 from the top or bottom edge, and all 150 elsewhere. The least stays 48. A child ring at a high zoom is brought in sooner than at 110 px; where none is in reach (2026-12-16, "Open") has not changed, since that depends on the least.

## Tests

- `core.pull` at the new distances, and that the slice gives way at most a fifth.
- `renderer.controlhost`: `theSnapEndsAtTheNotchAndFollowsBack` (the jump and the flash in the call that clicks, and gone in the call that unsnaps), `aPullSlidesWithASound`, `theNotchIsReachableAtTheEdgesOfASmallScreen` (40 places and zooms).
- `e2e.pull-feel`: further out, and how far the slice gave way.

Passed on Ubuntu 26.04 (Qt 6.10.2) in the local container, the end-to-end test in a headless KWin. How it feels in the hand, and on a real GPU at 120 Hz, is not tested.

## Interface needs

Tests elsewhere pull a fixed distance and fall short of 150 px, or just reach it. They need these before the pins move (each also passes with 110 px):

- tick-tock-table `tests/e2e/pull.sh:11`: `PULL_NOTCH=150`.
- tick-tock-windows `tests/e2e/driver.py:418`: `NOTCH = 150`.
- tick-tock-context-pies `tests/e2e/session.sh:592`: `r <= 300` to `r <= 340` (and the comment in line 582).
- tick-tock-notifications `tests/e2e/session.sh`, Dismiss in the arrival's and the recall's pie: lines 331 (295 px from the pill, about 5 short) and 1003 (two and a half times the way to the slice), 60 px further out. Read, not run.
- tick-tock-shell `tools/sound/scenarios/controls.sh:28` and `:30`: `R + 150` to `R + 190`, and the new loop `glass-rim` among the sounds its report knows, if it counts loops.
