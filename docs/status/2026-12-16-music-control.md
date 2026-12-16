# 2026-12-16: the music control's model and view (in review, branch `music-control`)

**Asked** (the maintainer, through integration): version A of the mock-ups, with Volume as a slice that opens the volume dial, Back as every control has it, and a seek ring that can be flung.

**Done,** in new files; nothing opens it yet. Described in `docs/music-control.md`.
- `MusicModel` (core), `MusicController`, `MusicView`, `MusicSlice`, `CoverImage` (renderer), and the binding `media-volume` (host).
- `MediaPlayerSource` gains `track`. **Fixed there:** browser integration and KDE Connect give every track the same id, so their song changes weren't seen and the old position ran on.
- The cover is painted, not masked, so it is the same without a GPU.

**Tests.**
- `core.music`: 24 cases, one or more for each of the ring's rules.
- `host.music-control`: the control over D-Bus against the fake player, a real-time flick included.
- `renderer.musicview`: drawn at scale 1 and 1.25, the knob's place, the cover, and the screen reader's tree.
- The picture beside the mock-up: `docs/readme/music-control-beside-mockup.png`. Repeat's and Players' glyphs in it are stand-ins from the mock-up.

**Next.**
1. Hooking it into `ControlHost` and `ControlLayer`, once the zoom PR and `ControlStage` are in.
2. How Players picks one, once it is drawn.
3. The Music slice in tick-tock-home-search.

**Open.**
- A player without a volume of its own (Firefox; Chromium ignores it): its sound stream's volume through WirePlumber. The stream has to be matched by process, and a browser plays sound from another process than the one on the bus. For now the slice is dimmed.
- `DialView` shows its volume glyph only for `output-volume`; `media-volume` needs it too (an existing file: with the hooking).
- Glyph names `tt-repeat` and `tt-players`, to agree with tick-tock-themes.
