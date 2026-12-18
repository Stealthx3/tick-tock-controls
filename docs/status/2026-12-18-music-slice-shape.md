# 2026-12-18: the music control's slices keep their shape on the GPU (round 35)

The maintainer saw the music control's Volume slice drawn garbled, on Qt 6.10.2 with Plasma 6.6.

## Cause
- Each slice (`MusicSlice.qml`) is a `Shape` on Qt's curve renderer, and its outline closed with an arc of 0.01° back onto its first point: a curve of almost no length on that point. Qt 6.10's curve renderer fills such a path wrong at some sizes: wedges of the slice missing, a band past the rim, its "on" edge in pieces. Volume, the widest slice (104°, across 12 o'clock), showed it most; the others did too at some sizes.
- It is not the GPU: Mesa's software OpenGL does the same with Qt 6.10.2. With Qt 6.11.2 (Intel, Mesa) the same path draws right.

## Done
- The outline closes with a straight line back to its first point instead. The shape meant is unchanged, and the curve renderer stays. Both of a slice's paths (its sector and its "on" edge) are built this way.
- `MusicSlice.rendererType` (the curve renderer) lets tests draw a slice with Qt's geometry renderer to compare; each slice in `MusicView` is named `musicSlice-<part>`.

## Tests
- `musicview`: `slicesKeepTheirShape`: the music view drawn as it is, and again with every slice on the geometry renderer, match everywhere but within a few pixels of the slices' edges, at radii 100 to 330 and zooms 1 to 2.
- `e2e.music-slices` (new): that test with OpenGL in a headless KWin (Mesa's software OpenGL unless `TICKTOCK_TEST_SOFTWARE_GL=0`), at device pixel ratios 1, 1.25 and 2; it fails when the slices are not drawn with OpenGL or Vulkan. Before the fix, on Qt 6.10.2, it fails at radii 100, 120 and 260 at every ratio (and 330 at 1.25 and 2), with 128 to 4259 points wrong; after it, it passes at every one.

## Checked, the same way of drawing elsewhere
- The hub pad's sectors close without such an arc (two arcs, the path closed by the fill), and drew right in the same comparison scene. The dials, the reel, the pull and the orbit draw arcs as strokes, not filled sectors. Not changed.
