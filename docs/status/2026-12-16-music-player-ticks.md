<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-16 music-player-ticks: the tick ring round the reel of further players (in review)

**Asked** (integration, round 32, item 34): the list of other players, the reel behind the music control's More pill, is the only reel without a tick ring. Give it the other reels' ring, from the same code.

**Found.** Since #96 and tick-tock-themes' control sweep (`controlRingShown`), that reel already has the ring, and it is the same one: ThemedLook's `reelRing`, which every reel has, placed by the engine's control centre and radius and zoomed by `controlRingZoom`. Measured here: its inner edge is the reel's rim and their centres are one, in every frame of a zoom. What was left:
- **Going back** to the music control (Back, or a player chosen), the ring went at once, while the reel and the music control cross-faded: for 120 ms there was no ring, or the music control's own fading in. It now stays until the music control is wholly there again, as it already did on the way in. The music control draws its own ring over it.
- **Back within 120 ms** of opening the reel or the volume dial left the music control's view gone: its stage was still fading out, and the same control coming back was not taken for a new one. It now fades back in from where it is (`ControlStage.comeBack`).

No new look: the ring, its size and its timing are the other reels'.

**Tests** (`renderer.musichost`, `morePlayersHaveTheTickRing`):
- no ring of the look's while the music control is open; with the reel, the ring's inner edge on the reel's rim and the same centre, in every frame of a zoom;
- after Back and after a player is chosen, the ring stays until the music control is there, then goes;
- Back at once after opening the reel: the music control comes back, and the ring goes;
- closed with the pie from the reel: `controlRingShown` goes back to false.

Without the layer's change the first check after Back fails; without the stage's, the quick Back does. It skips with a themes module older than `controlRingShown`.

**Checked by eye** in a headless KWin with OpenGL (not the Dell's GPU): the reel, and Back at 0, 40, 80 and 400 ms, before and after.

**Not checked:** the Dell, and a real home with nine players or more (More appears only then).
