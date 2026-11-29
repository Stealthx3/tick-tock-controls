# tick-tock-controls

Controls inside the pie for Tick-Tock, the pie-driven shell for KDE Plasma. Release 1, component 4.

The seven control types (dial, detent dial, flip slices, color wheel, pull past the rim, reel, hub pad), the binding model, and the built-in bindings for output volume and screen brightness. Media bindings follow the video and music pies after release 1; the app-facing API is a later cycle.

| | |
|---|---|
| Depends on | tick-tock-pie-engine, tick-tock-input. |
| Builds on | PipeWire, PowerDevil's `org.kde.ScreenBrightness`; later MPRIS, D-Bus and an xdg-desktop-portal backend. |
| First prototype | The dial bound to output volume, turned with a wheel, a finger and a two-finger twist. |
| Done when | One binding works unchanged with every release 1 input row, and each control matches its artbook plate. |
| Check first | The haptic tick on haptic touchpads. |
| Design sources | Artbook rules 2.7 to 2.16, plates pp. 39 to 46; case study pp. 39 to 41; motion studies (controls). |

License: GPL-2.0-or-later.

Visibility: public on GitHub (decided 29 Nov 2026) until the project owner says otherwise.
