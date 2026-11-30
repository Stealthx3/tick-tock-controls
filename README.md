# tick-tock-controls

Controls inside the pie for Tick-Tock, the pie-driven shell for KDE Plasma. Release 1, component 4.

The seven control types (dial, detent dial, flip slices, color wheel, pull past the rim, reel, hub pad), the binding model, and the built-in bindings for output volume, screen brightness, the accent color and night light. Media bindings follow the video and music pies after release 1; the app-facing API is a later cycle.

| | |
|---|---|
| Depends on | tick-tock-pie-engine, tick-tock-input, tick-tock-themes (the views' colors). |
| Builds on | PipeWire, PowerDevil's `org.kde.ScreenBrightness`, KWin's `org.kde.KWin.NightLight`, KConfig and plasma-workspace's `plasma-apply-colorscheme`; later MPRIS, D-Bus and an xdg-desktop-portal backend. |
| First prototype | The dial bound to output volume, turned with a wheel, a finger and a two-finger twist. |
| Done when | One binding works unchanged with every release 1 input row, and each control matches its artbook plate. |
| Check first | The haptic tick on haptic touchpads. |
| Design sources | Artbook rules 2.7 to 2.16, plates pp. 39 to 46; case study pp. 39 to 41; motion studies (controls). |

## What is here (milestone M3)

- **Core** (`src/core`, C++ standard library): the binding model (`binding.h`), the endless dial and the detent dial (`dial.h`), the A to Z reel (`reel.h`), pull past the rim (`pull.h`), the color wheel (`colorwheel.h`) and the hub pad (`hubpad.h`): all seven control types.
- **Renderer** (`src/renderer`, QML module `org.ticktock.controls`): `ControlHost`, which sits between the input layer and the pie engine and runs the control open in the pie's place; `MemoryBinding`; `ControlLayer` with placeholder views of the dial, the detent dial, the color wheel, the hub pad, the reel and a slice pulled past the rim.
- **Host** (`src/host`, QML module `org.ticktock.controls.desktop`): the built-in bindings `OutputVolume` (PipeWire through WirePlumber) `ScreenBrightness` (PowerDevil), `AccentColor` (kdeglobals) and `NightLight` (PowerDevil with KWin's night light), and `tick-tock-controls-demo`.
- The binding model and the built-in bindings: `docs/bindings.md`. Status, open points and interface needs: `docs/status.md`.

A host puts it together like this (the pie engine and input layer are used through their QObject interfaces, with no link):

```qml
PieController { id: pie }
ControlHost { id: controls; pie: pie; OutputVolume {} ScreenBrightness {} }
PieView { controller: pie }
ControlLayer { host: controls }
PieInputArea { controller: controls }
```

License: GPL-2.0-or-later.

Visibility: public on GitHub (decided 29 Nov 2026) until the project owner says otherwise.
