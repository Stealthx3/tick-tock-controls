# The media player source

`MediaPlayerSource` is whatever is playing (artbook rule 1.5: the home pie's Music): the media players on the session bus, the one of them that counts, and what can be done with it. It draws nothing. The music control and its bindings read it.

- In QML: `MediaPlayerSource`, in `org.ticktock.controls.desktop` (a normal element, one instance is enough).
- In C++: `src/host/media/mediaplayersource.h`.
- Players are found over MPRIS (`org.mpris.MediaPlayer2.*`). A phone's players come through KDE Connect, named "Player - Phone".

## Which players, and which one counts

As Plasma's own media widget (the maintainer, 2026-12-16). Its rules are the same in Plasma 6.6, 6.7 and 6.8 (plasma-workspace's `libkmpris`).

**The list:** every MPRIS player that answers and has a name (`Identity`), in the order they came.
- A player's name is its own; its icon is its desktop entry's, else `emblem-music-symbolic`.
- A phone's player (its bus name starts with `org.mpris.MediaPlayer2.kdeconnect.`) always has KDE Connect's icon, `kdeconnect`, whatever plays on the phone and whether or not KDE Connect's desktop entry is found. Its short name is the phone's. KDE Connect gives that only in the player's name, "Player - Phone", and either part may hold " - " itself: what follows the last one counts. So of a phone named "Kitchen - Tablet" the short name is "Tablet".
- While Plasma's browser integration plays for a browser (it names the browser's process, `kde:pid`), the browser's own player is left out: browser integration knows more.
- **Two additions to Plasma's rules**, which only take out exact repeats: one player under two bus names (VLC) is listed once, and `playerctld`, which shows another player again, is left out.

**Automatic,** the default and the list's first entry:
- it stays with a player while that one plays;
- when that one doesn't play and another starts, it goes to the one that started;
- when that one stops or pauses while others play, it goes to the first of them in the list;
- when none plays, it stays where it is; when its player goes away, it goes to the first one that plays, else to the first.

**Or one chosen player** (`choose(id)`), until it goes away; then automatic again. A choice isn't kept after a logout, as in Plasma.

### Why not Plasma's own QML module

`org.kde.plasma.private.mpris` offers the same model. It isn't used, because:
- **It is private:** no headers are installed, and no promise is made to keep it.
- **It can stop the program:** a call the player can't take trips an assertion (`Q_ASSERT_X`) in a debug build, and a new player costs a blocking call.
- **It doesn't say what failed,** and a hung player isn't noticed, so a control couldn't go back to the true value.
- **It leaves the rest to the widget:** no clock for the position, and covers from the web as they are.

The behavior is kept the same by porting the rules (named in `mediaplayersource.cpp` after their originals) and by tests for each of them, with the cases of Plasma's own widget tests.

## What it gives

Everything notifies with `changed()`, except where the table names another signal.

