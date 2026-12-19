# 2026-12-18: a phone's player in the music control (round 37)

The maintainer asked for KDE Connect's icon on the pill that chooses a phone as the source, and for the open bead to open KDE Connect's app.

## Found
- With KDE Connect's desktop entry found, a phone's pill already had its icon (`kdeconnect`, in Ember Ember's glyph), seen with KDE Connect 25.12's package and its way of naming players. Without the entry it had the plain music note. Names such as "Songs - Phone" seldom fit on the arc, so the glyph mostly stands alone.
- KDE Connect's players always say `CanRaise` false, and their `Raise()` does nothing.

## Done
- The maintainer chose from the pictures: Ember's KDE Connect icon with the phone's name beside it. The pill shows "Songs - Phone", else "Phone", else a long name cut short with at least five letters (PLACEHOLDER), else the icon alone (`shortName` in `MediaPlayerSource.players`). With five players there is room for the icon only.
- The phone's name is what follows the last " - " in the player's name: KDE Connect's players have it nowhere else. A phone with " - " in its own name shows the last part of it.
- A phone's player always has the icon `kdeconnect`, whatever plays there and whether or not the desktop entry is found: on its pill, in the reel behind More, and in the hub without a cover.
- The bead is no longer dimmed for it: it opens KDE Connect's app as it opens any other player's, then the control closes. The hub, the notice and the button say "KDE Connect", the app's own name (`MediaPlayerSource.openName`). Without the app it stays dimmed.
- Screen readers: the pill's description says "Through KDE Connect", or "Playing through KDE Connect".

## Tests
- `host.media-player`: `aPhonesPlayerHasKdeConnectsIcon`, `openingAPhonesPlayer` (not installed, installed, its program gone, one that can be raised).
- `renderer.musicview`: `aPhonesPill` and `aPhonesName` (full, short, cut short and no name, and the hub's full one for two players on one phone; the pill draws the icon, with a name that fits and one that doesn't, chosen or not, and its description); the bead's and the hub's words in `playersAsPills`. `renderer.musichost`: the icon in the reel behind More.

## Open
- `theDefaultMusicApp` in `host.media-player` fails now and then, before this change too (3 of 12 runs on Arch): it waits a fixed 500 ms for KDE to notice a changed desktop entry.
