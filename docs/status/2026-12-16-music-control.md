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
- On Ubuntu 26.04 (Qt 6.10) and Arch (Qt 6.12), everything in this repository passes. The Dell's run, with a GPU, is still to come.
- `host.media-player` (#86) failed on Ubuntu: its private environment had no application menu, which KDE's app database needs there. The test now brings its own.
- The picture beside the mock-up: `docs/readme/music-control-beside-mockup.png`. With the glyphs of tick-tock-themes#149.

**Next.**
1. Hooking it into `ControlHost` and `ControlLayer`, once the zoom PR and `ControlStage` are in.
2. How Players picks one, once it is drawn.
3. The Music slice in tick-tock-home-search.

**Open.**
- A player without a volume of its own (Firefox; Chromium ignores it): its sound stream's volume through WirePlumber, as a follow-up after this round (integration, 2026-12-16). For now the slice is dimmed. What is known about finding the stream (from reading, not measured):
  - The player's side is the process that owns the bus name (`MprisPlayer::pid()`); for a Flatpak app that is its D-Bus proxy, so there only the app id (`flatpakApp()`) helps.
  - The stream's side is PipeWire's `application.process.id`, `application.process.binary` and, in a sandbox, the portal's app id.
  - Chromium plays sound from a child process of its own, so the two process ids differ; the stream's would have to be followed up to its parent. One browser process plays for all its tabs, so its volume is the browser's, not the tab's.
  - Plasma's browser integration has a volume of its own (the page's), so browsers with it need none of this.
- `DialView` shows its volume glyph only for `output-volume`; `media-volume` needs it too (an existing file: with the hooking).
