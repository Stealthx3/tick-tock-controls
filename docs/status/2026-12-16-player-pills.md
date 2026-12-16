# 2026-12-16: choosing a player with pills (in review, branch `player-pills`)

**Asked** (the maintainer, through integration): curved pills on Back's orbit from 10 to 2 o'clock, sharing that arc evenly, as drawn in `player-orbits` (top row). The Players slice is gone.

**Done.** Described in `docs/music-control.md`, "The pills". New: `MusicPill.qml`, `MusicPills`. Still not hooked into `ControlHost`.

**Tests.** `core.music` (places, hits, easing, a press while they move, More, Tab, the room needed), `host.music-control` (choosing over D-Bus between two fake players), `renderer.musicview` (drawn with 1, 2, 3, 7 and 9 players at scale 1 and 1.25; any warning from the control's QML now fails it). Also `host.media-player`: the slow-cover test raced its own web server, and now waits for it.

**Needed elsewhere.**
1. tick-tock-pie-engine: a way for a control to say how much room it needs. Only 21 px past the rim is kept on screen; the pills reach about 57.
2. tick-tock-input: Tab and Shift+Tab, and a controller's buttons, for the pills of an open control.
3. tick-tock-themes: the glyph for Automatic (`tt-auto` is a placeholder name).

**Next.** With the hooking: More's reel.
