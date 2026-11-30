# Status

## Check first: the haptic tick on haptic touchpads (answered 2026-11-29)

**Result: the hardware and the kernel can tick, but nothing lets a Wayland client ask for it today.** The dial, the detent dial and the reel report every tick as an event (`ControlHost.tick`), so a haptic route can be added later without touching the controls; until then the tick is visual only (the dial turns one tick mark).

What exists, layer by layer (sources checked 29 Nov 2026):

- **Kernel: yes, since Linux 6.18.** Haptic touchpads that follow the HID Haptics page (the Windows "haptic touchpad" pads, first the Elan 2703) are driven by `hid-multitouch` with the new `hid-haptic` code (`CONFIG_HID_HAPTIC`). Userspace plays effects through ordinary evdev force feedback: upload an `FF_HAPTIC` effect (`struct ff_haptic_effect`: a HID waveform usage, vendor waveform page, intensity in percent, repeat count, retrigger period) with `EVIOCSFF`, then write `EV_FF` to play it. Waveforms are whatever the pad lists. The pad's firmware plays its own press and release clicks ("device mode"); uploading PRESS or RELEASE effects switches it to "host mode", where userspace must play every click. The device property `INPUT_PROP_PRESSUREPAD` marks such pads. ([HID pull for 6.18](https://lkml.iu.edu/2509.3/04466.html), [series v3](https://lkml.iu.edu/2508.2/02879.html), [`hid-haptic.c`](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-haptic.c), [`input.h`](https://github.com/torvalds/linux/blob/master/include/uapi/linux/input.h)). Fixes followed in 2026 (FF set-up race; a reported use-after-free when an evdev fd outlives the device, [LKML](https://lkml.iu.edu/2607.3/02023.html)); which distribution kernels enable `CONFIG_HID_HAPTIC` is not checked.
- **Device access: only the compositor.** `/dev/input/event*` is `root:input 0660`; logind hands the touchpad's fd to KWin (`TakeDevice`), and `70-uaccess` gives the session user joysticks only, not touchpads. A shell client such as the pie cannot open the pad, and putting the user in the `input` group would expose every keyboard: not an option.
- **libinput: no haptics API.** It reads `INPUT_PROP_PRESSUREPAD` to recognise pressure pads (MR 1359, merged). An open proposal (MR 1508, August 2026) would have libinput take host mode, upload click effects and add pressure thresholds and click strength; it offers nothing to clients and is not merged ([MR 1359](https://gitlab.freedesktop.org/libinput/libinput/-/merge_requests/1359), [MR 1508](https://gitlab.freedesktop.org/libinput/libinput/-/merge_requests/1508)).
- **Wayland and KWin: nothing.** No protocol in wayland-protocols or plasma-wayland-protocols, and no KWin merge request, offers clients haptic or force feedback (searched by title and description; the closest is KWin's game-controller work item, [kwin#296](https://invent.kde.org/plasma/kwin/-/work_items/296)). KWin scripts have no force-feedback API either.

What it would take (for the project, not built): a small Wayland protocol (or a KWin D-Bus call) through which a privileged shell surface asks the compositor to play a named effect ("tick", "detent", "lock") on the device that produced the last input event, with KWin uploading `FF_HAPTIC` effects to pads that have them. That is a KDE merge request to KWin and plasma-wayland-protocols (standing rules: upstream first, no compiled KWin plugin). It cannot be checked without a haptic pad; see Open points.

## Milestone M0 (Groundwork): done

Merged (#1): the layered CMake skeleton, the exported package, CI and REUSE.

## Milestone M3 (core interaction): done (merged 2026-11-29)

Merged as tick-tock-controls#2, with tick-tock-pie-engine#5 (menu format version 2) and tick-tock-input#3 (matrix format version 2).

**Fix (2026-11-30):** the host layer did not configure on Ubuntu with Plasma 6.6.7 ("Unknown CMake command qt_add_resources" in `src/host/demo`): that setup does not define Qt's versionless CMake commands. The demo now uses `qt6_add_resources`; configure, build and tests pass on `ubuntu-plasma` and `arch-plasma`.

**Exit check, our share of M3** (*the dial turns output volume from the mouse wheel, a touchpad and the keyboard in the nested session, flip slices toggle, and the reel replaces the engine's list for long menus; tests cover the binding model and each control's state*): **passed** in the lab on Plasma 6.8.3 (Arch), as `tick-tock-controls.e2e.dial-volume` in tick-tock-shell's integration build with the three branches as local sources. In a headless nested `kwin_wayland`, with PipeWire and WirePlumber running a null sink as the default output, the demo app's pie opens; a click on Volume opens the dial in the pie's place; three wheel notches, Up and Page Up, a finger circling the rim 30° (a touchpad's pointer with the button held) and a two-finger twist of 30° on the touch screen take `wpctl get-volume` from 0.50 through 0.56, 0.68 and 0.78 to 0.88, with one tick per step (19); Esc restores the pie; two clicks on the Mute flip slice mute and unmute with the pie open; a click on the twenty-item Apps submenu opens the A to Z reel, two Downs and Enter pick Discover. The whole integration suite passes there (28 tests, the M1 first test included), and on Ubuntu 26.04 with Plasma 6.6.7 (26 tests; the end-to-end test is skipped there, see Interface needs).

What this project adds:

- **The binding model** (`src/core/binding.h`, `docs/bindings.md`): a value source with read, write and change notification and a description (range, step, page, units, an on/off switch). Bindings are read by name between modules, so any module can provide one.
- **The built-in bindings** (`src/host`, QML module `org.ticktock.controls.desktop`): `OutputVolume` (`output-volume`, `output-mute`) on PipeWire through WirePlumber's mixer and default-nodes APIs, and `ScreenBrightness` (`screen-brightness`) on PowerDevil's `org.kde.ScreenBrightness`.
- **The dial** (`src/core/dial.h`, rule 2.9): turned by the wheel and a two-finger scroll (one tick per notch), a two-finger twist, keys (a tick each; Page Up and Page Down jump), the bar in the hub (absolute) and a finger circling the rim (the angle swept); one tick per step, an end stop at the range's ends, Mute on the rim at the bottom, the orbiting Back button (rule 2.7). It keeps turning from its last request while a slow source catches up.
- **Flip slices** (rule 2.12): the engine shows and flips them (pie-engine pull request); `ControlHost` keeps each in step with its bound value both ways; a click or key flips and stays open, a stroke flips and closes (rule 2.26); the hub counts what is on.
- **The A to Z reel** (`src/core/reel.h`, rules 2.15 and 2.21): every level of more than eight items, down to the third, opens as a reel in the pie's place instead of the engine's list. Names sorted A to Z spin along the rim past a marker; letters on the inner ring jump; the wheel, keys, twist and a flick with decaying momentum spin it; the hub or Enter picks at the marker; Back restores the previous pie.
- **`ControlHost`** (renderer): sits between the input layer and the pie, passes intents to the pie or to the control open in its place (each control runs its own input until a selection or Back, rule 2.7), and makes long levels and control slices possible by setting the engine's `controlsAvailable`. A host without it keeps version 1 behaviour.
- **Placeholder views** (`ControlLayer`, `DialView`, `ReelView`): system palette only; the look belongs to tick-tock-themes.
- **`tick-tock-controls-demo`** (host): the case study's prototype, the dial bound to output volume, with brightness, flips and a long menu.
- **Tests**: the binding model and the dial (`core.dial`, including one binding turned the same by every input), the reel (`core.reel`), `ControlHost` with the real engine (`renderer.controlhost`), the brightness binding against a stand-in PowerDevil (`host.screen-brightness`) and the end-to-end exit check (`e2e.dial-volume`).

In the other projects (pull requests, reviewed by tick-tock-shell as shared-interface changes):

- **tick-tock-pie-engine, menu format version 2**: items gain `control` (type, binding, args) and `checked`. Control slices and long levels open in the pie's place as levels of their own (forms `Control` and `Reel`), reset held input and take no engine input; Back restores the pie; flip slices are switches; pull past the rim stays dimmed until it is built. Version 1 documents read unchanged.
- **tick-tock-input, matrix format version 2**: `when: control`; the `rotate` event; the `turn`, `twist` and `jump` intents; bindings for the wheel, two-finger scroll and twist, Up and Down, Page Up and Page Down on an open control. `PieInputArea` passes twists from touchpad gestures and two touch points. The fake-input driver gains `scroll` and touch commands.

## Milestone M5: pull past the rim (merged 2026-11-30)

Merged as tick-tock-controls#4, with tick-tock-pie-engine#6. Rule 2.14: a destructive slice is pulled past the rim to a notch; let go there and its action runs, let go early and it springs back and nothing happens.

- **The engine** (pull request): with `ControlHost` present a pull slice is no longer dimmed. A click, a stroke that ends on it, Enter or its shortcut only aims it (case study p. 27, interpretation); its action runs only through the new `confirmPull(index)`. The new `held` property tells the host a press or the summon's own press is down. The menu format does not change.
- **The core** (`src/core/pull.h`, `PullModel`): the pull is measured along the slice's direction from where it was grabbed (the rim, if grabbed inside it), so sideways drift does not count. It locks at the notch with one click, holds still while locked, and unlocks when dragged back 25 px past the notch (motion studies). Pulses come every 120 ms at the rim, quickening to every 24 ms near the notch, and grow stronger with the pull. The notch distance and the give scale with pie zoom.
- **`ControlHost`**: grabs a pull slice when a held press or stroke aims it, so a press on the slice and a stroke out of the hub both work. While the slice is pulled the pointer is the pull's and the pie does not see it. On release it calls `confirmPull` when locked; otherwise the pie takes the release on the slice itself and stays open. New: the `pull` property (a `PullController`) and the `pulsed(control, strength)` signal; the lock emits `ticked("pull", 1)`. Pull past the rim does not take the pie's place: the pie stays.
- **`PullView`** (placeholder look, in `ControlLayer`): the slice stretched out to the pointer, the notch, a spring back (360 ms), a snap past the notch that settles (280 ms) with a flash, and a tremble with each pulse.
- **Tests**: `core.pull` (grab, stretch, lock, give, pulses, zoom, screen edge) and five cases in `renderer.controlhost` with the real engine (a click only aims; a pull past the notch runs the action and closes the pie; an early release over another slice only cancels; dragged back out unlocks; a stroke out of the hub grabs at the rim). Results: the integration build passes on Plasma 6.8.3 on Arch (13 of the controls and engine tests, the M3 end-to-end test included) and on Plasma 6.6.7 on Ubuntu (27 of 27).

## Milestone M5: the detent dial (merged 2026-11-30)

Merged as tick-tock-controls#5. Rule 2.11 and plate p. 40: stepped values such as a timer, a brush size or a zoom level.

- **The core**: `DialModel` in detent mode (`DialMetrics::detent`).
  - A full turn spans the range, like a kitchen timer's face: 0 at 12 o'clock, one detent per step (360° divided by the number of steps), an arc filling to the value.
  - It clicks at each step and stops at both ends with no wrap.
  - Labels round the ring every round number of detents, at most six (a timer of 0 to 60 gets 0, 10, ..., 50).
  - Every dial input works the same: wheel, keys, Page Up and Down, twist, and a finger round the ring. The arc follows the finger at any distance.
  - No bar in the hub and no Mute; Back orbits as on the dial.
- **The renderer**: ControlHost opens `detent-dial` slices as a `DialController` with `detent` set; `ticked("detent-dial", ±1)` per click. New properties `detent`, `arcAngle`, `labels`, `degreesPerStep`. `DetentDialView` is the placeholder look: the scale and labels, the arc (a 240 ms snap with overshoot, the motion studies' 120 ms doubled), the value with its unit in the hub, and Back.
- **Tests**:
  - `core.dial`: a 0 to 60 minute timer through every input, its labels and end stops; a five-step zoom.
  - `renderer.controlhost`: the timer slice opens a detent dial in the pie's place, clicks per step, and Back.

## After M5: the night light binding (in review)

Maintainer decision 2026-11-30 (former open point 32).

- **The host layer**: `NightLight` (binding id `night-light`, a pair binding for the hub pad), in `src/host/bindings/nightlight.*`.
  - Up is brightness: PowerDevil, through a `ScreenBrightness` inside it. Right is warmth: KWin's night light colour temperature, from 0 (6500 K, no tint) to 1 (1000 K), linear (the Night Light settings page's range; placeholder mapping).
  - A warmth change is applied as the settings page applies its sliders. KWin's `preview()` tints the screen at once. Once the turning pauses (600 ms, placeholder) the temperature is saved to kwinrc's `[NightColor]` with Notify, which KWin reloads, and the preview stops.
  - Which temperature is saved: open point 34.
  - Presets Day, Reading, Evening and Night (plate p. 46) with placeholder values (1, 0), (0.8, 0.3), (0.6, 0.6), (0.3, 0.85); edge words "brighter", "cool" and "warm".
  - Available while either service is there. Without PowerDevil (the lab, desktops without a backlight) only warmth moves.
- **Tests**: `host.night-light` with stand-ins for both services: the pad's description, the preview then save, fast turning saving once, the day temperature by day, turning night light on, brightness and a preset at once. `host.night-light-kwin` runs the binding against **a real KWin** (nested `kwin_wayland --virtual`, `tests/host/nightlight-real.sh`). KWin 6.8.3 (Arch) and 6.6.7 (Ubuntu) both reload the saved temperature as their own `targetTemperature`. PowerDevil is not in the lab containers: brightness is tested with the stand-in only.

## After M5: the accent color binding (in review)

Maintainer decision 2026-11-30 (former open point 29).

- **The host layer**: `AccentColor` (binding id `accent-color`, a color binding), in `src/host/bindings/accentcolor.*`; it adds KConfig (Core) to the host layer's dependencies.
  - It reads `AccentColor` from kdeglobals' `[General]` group (with none, the scheme's selection color).
  - It applies a color the way System Settings' Colors page does. It runs plasma-workspace's `plasma-apply-colorscheme --accent-color`, the same `applyScheme()` over kdeglobals with KWin's blend and KGlobalSettings' PaletteChanged, so apps restyle live. The tool does not store the setting, so the binding then writes `AccentColor` as the page does after the colors (found in the lab: the tool alone leaves `[General]` without it).
  - Picking turns "accent color from wallpaper" off, as a custom color on the Colors page does (interpretation).
  - The tool runs once at a time; requests meanwhile are coalesced to the latest. Without the tool the binding is unavailable.
  - Changes from elsewhere show live: kdeglobals written with Notify (KConfigWatcher), or PaletteChanged.
  - Colors are read and written in KConfig's `r,g,b` text form, so the binding needs no KConfigGui (whose QColor support Ubuntu's linker drops as unused).
- **Tests**: `host.accent-color` on a private bus and config folder, with a stand-in tool (the test program itself): reading, the fallback, a request confirmed exactly as asked, the wallpaper flag, coalescing, live changes both ways, no tool; and **the real `plasma-apply-colorscheme`** where installed (it runs in the lab on Arch and Ubuntu 6.6).
- Not in the demo menu yet: a seventh slice would move the end-to-end test's slice positions.

## After M5: uneven detents, binding interface version 4 (in review)

Maintainer decision 2026-11-30 (former open point 25).

- **The core**: `BindingDescription::detents`, a list of stops (`stops()` sorted without repeats, `nearestStop()`). With a list, `clamped()` snaps to the nearest stop and `DialModel` steps through the stops instead of the step grid; the detent dial spaces them evenly round its turn (four stops: 120° apart, the last sharing 12 o'clock with the first, as on the even grid), with its arc by the stop's place in the list and labels on the stops. The endless dial steps through them too, and its bar snaps. No list: the even step grid, as before.
- **The renderer**: a `detents` property (a list of numbers) on `ValueBinding` and `MemoryBinding`; `ObjectBinding` reads it by name.
- **Tests**: `core.dial`: uneven zoom stops (unsorted, with a repeat) through every input, end stops, snapping and a slow source; the endless dial's steps and bar. `renderer.controlhost`: a timer listing 1, 3, 5, 10, 15, 30 and 60 minutes.
- `docs/bindings.md`: version 4.

## Milestone M5: the color wheel (merged 2026-11-30)

Merged as tick-tock-controls#6. Rule 2.13 and plate p. 42: hue around the ring, softer tints toward the hub, the chosen color and its code in the hub.

- **Color bindings** (`docs/bindings.md`, interface version 2): a binding's description has a `kind`, either a number or a color. A color binding reads and requests a color (`Hsv` in the core; `kind: "color"`, a `color` property and `requestColor(QColor)` between modules; `MemoryBinding` has `kind` and `currentColor`). Additive: bindings without `kind` are numbers, as before.
- **The core** (`src/core/colorwheel.h`, `ColorWheelModel`):
  - A pointer, pen or finger anywhere outside the hub sets the color. Its direction is the hue, red at 12 o'clock and running clockwise. Its distance from the hub is the saturation: none at the hub's edge, full at the rim and beyond.
  - The color's brightness is kept.
  - The wheel, keys (5° a step) and Page Up and Down (30°) turn the hue round the step grid, ticking once per step in the direction turned; a twist turns it with the fingers.
  - Like the dial, it keeps turning from its own last request until the source confirms.
  - Back orbits as on the dial.
- **The renderer**: ControlHost opens `color-wheel` slices as a `ColorWheelController` (the new `colorWheel` property) and routes the input to it. Each hue step crossed emits `ticked("color-wheel", ±1)`. A color-wheel slice bound to a number, or to nothing, shows as unavailable. `ColorWheelView` is the placeholder look:
  - a conical hue ring with tints toward the hub, drawn at the color's brightness;
  - a knob that follows with 50 ms of lag (the motion studies' 25 ms, doubled);
  - the hub filled with the color and showing its code;
  - Back.

  The ring was rendered offscreen in the lab and sampled: hues 0, 90, 180 and 270 sit at 12, 3, 6 and 9 o'clock.
- **Tests**:
  - `core.colorwheel`: codes, point to hue and saturation, the hub, every input with its tick direction, greys, pending requests, unavailability, Back.
  - `renderer.controlhost`: picking cyan at the rim keeps the brightness, the wheel turns the hue, Back; a wheel bound to a number is unavailable.

## Milestone M5: the hub pad (merged 2026-11-30)

Merged as tick-tock-controls#8. Rule 2.16 and plate p. 46: two linked values, such as brightness and warmth, share the hub as a pad, with presets as slices around it.

- **Pair bindings** (`docs/bindings.md`, interface version 3, additive): a second value with its own range, step, page and unit, plus the words on the pad's edges and named presets.
- **The core** (`src/core/hubpad.h`, `HubPadModel`):
  - The pad is the hub grown into a square, its half side half the rim radius (PLACEHOLDER).
  - Up raises the first value and right the second. A press on the pad moves the puck there, and dragging sets both values at once; past the pad's edges the puck holds to them.
  - Presets are equal slices from 12 o'clock in the binding's order (the plate's Day, Reading, Evening and Night fall at 12, 3, 6 and 9), out to the screen edge. A press and release on the same one applies it.
  - The wheel, keys and Page Up and Down step the first value; a twist steps the second, 6° a step.
  - One tick per step of either value. Back orbits as on the dial.
- **The renderer**: ControlHost opens `hub-pad` slices as a `HubPadController` (the new `hubPad` property; `presetApplied(index)`; `ticked("hub-pad", ±1)`). A pad bound to anything but a pair shows as unavailable. `HubPadView` is the placeholder look:
  - the pad with its edge words, its two values and a puck that glides to a preset in 440 ms (the motion studies' 220 ms, doubled);
  - the preset slices, the current one marked and the chosen one flashing;
  - Back.
- **Tests**:
  - `core.hubpad`: geometry, dragging both values, presets and their sectors, every input, pending requests, Back and unavailability, the second axis's text.
  - `renderer.controlhost`: dragging the puck to a corner, the Evening slice, the wheel and a twist, Back.

All seven control types now exist; ControlLayer's "not built yet" placeholder is kept only for a control type this host does not know.

## WirePlumber init shares the process (in review)

`OutputVolume` now calls `wp_init(WP_INIT_ALL & ~WP_INIT_SET_GLIB_LOG)`. With `WP_INIT_ALL`, GLib aborted when another WirePlumber user in the same process (the Timepiece host's MicrophoneStatus) set GLib's log writer a second time (found by the Timepiece thread). WirePlumber's messages now go through GLib's default log writer.

## Next

- **Milestone M5 is done for this project** (2026-11-30): all seven control types exist. Context pies can use pull past the rim.
- **Waiting on tick-tock-input's matrix format version 3** (see Interface needs). The integration session routes it to an input thread. When it lands, `ControlHost` takes `aim`, `pull` and `step2`, and the color wheel, pull past the rim and the hub pad use them (open points 22, 28 and 31).
- **Maintainer decisions of 2026-11-30** (Decision log): uneven detents (#10), the accent color binding (#11) and the night light binding, all in review, one pull request each.
- **With hardware:** the checks under "Needs real hardware".

## Needs real hardware

- **A haptic touchpad**: the tick (see Check first), once a route exists.
- **A touchpad's two-finger twist**: KWin forwards pointer-gesture pinches to the surface; Qt turns their rotation into `RotateNativeGesture`, which `PieInputArea` routes as a twist. Its sign and units (degrees, clockwise) are taken from the Wayland protocol and not seen on a device yet; the nested session's fake input has no gestures.
- **A real mouse wheel**: one notch should be one tick (value120 of 120); KWin's fake axis carries no value120, which the end-to-end test calibrates for.
- **A touch screen** for the twist on real panels, and **a pen** (its row drives the dial through the same pointer calls; not tested end to end).
- **A real backlight with PowerDevil**: the display chosen, the indicator flag, the step.
- **A live Plasma session**: the screen tint following the night light pad on a real display (the lab checks KWin's values, not gamma on screen), and brightness through a real PowerDevil;
  running apps restyling as the accent color wheel turns (the lab checks kdeglobals and the tool, not apps on screen), and how fast the tool's runs feel while turning.
- **Real audio hardware**: volume through a device's route (WirePlumber's mixer API handles it; only a null sink is tested).

## Decision log

Answers to former open points; the numbers are kept free.

- **25, uneven detents** (maintainer decision, 2026-11-30): yes. A binding may list explicit detent stops (zoom 33, 50, 67, 100%); the detent dial snaps to those, spaced evenly round the arc. The even step grid stays the default when no list is given. An additive binding interface change: version 4.
- **29, a built-in color binding** (maintainer decision, 2026-11-30): release 1 ships the **accent color** on the color wheel: Plasma's `AccentColor` in kdeglobals, applied the way System Settings does, so apps pick it up live. Tested with stand-in services, and against the real ones in the lab where they exist.
- **32, a built-in pair binding** (maintainer decision, 2026-11-30): release 1 ships **night light** on the hub pad: brightness (PowerDevil) with night-light temperature (KWin's `org.kde.KWin.NightLight`). Presets from plate p. 46 (Day, Reading, Evening, Night) with placeholder values. Tested as the accent color is.

## Open points

Questions the design documents do not answer; each has a `GUESS` or `PLACEHOLDER` mark in code.

1. **Haptic route.** No API exists (Check first). Which component asks KWin for it, and the protocol upstream.
2. **Dial turning ratio**: one tick mark of 6° per step, for the twist and the rim (motion studies' guess). **One wheel notch is one tick** (the plate p. 38 says so; the decision log still lists "how far one scroll notch turns" as open).
3. **"Distance from the hub sets precision"** (plate p. 38): within the rim the dial turns under the finger; further out a sweep turns it less, in proportion to the distance (guess).
4. **End of the range**: the dial stops, with no tick and no turn (guess).
5. **Back's place** on its orbit: half past seven, as drawn (decision log, open), 26 px outside the rim (placeholder); whether it moves away from the hand is open.
6. **Sizes** of the bar (1.3 hub radii, 0.4 hub radii below the centre), Mute and Back (placeholders).
7. **Enter on the dial** keeps the value and closes the pie (placeholder: a selection ends a control, rule 2.7).
8. **Keys on a control**: Up raises and Down lowers (Right and Left as on the pie, clockwise raises); Page Up and Page Down jump 10% of volume (the decision log's old bumper jump) and 20% of brightness (guesses). On the reel this makes Up and the wheel up move toward A.
9. **Volume range**: 0 to 100%; Plasma's "raise maximum volume" (150%) is not offered. Balance is not kept: a turn sets every channel alike.
10. **Brightness**: the first internal display (else the first), 5% a tick, PowerDevil's indicator suppressed; several displays are open (the hub pad of plate p. 46 sets brightness and warmth together).
11. **A control near a screen edge** moves just far enough to stay whole on screen (placeholder; the documents say nothing).
12. **The reel's layout**, read from plate p. 38 and guessed: the marker at 3 o'clock, names every 18°, letters from about half past five clockwise to 1 o'clock, a "#" for names not starting with A to Z, sorting by label ignoring case (locale-aware collation is open). Timings: momentum time constant 760 ms, a letter's spin 640 ms (the motion studies' 380 and 320 ms, doubled for the default look), settling 240 ms (placeholder).
13. **A submenu chosen on a reel** opens in the reel's place; Back returns to the reel (interpretation of rule 2.7).
14. **Flip slices**: the hub's "N on" wording (placeholder, English); a plain value bound to a flip is on at its maximum (interpretation); Enter and quick-selects flip and stay open like a click (interpretation of rule 2.26).
15. **Two fingers on a touch screen** drop the single-finger stroke they interrupt, so nothing is chosen (interpretation, in tick-tock-input).
16. **Control types a host does not know** (from a newer menu) open in place with their name and Back.
17. **Animations** of closing (the dial folding into the hub, the reel folding back, the slices blooming back) are not drawn yet; Back orbits out (440 ms) and the dial turns (120 ms, placeholder).
18. Placeholder names: QML module `org.ticktock.controls.desktop`, types `OutputVolume`, `ScreenBrightness`, `MemoryBinding`, `ControlHost`, `ControlLayer`; and those chosen at M0 (CMake package `TickTockControls`, target `TickTock::ControlsCore`, QML URI `org.ticktock.controls`).
19. Toolchain minimums (CMake 3.24, Qt 6.8, KDE Frameworks 6.13) follow from the 6.6 LTS question (plan section 10).
20. **Pull past the rim: how far.** The notch sits 72 px past the grab at zoom 1 (placeholder; the decision log lists "how far a slice must be pulled" as open). The 25 px of give, the pulse rates and the 1.5 px tremble are the motion studies' guesses. The pulse rates are not doubled for the half-speed look, because they are haptics and not animation (interpretation).
21. **Pull near a screen edge**: where the notch would lie past the screen edge it moves inward so it stays reachable, but never closer than 32 px to the grab (placeholder). This weakens the safety near edges, and destructive slices sit at the bottom slot (rule 2.29), so a pie near the bottom edge meets it first.
22. **Pulling without a pointer**: keys, a D-pad and a stick have no way to pull yet, and a pull slice only aims. The motion studies give a gamepad the right trigger (pulled to the notch, eased back, let go), which needs an analog trigger intent from tick-tock-input. The keyboard has none in the documents.
23. **Pull in a list** (below the third level, rule 2.23): a list has no rim, so a pull item there can be aimed but not pulled (placeholder).
24. **Let go early**: the pie stays open, aimed at the pull slice (interpretation: "releasing early cancels" the pull, not the pie). A stroke that comes back inside the grab lets go of the slice, and the pointer is the pie's again.

26. **Enter on the detent dial** keeps the value and closes the pie, as on the dial. The watch's "pressing the crown starts it" (plate p. 41) belongs to the timer's binding, not to the control (interpretation).
27. **The color wheel's layout**: red at 12 o'clock with hue running clockwise, and saturation from none at the hub's edge to full at the rim, read from plate p. 42 (placeholder). Its brightness cannot be changed on the wheel (the plate shows none). Picking on black starts at full brightness, and turning a grey starts from full saturation (placeholders).
28. **The color wheel's steps**: 5° of hue a notch or key, 30° a page, and a tick every 5° (guesses). Keys cannot change saturation. The gamepad's "tilt the left stick to the hue" (motion studies) needs a stick-direction intent from tick-tock-input.

30. **The hub pad's layout**: the pad is a square whose half side is half the rim radius (placeholder; the plate shows a round hub). Up is the first value and right the second, as the plate's "brighter" and "warm" say. Presets are equal slices from 12 o'clock in the binding's order (placeholder; the plate's four fall at 12, 3, 6 and 9).
31. **The hub pad's keys**: the wheel and Up and Down step the first value, and a twist steps the second, 6° a step (guess). Keys cannot reach the second value, because the input layer sends Left and Right as the same step intent; a horizontal step intent from tick-tock-input would fix this. The motion studies' "screen tint follows the values live" belongs to the binding.
33. **Listed detents**: a page (Page Up and Down) is one stop, and the last stop shares 12 o'clock with the first, as on the even grid (placeholders).
34. **Night light's warmth**: the pad saves the temperature of the phase in effect now: NightTemperature at night or with night light always on, DayTemperature by day. With night light off, warmth above none turns it on, always on. Warmth is linear in kelvin from 6500 K to 1000 K; the save waits 600 ms after the last change and the preview stops 400 ms after it (placeholders). The plate shows no answer for any of these.

## Interface needs

- **tick-tock-pie-engine**: nothing open. Menu format version 2 (tick-tock-pie-engine#5) and pull past the rim (#6) are merged.
- **tick-tock-input: proposed matrix format version 3** (the integration session is starting an input thread for it). Matrix format version 2 is merged (tick-tock-input#3). Three additive intents for open controls, all under `when: control`:
  - `aim` (a direction, 0 to 360° clockwise from 12, plus a tilt from 0 to 1): the left stick tilted. The color wheel takes it as hue and saturation, as the motion studies' gamepad row says ("tilt the left stick to the hue"; open point 28). The control decides what a direction means, so other controls may use it later.
  - `pull` (an amount from 0 to 1): an analog trigger, here the right trigger. Pull past the rim follows it to the notch; easing it back unlocks and letting go releases (motion studies' gamepad row; open point 22).
  - `step2` (±1): a step on a control's second axis, from Left and Right while Up and Down keep `step`. The hub pad takes it for its second value (open point 31). This changes which intent Left and Right send on an open control, from `step` to `step2`. Controls with one axis treat `step2` as `step`, so the dial and the reel behave as they do now.

  On this side, `ControlHost` would gain `aim(angle, tilt)`, `pull(amount)` and `step2(delta)`, called by name as the other intents are.
- **tick-tock-shell** (for the integration session): the lab and CI images need PipeWire for the output volume binding and its end-to-end test. Ubuntu 26.04 lacks `pkg-config`, `libwireplumber-0.5-dev`, `pipewire`, `pipewire-bin` and `wireplumber` (without them the binding is not built and the test is skipped); Arch has them through Plasma's dependencies, but `pipewire` and `wireplumber` could be named in `ci/install-deps.sh`. This project's own CI job is Plasma-free and needs nothing new.
- **Hosts** (tick-tock-home-search, the context pies, the Timepiece): put `ControlHost` between `PieInputArea` and the `PieController` to get reels and controls; without it, nothing changes. For pull past the rim a menu marks the destructive item `"control": {"type": "pull"}` with its action; the host gets the action through the pie's usual `activated` signal once it is confirmed. `ControlHost.pulsed` and `ticked("pull", 1)` are there for sound or haptics.
- **CLAUDE.md** (the integration session's): the build section still says "No host layer yet"; the host layer now has the built-in bindings and the demo.
