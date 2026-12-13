<!--
SPDX-FileCopyrightText: Tick-Tock contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Accessibility: the controls (plan task 7.1)

The controls follow the pie engine's convention (`tick-tock-pie-engine` docs/accessibility.md, "For tick-tock-controls"; decision 12). They draw inside the pie's window, so they appear under the app that hosts the pie.

| What | Role | Name | Description, value | Notes |
| --- | --- | --- | --- | --- |
| Dial, detent dial | Dial | the slice's label | `valueText` ("50%") | Increase and Decrease do what Up and Down do. A change is announced as "name, value". |
| Mute | Button (checkable) | the binding's mute label, or "Mute" | | Checked while muted. |
| Back | Button | "Back" | | Every control has one; ignored while the control is closing. |
| Color wheel | Grouping of two Sliders | the slice's title | Hue ("Hue", degrees), Softness ("Softness", percent) | Increase and Decrease: the hue, the softness. |
| Hub pad | Grouping of two Sliders | the slice's title | each named by its axis word (first and second value) | |
| Reel (A–Z, long lists) | List | the menu's title | the marked name | Each name is a ListItem, the marked one selected. |
| Reel More | Button | "More" | | Only when the host opens context pies (`ControlHost.moreEnabled`). Its press action asks for the context pie of the marked name, as a click on the orbit does (2026-12-13). |
| Reel hub | Button | "Open *name*" | | Its press action opens the marked entry (what a click, Enter or A do). New in phase 7. |
| Reel letter ring, hub text, marker, brace, tick ring, the hold ring and the scrub's large letter | not exposed (`ignored` or drawn only) | | | The letters only help aim; the names carry the content. A letter tapped, typed or scrubbed to is announced when the reel lands ("Other" for #), and the list's marked name follows (2026-12-11). |
| Pull past the rim | ProgressBar | the pulled slice's label | the tension toward the notch (0 to 100, "40%"); "Release to confirm" once locked | Only while the pull is held. The snap is announced as "*name*, release to confirm". The slice itself is the pie's own (the engine reads it). Role and words are placeholders: the engine's convention names none for the pull (2026-12-11). Qt before 6.9.3 gives the progress bar no value interface, so there (Debian 13, Qt 6.8.2) the number reaches a screen reader through the description only. |

A control that is closing says nothing. Value changes are announced politely with `Accessible.announce`; a dodge or fade says nothing.

## Checks

- `renderer.controlhost` `theReelsMoreAsksForTheMarkersItem` checks the More button's role, name and press action.
- `renderer.controlhost` `screenReadersSeeTheControls` reads the Qt accessibility tree of the dial, the reel and the reel hub (QAccessible).
- `e2e.atspi` (`tests/e2e/test-atspi.sh`, `atspi-controls.py`) opens the volume dial and the Apps reel in a headless nested KWin with its own accessibility bus and walks the real AT-SPI tree: Dial "Volume" with Mute and Back; a List with list items, one selected, the "Open *name*" button, Back, More (the demo turns it on), and no single-letter labels. It needs the engine and input modules in the build (the integration build), KWin and python-gobject, like `e2e.dial-volume`.
- `renderer.controlhost` `thePieTurnsWithThePull` reads the pull's progress bar: its name, description and value, and "Release to confirm" once locked.
- Not checked by a test yet: the color wheel's two sliders and the hub pad (no demo binding opens them; their roles are set in `ControlLayer.qml`). Next to add when a binding for them is in the demo.

## Proposed for the engine's convention

The pull past the rim (rule 2.14), decided 2026-12-12 for release 1 (integration). tick-tock-pie-engine's docs/accessibility.md, "For tick-tock-controls", may adopt it:
- while the pull is held, it is a `ProgressBar` named by the pulled slice's label;
- its value is the tension toward the notch, from 0 to 100, and its description is the same as a percentage ("40%");
- once locked, the description is "Release to confirm", and the snap is announced as "*name*, release to confirm";
- the slice itself stays the engine's own `MenuItem`.
