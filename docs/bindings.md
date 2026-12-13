# The binding model

A control's **type** owns its look, its input mapping and its ticks; a **binding** is the value it turns (case study p. 40, "The control model"). Because the input mapping lives in the type, a binding written once works with every input: the dial turns output volume from the wheel, a two-finger scroll or twist, keys, the bar in the hub and a finger circling the rim, all through the same calls (`tests/dial_test.cpp`, "every input moves the same binding").

## In the core (`src/core/binding.h`)

`ticktock::controls::Binding`: a value source with read, write and change notification, plus a description.

| Part | Meaning |
|---|---|
| `description()` | `id`, `minimum`, `maximum`, `step` (one tick), `page` (one jump), `unit` (`%` shows the share of the range; anything else follows the number), `hasToggle` and `toggleLabel` (an on/off switch beside the value, such as Mute). |
| `available()` | False while the source is missing. Controls do nothing then. |
| `value()`, `requestValue(v)` | Sources may be asynchronous: the value changes when the source confirms. The dial keeps turning from its last request until then, so fast turning loses no step. |
| `label()` | What the value belongs to, for the hub: "Speakers". |
| `toggled()`, `requestToggled(on)` | The switch. |
| `kind` (in the description) | `Value`, a number (the dials, flip slices); `Color` (the color wheel, rule 2.13); or `Pair`, two numbers (the hub pad, rule 2.16). |
| `color()`, `requestColor(hsv)` | A color binding's value, as hue (0 to 360), saturation and value (0 to 1). The numeric fields do not apply to it. |
| `value2()`, `requestPair(v, v2)` | A pair binding's second value (the hub pad's horizontal axis; `value()` is its vertical one), and both set at once. The description's `minimum2`, `maximum2`, `step2`, `page2` and `unit2` describe it; `padTop`, `padBottom`, `padLeft` and `padRight` are the words on the pad's edges; `presets` are named pairs, shown as slices from 12 o'clock in their order. |
| `detents` (in the description) | Optional explicit stops for a number, such as zoom levels of 33, 50, 67 and 100% (version 4). The value snaps to the nearest stop and the dials step through the stops; the detent dial spaces them evenly over its 300° sweep (rule 2.11). Empty: the step grid from the minimum. `minimum` and `maximum` still set the range a `%` unit is a share of. |
| `subscribe()` | Called after any change. |
| `rejections()` | How many requests the source refused or failed to apply (version 5). When it grows, the control drops the request it was showing and shows `value()` again. A source calls the protected `notifyRejected()`; `MemoryBinding::reject()` refuses its waiting requests. |

`MemoryBinding` keeps its value itself (tests, demos, values the shell owns).

## In QML and between modules

`ControlHost` (renderer) takes its bindings as plain QObjects and reads them **by name**, as the input layer drives the pie, so a binding can come from any module with no link between them. A binding object has:

| Kind | Names |
|---|---|
| Properties | `bindingId` (string), `toggleBindingId` (string, optional), `value`, `minimum`, `maximum`, `step`, `page` (numbers), `unit`, `label` (strings), `available`, `hasToggle`, `toggled` (booleans), `toggleLabel` (string), `kind` (string, optional: `"value"`, the default, `"color"` or `"pair"`), `color` (a `QColor`, for color bindings); for pair bindings `value2`, `minimum2`, `maximum2`, `step2`, `page2` (numbers), `unit2`, `padTop`, `padBottom`, `padLeft`, `padRight` (strings) and `presets` (a list of `{label, value, value2}`); `detents` (a list of numbers, optional); `fullScale` (number, optional: the value written as 100% when it is not the maximum) and `percentFromZero` (boolean, optional: "%" counts from 0, not from the minimum) |
| Signal | `changed()`, after any change; `rejected()` (optional, version 5), when a request was refused or failed: the control shows `value` again |
| Methods | `request(double)`, `requestSwitch(bool)`, `requestColor(QColor)` (color bindings), `requestPair(double, double)` (pair bindings) |

