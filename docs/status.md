# Status

Per-PR entries are in docs/status/, newest first by file name. Newest: `2026-12-16-music-player-ticks.md` (the tick ring round the reel of further players, in review).

## The rotating destructive pull (2026-12-10, in review)

This is the maintainer's refinement of decision 17, with its pull feel and the upright hub (Decisions-answered-2026-12-01.md, 2026-12-10). The engine side merged as tick-tock-pie-engine#104.
- **Radial measure:** the pull is measured from the pie's centre in any direction. Once pulled, `direction` is the pointer's. ControlHost calls the engine's `setPullAngle(index, direction)` on every pulled move. It doesn't for a trigger, which has no direction.
- **Ending:** `endPull()` is called wherever a pull ends (`dropPull`), before `confirmPull` on a confirm. The engine eases the pie back.
- **No edge clamp:** the screen edge along the slice no longer brings the notch in. The engine keeps room for the whole pull in at least one direction. The core's `reach` parameter stays, for API compatibility, and the controls pass 0. (Since 2026-12-16 they pass the distance to the farthest screen corner, for child rings at a high zoom: `docs/status/2026-12-16-child-ring-pull-reach.md`.)
- **Resistance:** `drawn = notch·(1 − e^(−k·stretch/notch))`, with k = 1 (PLACEHOLDER; above 1 the drawn pull would run ahead of the pointer at first). The drawn pull is at 63% when the pointer reaches the notch, then it snaps (OutBack).
- **Drawing:** PullView draws along the engine's `levels[last].rotation`; the words stay upright. The red highlight shakes sideways with each pulse, harder with the tension (PLACEHOLDER: up to 3 px). Under reduced motion it pulses in colour instead (PLACEHOLDER: 70 ms).
- **Haptics:** a hook, the core's `Haptics` (`pullTension`, `pullSnapped`), set through `ControlHost::setHaptics`. It does nothing by default; no device is driven yet.
- **Tests:** `pull_test`:
  - `stretchesInAnyDirection`;
  - `locksInAnyDirection`;
  - `resistanceLagsThenSnaps`;
  - `hapticsFollowTheTensionToTheSnap`.
- **Tests:** `controlhost_test`:
  - `thePieTurnsWithThePull` (turned 60° and back; −90° to the notch confirms);
  - `aTriggerPullDoesNotTurnThePie`.
  - Both skip with an engine before #104.
- **Open:** the resistance k, the shake's size and the reduced-motion pulse are placeholders for the motion studies.

## The A to Z reel's letters' band (2026-12-10, in review)

