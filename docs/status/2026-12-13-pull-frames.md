# 2026-12-13: pull performance

**Asked.** The maintainer, from the workstation's release candidate test: "Performance during the pie rotation and destructive pull need to be vastly improved." Their screen is 3440×1440 at 120 Hz, scale 1.25, on an RTX 4090. The target is a steady 120 fps, with no frame over 8 ms in the pull.

**Profiled.** Dell, headless nested KWin, a 3440×1440 surface, Ember's look, the demo built RelWithDebInfo. Two scripted pulls: one out past the rim, round 140° and back, let go early so it eases back; one straight past the notch, let go so it confirms. Each was measured with QSG_RENDER_TIMING, frame intervals from the demo, and qmlprofiler.
- **Render thread:** cheap. The renderer took 0 ms at the median and 4 ms at most; sync took 0 ms.
- **GUI thread, the first pull:** QML ran 1087 ms of the pull's 1580 ms.
  - 955 ms of it (88%) was Ember's look rebuilding the pie (`ThemedLook` `sync`) on each `PieController.levels` change: 7.2 ms for each of 133 pointer moves. The placeholder look takes 10 to 12 ms. This is the engine's and the themes' to fix: the engine's ring-turn transform keeps the turn out of `levels`.
  - The controls' share was about 100 ms (0.7 ms a move): ControlLayer's lookup of the last level for the pull (53 ms), the unknown-control fallback re-reading `levels` while hidden (39 ms), and PullView's bindings (12 ms). PullView's own geometry work was within 1 ms per frame.
- **No stalls.** The early runs showed 270 to 870 ms gaps between frames at each pull's start. A 5 ms timer in the demo found the GUI thread never blocked over 50 ms during a pull, under either look (only at start-up). The gaps were stretches where nothing on screen changed, so no frame was drawn.
- **Limits of the Dell test:** the headless output runs at 60 Hz, so per-frame work is the measure, not the frame rate. The client got DPR 1 on a 3440×1440 surface: the right pixel count, but not the fractional scale.

**Done (controls' share).**
- PullView draws its shapes unturned, in items at the pie's centre that rotate with it. A turn at a constant stretch now moves a transform and rebuilds no geometry. The words stay upright and are positioned as before.
- The pull's turn adds the engine's `ringTurn` when it turns the ring by a transform (`ringTurnTransform`, `ringTurnLevel`). With an older engine those properties are missing, and the turn is `levels[].rotation` as before.
- ControlLayer reads `levels` once per change for the pull. The unknown-control fallback reads them only while such a control is up.
- The reel's Back and More orbits read the reel null-safe: More's Loader logged "Cannot read property … of null" as the reel was torn down (home-search's report).
- The demo takes an optional menu file and logs frame times with `TICKTOCK_FRAME_LOG=1`, for profiling.
- `thePieTurnsWithThePull` checks that the rotating frame draws where the turned drawing did.

**Before and after (controls' share, the same pull, Ember, engine main).** QML on the GUI thread per pointer move:
- ControlLayer's level lookups: 0.69 ms before (91 ms over 133 moves); 0.11 ms after (16 ms over 143 moves). The fallback no longer runs.
- PullView's bindings: about 0.09 ms, unchanged.
- PullView's geometry: within 1 ms per frame both ways, measured by polish. A turn at a constant stretch no longer rebuilds it.

Frame intervals are unchanged with engine main and Ember: Ember's rebuild takes 7.2 ms per move until themes adopts the ring-turn transform.

**Next.** Profile again once the engine's ring-turn transform and the themes change land (the main cost). Then check that `ringTurn` reaches the pull under Ember, with a test.

**Open points.** No device with a 120 Hz output and a fractional scale was available here. The 8 ms target is checked as per-frame work.

**Interface needs.** From tick-tock-pie-engine: `PieController.ringTurn`, `ringTurnLevel` and `ringTurnTransform`, as integration described. This PR reads them when present.
