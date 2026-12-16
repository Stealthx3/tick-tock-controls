# 2026-12-16: a bead that opens the player (in review, branch `open-player`)

**Asked** (the maintainer, through integration): "add a bead to the side opposite to the back orbit for opening the currently selected player", as drawn in `music-control-final`.

**Done.** Described in `docs/music-control.md`, "The bead that opens the player", and `docs/media-player.md`, "Bringing the player forward". New: `MediaPlayerSource::openPlayer()`. New dependency of the host layer: KF6 WindowSystem. Also: an app installed while its player is open is now noticed (its icon, and whether it can be opened).

**Tests.**
- `core.music`, `host.media-player` (raise, refusal, a player that goes away, its app instead, a phone), `host.music-control`, `renderer.musicview` (aimed, dimmed, the screen reader's button).
- By hand, in a nested KWin 6.6.7 with a real click: the player's window comes to the front. With a plain `Raise()` it stays behind.

**Needed elsewhere.** tick-tock-input: Ctrl+Enter (nothing uses it) and a controller's button on an open control, for `openPlayer()`.

**Next.** With the hooking: close the control and its pie on `closeRequested()`.
