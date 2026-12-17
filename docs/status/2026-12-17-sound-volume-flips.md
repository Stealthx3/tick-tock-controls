# 2026-12-17: one volume tick, and Shuffle and Repeat sound (round 32)

The maintainer's sound decisions of 2026-12-17 (sounds thread's listening page).

## Done
- **One tick for the volume.** A dial bound to a volume (binding id ending in `-volume`: output, input and media volume) and the music control's volume steps play the theme's `detent`, Ember's fine glass tick, as the wheel over the Timepiece's volume does. Before, they played the ratchet `tick`. Other dials, the reel, the color wheel and the hub pad keep the ratchet. The music control's volume steps come as `ticked("music-volume", …)` from `ControlHost`; the seek ring stays "music".
- **Shuffle and Repeat sound** as they turn over, like every flip slice: `flip` when switched on, `flipOff` when off (Repeat goes off, all, one, off, so all to one is still on). `MusicModel::flipped`, `MusicController::flipped` and `ControlHost::flipped(control, on)`, which `ControlLayer` plays in the Controls category. While music plays every sound is 6 dB quieter (tick-tock-themes' `SoundGate`).

## Tests
`music`: `pressingIts` (the four flips), `volumeStepsAreTheVolumes`. `controlhost`: `detentAndNotchHaveTheirOwnSounds` now expects `detent` from the volume dial.
