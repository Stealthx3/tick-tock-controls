# 2026-12-16: the theme's tick ring really follows a control's zoom

**Found** while measuring the real home with #90: the ring round the reel did not follow the eased zoom. It stood at the size the reel was going to while the reel glided there.

**Cause.** ControlLayer asked whether a look has `controlRingZoom` and `controlRingCenter` by comparing their values with `undefined`. tick-tock-themes#150 starts `controlRingCenter` as `undefined`, so the layer took it for a look without them and set neither. #90's test used a stand-in look whose centre started as a point, and the themes branch it was run against was not #150's.

**Done.**
- ControlLayer asks the look for each property by name, not by value, and sets each on its own.
- With no control open both go back to "not set": 0 and `undefined`.

**Tests** (`renderer.controlhost`): `whatIsDrawnZoomsTogether` puts the real engine, Ember's look and ControlLayer together and measures what is drawn in every frame of a zoom's ease, in the middle of the screen and near an edge:
- the reel: the ring's inner edge is the reel's rim, and their centres are one;
- the music control, which draws its own ring: at ControlHost's eased size and place.

With #90's ControlLayer the two reel cases fail in the first frame (reel 236, ring 371). It skips where the themes module or the engine is older than #150 and #124. The stand-in look in `theThemesRingFollowsTheControl` now starts as #150's does.

## The reel's zoom in the real home

The Apps reel of 233, Ember, 3440×1440 at scale 1.25 and 120 Hz, the Dell's GPU, real Ctrl and wheel events.

| | pins round 30 | #90 with pie-engine#124 |
|---|---|---|
| One notch, GUI thread blocked | 370 to 423 ms | 0.5 ms |
| What is seen | one jump, when the block ends | 27 frames over about 210 ms, at most 3 px apart |
| Eight quick notches, until at rest | 4.4 s | 0.95 s |
| Render thread in a frame (sync, render) | up to 9 and 2 ms | up to 0.8 and 3.4 ms |

The block is mostly not the controls': home-search keeps a hidden copy of every slice of the newest level for its search and built all of them again on every change of the pie (its own finding, 395 of 447 ms at the reel's opening). Seen from here: with home-search's newer build and everything else as in round 30, the block at a notch fell to about 20 ms, and ThemedLook's rebuild of the level followed, some 200 ms each in the trace. With a zoom of its own the pie does not change at a notch, so neither happens.

These runs had a themes module without the ring's properties; the ring is checked by the test above, and in the home by a run still queued on the Dell.