The maintainer approved the inner-ring mock-up (Decisions-answered-2026-12-01.md, 2026-12-10):
- **Aim** (a mouse or pen over a letter): the letter grows x1.35 in the accent with a soft accent plate behind it, and the names under it stand out (the others step back) in 90 ms.
- **Tap:** the letter pulses (x1.7, settling to x1.35), and an accent sweep runs along the band from the letter to the marker while the reel spins there (240 ms, ease-out).
- **Press and slide** (the maintainer, 2026-12-18; it replaces the mock-up's 0.4 s hold and its filling ring): press on the band and move, and the reel follows at once, letter by letter, skipping letters with no names. The hub shows the letter large, and release lands on it.
  - A tap becomes a slide 4 px from the press (at zoom 1, scaled with it), or as soon as the pointer reaches another letter. A press let go without sliding is a tap, however long it was held.
  - From the press to its release the pointer is the slide's, wherever it goes: it follows the direction from the reel's center, over the names, the hub, Back, More and outside the pie. Within 0.35 of the hub's radius of the center the letter stays. Nothing else lights up or answers, and the release chooses and closes nothing. Esc and Meta still leave.
  - The grab lost, or the reel closed: the slide lands on its letter.
  - `ControlHost.ownsPointer` says so to the input layer and the hosts (`docs/status/2026-12-18-reel-slide-at-once.md`).
- Mouse, touch and pen take the same path (ControlHost's pointer intents).
- Durations follow the animation speed; with reduced motion there is no pulse or sweep, only the state change.
- Screen readers hear the letter on landing.
- The mock-up's parameters (integration, 2026-12-10), as shares of the band and the reel:
  - letters at 11/26 of the band's depth;
  - the plate a rounded rectangle, 1.45 by 1.55 of the letter's size with corner radius 0.36, the accent at 22%;
  - the pulse x1.7 in 80 ms, then back to x1.35 in 160 ms;
  - the sweep clockwise from the letter to the marker on the band's centre line, 3/26 of its depth wide, revealed in 220 ms and faded over 260 ms from 200 ms;
  - the ring on the band's outer edge while sliding, 3 px at a 172 px reel, at 55%, fading out in 150 ms;
  - the hub letter at 0.85 of the hub radius;
  - names under the aimed letter tinted 60% accent toward white, nothing dimmed, and the names' distance fade, max(0.25, 1 - angle / 95 degrees);
  - a tap spins the reel in 260 ms, and each step of a slide is a 90 ms move.
- Tests: `reel_test` (aim, tap, slide, skipping, the center, a lost grab), `controlhost_test` (`anAimedLetterGrowsInTheAccent`, with a snapshot under `TICKTOCK_RENDERER_SNAPSHOT`; `slidingOnTheBandTurnsTheReel`, `nothingElseReactsDuringASlide`, `aSlidesReleaseOnlyLands`, `aSlideCutShortLeavesNothingStuck`) and the e2e `e2e.reel-scrub` (the mouse, then a finger, slide from K to D in a nested KWin).
  - #66: the e2e's finger rests 1 s on each letter it crosses. In shell#87's Arch run, software GL merged the whole drag into one touch move, so no name reached the marker between K and D. The result now lists the names that passed the marker.
  - #67: #66 wasn't enough. In shell CI's Arch container the demo drew no frames while the finger was down, and Qt Quick sends merged touch moves only with a frame, so they all came at the lift. The test now sets `QML_NO_TOUCH_COMPRESSION=1` for the demo, and records the frames it drew during the scrub (`frames=`). Why that window draws no frames isn't known; the Dell, even with `/dev/dri` hidden, draws them.

## Fix pass of the pre-checklist audit (2026-12-07)

The audit's findings (Planning phase/Audit-2026-12-06/controls.md) and those
routed here from input, themes, notifications and the live walk:

- Merged:
  - #48, anti-aliasing: CT-01, CT-21.
  - #49, core stepping: off-grid ends, slow twists, flings into an end, the pull's notch.
  - #50, desktop bindings: CT-05, CT-06, CT-17, CT-19, CT-25.
  - #51, the reel's view: CT-07, LW-22, CT-37, CT-27.
  - #52, input: IN-1, IN-2, IN-11/CT-28, CT-32.
  - #53, screen readers: CT-10, CT-11, CT-31, CT-36.
  - #54, sounds: TH-02/CT-26, TH-04.
  - #55, the e2e cleanup under dash, and CT-15.
  - #56, the look: NT-41, CT-13, CT-14, CT-22, and the controls' side of CT-30.
  - #57, a letter typed into a reel: LW-53.
- In review:
  - #59: CT-08 and CT-18 (binding interface version 5: a refused request shows the source's value again), and CT-29 (the volume keeps its left/right balance).
  - #60: CT-12 (the pulled slice's words stay readable). The pie engine routed it back: the cause isn't the engine's draw order.
- Routed elsewhere:
  - to tick-tock-themes: Petal's `danger` token (CT-30) and Petal's label
    clipping;
  - to the pie engine: the pull hub's elide.
- Design questions, left open: CT-16 (the brightness minimum) and CT-20 (a
  hub tap during a spin).

## Anti-aliasing (2026-12-05, corrected 2026-12-07)

Done: every Shape uses the curve renderer, and file icons in the reel hub are
smooth and mipmapped. The 2026-12-05 note said every Rectangle had
`antialiasing: true`; the pre-checklist audit (CT-01) found six without it.
Fixed 2026-12-07: the dial's knurl ridges and the detent dial's stop ticks are
now one curve-rendered path each (in place of 180 and up to 61 rotated
Rectangles), and the detent's current-stop disc, the reel band's hairlines,
the reel hub's glow rings and the hue mark's shadow ring are anti-aliased.
Rectangle borders are whole pixels (CT-21). `controlhost_test`
(`everyEdgeIsAntiAliased`) walks every control's items and fails on a round,
rotated or transformed Rectangle without anti-aliasing, or a Shape without the
curve renderer. Open: icons drawn by the theme (`ThemeIcon`) and the pie's own
drawing belong to tick-tock-themes and the pie engine.

## Reel: two rings (2026-12-04)

Done: the letters (and #) have their own band just outside the hub, in its own
shade with hairline edges and the same angles as before; the names have the
ring from there to the tick ring, wider and eliding less. Hit-testing follows
the rings: the band picks a letter; a tap on a name brings it to the marker
(interpretation: it does not open it, the hub does); a drag spins as before.
Letters and names scale with pie zoom.

Open points: the band's depth and gap are placeholders; the hub's "Open" text
does not scale with zoom.

## Reel hub highlight (2026-12-04)

Done: the reel's hub, which a click picks, shows a thicker amber ring and a
soft fill and glow (140 ms times AnimationSpeed; instant with effects off; no
growing) while a mouse is over it, with a pointing hand, and while a tap or
Enter is held on it. `ReelController.hubLit`, set by `ControlHost`. No other
control has a hub that a click picks.

Open points: the amounts are placeholders; the cursor has not been seen in a
live session. The highlight stays if the pointer leaves the pie's window from
the hub, as no leave event reaches ControlHost.

Interface need (tick-tock-input, asked by the integration session): a
press-phase activate signal. `ControlHost.activationHeld(bool)` is ready for it
(home-search's input wrapper must forward it); the name may change to input's.
Until then a gamepad's A does not light the hub; Enter is watched as a Qt key.

## The reel's hub shows the icon (2026-12-04)

*Replaced in part on 2026-12-18 (the maintainer: "Yes, in every reel"): the hub has the marked entry's whole name between its icon and "Open", in every reel, All apps included. See `docs/status/2026-12-18-reel-full-names.md`.*

Maintainer decision, replacing the 3 o'clock icon bead: when the marked entry has an icon (the menu item's `icon`: a theme icon name, or a file path or file: URL), the reel's hub shows it with "Open" instead of the name; without one, the name and count. The hub opens the entry by click, tap, Enter and A. The marker is a dot in a brace that follows the rim and tapers into the outer edge of the theme's tick ring (reel radius to discOuter times it); the dotted arc, a third of its former sweep, sits just outside the ring (maintainer, 2026-12-04; sizes are placeholders). The reel's hub is drawn here (`ReelView`), not by the engine or themes' look, which skip reel levels. Interface needs: home and search set `icon` on app items; themes draws Ember's rim ticks around the reel (`ControlHost.reel.center` and `radius`).

## The tick sound (2026-12-04)

Maintainer request: a light ratchet tick where the motion studies have a haptic tick. `ControlLayer` calls the themes' `FeedbackSounds.tick()` once per `ControlHost.ticked`: dial and detent notches, reel steps, hue and softness steps, hub pad steps, and the pull locking. Not the pull's rumble pulses, and not a drag in the softness disc, which has no steps. Needs tick-tock-themes with `tick()` (themes#79). Hand check: turn the volume dial slowly with the wheel: one light tick a notch.

## Exit check pre-run (2026-12-04)

See `docs/exit-check.md`: every release 1 input row passes; the color wheel now has the plate's ring and disc (maintainer decision 2026-12-04; `ColorWheelController.knob` became `hueMark` and `softMark`, with `discRadius`). Hand checks are listed there. Interface: the renderer test takes `TICKTOCK_INPUT_QML_DIR` and `TICKTOCK_INPUT_MATRIX` (`dell-test.sh` already passes both).

## Artbook walk (2026-12-04)

Done: see `docs/artbook-walk.md`. Back, Mute and hub glyphs, upright reel names, pad and pull fixes. Open: the detent plate against rule 2.11 (decision), the look differences (themes), the pull's hub text (engine), Back's orbit start point.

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
- **Placeholder views** (`ControlLayer`, `DialView`, `ReelView`): system palette only (since 2026-11-30 the active theme's colors through `ThemePalette`); the look belongs to tick-tock-themes.
- **`tick-tock-controls-demo`** (host): the case study's prototype, the dial bound to output volume, with brightness, flips and a long menu.
- **Tests**: the binding model and the dial (`core.dial`, including one binding turned the same by every input), the reel (`core.reel`), `ControlHost` with the real engine (`renderer.controlhost`), the brightness binding against a stand-in PowerDevil (`host.screen-brightness`) and the end-to-end exit check (`e2e.dial-volume`).

In the other projects (pull requests, reviewed by tick-tock-shell as shared-interface changes):

- **tick-tock-pie-engine, menu format version 2**: items gain `control` (type, binding, args) and `checked`. Control slices and long levels open in the pie's place as levels of their own (forms `Control` and `Reel`), reset held input and take no engine input; Back restores the pie; flip slices are switches; pull past the rim stays dimmed until it is built. Version 1 documents read unchanged.
- **tick-tock-input, matrix format version 2**: `when: control`; the `rotate` event; the `turn`, `twist` and `jump` intents; bindings for the wheel, two-finger scroll and twist, Up and Down, Page Up and Page Down on an open control. `PieInputArea` passes twists from touchpad gestures and two touch points. The fake-input driver gains `scroll` and touch commands.

## Milestone M5: pull past the rim (merged 2026-11-30)

Merged as tick-tock-controls#4, with tick-tock-pie-engine#6. Rule 2.14: a destructive slice is pulled past the rim to a notch; let go there and its action runs, let go early and it springs back and nothing happens.

- **The engine** (pull request): with `ControlHost` present a pull slice is no longer dimmed. A click, a stroke that ends on it, Enter or its shortcut only aims it (case study p. 27, interpretation); its action runs only through the new `confirmPull(index)`. The new `held` property tells the host a press or the summon's own press is down. The menu format does not change.
- **The core** (`src/core/pull.h`, `PullModel`): the pull is measured along the slice's direction from where it was grabbed (the rim, if grabbed inside it), so sideways drift does not count. It locks at the notch with one click, holds still while locked, and unlocks when dragged back 25 px past the notch (motion studies). Pulses come every 120 ms at the rim, quickening to every 24 ms near the notch, and grow stronger with the pull. The notch distance and the give scale with pie zoom.
- **`ControlHost`**: grabs a pull slice when a held press or stroke aims it, so a press on the slice and a stroke out of the hub both work. While the slice is pulled the pointer is the pull's and the pie does not see it. On release it calls `confirmPull` when locked; otherwise the pie takes the release on the slice itself and stays open. New: the `pull` property (a `PullController`; renamed `pullSlice` with matrix format version 3, below) and the `pulsed(control, strength)` signal; the lock emits `ticked("pull", 1)`. Pull past the rim does not take the pie's place: the pie stays.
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

## After M5: the night light binding (merged 2026-11-30)

Maintainer decision 2026-11-30 (former open point 32).

- **The host layer**: `NightLight` (binding id `night-light`, a pair binding for the hub pad), in `src/host/bindings/nightlight.*`.
  - Up is brightness: PowerDevil, through a `ScreenBrightness` inside it. Right is warmth: KWin's night light colour temperature, from 0 (6500 K, no tint) to 1 (1000 K), linear (the Night Light settings page's range; placeholder mapping).
  - A warmth change is applied as the settings page applies its sliders. KWin's `preview()` tints the screen at once. Once the turning pauses (600 ms, placeholder) the temperature is saved to kwinrc's `[NightColor]` with Notify, which KWin reloads, and the preview stops.
  - Which temperature is saved: open point 34.
  - Presets Day, Reading, Evening and Night (plate p. 46) with placeholder values; edge words "brighter", "cool" and "warm". Steps and presets changed with edition 5.13 (below).
  - Available while either service is there. Without PowerDevil (the lab, desktops without a backlight) only warmth moves.
- **Tests**: `host.night-light` with stand-ins for both services: the pad's description, the preview then save, fast turning saving once, the day temperature by day, turning night light on, brightness and a preset at once. `host.night-light-kwin` runs the binding against **a real KWin** (nested `kwin_wayland --virtual`, `tests/host/nightlight-real.sh`). KWin 6.8.3 (Arch) and 6.6.7 (Ubuntu) both reload the saved temperature as their own `targetTemperature`. PowerDevil is not in the lab containers: brightness is tested with the stand-in only.

## After M5: the accent color binding (merged 2026-11-30)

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

## After M5: uneven detents, binding interface version 4 (merged 2026-11-30)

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

## WirePlumber init shares the process (merged 2026-11-30)

`OutputVolume` now calls `wp_init(WP_INIT_ALL & ~WP_INIT_SET_GLIB_LOG)`. With `WP_INIT_ALL`, GLib aborted when another WirePlumber user in the same process (the Timepiece host's MicrophoneStatus) set GLib's log writer a second time (found by the Timepiece thread). WirePlumber's messages now go through GLib's default log writer.

## Artbook edition 5.13: the layout answers (merged 2026-11-30)

The integration session passed on the maintainer's final values (`ed5.12-for-code.md`, `ed5.13-for-code.md` and plate p. 42 in tick-tock-shell; Decision log). One pull request.

- **The detent dial (rule 2.11, plate p. 42)**:
  - The stops, uneven ones included, sit evenly over five sixths of the dial (300°, `DialMetrics::detentSweep`), with the gap at the bottom marking both ends. The first stop is at 7 o'clock and the last at 5 o'clock. The arc fills from the first stop. A full turn no longer spans the range.
  - With twelve stops or fewer every stop is labeled; with more, labels fall on round values about a sixth of a turn apart, plus the current one. How "round" is chosen: from the first stop, each next label is the roundest value between half and one and a half sixths of a turn further on, the nearest to a sixth when equally round (rounder: a multiple of a larger 1, 2 or 5 times a power of ten). The plate's timer gets 0, 10, ..., 60 and the current 25. Labels are bare numbers, as the plate draws them; the hub keeps the unit. A `%` binding's labels show its share of the range, as its hub does.
  - New in `DialModel`: `arcStart()`, `stopAngle(i)` and `DialLabel::current`. `arcAngle()` is now measured from `arcStart()`. `DialController` gains `arcStart` and `stopCount`, and each label a `current` flag. `DetentDialView` draws the ticks over the sweep, lights those the arc has reached, and puts the current label on a highlight disc.
- **The hub pad (rule 2.16)**: the pad is round. Both ranges are spread over the disc with the elliptical grid mapping of a square onto a disc: the middle of each range's edge is the rim at 12, 3, 6 and 9 o'clock, and the corners (brightest and warmest) are the rim on the diagonals, so every pair can still be reached (interpretation). Past the rim the puck holds to it. `HubPadModel::padHalf` is now `padRadius` (also the controller's property).
- **Night light (rule 2.16)**: up brighter and right warmer, as before. A step is now 5% of brightness or 100 K of warmth (the second axis's step is 100 / 5500 of the range; page 1000 K, placeholder). The presets keep the plate's order, so they sit at 12, 3, 6 and 9 o'clock, and their warmths are on the 100 K grid: Day 6500 K, Reading 4900 K, Evening 3200 K and Night 1800 K (values still placeholders).
- **The color wheel (rule 2.13)**: no change in behavior. It already sets hue and softness only, keeps brightness with the theme, and steps 5° with a 30° page. The comments now cite the rule.
- **Flip slices (rule 2.12)**: "turns over like a card" is a look of the flip slice, which tick-tock-pie-engine draws (see Interface needs); nothing changes here.
- **Tests**:
  - `core.dial`: the timer over 300°, its labels with the current one, and the plate's two dials (nine uneven zoom stops, all labeled, 75 at 12 o'clock; thirteen uneven stops).
  - `core.hubpad`: the round pad, its rim and diagonals.
  - `renderer.controlhost`: the detent dial's start, stops and labels.
  - `host.night-light`: the new steps and presets on the 100 K grid; `host.night-light-kwin` against a real KWin at 3700 K.

## Matrix format version 3: aim, pull and step2 (merged 2026-11-30)

tick-tock-input#8 (merged) adds three intents for open controls. `PieInputArea` calls them by name on `ControlHost`. Keys come from `data/desktop-release1.json`. The gamepad is release 2: its draft row (`data/controller-release2-draft.json`) is loaded only in tests.

- **`ControlHost.aim(angle, tilt)`**: a stick's direction (clockwise from 12) and tilt.
  - **Color wheel**: the direction sets the hue, on the 5° grid, ticking per step crossed. The softness and the brightness are kept.
  - **Dial, detent dial and reel**: turning the stick round turns them, as a twist (rule 2.10, "rotating it turns a dial").
  - **Threshold**: the stick counts only while tilted past half way (PLACEHOLDER). Nearer the middle it is let go, so a stick springing back changes nothing.
  - **Hub pad and an open pie**: ignored (open point 31; the pie's stick is release 2).
- **`ControlHost.step2(delta)`**: Right and Left (and the D-pad's left and right).
  - **Hub pad**: steps its second value (night light's warmth, 100 K).
  - **Color wheel**: steps the softness, 10% a step (GUESS).
  - **Controls with one axis**: a step, as before.
- **`ControlHost.pull(amount)`**: an analog trigger, 0 to 1, on the pull slice the pie aims (aimed by keys, a pointer or a stroke; no press needed). It grabs the slice at the rim, and 1 is the notch.
  - **Locking**: at the notch it locks with the one click.
  - **Easing back**: eased back past the give, it unlocks as a pointer dragged back does.
  - **Letting go**: let go from the notch (0 within 120 ms, PLACEHOLDER), the action runs and the pie closes. Before the notch, it springs back.
  - **Pointer**: while the trigger pulls, the pointer waits.
  - **With a control open**: ignored, since pull slices are on pies.
  - **Not reachable yet**: the draft matrix sends `pull` only with a control open, so nothing calls this on a pie yet (Interface needs).
- **Renamed**: `ControlHost`'s `pull` property is now `pullSlice`, so that `pull(amount)` is free. Hosts read it only through `ControlLayer`.
- **Tests**:
  - `core.colorwheel`: the stick's hue and the softness steps.
  - `core.hubpad`: the second value's steps.
  - `renderer.controlhost`, six cases: the stick on the color wheel and the dial, step2 on the hub pad, the trigger pulling to the notch and letting go, easing back, and a trigger over a control. In the integration build a seventh case drives the host through tick-tock-input's real `PieInputArea` with both matrix files:
    - the stick aims the color wheel;
    - Right and the D-pad step its softness;
    - Right and Up step the hub pad's two values;
    - B and Esc go back;
    - Right steps the dial.
- **Lab results**:
  - Arch: 12 of 12.
  - The Arch integration build with tick-tock-input and the engine at their main: 18 of 18, including the input layer's tests and `e2e.dial-volume`.
  - Ubuntu (Plasma 6.6.7): 10 of 10, and 18 of 18 in its integration build.

## `ControlHost.pullAimed` for matrix format version 4 (merged 2026-11-30)

tick-tock-input#11 (matrix format version 4) has `PieInputArea` read `pullAimed` by name for its `when: pull-slice` bindings. On an open pie the release 2 draft's right trigger then pulls an aimed pull slice instead of zooming (open point 22).

- **`pullAimed`** (bool, notifies with `changed`): true while the pie is open, no control is open in its place, and the newest level's aimed slice is an enabled pull slice on a ring (not a list). Aim by a pointer, keys or a stroke all count. `watchPull` now uses the same lookup.
- **Tests**:
  - `renderer.controlhost`: `pullAimedFollowsTheAim` (pointer and keys, another slice, a control open, the pie closed).
  - In the integration build, the matrix case also pulls with the real `PieInputArea`'s right trigger once the draft row has `pull-slice`: to the notch, let go, the action runs.
- **Lab results**:
  - Arch: 12 of 12.
  - Arch integration build with tick-tock-input#11's branch: 18 of 18, the trigger case included.

## Views draw in the active theme's colors (merged 2026-11-30)

On real hardware the maintainer saw blue highlights where Ember's amber belongs: the views drew in the desktop's `SystemPalette`. tick-tock-themes#7 adds `ThemePalette`, which has the same properties filled from the active theme.

- **The seven placeholder views** (`ColorWheelView`, `ControlLayer`, `DetentDialView`, `DialView`, `HubPadView`, `PullView`, `ReelView`) import `org.ticktock.themes` and use `ThemePalette { id: themePalette }` in place of `SystemPalette { id: palette }`, with every `palette.<role>` read as `themePalette.<role>` (an outer `id: palette` is shadowed by Qt 6's `Item.palette` inside nested components). Nothing else changes; the controls' real look still comes from tick-tock-themes.
- **The module** `org.ticktock.controls` now depends on `org.ticktock.themes`, a run-time dependency only: there is no link.
- **The `renderer.controlhost` test** finds the themes module in the same build or at `TICKTOCK_THEMES_QML_DIR` (new). In the integration build, themes is added after this project, so the dependency is added once the whole build is configured.

## qmllint clean (merged 2026-11-30)

The plan's editor and CI checks (section 8, level 7) include `qmllint`. The module's `TickTockControlsQml_qmllint` target now runs with no warnings in the integration build:

- Every view sets `pragma ComponentBehavior: Bound`, and delegates name their own properties through an id.
- `DialView` drops an unused `QtQuick.Shapes` import.
- `ControlLayer` reads the engine's `levels` through an untyped `pie` (this module does not link the engine).
- The delegates inside the detent dial, hub pad and reel read their control null-safe: with Bound, they outlive it by a moment as it closes. Before this, the `renderer.controlhost` run printed TypeErrors there; now it prints none.
- Not in CI: the Plasma-free job has no engine or themes modules to lint against. Run it in the integration build: `cmake --build <build> --target TickTockControlsQml_qmllint`.

## Robustness test at the edges (merged 2026-11-30)

`core.degenerate` (`tests/degenerate_test.cpp`) drives every control model through every input with edge cases:
- bindings at their edges: an empty or reversed range, no step or a negative one, a step larger than the range, one listed stop or a repeated one, a million stops, unavailable;
- the hub pad with zero, one, four or seven presets, and a preset one past the end;
- colors out of range;
- empty and odd reels;
- a pull grabbed at the centre;
- zero radii, and presses at the centre and far off screen.

Nothing crashes, and nothing shown becomes NaN or infinite. It found no bug; it guards against regressions.

## A closing control folds into its hub (merged 2026-11-30)

Open point 17. The interface was agreed with the integration session, and the engine's re-bloom is asked of the pie-engine thread.
- **`ControlHost.closing` and `closingType`**: a control that has just closed is kept for its view to fold away. It takes no input. It is dropped when the view calls `folded()`, when another control opens, or after `foldTimeoutMs` (1.5 s) with no view.
- **`ControlFold`** (new QML type): a `Scale` transform that `ControlLayer` puts on each control's view. It folds the view into the hub while the view fades. The durations are the motion studies' guesses, marked placeholder (open point 17). With `motionScale` 0 the fold is instant.
- **A fix found on the way**: when a bound object was destroyed while its control was open, the adapter went at once but the controller only later, so the controller's model unsubscribed from freed memory. The same happened when the host itself went. Now an adapter in use is kept until the host goes, and the control shows "Not available", as it does for a missing binding. The host frees its controllers before its adapters.
- **Tests** (`renderer.controlhost`): `aClosedControlFoldsIntoItsHub`, `aControlOpeningStopsTheFold`, `aBindingGoingLeavesItsControlUnavailable`.
- **Lab** (Arch integration): 12 of 12, e2e included; `renderer.controlhost` 30, with no QML warnings; qmllint clean.

## The dial's grip spin has momentum (merged 2026-12-01)

Maintainer decision of 2026-11-30 (Decision log): a dial spun by its grip carries on as the reel does.
- **One momentum model** (`src/core/momentum.h`, new): the speed over the drag's last 100 ms, a fling threshold of 3 units a second, decay with a 760 ms time constant, coming to rest on a whole unit. The reel now uses it unchanged (units are names), and the dial uses it with units of steps. `DialMetrics::momentum` and `ReelMetrics::momentum` default to the same numbers. This replaces `ReelMetrics::flickTimeConstant` and `minFlick`, an API change within 0.x that nothing outside this project uses.
- **The dial**: a fling of the rim carries the value on, one tick per step. It ends at the range's ends, with no wrap-around: the fling is aimed so it slows to a stop at the limit. A detent dial's fling rests on a stop, listed stops included. The bar, a slow release and an unavailable source do not fling. Any other input, a press, or the dial closing stops it. `DialModel::press`, `move` and `release` take a time (default 0, so no fling), plus `advance(ms)`, `moving()` and `stop()`. `DialController` runs it on a frame timer, as `ReelController` does, and has a `moving` property.
- **The e2e test**: its scripted finger now holds still for 250 ms before it lifts, so the rim check stays five ticks.
- **Tests**:
  - `core.dial`: `gripFlingCarriesTheDialOn`, `gripFlingSettlesAtTheEnds`, `slowGripJustStops`, `anyInputStopsAFling`, `gripFlingFeelsLikeTheReel`, `detentDialFlingRestsOnAStop`;
  - `core.degenerate`: dials are now flung at the edges too;
  - `renderer.controlhost`: `dialGripFlingCarriesOn`.
- **Lab**: arch-plasma-free 7 of 7; Arch integration 13 of 13 for this project, e2e included. qmllint found duplicate ids in `ControlLayer.qml` (from the fold); fixed in #22 (merged).

## A control moved to stay on screen glides there (merged 2026-12-01)

Maintainer decisions of 2026-12-01 (Decision log): controls and reels keep moving to stay whole on screen, and the move is animated.
- The engine moves a control or reel off the pie's place near a screen edge (its `layoutInPlace`).
- **`ControlHost.shift`** (new) is the offset from the open control's centre back to the pie's place; it is zero in the middle of the screen. **`closingShift`** is the same for `closing`.
- **`ControlShift`** (new QML type): a `Translate` that `ControlLayer` puts after each view's `ControlFold`. An opening view glides from the pie's place to its own. A closing view glides back as it folds, so the pie blooms back where it was. Input is at the control's own place from the start.
- PLACEHOLDER: 400 ms (200 ms authored, doubled), ease-out; open point 11.
- **Tests** (`renderer.controlhost`): `aControlNearAnEdgeGlidesIntoPlace`. The harness gains `summonAt`.
- **Lab** (Arch integration): 13 of 13, e2e included; `renderer.controlhost` 32, with no QML warnings; qmllint clean.

## The animation speed setting (merged 2026-12-01)

The ticktockrc conventions (tick-tock-themes#24) and the maintainer's answer of 2026-12-01: standard is the default half-speed look.
- **`AnimationSpeed`** (new QML singleton in `org.ticktock.controls.desktop`, host layer): reads `[Controls] ControlsSpeed` in `~/.config/ticktockrc`, or `[Animation] AllEffects` when that key is absent. It reads them through a KConfigXT class (`src/host/settings/controlssettings.kcfg`) and never writes them. It follows changes live (KConfigWatcher).
- **`motionScale`**: off 0, faster 0.5, fast 0.75, standard 1, slow 1.5, slower 2. A host sets `ControlLayer { motionScale: AnimationSpeed.motionScale }`, as the demo now does. The views are unchanged: 1 was already the half-speed look.
- **The reel**: a letter's spin and the settling now follow `motionScale` (`ReelModel::setMotionScale`, set by `ReelView`). A flick's momentum does not, and neither does the dial's: they follow the finger.
- **Tests**:
  - `host.animation-speed` (new): the scales, the override and its absence, and that the file is never written;
  - `core.reel`: `motionScaleTimesTheGlidesNotTheFlick`.
- **Lab** (Arch integration): 14 of 14, e2e included; `renderer.controlhost` 32, with no QML warnings; qmllint clean.

## Screen readers see the controls (merged 2026-12-01)

Decision 12 (2026-12-01), built from the engine's convention (tick-tock-pie-engine#29, `docs/accessibility.md`, "For tick-tock-controls").
- **`ControlAccess`** (new QML type): `ControlLayer` puts one over each open control.
  - **Dials and detent dials**: a `Dial` named by the slice's label, with `valueText` as its description and the value as a share of the range, 0 to 100.
  - **The reel**: a `List` named by its title. Its names are `ListItem`s, and the one at the marker is `selected`.
  - **The color wheel**: a group of two `Slider`s, "Hue" (0 to 360°) and "Softness" (%).
  - **The hub pad**: a group of two `Slider`s, named by the direction that raises each (`padTop`, `padRight`).
  - Increase and decrease actions do what the keys do (`step`, `step2`).
  - A control announces itself when it opens ("name, value"), and announces each value or marker change, as the engine announces the aim. A closing control's view is ignored and stays silent.
- **Back and Mute** are `Button`s. A screen reader's press does what a click does (Mute through the new `DialController.toggleMute()`).
- The names "Back", "Hue" and "Softness", the fallbacks "Mute", "First value" and "Second value", and night light's pad words are English, marked for translation (`qsTr`, `QCoreApplication::translate`; decision on open point 37).
- **Tests** (`renderer.controlhost`): `screenReadersSeeTheControls` reads the tree through `QAccessible`: role, name, description and value; increase; Mute and Back pressed; the reel's list with its marked item.
- **Lab** (Arch integration): 13 of 13, e2e included; `renderer.controlhost` 33, with no QML warnings; qmllint clean.

## AnimationSpeed follows the file too (merged 2026-12-01)

Context pies' e2e `menu` (`motion-scale-faster`) misses about one run in three: `[Controls] ControlsSpeed=faster`, written with `kwriteconfig6 --notify` a second after `[Animation] AllEffects=slower`, never reaches the running host.
- **Not reproduced here.** `host.animation-speed` now writes the two groups from another `KConfig` and with `kwriteconfig6 --notify`, 0, 20, 300 and 1000 ms apart. All of them pass, over 5 runs of 14 cases.
- **Made robust anyway:**
  - any change the watcher reports now reloads, not only `[Animation]` and `[Controls]`;
  - a `QFileSystemWatcher` on `ticktockrc` and its folder, settled for 50 ms, reloads too. A notification that is missed, or sent before the object listens, no longer loses the change.
- **Tests**: `followsNotifiedWritesToTwoGroups` (8 rows) and `followsAWriteWithoutNotify`.
- If context pies still flakes with this, the cause is outside `AnimationSpeed` (for example the host reading another window's pie).

## qmllint in CI (merged 2026-12-01)

The duplicate ids that #20 brought in reached main because CI did not lint (fixed in #22). The `plasma-free` job now runs qmllint on the QML module with the module's own lint arguments. tick-tock-themes is not installed there, so its `[import]` warnings are off; any other finding fails the job. In the lab: exit 0 on main, and 255 with a duplicate id put back in.

## The [Controls] schema is installed (in review)

`controlssettings.kcfg` installs to `${KDE_INSTALL_KCFGDIR}` (`share/config.kcfg`). The Tick-Tock modules in System Settings read the `[Controls]` schema (`ControlsSpeed`) from it at run time and write through it (tick-tock-themes `docs/settings-conventions.md`; plan task 6.3). The lab (arch-plasma) shows the file installed.

## Next

- **Milestone M5 is done for this project** (2026-11-30): all seven control types exist. Context pies can use pull past the rim.
- **Matrix format version 3 is wired** and `pullAimed` for version 4 is merged, so a trigger can pull on an open pie (tick-tock-input#11).
- **Maintainer decisions of 2026-11-30 and 2026-12-01** (Decision log) are all built and merged: dial momentum, controls staying on screen with the glide, the animation speed setting, screen readers and their names.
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
- **Real browsers**: the music control's volume for Firefox and Chromium through their PipeWire streams, also as Flatpak and Snap apps (only stand-in players and streams are tested; `docs/status/2026-12-16-music-browser-volume.md`).

## Decision log

Answers to former open points; the numbers are kept free.

- **CT-20, a hub tap during a spin** (maintainer decision, 2026-12-08): it stops the reel on the marked name and picks nothing; a second tap picks it. Enter and a gamepad's A on the hub behave alike. A step's short settle onto the marked name is not a spin, so a quick tap after a step picks.
- **25, uneven detents** (maintainer decision, 2026-11-30): yes. A binding may list explicit detent stops (zoom 33, 50, 67, 100%); the detent dial snaps to those, spaced evenly round the arc. The even step grid stays the default when no list is given. An additive binding interface change: version 4.
- **29, a built-in color binding** (maintainer decision, 2026-11-30): release 1 ships the **accent color** on the color wheel: Plasma's `AccentColor` in kdeglobals, applied the way System Settings does, so apps pick it up live. Tested with stand-in services, and against the real ones in the lab where they exist.
- **Artbook edition 5.13** (maintainer-approved final values, 2026-11-30; passed on by the integration session):
  - **2.11, the detent dial (open point 33 in part)**: stops, uneven ones included, sit evenly over 300°, and a gap at the bottom marks both ends. With twelve stops or fewer every stop is labeled; with more, labels fall on round values about a sixth of a turn apart, plus the current one.
  - **2.12, flip slices**: a flip slice turns over like a card to show its new state.
  - **2.13, the color wheel (open points 27 and 28)**: hue and softness only, brightness stays with the theme; hue step 5°, page 30°.
  - **2.16, the hub pad (open points 30 and 31)**: the pad is round. Night light: up brighter, right warmer; presets Day, Reading, Evening and Night at 12, 3, 6 and 9 o'clock; a step is 5% of brightness or 100 K of warmth.
- **Dial momentum** (maintainer decision, 2026-11-30): the volume dial, spun by its grip, has momentum like the A to Z reel's, with the same model, friction and fling threshold. It stops at the dial's ends with no wrap-around, and respects detents.
- **36, which dials fling** (maintainer decision, 2026-12-01): every dial, seeking included; all dials behave alike. This is what the code does.
- **35, screen readers** (maintainer decision, 2026-12-01): approved as proposed, once the pie engine sets the convention for slices. Dials and detent dials report as `Accessible.Dial`, named by the label, with `valueText` as the value. The reel reports as a list with its marker item selected, the color wheel and the hub pad as two values each, and Back and Mute as buttons. Waiting on the engine (Interface needs).
- **11, a control near a screen edge** (maintainer decision, 2026-12-01): controls and reels keep moving to stay whole on screen, and the move is animated (done here; the timing is a placeholder).
- **17, closing animations** (maintainer decision, 2026-12-01): the interface is confirmed: the control stays alive while it folds, and the engine re-blooms the restored pie. The durations stay placeholders.
- **Settings storage** (maintainer decision, 2026-12-01): hybrid. Every repository uses KConfigXT-generated classes, and all of them write groups of their own in one `~/.config/ticktockrc`. This project reads `[Animation] AllEffects` and its own `[Controls] ControlsSpeed` through a KConfigXT class in the host layer; the core stays on the standard library.
- **37, screen reader names** (maintainer decision, 2026-12-01): keep the English names ("Back", "Hue", "Softness", the hub pad's directions) and mark them for translation. Done: `qsTr` in the views, `QCoreApplication::translate` for night light's pad words.
- **Animation speed** (maintainer, 2026-12-01, through the integration session): the 29 Nov half-speed default holds, and standard is the half-speed look. Reel and dial momentum have no speed; the fold, the glide and a letter's spin follow it.
- **32, a built-in pair binding** (maintainer decision, 2026-11-30): release 1 ships **night light** on the hub pad: brightness (PowerDevil) with night-light temperature (KWin's `org.kde.KWin.NightLight`). Presets from plate p. 46 (Day, Reading, Evening, Night) with placeholder values. Tested as the accent color is.
- **CT-16, the brightness floor** (maintainer decision, 2026-12-08): screen brightness and night light's brightness axis never go below 5%, which reads as 5% (`percentFromZero`, binding interface version 6). On a coarse panel the floor is its first level.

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
9. **Volume range**: 0 to 100%. A volume already set above 100% (Plasma's "raise maximum volume") raises the dial's maximum to it, so a turn never drops it to 100%; the dial itself does not offer more (CT-05, in review). Balance is not kept: a turn sets every channel alike.
10. **Brightness**: the first internal display (else the first), 5% a tick, never below 5% (decided, CT-16), PowerDevil's indicator suppressed; several displays are open (the hub pad of plate p. 46 sets brightness and warmth together).
11. **A control near a screen edge** moves just far enough to stay whole on screen, and the move is animated (both decided, 2026-12-01). Placeholders: how far it moves (the engine's), and the glide's timing and motion: 400 ms (200 ms authored), ease-out, back again as it folds.
12. **The reel's layout**, read from plate p. 38 and guessed: the marker at 3 o'clock, names every 18°, letters from about half past five clockwise to 1 o'clock, a "#" for names not starting with A to Z, sorting by label ignoring case (locale-aware collation is open). Timings: momentum time constant 760 ms, a letter's spin 640 ms (the motion studies' 380 and 320 ms, doubled for the default look), settling 240 ms (placeholder).
13. **A submenu chosen on a reel** opens in the reel's place; Back returns to the reel (interpretation of rule 2.7).
14. **Flip slices**: the hub's "N on" wording (placeholder, English); a plain value bound to a flip is on at its maximum (interpretation); Enter and quick-selects flip and stay open like a click (interpretation of rule 2.26).
15. **Two fingers on a touch screen** drop the single-finger stroke they interrupt, so nothing is chosen (interpretation, in tick-tock-input).
16. **Control types a host does not know** (from a newer menu) open in place with their name and Back.
17. **Animations.** A closing control folds into its hub (rule 2.7; interface confirmed by the maintainer, 2026-12-01). PLACEHOLDER timings, the motion studies' guesses doubled for the default half-speed look: the dial 360 ms (180 authored), the reel 440 ms (220 authored). Interpretations: the detent dial, the color wheel and the hub pad fold as the dial does (the hub pad into its pad); the reel folds the same way on Back as after a pick; the motion is straight in, ease-in. The pie's slices blooming back are the engine's (it re-blooms the restored pie when `controlActive` goes false). Not drawn yet: the slices blooming back on the engine's side, and closing animations of the pie itself. Back orbits out (440 ms) and the dial turns (120 ms, placeholder).
18. Placeholder names: QML module `org.ticktock.controls.desktop`, types `OutputVolume`, `ScreenBrightness`, `MemoryBinding`, `ControlHost`, `ControlLayer`; and those chosen at M0 (CMake package `TickTockControls`, target `TickTock::ControlsCore`, QML URI `org.ticktock.controls`).
19. Toolchain minimums (CMake 3.24, Qt 6.8, KDE Frameworks 6.13) follow from the 6.6 LTS question (plan section 10).
20. **Pull past the rim: how far.** The notch sits 72 px past the grab at zoom 1 (placeholder; the decision log lists "how far a slice must be pulled" as open). The 25 px of give, the pulse rates and the 1.5 px tremble are the motion studies' guesses. The pulse rates are not doubled for the half-speed look, because they are haptics and not animation (interpretation).
21. **Pull near a screen edge**: where the notch would lie past the screen edge it moves inward so it stays reachable, but never closer than 32 px to the grab (placeholder). This weakens the safety near edges, and destructive slices sit at the bottom slot (rule 2.29), so a pie near the bottom edge meets it first.
22. **Pulling without a pointer**: the trigger is wired: `ControlHost.pull(amount)` pulls the aimed pull slice, 1 being the notch (motion studies' gamepad row). Placeholders:
    - a let-go is the trigger reaching 0 within 120 ms of leaving the notch; slower, it eases back and unlocks;
    - the grab is at the rim.

    Still open:
    - The routing is decided: the release 2 draft row's right trigger pulls an aimed pull slice on an open pie, and otherwise zooms (tick-tock-input#11, `when: pull-slice`, read from `ControlHost.pullAimed`). It is marked as an interpretation for the artbook.
    - The keyboard has no way to pull in the documents.
23. **Pull in a list** (below the third level, rule 2.23): a list has no rim, so a pull item there can be aimed but not pulled (placeholder).
24. **Let go early**: the pie stays open, aimed at the pull slice (interpretation: "releasing early cancels" the pull, not the pie). A stroke that comes back inside the grab lets go of the slice, and the pointer is the pie's again.

26. **Enter on the detent dial** keeps the value and closes the pie, as on the dial. The watch's "pressing the crown starts it" (plate p. 41) belongs to the timer's binding, not to the control (interpretation).
27. **The color wheel's layout**: red at 12 o'clock with hue running clockwise (placeholder); a hue ring around a softness disc ending at 0.67 of the radius, none at the hub and full at its edge (plate p. 42; maintainer, 2026-12-04). Hue and softness only (rule 2.13, settled). Picking on black starts at full brightness, and turning a grey starts from full saturation (placeholders).
28. **The color wheel's keys and stick**: the hue steps are settled (5° and 30°, rule 2.13). Right and Left now step the softness, 10% a step (GUESS). The left stick's direction is the hue ("tilt the left stick to the hue", motion studies), counted while tilted past half way (PLACEHOLDER). The stick does not set the softness: a stick springs back through every tilt when let go, so the softness would fall to none each time (interpretation). Which control sets it from a gamepad is open; the D-pad's left and right do now.

30. **The hub pad's layout**: round, up the first value and right the second, presets at 12, 3, 6 and 9 (rule 2.16, settled). Still placeholders: the pad's radius (half the rim radius), and how the two ranges spread over the disc (the elliptical grid mapping, so the corners of both ranges are on the rim's diagonals: interpretation). Presets are equal slices from 12 o'clock in the binding's order, so a binding with other than four presets spaces them evenly (interpretation).
31. **The hub pad's keys**: the steps are settled for night light (5% and 100 K, rule 2.16). The wheel and Up and Down step the first value. Right and Left (and the D-pad's left and right) step the second (`step2`). A twist steps the second value too, 6° a step (guess). The pad takes no stick direction: the stick would drag the puck back to the middle as it springs back (interpretation); whether the stick should move the puck, and how, is open. The motion studies' "screen tint follows the values live" belongs to the binding.
33. **Listed detents**: a page (Page Up and Down) is one stop (placeholder). Their spacing and labels are settled (rule 2.11, edition 5.13). Which values count as "round" over twelve stops, and that labels start from the first stop, are this project's reading of the rule.
34. **Night light's warmth**: the pad saves the temperature of the phase in effect now: NightTemperature at night or with night light always on, DayTemperature by day. With night light off, warmth above none turns it on, always on. Warmth is linear in kelvin from 6500 K to 1000 K; the save waits 600 ms after the last change and the preview stops 400 ms after it (placeholders). The plate shows no answer for any of these.

## Interface needs

- **tick-tock-pie-engine**: the accessibility convention for slices (decision 35, 2026-12-01) is merged (tick-tock-pie-engine#29), and the controls follow it.
- **tick-tock-pie-engine**: re-bloom the restored pie when `controlActive` goes false (motion studies: "the pie's slices bloom back"), while `ControlLayer` folds the control into the hub. Asked by the integration session, 2026-11-30; confirmed by the maintainer, 2026-12-01.
- **tick-tock-pie-engine**: rule 2.12 (edition 5.13) says a flip slice turns over like a card to show its new state. The engine draws flip slices, so the card turn is its part (or tick-tock-themes', for the look); nothing is needed from this project. Menu format version 2 (tick-tock-pie-engine#5) and pull past the rim (#6) are merged.
- **tick-tock-input**: matrix format version 3 is merged (tick-tock-input#8) and wired here. Version 4 (tick-tock-input#11) reads `ControlHost.pullAimed` by name; this project provides it (merged).
- **tick-tock-themes**: `ThemePalette` (tick-tock-themes#7) is used by every view here. A standalone build of this project's renderer test needs the themes module beside the engine's or at `TICKTOCK_THEMES_QML_DIR`.
- **tick-tock-shell** (for the integration session): the lab and CI images need PipeWire for the output volume binding and its end-to-end test. Ubuntu 26.04 lacks `pkg-config`, `libwireplumber-0.5-dev`, `pipewire`, `pipewire-bin` and `wireplumber` (without them the binding is not built and the test is skipped); Arch has them through Plasma's dependencies, but `pipewire` and `wireplumber` could be named in `ci/install-deps.sh`. This project's own CI job is Plasma-free and needs nothing new.
- **Hosts** (tick-tock-home-search, the context pies, the Timepiece): put `ControlHost` between `PieInputArea` and the `PieController` to get reels and controls; without it, nothing changes. For pull past the rim a menu marks the destructive item `"control": {"type": "pull"}` with its action; the host gets the action through the pie's usual `activated` signal once it is confirmed. `ControlHost.pulsed` and `ticked("pull", 1)` are there for sound or haptics. `ControlLayer` folds a closing control away by itself; a host drawing its own controls reads `closing` and calls `folded()` when done.
- **Hosts, after the fix pass** (in review):
  - pass the host's `ThemedLook` as `ControlLayer.look`: the controls then play on its feedback player and follow its mute gate (rule 1.18). Without one, set `ControlLayer.soundMuted` (#54).
  - `ControlHost.input` takes the input in use from `PieInputArea` and passes it to the pie, so home-search's `pieInput` wrapper may forward `input` (#52, IN-1).
  - `ControlHost.pointerCancelled()` ends a press with no outcome and passes it to the pie (tick-tock-pie-engine#77); tick-tock-input's `PieInputArea` calls it where it sends no release (#52, IN-2).
  - The Enter key filter is gone: the input layer calls `activationHeld()` (#52, IN-11).
  - `ControlHost.typeLetter(text)` spins an open reel to a typed letter and returns whether it was taken. home-search offers letters to it before starting a search (#57, LW-53).
- **CLAUDE.md** (the integration session's): the build section still says "No host layer yet"; the host layer now has the built-in bindings and the demo.
