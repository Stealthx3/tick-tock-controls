# 2026-12-13: the pull's resistance, shake and snap, under Ember

**Asked.**
- The maintainer, testing 0.1.0~20261213 on the workstation (Ember, scale 1.25, 120 Hz): "the destruct slice is still missing the additional resistance and shake/vibrate design rules set earlier this week."
- Then: "once the 'snap' is triggered, resistance and vibration should stop, and the action is ONLY triggered if the user releases within the 'snap'. If a user holds and returns out of the snap range, nothing should happen."

**Found.** Every shipped host draws PullView over Ember's pie: home-search, context-pies, the Table and notifications each have a ControlLayer with the shared animation speed. Ember draws only the slice's red fill, with no pull of its own, so nothing needed routing to tick-tock-themes. The home pie's Power items are not pull slices; the pulls are in context pies (file, window, app icon, image, game), the Table's widget pie and notifications.

A frame-by-frame probe of the shipped path's view (the demo under Ember, Dell, 3440×1440) showed:
- **The shake never showed.** Each pulse was a 12 ms jog out and 12 ms back. Only 21 of 286 frames showed any offset, at most 1.2 px of the designed 3.
- **The resistance was mild.** The drawn pull trailed the pointer by 8 px at half way and 26 px at the notch (63% drawn), then snapped.
- **The snap did not match the new rules:**
  - Snapped, the pull was pinned at the notch instead of following the pointer.
  - It only unsnapped 25 px back inside the notch, so a release up to 25 px short of the notch still ran the action.

**Done.**
- **Resistance:** the drawn pull is `notch · s / (1 + 1.5 s)`, with `s` the pointer's share of the way to the notch. It keeps up at first, lags more and more, and is 40% of the way at the notch (was 63%), then snaps.
- **Shake:** each pulse jumps the red highlight sideways at once, up to 4 px at the notch (with the pointer's progress), and settles back over 60 ms. Every pulse now shows for several frames at 120 Hz. Reduced motion still pulses the colour instead.
- **Snapped:** no resistance and no shake. The drawn pull follows the pointer past the notch, the fill is steady at its brightest, and the haptic hook gets its one snap.
- **Unsnap:** brought back 4 px inside the notch it unsnaps (a hysteresis; was 25 px of give), and the resistance and the pulses resume.
- **Release:** only while snapped does it run the action. The snap animation plays only on the snap and the unsnap, not on every move while snapped.
- **Placeholders:** `PullSettings::resistance` 1.5, `give` 4, and PullView's `shakeMax` 4 and `shakeSettle` 60 are PLACEHOLDER for the motion studies.
- **Demo:** it draws with the active look (`ActiveTheme.look`, Ember by default), as every shipped host does, and `TICKTOCK_PULL_LOG=1` logs each frame of a pull.

**Tests.**
- `core.pull`:
  - `resistanceLagsThenSnaps` (40% at the notch);
  - `snappedItFollowsFreelyWithNoPulses`;
  - `outOfTheSnapItUnsnapsAndReleasingCancels`;
  - `releasedJustShortOfTheNotchAfterASnapCancels`;
  - `scalesWithZoom` (the hysteresis scales).
- `renderer.controlhost`, with the real engine:
  - `aPullSnappedThenBroughtBackShortOfTheNotchCancels`: snapped, the pull follows with no pulses and no shake; back out, the resistance and pulses resume; let go, nothing runs.
  - `aPullShakesHarderTowardTheNotch`: a visible shake, larger near the notch.
- `e2e.pull-feel` (new), headless nested KWin at 3440×1440, scale 1.25, under the active look. It samples every frame of a pull and checks that:
  - the drawn pull lags the pointer;
  - the highlight shakes over 1.5 px near the notch, more than far from it;
  - snapped, it follows with no shake;
  - unsnapped, it lags again;
  - let go after coming back out, nothing runs;
  - let go snapped, the action runs.

**Open points.** Whether the new resistance and shake feel right is the maintainer's to judge on the test sheet (hand check 6); the values are placeholders.

**Interface needs.** None. `PullModel::drawn()` while snapped is now the pointer's stretch, and `tension()` is at most 1; the core stays 0.x compatible.
