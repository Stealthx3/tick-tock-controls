<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-16 frame-clock: the reel moves in every frame

**Measured** (the Dell's GPU, the real home pie, 3440x1440 at 1.25 and 120 Hz, medians of three runs): the reel's spin showed 32 frames in 625 ms and missed 28, with both threads nearly idle (1 ms of work a frame). A jump to a letter missed 39.

**Cause:** the reel's spin, the dial's fling and the music control's motions ran on a 16 ms timer, coarse by default. It drifted against the screen and moved them in every third frame at 120 Hz.

**Done:** `FrameClock` ticks with Qt Quick's own animations, once for every frame. The motions are the same, worked out from the time that passed, as before.

**After** (the same runs): the spin shows 66 frames in 671 ms and misses none; the jump to a letter misses 2.

The pull keeps its timer: its pulses and shake were set by hand on the maintainer's device, and a change there is theirs to feel.

**Test:** `renderer.spinframes`: the reel moves once in each of Qt Quick's frames: 45 of 45, against 31 of 47 with the timer.

**Interface needs:** none.
