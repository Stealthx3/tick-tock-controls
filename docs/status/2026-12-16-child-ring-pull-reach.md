<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-16: a child ring's pull reaches its notch on a small screen

## Found

Round 32, item 35 (integration): "child rings at zoom 2 and more on small screens: the pull's notch doesn't fit". Reproduced with the real engine (pie-engine main, after #123) on a 1366 × 768 screen, a pie summoned in the middle at zoom 2.21 (seven notches), its submenu opened as a child ring, Delete (a pull) pressed and pulled out, swung round to the nearest screen corner and on into it:

- The ring's rim is 604 px from the centre and the screen's farthest corner 784 px. The notch, 110 px at zoom 1, is 243 px at this zoom, so the pull snaps 847 px out: 63 px past any point the pointer can reach, in every direction.
- The slice stretches, but never snaps. A release in the corner only springs back. Nothing else is wrong: the right slice is grabbed, the ring turns with the pull, and the notch mark lies off screen along with the snap.

Cause: since the rotating pull, `ControlHost` passed `PullModel` no reach, relying on the engine to keep room for the whole notch in at least one direction. The engine does that for pies, fans and hollow rings (pie-engine#104, #123), but a child ring is centred on its pie and from some zoom on it is too large for the screen (pie-engine `docs/status/2026-12-16-pull-reach.md`, "Interface needs").

## Done

`ControlHost` passes `PullModel` the distance from the pie's centre to the screen corner farthest from it. The pull turns toward the pointer, so that is as far as the pointer can get. Where the whole notch fits there (every pie, fan and hollow ring, and child rings at lower zooms) nothing changes. Where it doesn't, the notch comes in to 2 px short of that corner, but never closer to the grab than `minNotchDistance` (48 px at zoom 1, scaled with the zoom), as `PullModel` already did for a screen edge. In the case above the notch is 178 px, the snap 782 px out, and a pointer thrown into the corner snaps it.

The trigger's pull (along the slice, unturned) uses the same shorter notch, so 1 on the trigger is still the snap.

## Where it now works and where it still doesn't

Measured on the engine's own layout (`layoutLevel`), the pie summoned at 441 places on each screen, at the zoom steps a person can reach (1.12 a notch):

| Screen | Ring | Zoom | Middle of the screen, before / now | Places failing, before / now |
|---|---|---|---|---|
| 1366 × 768 | 1st | 2.21 | fails / works | 9 / 0 |
| 1366 × 768 | 1st | 2.48 | fails / fails | 53 / 1 |
| 1366 × 768 | 1st | 2.77 | fails / fails | 137 / 19 |
| 1366 × 768 | 1st | 3.00 | rim off screen | 147 / 77 |
| 1366 × 768 | 2nd | 1.57, 1.76 | fails / works | 1, 19 / 0 |
| 1366 × 768 | 2nd | 1.97 and up | rim at or past the corner | 87 to 217 / 15 to 217 |
| 1920 × 1080 | 1st | 3.00 | fails / works | 3 / 0 |
| 1920 × 1080 | 2nd | 2.21, 2.48 | fails / works | 1, 19 / 0 |
| 1920 × 1080 | 2nd | 2.77, 3.00 | fails / fails | 87, 145 / 15, 53 |
| 2752 × 1152 | 2nd | 3.00 | fails / works | 3 / 0 |

Where it still fails, the room left past the rim is less than the notch's minimum (48 px × zoom), or the rim itself lies at or past the farthest corner, so the pull cannot start. How short a pull may get, or whether a child ring that large should be laid out differently, is a look and feel question, not settled here (see "Open").

## Tests

`renderer.controlhost`: `aChildRingPullReachesItsNotchOnASmallScreen` (the case above, every pointer position on screen; skips with an engine before #104). With the old `ControlHost` it fails: the snap lies 847 px out and the farthest corner 784. The whole `renderer.controlhost` suite passes with pie-engine and tick-tock-themes main on Arch (Qt 6.12.1). The plasma-free CI job does not build the renderer tests that need the engine; the integration build runs them.

## Open

- **For the maintainer:** the first child ring from zoom 2.48 on a 1366 × 768 screen, and the second from 1.97 there and from 2.77 on 1920 × 1080, still have no reachable notch in some or all places. The choices, each a look or feel decision: let the notch come in further than 48 px × zoom (a shorter pull is easier to set off by mistake); keep the minimum in plain pixels, not scaled by the zoom; have the engine lay a child ring out smaller, or as a node-chain pie, when it would not fit with the notch; or measure the pull from where the slice was grabbed, not from the rim.
- The notch's minimum (`minNotchDistance`, 48) stays a PLACEHOLDER.

## Interface needs

None. tick-tock-pie-engine's status asked for this ("passing the reach there would fix it"); no engine change is needed.
