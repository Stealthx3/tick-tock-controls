# 2026-12-13: a speed deadzone for the reel's momentum

**Asked.** The maintainer, from the workstation: "Momentum for the a-z reel needs a speed deadzone before it gets triggered. There are cases where a drag and release turns into unwanted momentum."

**Cause.** The release speed was the drag's average over its last 100 ms of samples, with a threshold of 3 items a second (54°/s):
- A drag held still for less than 100 ms before letting go kept its earlier speed, and flung.
- An ordinary slow drag was over that low threshold, and flung too.

**Done** (in the momentum model the reel and the dial share, so they still feel alike):
- **Speed:** taken over the last 80 ms up to the release, with the position at the window's start interpolated between events. It is in units a second (names, steps): the same at 60, 120 or 1000 events a second and at any screen scale.
- **Pause:** a pointer held still 60 ms before it lets go has no speed. Wobble within 0.05 units of the release point counts as still, so a jitter at the release does not fling.
- **Thresholds by input:** a mouse or touchpad drag needs 14 units a second to fling, a finger or pen 8. ControlHost passes its `input` (as tick-tock-input reports it) to the open reel or dial; an unknown input takes the higher bar.
- The values (`minFling`, `minFlingPointer`, `window`, `pause`, `still`) are PLACEHOLDER in `MomentumMetrics`, for the artbook and the motion studies.
- **Tests (`reel_test`):** `aSlowDragDoesNotFling`, `aPauseBeforeTheReleaseDoesNotFling`, `aFastFlickFlings`, `aJitterAtTheReleaseDoesNotFling`, `aMouseNeedsAFasterFlingThanAFinger`, and `theSpeedIsTheSameAtAnyEventRate`. `dial_test` checks that the dial shares the new numbers.

**Needed elsewhere.** tick-tock-home-search's `Home.qml` gives its ControlHost no `input`, so in the shell every drag takes the mouse bar. One line, `input: pieInput.input` on the ControlHost, lets a finger fling at the touch bar.

**Open points.** The values are guesses until the motion studies give a speed for "a fling" by input.

**Interface needs.** None; `ReelModel`/`DialModel::setPointerInput` and the new `MomentumMetrics` fields are additive.
