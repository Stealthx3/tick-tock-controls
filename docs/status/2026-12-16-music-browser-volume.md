<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-16 music-browser-volume: volume for Firefox and Chromium in the music control (in review)

**Asked** (integration, round 32, item 46): browsers' MPRIS players have no working volume, so the music control's volume did nothing for them. Set a browser player's volume through its sound stream where the MPRIS volume is missing or read-only. Players with a working MPRIS volume keep using it. The open point of `2026-12-16-music-control.md`.

**Done.**
- **`StreamVolume`** (`src/host/bindings/streamvolume.h`, with WirePlumber): the volume of a player's PipeWire streams, on WirePlumber's cubic scale.
  - A stream is the player's when it is played by the process that owns the player's bus name, or by any of that process's children. A stream's processes are its `application.process.id` and its client's `pipewire.sec.pid`.
  - For a Flatpak player, whose bus name is owned by the D-Bus proxy, a stream from the same Flatpak app counts: the portal's app id, or the app its process runs in.
  - Nothing is matched by name.
- **`MediaVolume`** uses the player's MPRIS volume where it works. Otherwise it uses the streams: when the player has no volume, a read-only one, or one it has ignored. With Chromium the first turn of more than 10% goes to the player. Once the player is seen to keep its own volume (1.5 s), that value and every later one go to the streams. `MediaVolume.route` says which is in use.
- `MediaPlayerSource` gains `playerPid()` and `playerFlatpakApp()` (C++).
- Without WirePlumber, `MediaVolume` is as it was.
- Described in `docs/media-player.md`, "Volume without MPRIS".

**Tests** (`host.media-volume-streams`; fake MPRIS players, stand-in streams playing silence into a null sink, a private PipeWire and WirePlumber):
- the matching rules, Flatpak included, and reading a process's parent;
- Firefox's way: no MPRIS volume, a stream from the player's own process. The dial sets the stream, follows a volume set elsewhere, and is unavailable once the stream ends;
- Chromium's way: a volume it ignores, the stream from a child process. The value moves to the stream, and nothing more goes to the player;
- a working MPRIS volume stays the player's, and its stream is left alone;
- in every case another app's stream is never touched;
- a PulseAudio client's stream (`pacat`, a child, through `pipewire-pulse`), as browsers play. It runs where `pipewire-pulse` and `pacat` are installed (`outputvolume-real.sh` now starts `pipewire-pulse` if it is there), and is skipped otherwise.

Passed on Arch (PipeWire 1.6, WirePlumber 0.5.21) and Debian 13 (PipeWire 1.4, WirePlumber 0.5.8). The images have no `pipewire-pulse`, so the PulseAudio case was run once in a throwaway Arch container with it added: passed. With a media role the stand-ins took each other's volume on Debian's WirePlumber, so they have none.

**Not checked:**
- real Firefox and Chromium;
- Flatpak or Snap browsers;
- the Dell.

What should hold there, from reading and not measured:
- Chromium's audio service is a child of the browser process;
- inside a Flatpak the process id a stream gives is the sandbox's own, so there the app id has to match.

**Open.**
- A browser closes its stream a while after pausing; until it plays again the volume slice is dimmed.
- One browser process plays for all its tabs, so this is the browser's volume, not the tab's.