| Property | Type | Meaning |
|---|---|---|
| `available` | bool | There is a player. If not, offer `openDefaultApp()`. |
| `players` | list of maps | What can be chosen: the automatic entry first (`automatic` true, `id` empty), then every player. Each has `id`, `automatic`, `name`, `icon` (a theme icon's name), `status`, `title`, `current` (it is the one chosen) `through` (`"KDE Connect"` for a phone's player, else empty) and `shortName` (the phone's name for a phone's player, else empty). Empty without a player. Signal: `playersChanged()`. |
| `playerId`, `playerName`, `playerIcon` | string | The current player. |
| `automatic` | bool | False while a player is chosen. |
| `followedId`, `followedName` | string | The player automatic follows, also while another is chosen. Signal: `playersChanged()`. |
| `responding` | bool | False while it leaves calls unanswered. Requests are refused until it answers again. |
| `status` | string | `"playing"`, `"paused"` or `"stopped"` |
| `playing` | bool | |
| `track` | string | Changes with the track and the player; not for showing. |
| `title`, `artist`, `album` | string | One line each, empty when not given. As Plasma: without a title the file's name, without an artist the album's, and for a local file without an album its folder. Several artists are joined with ", ". |
| `cover` | url | A local file, or empty. Signal: `coverChanged()`. See below. |
| `length` | ms | 0: unknown (a stream). |
| `position` | ms | Right whenever it is read. Signal: `positionChanged()`, when it jumps and every `positionInterval`. |
| `hasPosition` | bool | False when the player does not know where it is. |
| `positionInterval` | ms, writable | How often `positionChanged()` comes while playing. 0, the default: never. Set it while the position is on screen, so nothing wakes up for it otherwise. |
| `rate` | number | 1 is normal speed. |
| `volume`, `hasVolume`, `canSetVolume` | number, bool, bool | 0 to 1 (a player may be above 1). `canSetVolume` also turns false when a player ignores the volume it is given, as Chromium does. Without it, `MediaVolume` uses the player's sound streams: see "Volume without MPRIS". |
| `shuffle`, `hasShuffle` | bool | |
| `loop`, `hasLoop` | string, bool | `"off"`, `"track"` or `"list"` |
| `canControl`, `canPlay`, `canPause`, `canGoNext`, `canGoPrevious`, `canSeek`, `canRaise`, `canQuit`, `canSetFullscreen` | bool | As the player says. The first six are false when `CanControl` is. |
| `canOpenPlayer` | bool | `openPlayer()` can do something. |
| `openName` | string | What `openPlayer()` opens: the player's name; for a phone's player, the name of KDE Connect's app. |
| `hasDefaultApp`, `defaultAppName`, `defaultAppIcon` | bool, string, string | The default music app. Signal: `defaultAppChanged()`. |

**Show titles and names as plain text** (`textFormat: Text.PlainText`). They come from apps and web pages.

## What it does

Every call returns at once. False: not sent, because there is no player, it cannot do that, or it is not responding. True: sent; the properties change when the player says so.

A request that was sent and then failed gives `requestFailed(action)`, once: the player refused it, ignored it, did not answer within 3 s (PLACEHOLDER) or went away. A control then shows the property again, as with a binding's `rejected()`.

| Call | `action` | |
|---|---|---|
| `playPause()`, `next()`, `previous()` | the same names | |
| `seekBy(ms)` | `seek` | Negative goes back. |
| `seekTo(ms)` | `seek` | For scrubbing: while one is on its way, only the newest follows. |
| `setVolume(v)` | `volume` | 0 to 1; likewise only the newest follows. |
| `setShuffle(on)` | `shuffle` | |
| `setLoop("off" / "track" / "list")` | `loop` | |
| `raise()` | `raise` | The player's window; KWin may only mark it as wanting attention. |
| `openPlayer()` | `openPlayer` | Brings the player forward, see below. |
| `choose(id)` | | An `id` from `players`; empty is automatic. |
| `refresh()` | | Asks every player for its state again. Call it when the control opens, for players that change without saying so. |
| `openDefaultApp()` | `openDefaultApp` | See below. |

`position` moves at once on a seek, and goes back if the seek fails. Every other property waits for the player.

## Volume without MPRIS

The volume dial's binding, `MediaVolume` (`media-volume`), sets the player's own MPRIS volume where it works. Browsers' doesn't: Firefox has none, and Chromium says yes and keeps its own. For those it sets the volume of the player's sound streams in PipeWire instead (`StreamVolume`, `src/host/bindings/streamvolume.h`, built with WirePlumber), as Plasma's applications sliders and `wpctl` would.

