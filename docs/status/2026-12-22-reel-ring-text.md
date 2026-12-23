<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-22: the reel's tick ring is one object with the reel; its text is drawn as curves

## Asked

The maintainer: some of the A to Z reel's transitions still use separate objects for the tick ring, and it comes apart; and the reel's text is very jagged at 125 %.

## How it was looked at

`controls_reelframes` (new, `tests/reelframes.cpp`) films one transition of `tests/qml/MorphHarness.qml` (the real engine, Ember's look, ControlLayer) frame by frame: a QRhi readback after each frame on the render thread, as the smoothness notes say (`grabWindow()` disturbs the animators). Run in a headless nested KWin on the Dell's GPU (Intel HD 530), 1920×1080 at 120 Hz, scale 1.25, KWin's Scale effect off.

## The ring: what came apart, and why

The ring round the reel was tick-tock-themes' `reelRing`, drawn by the look in the PieView, apart from the reel (ControlLayer). It followed the reel's zoom (2026-12-16) but nothing else the stage does to the reel:

| Transition | Before |
|---|---|
| Fold into the hub (closed with the pie) | The ring stayed full size and faded on the pie's own close timing; the reel shrank into its hub alone. |
| Back | The ring went at once (the live level was no longer a reel); for two or three frames the brace and the dotted arc hung with no ring, until MorphRing drew it. |
| Back or closing with effects off, a control over the reel | The ring went at once while the reel faded out over 120 ms. |
| Coming in by a cross-fade | The ring was there at once, the reel faded in under it. |
| Coming in from the pie (MorphRing) | Together: MorphRing hands over in the frame it ends. |
| Zoom, the letters' slide and jump, the hub's name | Together. |

**Change.** ReelView draws the tick ring itself (`reelTickRing`), inside its zoomed item, as the look drew it (the theme's band, rim and ticks, at the reel's size at zoom 1): one object with the disc, the brace and the names, under the same transforms and opacity. The look leaves it out when ControlLayer sets tick-tock-themes' new `controlDrawsRing` (themes#193). While MorphRing has the ring (the look's `ringDrawn`), the view draws none. The players' reel going back to the music control keeps the old way (`ringHeld`): the look's ring under both.

**Test.** `renderer.morph` `theRingStaysWithTheReel`: `tests/ringwatch.h` reads the scene graph as each frame is drawn (animators included, public API only: an empty child item gets its node). In every frame where the reel shows and MorphRing does not, the ring must be drawn, its centre and inner edge within 0.5 px of the reel's, its opacity within 0.02. Rows: coming, Back, folded with the pie, zoomed, and coming, Back and closed with effects off. On main five rows fail (coming and coming with effects off: ring at 1 with the reel at 0.14; Back and Back with effects off: no ring in frame 0; the fold: ring 0.6 px larger, then more). With this branch and themes#193 all pass.

## The text

The reel's labels (letters, rim names, the hub's name and line, the sliding letter) used Qt Quick's default, distance-field text, which on the desktop uses **subpixel** anti-aliasing: colour fringes round every glyph, on a translucent surface at that (tick-tock-timepiece's TP-13 is the same finding; the home's process does not set `QSG_DISTANCEFIELD_ANTIALIASING`). Measured in the hub's name at 1.25: chroma up to 148 with the default, 11 with gray. Native text was looked at too: hinted and crisp at zoom 1, but drawn at its zoom-1 size and stretched by the zoom, and fringed as well.

**Change.** `renderType: Text.CurveRendering` on the reel's five Texts (Qt 6.7+): gray edges, exact under the zoom's scale, the fold, a letter's pulse and fractional positions, so nothing needs drawing again when a motion stops. The same chroma as gray distance fields at rest (11). On the software renderer nothing changes (it ignores the render type; identical pixels).

## Pictures

For the maintainer, in the planning folder (`Reel-ring-and-text-2026-12-22`), not in the repository: 2× crops of the text at rest before and after (Dell GPU and local software), frame strips of the fold into the hub, Back and reduced motion before and after (Dell GPU), and a before and after video of the fold.

## Not yet done

See the end of this note (filled in as the Dell runs finish).
