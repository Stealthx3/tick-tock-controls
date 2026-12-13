# 2026-12-13: Back lights up on every control

**Done.** Back on the dial, detent dial, colour wheel and hub pad now lights up as the reel's orbits do (#80):
- aimed under the pointer: an accent tint, a thicker edge, growing slightly, in the theme's aim timing;
- held pressed on it: it dips and flashes.

ControlHost works it out from the pointer and the open control's Back (its models' `backCenter`/`backRadius`) and exposes `backAimed` and `backPressed`; ControlLayer hands them to each view's ControlBack. A press elsewhere that slides over Back does not light it. Sliding off a press clears it, as does the control closing. The reel keeps reporting its own (with More).

**Tests.** `renderer.controlhost` `backLightsUpOnEveryControl` (dial, colour wheel, hub pad):
- hover aims Back and the view's Back follows;
- a press shows pressed;
- sliding off clears it, and letting go there keeps the control open;
- a click on Back goes back and clears the highlight.

**Interface needs.** Additive: ControlHost `backAimed`, `backPressed`, `backHighlightChanged()`.
