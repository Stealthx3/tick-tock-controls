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
| Back, built without Qt Shader Tools (no MorphRing: a cross-fade) | The ring went at once (the live level was no longer a reel); the brace and the dotted arc hung with no ring while the reel faded out. The Dell's films are of such a build. |
| Back or closing with effects off, a control over the reel | The ring went at once while the reel faded out over 120 ms. |
| Coming in by a cross-fade | The ring was there at once, the reel faded in under it. |
| Coming in from the pie, and Back to it, as a ride (MorphRing; needs Qt Shader Tools) | Together: MorphRing hands over in the frame it ends. |
| Zoom, the letters' slide and jump, the hub's name | Together. |

**Change.** ReelView draws the tick ring itself (`reelTickRing`), inside its zoomed item, as the look drew it (the theme's band, rim and ticks, at the reel's size at zoom 1): one object with the disc, the brace and the names, under the same transforms and opacity. The look leaves it out when ControlLayer sets tick-tock-themes' new `controlDrawsRing` (themes#193). While MorphRing is on screen (the look's new `morphRingShown`; an older look: `ringDrawn`), the view draws none, and takes the ring over in the frame MorphRing goes. The players' reel going back to the music control keeps the old way (`ringHeld`): the look's ring under both.

**Test.** `renderer.morph` `theRingStaysWithTheReel`: `tests/ringwatch.h` reads the scene graph as each frame is drawn (animators included, public API only: an empty child item gets its node). In every frame where the reel shows and MorphRing does not, the ring must be drawn, its centre and inner edge within 0.5 px of the reel's, its opacity within 0.02. Rows: coming, Back, folded with the pie, zoomed, and coming, Back and closed with effects off. On main, with Qt Shader Tools (Arch image, Qt 6.12.1: the ride), three rows fail: the fold (the ring 0.6 px larger in frame 8, then more), coming with effects off (the ring at 1 with the reel at 0.14) and Back with effects off (no ring from frame 0); without them (Ubuntu image, Qt 6.10) five, coming and Back too, which are cross-fades there. With this branch and themes#193 all rows pass on both, three runs in a row on Arch. A first version of the probe read the GUI thread's visibility and saw a one-frame gap at the ride's end that was not drawn: it reads visibility from the scene graph now (opacity 0).

## The text

The reel's labels (letters, rim names, the hub's name and line, the sliding letter) used Qt Quick's default, distance-field text, which on the desktop uses **subpixel** anti-aliasing: colour fringes round every glyph, on a translucent surface at that (tick-tock-timepiece's TP-13 is the same finding; the home's process does not set `QSG_DISTANCEFIELD_ANTIALIASING`). Measured in the hub's name at 1.25: chroma up to 148 with the default, 11 with gray. Native text was looked at too: hinted and crisp at zoom 1, but drawn at its zoom-1 size and stretched by the zoom, and fringed as well.

**Change.** `renderType: Text.CurveRendering` on the reel's five Texts (Qt 6.7+): gray edges, exact under the zoom's scale, the fold, a letter's pulse and fractional positions, so nothing needs drawing again when a motion stops. The same chroma as gray distance fields at rest (11). On the software renderer nothing changes (it ignores the render type; identical pixels).

## Pictures

For the maintainer, in the planning folder (`Reel-ring-and-text-2026-12-22`), not in the repository: 2× crops of the text at rest before and after (Dell GPU and local software), frame strips of the fold into the hub, Back and reduced motion before (Dell GPU) and before and after (local container, llvmpipe), a before and after video of the fold at a quarter speed (local), and the text at 1.0, 1.5 and 2.0 (local).

## Smoothness

On Qt's null backend (paced at 8 ms a frame, three runs each, same on any machine; `controls_reelframes --time`, Ubuntu image), before and after:

| | frames | frames that built a shape or text again | most in one frame |
|---|---|---|---|
| open | 22 / 22 | 4 of 21 / 4 of 21 | 36 / 36 |
| Back | 26 / 26 | 2 of 25 / 2 of 25 | 2 / 2 |
| fold into the hub | 36 / 36 | 0 / 0 | 0 / 0 |
| zoom (2 notches in, 2 out) | 34 / 34 | 0 / 0 | 0 / 0 |
| letters' slide | 62 / 61 | 21 of 61 / 18 of 60 | 10 / 5 |
| letter jump | 22 / 22 | 0 / 0 | 0 / 0 |

No frame is lost; nothing more is built during motion. The one frame in which the reel's view is first drawn (hidden, before it comes in) takes about 4 ms more on the render thread there (the curves of the text are built once). In a nested KWin on llvmpipe (software OpenGL), 120 Hz: open, Back and the fold missed no frame after, the longest gap 9 to 10 ms. Not measured yet on the Dell's GPU (below).

## Tests

- Arch image (Qt 6.12.1, with Qt Shader Tools): every `tick-tock-controls.renderer|core` test and every `tick-tock-themes` test pass, run one at a time. `themes.plasma.boot_splash` fails as the container's non-root user only (fontconfig has no writable cache there) and passes as its root; it does not load the look.
- Ubuntu image (Qt 6.10.2, no Qt Shader Tools, no Qt Quick private headers): every `tick-tock-controls.renderer|core` test and the 40 `tick-tock-themes` tests pass, run one at a time. Run four at a time, `renderer.morph` and `renderer.spinframes` failed on timing: they are not to be run in parallel.
- The Dell (Qt 6.11, GPU): `renderer.morph`'s new rows, before the hand-off on `morphRingShown`.

## Not yet done

- **The Dell went off the network** at about 18:05 PST and had not come back by 19:00: the "after" films and the text crops on its GPU, and the frame times on its GPU, are still to be made. Its folder is `~/tt-work/reel-ring-text` (all eleven sources, `build.sh`, `film.sh`, `after.jobs`, `timing.jobs`). The Dell's build seems to have no Qt Shader Tools (its films show no ride): check its `c.log` before filming the ride there.
- Ready for review once those pictures are in the folder.
