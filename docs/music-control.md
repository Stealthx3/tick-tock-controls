# The music control

The home pie's Music (artbook rule 1.5), as the maintainer's version A of 2026-12-16 draws it. With two players or more, pills on Back's orbit choose one and a bead opposite Back opens the player (the maintainer's final drawing, `music-control-final`, 2026-12-16). The picture shows the mock-up, then what is built at scale 1.25 and at 1: [built beside the mock-up](readme/music-control-beside-mockup.png).

| Piece | Where |
|---|---|
| The model: parts, slices, the seek ring | `src/core/music.h` (C++ only) |
| For QML, reading a player by name | `MusicController`, `src/renderer/musiccontroller.h` |
| The view | `MusicView.qml`, `MusicSlice.qml`, `MusicPill.qml`, `CoverImage` |
| The pills as a list | `MusicPills`, `src/renderer/musicpills.h` |
| The player | `MediaPlayerSource`, [media-player.md](media-player.md) |
| The volume dial's value | the binding `media-volume`: `MediaVolume`, `src/host/bindings/mediavolume.h`; for a browser, its sound streams ([media-player.md](media-player.md), "Volume without MPRIS") |

**In the shell:** a menu slice with `"control": {"type": "music"}` opens it (tick-tock-pie-engine#127 or later). The host gives `ControlHost.mediaSource` a `MediaPlayerSource`, and a `MediaVolume` among the bindings. What opens in its place, its volume dial and the reel of the players behind More, is `ControlHost`'s own: Back there returns to the music control, and the pie engine sees one control all along, with one zoom (`control/music`).

## Using it

| | Mouse, touch, pen | Keys | Stick |
|---|---|---|---|
| Play, pause | the cover | Space; Enter with nothing aimed | A, with nothing aimed |
| Next, previous | the sides | Right, Left | aim, A |
| Volume | press the slice for the dial; scroll over it | Up, Down | aim, A |
| Shuffle, repeat (off, all, one) | their slices | | aim, A |
| Player | its pill | Tab, Shift+Tab, then Enter | release 2 |
| Seek | drag, scroll over or fling the ring | Page Up, Page Down (10 s) | |
| Open the player | the bead at half past four | Ctrl+Enter, or Tab to it and Enter | release 2 |
| Back | the orbit | Esc | B |

A part that the player can't do is dimmed and never aimed. While the player doesn't answer, everything but the pills and Back is.

## The pills

- **When:** with two players or more. With one there is nothing to choose, and no pills.
- **Where:** on Back's orbit, as thick as Back, from 10 to 2 o'clock. All equally long, 2.4° apart, and together they fill that arc exactly. Automatic first, then the players in KDE's order.
- **What they show:** the app's glyph and, where it fits, its name along the arc; "Auto" where "Automatic" doesn't fit; else the glyph alone. Each on its own. The chosen one is filled with the accent; a dot marks one that plays and isn't chosen.
- **A phone's player** shows "Songs - Phone" where that fits, else the phone's name. A long one is cut short ("Kitchen…") as long as five letters of it stay (PLACEHOLDER); else the glyph stands alone. Two players on one phone can look the same then: the hub names the one aimed at in full. It has KDE Connect's icon, also where no name fits and in the reel behind More: Ember's glyph with Ember, else the icon theme's own.
- **Aimed:** the hub shows the full name, what it plays (for Automatic, whom it follows) and its state. Highlight and press are `ControlBack`'s.
- **One click** switches, and the control stays open.
- **A player comes or goes:** the pills ease to their new places in the theme's `controlIn` time, and the new one grows from nothing. The pointer hits a pill where it is drawn at that moment; a press stays with the pill it began on, even if that has moved from under a still pointer. With reduced motion they change at once.
- **More than fit:** at most 8 pills, and never one shorter than it is thick. The last is then More, filled if the chosen player is behind it.
- Names in scripts whose letters join (Arabic, the Indic scripts) stand whole on the arc, not letter by letter.

## The bead that opens the player

- **Where:** at 135°, mirroring Back: `ControlBack` with `tt-open`, always there (with one player too), not on the volume dial.
- **Opens** the player the control shows: the chosen one, or the one Automatic follows. Aimed, the hub says "Open Elisa".
- **For a phone's player** it opens KDE Connect's app, which is the way to the phone from here: "Open KDE Connect", by the app's own name.
- **How:** `MediaPlayerSource::openPlayer()`, [media-player.md](media-player.md).
- **Then** `closeRequested()`: the host closes the control and its pie. Not before the player has answered.
- **If it fails**, the control stays and the hub says "Elisa did not open" for 4 s (PLACEHOLDER), announced to screen readers.
- **Dimmed** when the player has neither a window to raise nor an installed app; for a phone's player, when KDE Connect's app isn't installed.

## The seek ring

- **A turn is the song.** A drag moves the place with the pointer, at once. Past the top it stops at that end, and comes back with the pointer.
- **A flick** is told from a slow drag as on every dial: in tick marks a second, with the shared deadzone and pause rule (`MomentumMetrics`). It then coasts in **seconds of music**, one for each tick mark's worth of speed, over the shared time constant. So the same flick covers the same stretch in any song:

| Flick | Coasts |
|---|---|
| just past the mouse's threshold (14 marks a second) | about 11 s |
| calm (20) | about 15 s |
| a turn a second (60) | about 45 s |

- **It ends** on a whole second, at the start, or 1 s before the end: never in another song. When it is within half a second of its goal it is there; the momentum's tail would creep for seconds.
- **A press, a tap or a scroll** stops it where it is. The rest of that scroll does nothing more; a drag goes on from there.
- **Seeks:** at most one in 300 ms and none for less than a second's difference, then one exact seek at the end. What the player reports meanwhile doesn't move the knob. For 1.2 s after the exact seek the control's own clock runs on.
- **Another song** ends a drag or a coast, with no further seek.
- **Closing** sends the exact seek for where the knob is.
- **Reduced motion:** no coasting.
- Each tick mark passed is a `ticked()`, as the dial's.

All these numbers are PLACEHOLDERS in `MusicMetrics`.

## How `ControlHost` drives it

- **The intents** go to it by their own names. `stepStop(±1)` (Tab) aims at the next stop: the pills, the bead, Back. `select()` (Enter, A) chooses what is aimed. `primaryAction()` (Space) plays or pauses whatever is aimed. `secondaryAction()` (Ctrl+Enter) opens the player. The last three calls do nothing on any other control.
- **Room:** `MusicController.room` goes to the engine's `controlRoom`, at zoom 1 and in quarters of a pixel, when it opens and whenever the pills come or go. The control then eases to its new place. An engine without it keeps 21 px past the rim.
- **Zoom:** as every control, one eased transform; the theme's ring in the model grows with it, so a zoom asks for no new room.
- **It closes** to the pie on `backRequested()` (Back, or the last player went away, from the dial or the reel too), and with the pie on `closeRequested()` (the player was asked to come forward).
- **`MusicView`**: the amber part of the morph is the progress on the ring (`docs/control-views.md`).
- Glyphs: `tt-repeat`, `tt-repeat-one` and `tt-players` come with tick-tock-themes#149. Automatic's, as drawn, is `tt-auto` (tick-tock-themes adds it). Without its glyph a part shows a character.

## For screen readers

What Tab aims at is announced: "Firefox, Paused", "Open Elisa", "Back". A group named by the slice ("Music") with the song as its description, announced when it changes. In it: a slider "Position" with the time as its description (steps of 10 s); buttons "Play" or "Pause", "Volume" (with its percentage), "Next song", "Previous song", "Shuffle" and "Repeat" (checkable; "Repeat all", "Repeat this song") and "Back". Each pill is a radio button with the full name, checked when chosen, and "Playing" as its description when it plays and isn't; a phone's says "Through KDE Connect", or "Playing through KDE Connect". More is a button. The bead is a button, "Open Elisa", disabled when dimmed.
