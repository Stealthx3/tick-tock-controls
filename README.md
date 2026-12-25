# tick-tock-controls

Controls inside the pie for Tick-Tock, the pie-driven shell for KDE Plasma. Release 1, component 4.

Part of the Tick-Tock release 1 candidate: install the [.deb from tick-tock-shell](https://github.com/Stealthx3/tick-tock-shell/releases/tag/v0.1.0-rc.20261212).

<table>
<tr>
<td width="50%"><img src="docs/readme/shot-dial.png" alt="The dial open in the pie's place, bound to output volume: 56% on Speakers in the hub, with a mute button at the bottom and a back button outside the rim."></td>
<td width="50%"><img src="docs/readme/shot-reel.png" alt="The A to Z reel open for a long Apps menu: the letters round the hub, Ark at the marker, and the names after it along the rim."></td>
</tr>
<tr>
<td><sub><b>The dial,</b> turning output volume with a wheel, keys, a finger on the rim or a two-finger twist.</sub></td>
<td><sub><b>The reel,</b> which replaces the list for long menus: letters round the hub, names along the rim.</sub></td>
</tr>
</table>

<sub>Screenshots of the controls demo built from main, in a headless nested KWin with the Ember theme (1280 × 800, cropped).</sub>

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

- **Core** (`src/core`, C++ standard library): the binding model (`binding.h`), the endless dial and the detent dial (`dial.h`), the A to Z reel (`reel.h`; a reel slice with `control.args.order` `"kept"` keeps its items' order and has no letters, for the clipboard history), pull past the rim (`pull.h`), the color wheel (`colorwheel.h`) and the hub pad (`hubpad.h`): all seven control types.
- **Renderer** (`src/renderer`, QML module `org.ticktock.controls`): `ControlHost`, which sits between the input layer and the pie engine and runs the control open in the pie's place; `MemoryBinding`; `ControlLayer` with placeholder views of the dial, the detent dial, the color wheel, the hub pad, the reel and a slice pulled past the rim.
- **Host** (`src/host`, QML module `org.ticktock.controls.desktop`): the built-in bindings `OutputVolume` (PipeWire through WirePlumber) `ScreenBrightness` (PowerDevil), `AccentColor` (kdeglobals) and `NightLight` (PowerDevil with KWin's night light), and `tick-tock-controls-demo`.
- **The calendar** (`calendar.h`, `CalendarView.qml`, `PlasmaCalendarEvents`): a month in the pie's place with the desktop's holidays and events, for the Timepiece's Calendar slice: `docs/calendar.md`.
- A control's view and the morph from the pie to it, and how to add one: `docs/control-views.md`. The binding model and the built-in bindings: `docs/bindings.md`. Status, open points and interface needs: `docs/status.md`.

A host puts it together like this (the pie engine and input layer are used through their QObject interfaces, with no link):

```qml
PieController { id: pie }
ControlHost { id: controls; pie: pie; OutputVolume {} ScreenBrightness {} }
PieView { controller: pie }
ControlLayer { host: controls }
PieInputArea { controller: controls }
```

## Roadmap

Tick-Tock grows one form factor at a time, on the same pie engine. Every release keeps the earlier ones working.

| Release | What it adds | First hardware |
|---|---|---|
| **Release 1** (release candidate now) | The desktop and laptop shell on KDE Plasma 6 (Wayland): the home pie and search, controls inside the pie, context pies, the Timepiece, notifications, the window overview, the Table and widgets, and themes. Mouse, touchpad, keyboard, pen and touch screen. Shipped as a `.deb` for Ubuntu 26.04. | A Linux desktop and a 2016 laptop as the low-end floor |
| **Release 1.5** | Gestures and game controllers on the desktop: shared hold timings, a gesture vocabulary in the input layer, and SDL3 controllers working alongside KWin. | The same machines, plus a desktop controller |
| **Release 2** | PC handhelds: a 10-foot-friendly layout driven by the controls and the touch screen. | Steam Deck |
| **Release 3** | The living room: TV and remote, with a game mode. | A home theater PC |
| **Release 4** | Tablets. | A Linux tablet |
| **Later** | Phones, watches and XR, on thin hosts around the same portable core. | |

Alongside the releases, **Tick-Tock OS** is planned: an Ubuntu 26.04 LTS based distribution with Tick-Tock as its default session, starting after the first package release.

License: GPL-2.0-or-later.

Visibility: public on GitHub (decided 29 Nov 2026) until the project owner says otherwise.
