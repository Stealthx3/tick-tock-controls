# 2026-12-13: the reel's orbits and zoom

**Asked.** The maintainer, from the workstation (Ember, scale 1.25, 120 Hz): "For the A-Z reel, the orbits need highlight animations too, the orbits need some space between them and the tick-ring, the tick-ring isn't zooming with the rest of the control, and zoom is incredibly laggy."

**Done.**
- **Orbit highlights:** the reel model tracks which orbit is aimed (hovered, or held pressed on it) and pressed, and ReelController exposes `backAimed`, `backPressed`, `moreAimed` and `morePressed`. ControlBack takes `aimed` and `pressed`:
  - aimed, it tints with the accent, its edge thickens to 2 px and it grows 8%, in the theme's `aimFill` and `aimDrain` timings, as a pie slice does;
  - pressed, it dips 10% and flashes in the theme's `flash`, over half of `selectFlash`;
  - the palette is the fallback where a theme has no token.
  The other controls' Back keeps its look until their models report aim (its signal is now `activated`, the name `pressed` being the state).
- **Gap from the tick ring:** ReelView asks the theme where its ring ends (tick-tock-themes' `controlRingOuter(radius, zoom)`, on themes' zoom branch). It hands that to the reel model, which places Back and More with their edges `orbitGap` past it: 6 px at zoom 1, scaled with zoom, PLACEHOLDER. Hit testing and drawing use the same place. A theme module without the method leaves the old placement. The hand-off waits for the binding to settle, so no binding loop.
- **The tick ring not zooming:** Ember's ring, fixed by tick-tock-themes on their zoom branch.
- **Zoom lag (the reel's share):** ReelView draws at the reel's zoom-1 size inside one Scale about its centre, so a zoom changes that transform and nothing else: no shape rebuilt and no name laid out again. Font floors stay in screen pixels. The orbits are drawn in the same frame. The letters' faces are a constant list (`letterFaces`), read once instead of on every spin or zoom, and placed by angle.

**Measured** (Dell, headless nested KWin at 3440×1440, scale 1.25, Ember, the demo built RelWithDebInfo; qmlprofiler over five single notches and ten quick ones):

| GUI-thread QML per zoom notch | before | after |
|---|---|---|
| The reel (ReelView) | about 12 ms (133 ms over 11 notches) | about 0.7 ms (9 ms over 12) |
| Ember (ThemedLook, themes' share) | about 54 ms | about 61 ms (unchanged here; themes' zoom branch addresses it) |

Before, one binding (the More orbit's size, which pulled the rest along) took 7.8 ms a notch.

**Tests.**
- `core.reel`: `orbitsAreAimedAndPressed`; `orbitsKeepAGapOutsideTheRing` (at zoom 1 and 1.6, a press still lands on the orbit, and the fallback is the old place).
- `renderer.controlhost`:
  - `aReelZoomsByOneTransform`: a zoom scales the drawing by the zoom ratio while the band and hub keep their laid-out size, and Back is drawn where the model hit-tests it.
  - `reelOrbitsHighlightAndClearTheRing`: hover aims Back and thickens its edge; a press shows pressed until the pointer slides off; with the theme's method, the orbit's edge is outside the ring. It fails on a binding loop.
- Run against themes' zoom branch (with `controlRingOuter`) and against the integration build's themes (without it).

**Open points.** `orbitGap` and the highlight's amounts are placeholders. Ember has no orbit-specific tokens; the orbits borrow the slices' aim, flash and accent.

**Interface needs.** From tick-tock-themes: `controlRingOuter(radius, zoom)` (their zoom branch); used when present. ReelController gains `zoom`, `letterFaces`, the orbit states and `setRingOuter`; all additive.
