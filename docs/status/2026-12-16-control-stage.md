<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-16 control-stage: a pie turns into its control, and back

Approved by the maintainer on 2026-12-16 ("Build the morph now actually."), as the motion study shows it. The last of the pull requests for it, after tick-tock-pie-engine#126 and tick-tock-themes#154, #155 and the one with `MorphSweep`. **This one turns it on.**

**Done**
- **`ControlStage`** replaces the copied repeaters, `ControlFold` and `ControlShift` for every control. Adding one takes its model and a few lines: `docs/control-views.md`.
- **All six controls** become what the study draws: the slice turns into the reel's marker, the dial's bar, the detent dial's arc, the pad's preset and the music control's progress. The wheel's hues, the ridges, the ticks and the music control's sectors unroll from it, the names fan out from the marker, Back swings out from the slice. Back plays it backwards.
- **The view is made one frame after the choice** (`FrameGate`), so the pie's ring keeps moving while this thread is busy with it. All the parts are moved by the render thread.
- **Any input finishes it at once:** pressing, turning, stepping, typing, zooming, selecting. Not a hover, a release or Back.
- **A cross-fade of 120 ms** with effects off, without the look's ring, from a list, and between the music control and its volume dial or the reel of its players. That reel has the pie's tick ring round it now.
- A control that closes with the whole pie still folds into its hub, now on the render thread.

**Changed on the way**
- Back no longer orbits out by itself when a control cross-fades; it is there with the rest.
- `ControlHost.backOrigin` is gone, with nobody left to read it; `openedFrom` is new (the pie's level the control replaced).
- `ControlBack` is the button alone; `ControlOrbit` places it.
- The reel computes its sizes from one moment's zoom. Its orbits were laid out twice at the end of each zoom otherwise.

**Tests**
- New, `renderer.morph` and `renderer.morph_software`: every control there and back, each input at 0, 100 and 250 ms, leaving at four moments, one control taking over from another, effects off, the music control's inner ones. With the ring it runs on Qt's null graphics backend with a real render thread; on the software renderer all of it is a cross-fade.
- `renderer.controlhost`: `aControlNearAnEdgeSaysWhereThePieIs` takes the place of the test that followed the old glide on this thread; `theHostSaysWhichPieAControlCameFrom` that of `backOrigin`'s.

**Measured** (the Dell's GPU, the real home pie with 233 apps, 3440x1440 at 1.25 and 120 Hz, medians of three runs):

| All apps, from the click | First frame | Longest gap | Frames dropped |
|---|---|---|---|
| 16 December, morning | 1153 ms | not comparable | 7 |
| with tick-tock-themes#155 | 641 ms | 10 ms | 0 |
| with this, and tick-tock-home-search#111 | **34 ms** | 21 ms | 2 |

Without tick-tock-home-search#111 the first frame still takes 589 ms: the home program makes a hidden copy of every app's icon in the step of the choice itself, before anything can move. The two dropped frames are the view being drawn for the first time. Back: first frame 45 ms, none dropped.

**PLACEHOLDER:** the music control and the detent dial are not in the study; they follow the dial's and the reel's. The frame gate gives up after 250 ms in a window that draws nothing.

**Interface needs:** tick-tock-themes with `MorphSweep` and `MorphPiece`; without them this module does not load.
