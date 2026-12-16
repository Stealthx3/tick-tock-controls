# The music control

The home pie's Music (artbook rule 1.5), as the maintainer's version A of 2026-12-16 draws it. The picture shows the mock-up beside what is built, at scale 1.25 and 1: [built beside the mock-up](readme/music-control-beside-mockup.png).

| Piece | Where |
|---|---|
| The model: parts, slices, the seek ring | `src/core/music.h` (C++ only) |
| For QML, reading a player by name | `MusicController`, `src/renderer/musiccontroller.h` |
| The view | `MusicView.qml`, `MusicSlice.qml`, `CoverImage` |
| The player | `MediaPlayerSource`, [media-player.md](media-player.md) |
| The volume dial's value | the binding `media-volume`: `MediaVolume`, `src/host/bindings/mediavolume.h` |

**Not hooked in yet.** `ControlHost` and `ControlLayer` don't know the type "music"; that waits for the zoom and `ControlStage` work (integration, 2026-12-16).

## Using it

| | Mouse, touch, pen | Keys | Stick |
|---|---|---|---|
| Play, pause | the cover | Space, Enter | A, with the stick at rest |
| Next, previous | the sides | Right, Left | aim, A |
| Volume | press the slice for the dial; scroll over it | Up, Down | aim, A |
| Shuffle, repeat (off, all, one), players | their slices | | aim, A |
| Seek | drag, scroll over or fling the ring | Page Up, Page Down (10 s) | |
| Back | the orbit | Esc | B |

A part that the player can't do is dimmed and never aimed. While the player doesn't answer, everything but Players and Back is.

## The seek ring

- **A turn is the song.** A drag moves the place with the pointer, at once. Past the top it stops at that end, and comes back with the pointer.
- **A flick** is told from a slow drag as on every dial: in tick marks a second, with the shared deadzone and pause rule (`MomentumMetrics`). It then coasts in **seconds of music**, one for each tick mark's worth of speed, over the shared time constant. So the same flick covers the same stretch in any song:

| Flick | Coasts |
|---|---|
| just past the mouse's threshold (14 marks a second) | about 11 s |
| calm (20) | about 15 s |
| a turn a second (60) | about 45 s |

- **It ends** on a whole second, at the start, or 1 s before the end: never in another song. When it is within half a second of its goal it is there; the momentum's tail would creep for seconds.
- **A press, a tap or a scroll** stops it where it is. The rest of that scroll does nothing more; a drag goes on from there.
- **Seeks:** at most one in 300 ms and none for less than a second's difference, then one exact seek at the end. What the player reports meanwhile doesn't move the knob. For 1.2 s after the exact seek the control's own clock runs on.
- **Another song** ends a drag or a coast, with no further seek.
- **Closing** sends the exact seek for where the knob is.
- **Reduced motion:** no coasting.
- Each tick mark passed is a `ticked()`, as the dial's.

All these numbers are PLACEHOLDERS in `MusicMetrics`.

## For the host (`ControlHost`)

- Make `MusicController(source, title)`, then `setGeometry(center, radius, zoom)`, and feed it the intents: they have `ControlHost`'s names.
- Open it only while the source is `available`. `backRequested()`: back to the pie; it also comes when the last player goes away. `volumeRequested()`: open the dial on `media-volume` in its place; its Back returns here. `playersRequested()`: the Players slice was pressed. How a player is picked is being drawn; the source has `players` and `choose(id)`.
- `ticked(direction)`: the sound and the haptic tick.
- `MusicView` takes `music`, `motionScale`, `backOrigin`, `active`. `accent` is the amber part for the morph: the progress on the ring, as `angle`, `halfSpan`, `inner`, `outer`.
- The glyphs `tt-repeat`, `tt-repeat-one` and `tt-players` come with tick-tock-themes#149; an older icon theme shows a character in their place.

## For screen readers

A group named by the slice ("Music") with the song as its description, announced when it changes. In it: a slider "Position" with the time as its description (steps of 10 s); buttons "Play" or "Pause", "Volume" (with its percentage), "Next song", "Previous song", "Shuffle" and "Repeat" (checkable; "Repeat all", "Repeat this song"), "Players" and "Back".