- **When:** the player has no MPRIS volume, or its volume is read-only (`CanControl` false), or it has ignored one (a set of more than 10% that it kept, seen 1.5 s later). In that last case the value it ignored goes to its streams then. A player whose own volume works keeps using it, streams or not.
- **Which streams** (`Stream/Output/Audio`): those played by the process that owns the player's bus name, or by any of its children (Chromium plays from a helper; Firefox from itself or a helper). A stream's processes are its `application.process.id` and its client's `pipewire.sec.pid`. For a Flatpak player, whose bus name the D-Bus proxy owns, those of the same Flatpak app: the stream's `pipewire.access.portal.app_id`, or the app its process runs in. Nothing is matched by name.
- **The value:** WirePlumber's cubic scale, the one Plasma's sliders show; the loudest stream's. A set gives every stream of the player the same volume, and WirePlumber remembers it for the app as for any stream.
- **Not available,** and the slice dimmed, when neither works: a browser with no stream open (it closes it a while after pausing), for one.
- **One browser process plays for all its tabs:** this is the browser's volume, not the tab's.
- `MediaVolume.route` says which is in use: `"player"`, `"stream"` or empty.

Plasma's browser integration has a volume of its own (the page's), so a browser with it never needs this.

## Bringing the player forward

`openPlayer()` brings the current player to the front, if `canOpenPlayer`; then `playerOpened()`, or `requestFailed("openPlayer")`.

- **With CanRaise:** `Raise()`. MPRIS has no room for an activation token in it, and without one KWin leaves the window behind. But KWin also lets a window come forward when its app is the one the last token was asked for (`Workspace::mayActivate`, the same in Plasma 6.6, 6.7 and 6.8). So a token is asked for in the player's name first, from the window the person pressed in. Seen in a nested KWin 6.6.7 with a real click: a plain `raise()` leaves the window behind, `openPlayer()` brings it to the front. It needs a player that says its desktop entry, and that raises its window when told.
- **Without it, with an installed app:** that app is started, with a token; one that runs once comes forward.
- **A phone through KDE Connect:** KDE Connect's app (`org.kde.kdeconnect.app`) is started the same way, with a token. Its players say they can't be raised (`CanRaise` is always false, and `Raise()` does nothing: KDE Connect 25.12's `mprisremoteplayermediaplayer2.cpp`); one that could would be. Where the app isn't installed there is nothing to open.

## Nothing open: the default music app

`openDefaultApp()` starts the app System Settings' Default Applications shows as the music player: the preferred app for `audio/mpeg` (the same look-up as that page's).

- With none set by hand, that is the app the system prefers among those that play audio, as the page shows too.
- **If no installed app plays audio,** `hasDefaultApp` is false, and `openDefaultApp()` returns false and starts nothing. What the control shows then is a design question (open point).

## Covers

- A local file is passed on unread, so a file on a share that hangs holds nothing up. Draw it with `asynchronous: true`, and expect that it may fail to load: a Flatpak app may name a file only it can see.
- A data URL is written to the cache.
- One from the web is fetched into the cache in the background. `cover` is empty until it is there, and the last track's cover goes at once.
- The cache is `~/.cache/tick-tock/covers`, for the user only: 100 files (PLACEHOLDER), the least recently used go first. A fetch sends no cookies, stops at 10 MB or 15 s (PLACEHOLDERS) and keeps only a raster image.

## Positions

A clock keeps the position. It is read over D-Bus when something happens (the player appears; its status, rate or track changes; a seek), and once more a second later, since many players give the old place at first. `Seeked` corrects it. A player that still says 0 after a second of playing does not know, and `hasPosition` turns false.

## Tests

`tick-tock-controls.host.media-volume-streams`: `MediaVolume` with fake players and stand-in streams (silence into a null sink) in a private PipeWire and WirePlumber: a player without a volume and a stream of its own process (Firefox's way), one that ignores its volume with a stream from a child process (Chromium's), one whose volume works, another app's stream, which is never touched, and, where `pipewire-pulse` and `pacat` are installed, a PulseAudio client's stream, as browsers play. Skipped without PipeWire's tools.

`tick-tock-controls.host.media-player`: fake players on a private bus that leave things out, send wrong types, ignore what they are told, hang, or go away in mid-call. With `TICKTOCK_REAL_PLAYER=1`, the same program only reads a real player on the session bus and compares the clock with the player's own position.
