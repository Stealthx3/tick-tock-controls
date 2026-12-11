# Cross-repo follow-ups after the fix pass (2026-12-11, in review)

Three follow-ups the integration session sent to every component, in one PR.

- **No implicit string casts.** The top-level `CMakeLists.txt` defines `QT_NO_CAST_FROM_ASCII`, `QT_NO_CAST_TO_ASCII` and `QT_NO_URL_CAST_FROM_STRING` for every target here, tests included (directory scope, so tick-tock-shell's own targets keep theirs). Nothing was flagged: ECM's `KDECompilerSettings` already turns all three on at this project's ECM level (6.13, with `QT_NO_CAST_FROM_BYTEARRAY` and `QT_NO_KEYWORDS`), as the Dell's `build.ninja` shows on all 85 compile lines. Now they no longer depend on that level (tick-tock-timepiece#125, tick-tock-pie-engine#100).
- **A lost settings notification can't leave a setting stale** (from tick-tock-table#117: `kwriteconfig6 --notify` can exit before KConfig's asynchronous signal leaves).
  - `AnimationSpeed` (`ticktockrc`: `[Controls] ControlsSpeed`, `[Animation] AllEffects`) already rereads when the file changes, notified or not (`followsAWriteWithoutNotify`, since 2026-12-01).
  - The accent color binding (kdeglobals `[General] AccentColor`, not ticktockrc) followed only KConfigWatcher and KGlobalSettings' PaletteChanged. It now also watches kdeglobals and its folder, as `AnimationSpeed` does, so the color wheel never opens on a stale accent. New test: `aChangeWithoutANotificationShowsToo` (a plain write, then a rewrite, no signal).
  - The control sound volumes are not read here: the theme's feedback player (`org.ticktock.themes`) plays every control sound and owns its volume (themes#116).
  - The e2e scripts write no settings; `animationspeed_test` already sends its own signal with `gdbus` rather than `kwriteconfig6 --notify`.
- **Status entries:** from this PR on, each PR adds its own file here, `docs/status/<YYYY-MM-DD>-<short-branch>.md`; `docs/status.md` keeps its header and its old sections, and gets no new ones. `CLAUDE.md`'s four lines about `docs/status.md` now describe this. Two say to write the PR's entry file, and two say to read the newest entries too (maintainer, 2026-12-11).

Tested on the Dell (under the lock, nested and headless KWin, against tick-tock-pie-engine main 3632ec7):
- the build is clean with `-k 0`;
- `ctest --no-tests=error`: 15 of 15 pass, including `aChangeWithoutANotificationShowsToo` and `followsAWriteWithoutNotify`;
- the 3 e2e scripts pass (`test-dial-volume`, `test-reel-scrub`, `test-atspi`), with no processes left.
