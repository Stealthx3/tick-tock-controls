# The reel in kept order (2026-12-24)

Branch `feat/reel-kept-order`. For Tick-Tock's own clipboard history (missing tools, line 15; the maintainer's decisions of 2026-12-23 and 2026-12-24): Meta+V opens a reel of the copies, newest first, in tick-tock-home-search.

## Done

- **Core** (`reel.h`): `ReelOrder::Kept`, a third argument of `ReelModel`. The items stay in the order given and there are no letters (`letters()` is empty), so the band takes no press, hover or slide, a typed letter does nothing, and Page Up and Down (`jump`) move by `ReelMetrics::keptJump` names (5, PLACEHOLDER). The A to Z reel is unchanged.
- **ControlHost**: a reel level whose `control.args.order` is `"kept"` opens in kept order. A root item that is a reel already opens in the pie's place (the engine's `opensInPlace`), so a host can summon a reel directly. No engine change is needed: the level's `control` map carries `args`.
- **ReelController**:
  - `keptOrder`
  - `markerDescription`: the marked item's `description`, for the hub's second line, in place of "Open" or the count. Every reel gets it; the apps reels set none, so they look as before.
  - `markerIconUrl` passes `image://` URLs, so a host's image provider can give the hub a picture that never touches the disk (clipboard thumbnails).
- **ReelView**: two lines. `isFile` takes `image:` icons, and the hub's line shows `markerDescription` when there is one. Nothing else changes in the view. With no letters, the band is drawn empty.

## Tests

- `core.reel`: `keptOrderKeepsTheItemsAsGiven`, `keptOrderJumpsAPage`.
- `renderer.controlhost`: `aKeptReelKeepsItsOrderAndHasNoLetters`, a root kept reel with descriptions and an `image://` icon.
- All 29 `tick-tock-controls.*` tests pass in the whole-shell podman build (Arch image, nested headless KWin).

## Open points

- `keptJump` is a placeholder.
- The draft #114 (the reel's ring and text) also edits `ReelView.qml`. Its hunks don't touch these two lines, so either order merges.
- moc trap, for test writers: `//` inside a raw string literal (`R"(… image://x …)"`) reads to moc as a comment and hides the whole test class (`undefined reference to vtable`). Pass such text in through `.arg()`.
