# 2026-12-16: the music control in ControlHost (in review, branch `music-hook`)

**Asked** (integration): the hook, small and in the other controls' shape, after the zoom PR; More's reel; `stepStop(int)`, `primaryAction()`, `secondaryAction()` as agreed with tick-tock-input.

**Done.**
- The control type `music` opens `MusicController` and `MusicView` from `ControlHost.mediaSource`, with the fold, the shift and the zoom of the others.
- Its volume dial (`media-volume`) and the reel of the players behind More open in its place, inside `ControlHost`. The engine sees one control, so nothing changes in the menu. `music` is null meanwhile, so every intent goes where it would for a dial or a reel.
- The engine is asked for the room its orbits need (`controlRoom`).
- **Enter now chooses what is aimed**, by the pointer too, as on a pie. Space is play and pause.
- Tab's stops: the pills, the bead, Back.
- `DialView` shows the volume glyph for `media-volume`.

**Tests.** `renderer.musichost`: with the pie engine and the theme's look, every key, the dial, the reel as players come and go, a player leaving at each point, a top edge and a corner, hits in the middle of a zoom. It is skipped with an engine before tick-tock-pie-engine#127.

**Next.** tick-tock-home-search: the Music slice. Then the animations thread's `ControlStage`.

**Open.** The hub of More's reel reads "Open", as the app reel's. "Choose" would say what it does.
