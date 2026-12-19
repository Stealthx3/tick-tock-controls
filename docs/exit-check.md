<!--
SPDX-FileCopyrightText: Tick-Tock contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Exit check pre-run: the controls (plan task 7.6, 2026-12-04; re-run 2026-12-06 and 2026-12-11)

**Second pass, 2026-12-11** (Phase 7 after the audit), on main d5220e6 plus this PR, against the Dell's live build from every main (tick-tock-shell c856c39, pins round 24; engine 3d948ba, themes e8a4766, input 07e5e3e). Nested and headless KWin, under the Dell lock:
- `ctest --no-tests=error`: 15 of 15 pass. `renderer.controlhost` passes 77 of 77 with none skipped, including every release row and the rotating pull's cases.
- The 3 e2e scripts pass: `e2e.dial-volume`, `e2e.reel-scrub` (new since 12-06) and `e2e.atspi`.
- qmllint reports no warnings.
- Every row below still passes. The pull and reel rows changed in the audit's fix pass and are re-marked, with new hand checks 6 to 8.
- The two-finger-twist flake from 12-06 did not recur in these runs.

Re-run 2026-12-06 on main 17be10a plus the 7.1 accessibility change, on the Dell: `renderer.controlhost` and the other 13 `ctest` tests pass (14 of 14), the new `e2e.atspi` walk passes (docs/accessibility.md), and the lists below are unchanged. Known flake: `everyReleaseRowTurnsTheSameBinding` (touch screen: two-finger twist) failed about once in 200 runs and has no cause yet; it is a test timing issue to watch, not a failing row.

Done when (plan 5.4): one binding works unchanged with every input row in scope, and each control matches its plate.

Run on the Dell (Plasma 6.7.5): `scripts/dell-test.sh controls exit-check` (tick-tock-shell), 14 of 14. `e2e.dial-volume` was run by hand against the Dell's integration build, so against the controls pinned there, and passed. Rules win over plates; where no rule speaks, the plate stands.

## One binding, every release 1 input row

| Check | Proof | Result |
| --- | --- | --- |
| Mouse: wheel and drag round the rim | `renderer.controlhost` `everyReleaseRowTurnsTheSameBinding` (new; real Qt events through tick-tock-input's `PieInputArea` and its desktop matrix) | pass |
| Touchpad: two-finger scroll and twist | same, with a touchpad device and a rotate gesture | pass; hand check 1 |
| Keyboard: Up, Page Up | same | pass |
| Pen: tip round the rim | same, with a stylus device | pass; hand check 3 |
| Touch screen: finger round the rim, two-finger twist | same, with touch events | pass; hand check 2 |
| Real compositor and real volume (wheel, keys, rim, twist) | `e2e.dial-volume` | pass |
| The binding model gives every input the same value | `core.dial` `everyInputMovesTheSameBinding` | pass |

The release 2 controller is not in scope.

## Each control against its plate

From `docs/artbook-walk.md`; behavior is covered by `core.*` and `renderer.controlhost`.

| Control | Result |
| --- | --- |
| Dial | pass |
| Detent dial | pass: rule 2.11 (five sixths, with a gap) wins over the plate's full circle |
| Flip slices | not provable here: the pie's own slices, drawn by the engine and themes (their walks) |
| Color wheel | pass: a hue ring around a softness disc, each with its mark (maintainer, 2026-12-04: build the plate). `core.colorwheel` and `renderer.controlhost` `everyReleaseRowPicksHueAndSoftness` (every row picks hue and softness) |
| Pull past the rim | pass, 2026-12-11: the rotating pull (decision 17 refined, 2026-12-10). The pie turns toward the pointer, the pull lags on its resistance curve, then snaps. `core.pull` and `renderer.controlhost` `thePieTurnsWithThePull`, `aTriggerPullDoesNotTurnThePie`, `aPieAtTheBottomEdgePullsUpward`. 2026-12-13: the shake made visible (each pulse jumps, then settles over 60 ms), the snap stops resistance and shake, and only a release while snapped runs the action; 2026-12-16: the notch 110 px out (was 72), the stretch ends at the snap, and the slice follows the pointer back in. `e2e.pull-feel` checks it under the active look. The resistance and the shake's size are placeholders (motion studies); hand check 6 |
| Reel | pass (dotted arc and marker added); the hub names the marked item (rule 1.3) instead of "spin to scroll". 2026-12-11: the letters' band (approved mock-up, 2026-12-10) aims, pulses, sweeps and slides (from the press on, with no hold, since 2026-12-18). `core.reel` and `e2e.reel-scrub`; hand check 7 |
| Hub pad | pass, without the plate's drag trail (a motion frame) |
| Seek | not release 1 |

## Hand checks for the Dell test sheet

In the Tick-Tock session, open the volume dial.

1. Touchpad: scroll two fingers up, then twist them clockwise. Both should raise the volume, one tick per step. (With tick-tock-input's item 9.)
2. Touch screen, if attached: circle one finger round the rim, then twist two fingers. Clockwise raises the volume.
3. Pen, if attached: drag the tip round the rim clockwise. The volume rises.
4. Mouse wheel: one notch changes the volume by exactly one step (2%).
5. Color wheel (accent color): click and drag on the outer ring: only the hue changes. Click and drag in the inner disc: only the softness changes (whiter toward the hub). A drag keeps its part when it crosses over. Up and Down turn the hue; Left and Right the softness.
6. Pull past the rim (Remove on a widget's pie, or Delete): press the slice, drag out past the rim, then sideways.
   - The pie turns so the slice follows the pointer.
   - It stretches more slowly than the pointer, shaking harder toward the notch, then snaps.
   - Release past the notch: the action runs. Release before it: nothing runs, and the pie turns back.
   - Also try it on a widget near the bottom of the screen, pulling upward.
   - Does the resistance feel right? It's a placeholder.
7. A–Z reel (Apps): hover a letter, and it grows in the accent. Tap one, and the reel spins there. Press on a letter and slide round the band, with no wait: the hub shows each letter large, the reel follows, and release lands there. Slide on over the hub, Back and outside the pie, and let go there: it only lands on the letter. Turn the wheel or right-click on the way: nothing happens. Try it with the mouse, and with a finger if a touch screen is attached.
8. Screen reader (Orca on): pull a slice to the notch. Orca should say the slice's name with "release to confirm". In the reel, landing on a letter is spoken.

## Not part of "done when"

The haptic tick (check first) has no route to a Wayland client (`docs/status.md`). Back now orbits out from the chosen slice (needs the engine's `openedFromX/Y`, pie-engine#75).
