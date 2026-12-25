# The controls read Plasma's global animation speed (2026-12-25, branch `feat/plasma-animation-speed`)

Settings fold, phase 3 (the maintainer's answer 2 of 2026-12-25: animation speed is shared with the plain Plasma session). Plumbing only: no page, label or layout changes, no visible change.

- **Change:** `AnimationSpeed` (`src/host/settings/animationspeed.cpp`) works out the all-effects factor in this order: kdeglobals `[KDE] AnimationDurationFactor` when it is set (read through `KSharedConfig::openConfig("kdeglobals")`, the full cascade; negative reads as 0, so instant), else `[Animation] AllEffects` while `[Animation] MovedToPlasma` is not `true` (same step mapping as before), else 1. `[Controls] ControlsSpeed` still wins when it names a speed; absent or unknown it follows the factor above.
- **`motionScale` and `speed`:** `motionScale` carries the exact factor. `speed` stays a step name; for a Plasma factor it is the closest step (`off`, `faster`, `fast`, `standard`, `slower`).
- **Live:** a second `KConfigWatcher` on kdeglobals re-reads on a change. The file watcher also watches kdeglobals, so a write without Notify is followed too. `MovedToPlasma` arriving through the ticktockrc watcher re-reads as well.
- **Kcfg:** `controlssettings.kcfg` gains `[Animation] MovedToPlasma` (Bool, default false), read only.
- **Never written:** the controls write neither kdeglobals nor `MovedToPlasma`; tick-tock-themes' `ThemeSettings` does the one-time copy. `AllEffects` stays readable (never deleted).
- **Tests** (`tests/host/animationspeed_test.cpp`, private `XDG_CONFIG_HOME` and `XDG_CONFIG_DIRS`): Plasma's key wins (including 0 and a negative value); `AllEffects` honoured with Plasma's key absent and not moved; ignored after `MovedToPlasma`, also when Plasma's key goes away at 1x; `ControlsSpeed` still wins; a live kdeglobals change with and without Notify; a live `MovedToPlasma` change; neither kdeglobals nor ticktockrc is written.

Open points: until tick-tock-themes writes `MovedToPlasma` (its phase-3 PR), users with an old `AllEffects` and no Plasma key see no change. The pages of the other components still show their own speed steps; they move in phase 4. Interface needs: tick-tock-themes' one-time copy and marker, as the spec describes.
