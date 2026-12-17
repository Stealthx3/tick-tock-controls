<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-17: zooming out resolves a child ring's pull; a zoom in the middle of a pull

## Asked

The maintainer, on round 32's item 35 (after #99): where a child ring's pull still cannot reach its notch (less than 48 px × zoom left past the rim toward the farthest corner), zooming the pie out must resolve it. A centred-only interaction for such screens, taken from TV mode, comes later.

## Checked, with the real engine and the real input area

Reproduced on a 1366 × 768 screen with pie-engine, tick-tock-input and tick-tock-themes main: a pie in the middle at zoom 2.48, Edit's child ring opened from the keyboard (the desktop's child rings are the keyboard's), Delete pulled with the mouse into the farthest corner. It doesn't snap. Then one notch out:

- **Every input that zooms works while the ring is open**: Ctrl and the wheel, Ctrl and a touchpad's two-finger scroll, Ctrl and minus, a touchpad pinch, a touch-screen pinch, and the gamepad's left trigger. Each takes the pie from 2.48 to 2.21.
- **What the ring becomes depends on the input in use.** Once the mouse has pulled, the mouse is the active input, and its layout (node chain) applies at the next zoom (audit LW-30: a change of layout waits for a submenu, Back or a zoom). So after every zoom but the gamepad's, Edit opens again as a pie of its own, smaller and whole (here a half fan by the right edge). The gamepad's trigger makes the gamepad the input again, so there the ring stays a ring, smaller (rim 676 to 604 px).
- **A pull that starts after the zoom uses the new zoom**: `ControlHost` makes the pull's reach and notch when the pull starts. The same pull into the farthest corner now snaps and confirms Delete, in all six cases. This already held on main; nothing needed changing for it.
- **A pull under way when the zoom came was wrong.** It kept the old centre, rim and notch. The slice was drawn where the ring no longer was, and on the next move the pie turned it toward the pointer as seen from the old centre (by 173° where the ring had become a pie). If the slice was let go early there, the pie took the release at the old Delete's place, which in the new pie is Copy: **a cancelled pull of Delete ran Copy.**

## Done

A pull under way when the pie is laid out again (a zoom, a change of layout) is measured again on the new level, with the slice still in hand. It is grabbed at the new rim, and the reach and notch are taken at the new zoom. The pointer stays where it is: if it is already past the new notch, the slice snaps at once (the one click). If it is inside the new rim, the next move lets the slice go, as a pull brought back inside its grab always does. The pie turns the slice to the pointer again. A trigger pull keeps how far the trigger is in, as a share of the new notch. If the slice is no longer there, the pull springs back. Nothing new is drawn and no hint is added.

## How far to zoom out

The highest zoom at which a child ring's pull works again from every place on the screen (the engine's own layout, a pie summoned at 441 places a screen). Below these zooms every place works at every zoom, so zooming further out never breaks it again. The middle of the screen is always the last to work. No place is left that no reachable zoom fixes.

| Screen | Ring | Fails from (some place) | Works everywhere at or below | From zoom 3, notches out |
|---|---|---|---|---|
| 1366 × 768 | 1st | 2.48 (1 notch: 2.21) | 2.44 | 2 (2.39) |
| 1366 × 768 | 2nd | 1.97 | 1.76 | 5 (1.70) |
| 1920 × 1080 | 1st | never | 3.00 | 0 |
| 1920 × 1080 | 2nd | 2.77 | 2.48 | 2 (2.39) |

From the zoom steps a person reaches from 1 (1.12 a notch): on 1366 × 768 one notch out from 2.48, two from 2.77, and from the limit 3.00 two notches. The second ring needs 1.76 or less, which is one to five notches out depending on where it started. On 1920 × 1080 the second ring needs one notch out from 2.77, and two from 3.00. Where the ring becomes a pie (the mouse in use, above), one notch out is always enough, at any zoom: pies keep room for the notch.

## Tests

`renderer.controlhost`, with tick-tock-input's `PieInputArea` (the integration build; they skip without it):

- `aChildRingPullWorksAfterZoomingOut`: six rows, one for each input that zooms. A pull into the corner at 2.48 doesn't snap; zoomed out a notch by the input, the ring smaller (a ring still only for the gamepad), the same pull snaps and confirms Delete. It passes on main too: item 35's first two points already held.
- `aZoomInTheMiddleOfAPullMeasuresItAgain`: the wheel (the ring becomes a pie) and the gamepad (the ring stays), each going on into the corner or let go early. With main's `ControlHost` all four fail (old centre and rim kept; letting go early ran Copy).
- `aTriggerPullFollowsAZoom`: the trigger half in, a zoom out, then all the way and let go: Delete confirms. With main it fails (old rim).

The whole `renderer.controlhost` suite passes with pie-engine, themes and input main on Arch (Qt 6.12.1).

## Not checked

The Dell (real input, the feel of a slice that snaps because of a zoom). The ring turned into a pie while held was checked in the engine's layout and the test only, not seen.

## Open

- **For the maintainer:** after a zoom with the mouse in use, the keyboard's child ring opens again as a pie of its own, not as a smaller ring (the existing rule that a change of input's layout waits for a submenu, Back or a zoom). The pull works there at any zoom. If the ring should stay a ring at a zoom, that is the pie engine's layout rule (LW-30) and a decision.
- The centred-only interaction from TV mode (later, the maintainer).

## Interface needs

None.
