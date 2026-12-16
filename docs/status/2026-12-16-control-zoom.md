# 2026-12-16: controls zoom by one eased transform, with a zoom of their own

**Asked.** The maintainer, on pins round 30: "A-Z reel zoom is still incredibly laggy", and "Zoom values for controls should only affect the control that's been zoomed, not the pie."

**Found.** The reel took the pie's zoom directly: one jump a notch, where the pie eases to its new size. Each notch also laid the control out again: every control's controller took the new geometry, and with it the views' shapes and words.

Measurements on the real home (the Apps reel of 240, Ember, 3440×1440 at scale 1.25 and 120 Hz, on the Dell's GPU) are queued there and come in a follow-up entry.

**Done.**
- **One eased value, in ControlHost:** `shownZoom`, `shownRadius` and `shownCenter` ease to what the pie says, with the theme's `zoom` motion (240 ms ease-out in Ember) at the effects' speed, as the pie's own zoom. One signal, `shownChanged()`, once a frame while easing. A quick notch takes over from wherever the last one is.
- **Nothing is laid out on the way:** the controllers keep the geometry they had, and ControlLayer takes every control's view to the eased size with one transform (`ControlPlace`). 120 ms after the last ease the controllers take the new size, once. For the reel that shows nowhere: it draws at zoom 1 inside its own scale, and only words at their smallest size on screen are laid out again.
- **What is drawn is hit:** a pointer position goes through the same transform backwards, so hit testing is right in the middle of a zoom.
- **All controls alike:** dial, detent dial, color wheel, hub pad and reel. A control that closes in the middle of a zoom folds from the size it is drawn at.
- **A zoom of its own** (tick-tock-pie-engine#124): where the pie has `separateControlZoom`, ControlHost turns it on and takes the control's size from `controlZoom`, `controlRadius`, `controlHubRadius` and `controlCenter` on `controlGeometryChanged()`, without reading `levels`. With an older engine the control follows the pie's zoom as before, eased.
- **The theme's tick ring** follows the control frame by frame: ControlLayer sets `controlRingZoom` and `controlRingCenter` on the look that draws the pie (the host's `look`, else that of the PieView beside the layer for the same pie), and 0 once the control has closed. A look without them is left alone.
- The reel's ring reach grows with the reel in the core model, so Back and More no longer jump for a moment when a zoom settles.

**Tests** (`renderer.controlhost`, `core.reel`):
- `aZoomEasesAndRebuildsNothing`: a reel of 240 names, four zooms. Over all of them no shape is built again, and a word is laid out at most once a settled zoom. With the controllers taking every eased frame it fails.
- `inTheMiddleOfAZoomWhatIsDrawnIsHit`, `aControlsOwnZoomReadsNoLevels`, `theThemesRingFollowsTheControl`, `theRingGrowsWithTheReel`.

**Left to the animations thread** (integration): the dial's drawing by a transform, and names laid out again while the reel spins.

**Interface needs.** tick-tock-themes' `controlRingZoom` and `controlRingCenter` in the same pins round: with the engine's own control zoom, a ring that still follows the levels would stay at the pie's size. Additive in ControlHost: `shownZoom`, `shownRadius`, `shownCenter`, `shownScale`, `shownOffset`, `closingScale`, `closingOffset`, `zoomMs`, `zoomCurve`. The controllers' own geometry is the real one at rest, and the last settled one during a zoom.
