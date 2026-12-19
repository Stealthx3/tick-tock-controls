# 2026-12-18: the A to Z reel's letters slide at once (round 37)

The maintainer, 2026-12-18: no press and hold before sliding round the reel's inner ring; press there and slide to any letter, and nothing else interferes until the release. This replaces the 0.4 s hold of the mock-up approved on 2026-12-10.

## Done
- **Core** (`ReelModel`): a press on the band slides from its first move. `slideSlop`, 4 px at zoom 1 (PLACEHOLDER), tells a tap with an unsteady hand from a slide; reaching another letter slides at once. `slideDeadZone`, 0.35 of the hub's radius (PLACEHOLDER): nearer the center the letter stays. `cancel()` lands a slide on its letter. `bandHeld()` is new; `holdDelay`, `holdSlop`, `holdProgress()` and `busy()` are gone.
- **A tap** is any press let go without sliding, however long it was held.
- **`ControlHost.ownsPointer`** (new, with a change signal): true from a press on the band to its release. Meanwhile only that pointer's moves and release, `back()` and `dismiss()` do anything. The wheel, twists, keys, the stick, zoom, Enter, More and typed letters do nothing (`typeLetter()` says it took the letter, so the host starts no search).
- **The release** lands the reel and nothing more, wherever it is. The hover then comes from where the pointer is; a lifted finger hovers nowhere.
- **The view**: the filling ring is gone; the ring at 55% shows while sliding (`reelSlideRing`). `ReelController.holdProgress` is gone.

## What the controls cannot see
The input layer turns a right-click, a second finger and a still touch into `back()`, a release and the item's context. It holds them back while the controller says `ownsPointer`: tick-tock-input `feat/controller-owns-pointer`. Home's wrapper passes the property on, and the Timepiece's own click rules over an open pie step aside (both `feat/reel-slide-owns-pointer`). Each works without the others.

A pinch or twist whose first finger lands on the letters does nothing on the reel now: from that press on, the pointer is the slide's. Both fingers landing in the same instant, or the first one anywhere else, work as before.

The pie engine needed no change: with a control open, ControlHost passes it no pointer, and it ignores a release whose press it did not see.

## Tests
- `core.reel`, `renderer.controlhost` and `e2e.reel-scrub` (the mouse, then a finger: K to D with no rest first, a wheel notch, a right-click and a second finger on the way, let go outside the pie).
- `renderer.controlhost` now has a config folder of its own. Before, its zooms were remembered in the `ticktockrc` of whoever ran it: each run made that person's reel larger (`[Pie][Zoom] control/a-z-reel`, up to 3) and their home pie and music control smaller.

## Interface needs
None open.
