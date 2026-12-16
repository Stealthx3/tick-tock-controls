# 2026-12-16: a deeper pull that ends at the snap

## Decision

The maintainer, on the workstation with pins round 30 (Ember, scale 1.25, 120 Hz), refining 2026-12-13: "The destructive pull field seems a bit shallow, and the stretch animation should stop at the click and not extend past that. It should still follow a mouse that pulls it back to center". The click is the snap.

Unchanged from 2026-12-13: only a release while snapped runs the action; no resistance and no vibration while snapped; both resume once unsnapped; reduced motion pulses the colour.

## Done

- **Deeper:** the notch is 110 px past the grab at zoom 1 (was 72), and never less than 48 (was 32) where a screen edge brings it in. Both scale with the zoom. PLACEHOLDER.
- **Resistance 1 (was 1.5), PLACEHOLDER:** at 110 px and 1.5 the slice was drawn 44 px out just before the snap and jumped 66. At 1 it is drawn 55 px out and jumps 55. At half way it still lags the pointer by 18 px (72 px at 1.5: 15 px), and no frame of the snap moves further than it did.
- **The stretch ends at the snap:** snapped, the slice is drawn at the notch however far out the pointer goes, and still turns with it. The snap eases out and ends at the notch (`OutCubic`, was `OutBack`, which passed it).
- **It follows the pointer back:** inside the notch the slice is at the pointer, to the rim, where it meets the resistance curve. It cannot meet the curve earlier: the curve is behind the pointer everywhere before the rim, so the slice would have to move faster than the pointer.
- **Out again from part way** it goes on from where it is and gains what the curve gains, so it is resisted again with no jump.
- **The snap is now a lag that runs out, not an animation of the stretch:** a pointer that turns back while it plays is followed with no leap.
- **The fill** is at its strongest only while snapped. The slice can now be drawn near the notch without being armed, and letting go there does nothing, so the fill must not look armed.

A gamepad trigger eased back past the hysteresis takes the slice to its new place at once, as a pointer does (before, it eased there).

## Smoothness

The rotation is unchanged. Same method as `2026-12-13-pull-frames.md`: the Dell's GPU, 3440×1440, Ember, RelWithDebInfo, the same two scripted pulls, three runs each of main (f85d33c) and this branch (227f161).

| | main | this branch |
|---|---|---|
| Frame interval, first pull: median / p95 (60 Hz display) | 16.7 / 17.4 to 17.9 ms | 16.7 / 17.3 to 18.3 ms |
| Frame interval, pull to the snap: median / p95 | 16.7 / 17.4 to 17.9 ms | 16.7 to 16.8 / 17.6 to 17.9 ms |
| Render thread, sync and render: median / p95 | 0 / 0 to 1 ms | 0 / 1 ms |
| GUI-thread QML over the first pull (1.58 s) | 103 ms | 106 ms |

## Tests

- `core.pull`: `snappedItIsDrawnAtTheNotchWithNoPulses` (two zooms, far out, turning), `broughtBackItComesInWithThePointer` (three zooms and step sizes), `outAgainFromPartWayItGoesOnWithoutAJump` (5000 random moves: never further than the pointer moved, never past it, never behind the curve), `notchStaysOnScreen` (the same over a shorter way).
- `renderer.controlhost`: `theSnapEndsAtTheNotchAndFollowsBack` (the view's own stretch, with motion on, and a pointer that turns back while the snap plays).
- `e2e.pull-feel`: the pointer goes to twice the notch, back in, and out again part way. No frame is drawn past the notch, every frame on the way back is at the pointer, and none leaps going out again. These checks use no clock, so a slow runner does not change them.

## Interface needs

tick-tock-pie-engine keeps room on screen for the pull (`Metrics::pullReach`): 120 px, asked of that thread by integration. Both are pinned together. Until then a notch near a screen edge can lie off screen.
