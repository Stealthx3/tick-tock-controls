# AllEffects without a notification (2026-12-11, in review)

- tick-tock-table#119 lost an `AllEffects=off` written with `kwriteconfig6 --notify`.
- Here `AnimationSpeed` reads `[Animation] AllEffects` from `ticktockrc`. Its file watch rereads both keys on any change, notified or not, so no code change is needed.
- New test `followsAllEffectsWithoutNotify` writes off, then standard, with no signal; the motion follows both times.
- The Table's lift follows tick-tock-pie-engine's own `AnimationSpeed`. Rereading it there is that project's part of the follow-up.
