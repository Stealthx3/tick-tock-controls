# 2026-12-13: the reel's More orbit (right-click goes back)

**Done.** The maintainer's decision from the release candidate test: right-click on the A–Z reel goes back instead of opening the aimed item's context pie, and a second corner orbit, More, opens that pie.
- `ReelModel` has an optional More orbit. It sits at half past four, mirroring Back at half past seven, at Back's orbit and size (PLACEHOLDER placement until the artbook places it). The model adds `Grip::More` and `Outcome::More`.
- `ReelController` exposes `hasMore`, `moreCenter` and `moreRadius`.
- `ControlHost`:
  - `moreEnabled` is off by default; a host that opens context pies sets it, and only then does the reel show the orbit.
  - `more()` emits `moreRequested(menuIndex, at)`, with the marker item's index in the engine's level and the orbit's place. The reel stays open.
  - A click on the orbit and a screen reader's press both reach it.
- `ControlBack` takes a glyph, a fallback and a label. More reuses it with the glyph name `tt-more` and the name "More". Ember has no such glyph yet (its `tt-context` is the context pie's mark, and `tt-widgetactions` frames its dots as a widget), so a "⋯" shows in its place (PLACEHOLDER).
- The demo turns More on and logs each request.
- Tests:
  - `reel_test` `moreButtonOnlyWhenShown`.
  - `controlhost_test` `theReelsMoreAsksForTheMarkersItem`: off by default; on, the orbit's role and name, and a tap or a screen reader's press asks for the marked item (Bea after a step); nothing runs, and Back still goes back.
  - The AT-SPI e2e expects the More button on the reel.

**Not here (other repositories, routed through integration):**
- tick-tock-input's matrix needs a `"when": "control"` row ahead of the open-pie rows: a right-button release (and the touchpad's two-finger tap) with a control open is `back`. The Menu key, Shift+F10, the pen's barrel button and a touch hold stay `item-context`, so the keyboard, pen and touch still reach the marked item's pie directly.
- home-search's `Home.qml` needs to set `moreEnabled: true` on its ControlHost and, on `moreRequested`, open the app-icon pie for the app at the marker (as `aimedApp()` already finds it), at `at`.

**Open points.** tick-tock-themes needs a `tt-more` glyph (an overflow mark), with its icon-source fallbacks (`overflow-menu view-more-symbolic`). Where the artbook puts More; the orbit's look follows Back's (PLACEHOLDER colors; tick-tock-themes owns the look). The pie engine and themes have no shared orbit component: the controls' `ControlBack` is the only one.

**Interface needs.** ControlHost gains `moreEnabled`, `more()` and `moreRequested(int, QPointF)`; additive, so 0.x compatible.