C++ bindings can derive from `ValueBinding` (`src/renderer/valuebinding.h`, a static helper library), which provides all of it. In QML, `MemoryBinding` is one with every property writable (`current` for the value, `text` for the label, `present` for availability, `on` for the switch, `kind` and `currentColor` for a color, `current2` for a pair's second value).

A menu names a binding by `bindingId` in a control slice (`"control": {"type": "dial", "binding": "output-volume"}`, menu format version 2 in tick-tock-pie-engine). A flip slice names either a binding's switch, by its `toggleBindingId`, or a binding of its own: then on is the switch if it has one, or else the value at its maximum.

## Built-in bindings (desktop host, QML module `org.ticktock.controls.desktop`)

| Binding id | QML type | Source | Step | Notes |
|---|---|---|---|---|
| `output-volume` | `OutputVolume` | PipeWire, through WirePlumber's mixer and default-nodes APIs (`libwireplumber-0.5`), the default audio output | 2% (rule 2.10) | WirePlumber's cubic scale, as Plasma's volume applet and wpctl show it; 0 to 100%, or to 150% while Plasma's "Raise maximum volume" is on (plasmaparc [General] RaiseMaximumVolume, followed live), as plasma-pa's sliders; a volume set higher elsewhere raises the maximum to it (audit CT-05). Page: 10% (GUESS). Label: the output's description. Shows the loudest channel, as Plasma does; a turn scales every channel alike, so a left/right balance is kept (audit CT-29). |
| `output-mute` | (the switch of `OutputVolume`) | the same | | For a Mute flip slice, and the dial's Mute on the rim. |
| `input-volume` | `InputVolume` | the same, the default audio input (the microphone) | 2% (rule 2.10) | As `output-volume`, for the default source (2026-12-13, timepiece#155: the Timepiece's microphone glyph scrolls it). Label: the input's description. |
| `input-mute` | (the switch of `InputVolume`) | the same | | The microphone's mute. |
| `accent-color` | `AccentColor` | Plasma's accent color: `AccentColor` in kdeglobals' `[General]` group, applied with plasma-workspace's `plasma-apply-colorscheme --accent-color`, as System Settings' Colors page applies it (the same `applyScheme()`, KWin's blend and KGlobalSettings' PaletteChanged, so apps restyle live); the setting is then stored as the page stores it | (the color wheel's) | A color binding (maintainer decision 2026-11-30). Without an accent of its own it shows the scheme's selection color. Picking turns "accent color from wallpaper" off, as a custom color on the Colors page does. The tool runs once at a time; requests meanwhile are coalesced to the latest. Unavailable without the tool. Changes from elsewhere show live (kdeglobals written with Notify, or PaletteChanged). |
| `night-light` | `NightLight` | Brightness through PowerDevil (as `ScreenBrightness`) with KWin's night light colour temperature (`org.kde.KWin.NightLight`), a pair for the hub pad | brightness 5%, warmth 100 K (rule 2.16, edition 5.13) | Maintainer decision 2026-11-30. Up is brightness (never below 5%, CT-16), right is warmth: 0 is 6500 K (no tint), 1 is 1000 K, linear (the Night Light settings page's range; PLACEHOLDER mapping). A warmth change is previewed at once (KWin's `preview()`), saved to kwinrc's `[NightColor]` with Notify once the turning pauses (600 ms), and the preview then stops; KWin reloads it. Which temperature is saved: open point 34. Presets Day, Reading, Evening, Night at 12, 3, 6 and 9 o'clock (rule 2.16; PLACEHOLDER values 6500, 4900, 3200 and 1800 K); edge words "brighter", "cool", "warm". Available while either service is there. |
| `screen-brightness` | `ScreenBrightness` | PowerDevil's `org.kde.ScreenBrightness` D-Bus service (Plasma 6.2 and later) | 5% (PLACEHOLDER) | The first internal display, else the first listed (PLACEHOLDER). Page: 20% (PLACEHOLDER). PowerDevil's own indicator is suppressed (flag 1). Never below 5%, read as 5% (maintainer decision on CT-16): on a coarse panel the floor is its first level. |

`OutputVolume` is built only where `libwireplumber-0.5`'s development files are found. MPRIS bindings (media volume and position, seeking) follow the video and music pies after release 1; the app-facing API is a later cycle (plan section 5.4).

## Versions of this interface

Owned by this project, not a shared format (CLAUDE.md lists those); changes are recorded here.

| Version | Date | Change |
|---|---|---|
| 1 | 2026-11-29 | First version (milestone M3): a number with a range, a step, a page, a unit and an optional switch. |
| 2 | 2026-11-30 | Color bindings, for the color wheel (milestone M5): `kind` and `color` properties and `requestColor(QColor)`; in the core, `BindingKind`, `Hsv`, `color()` and `requestColor()`. Additive: a binding without `kind` is a number, as before. |
| 3 | 2026-11-30 | Pair bindings, for the hub pad (milestone M5): `kind: "pair"`, the second value and its description, the pad's edge words and presets, and `requestPair(double, double)`; in the core, `BindingKind::Pair`, `BindingPreset`, `value2()`, `requestPair()`, `clamped2()` and `BindingDescription::secondAxis()`. Additive. |
| 4 | 2026-11-30 | Uneven detents (maintainer decision): an optional `detents` property, a list of numbers; in the core, `BindingDescription::detents`, `stops()` and `nearestStop()`. Additive: without a list, the step grid as before. |
| 5 | 2026-12-07 | Refused requests (audit CT-08): an optional `rejected()` signal; in the core, `Binding::rejections()` and the protected `notifyRejected()`, `MemoryBinding::reject()`; `ValueBinding::rejectRequest()` for C++ bindings. The built-in bindings call it when PowerDevil refuses a brightness, WirePlumber refuses a volume, the accent tool fails, or night light's warmth has no KWin behind it (CT-18). Additive: a binding without the signal is never seen to refuse. |
| 6 | 2026-12-08 | How "%" is written: `fullScale` and a new `percentFromZero` pass between modules as optional properties (`ObjectBinding` had dropped `fullScale`, so a volume raised above 100% read 100% on the dial); in the core, `BindingDescription::percentFromZero`. For the 5% brightness floor (maintainer decision on CT-16). Additive. |

**Exact requests** (2026-12-13, timepiece#155): `requestExact(value)` keeps a value to the binding's range but not to its step grid, for a host's own steps, such as the Timepiece's scroll in Plasma's 5% steps. A control's own input still goes through `request()` and the grid (rule 2.10).
