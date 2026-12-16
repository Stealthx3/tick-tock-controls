<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# A control's view, and the morph

A pie turns into the control opened from one of its slices, and back (the maintainer, 2026-12-16). `ControlStage` does that for every control: it makes the view, brings it in, finishes at once on any input, and takes it out. The engine's side is in tick-tock-pie-engine `docs/looks.md`, "The morph to a control"; the pie's is tick-tock-themes' look.

## Adding a control

1. Its model in `ControlHost`, as the others: a property, opened in `syncFromPie()`, with `center`, `radius` and `hubRadius`. Call `settleMorph()` first in any new input method.
2. Its view in `ControlLayer.qml`:

   ```qml
   ControlStage {
       id: knobStage
       stack: root
       open: root.host.knob
       view: KnobView {
           knob: knobStage.control
           motionScale: root.motionScale
           morph: knobStage.morph
       }
   }
   ```

That is enough: it comes out of the pie's ring and goes back into it. A view that does nothing with `morph` is there at once as the ring gives way; wrap its body in one `MorphPart` and it fades in.

`knobStage.control` is the control the view shows, also while it goes. The view is gone before its control is, so nothing in it has to guard against a missing one.

## The parts

Each takes `morph` and says in which share of the way in (0 to 1) it moves. The way back is the same backwards.

| Part | For | Example |
|---|---|---|
| `ControlPiece` | the chosen slice becoming the control's accent part: a sector (`rest`: angle, half its span, inner and outer radius) or a bar in the hub (`bar`) | the reel's marker, the dial's bar |
| `ControlSweep` | a drawing that unrolls both ways round from the slice (`part`: an item in the same place) | the wheel's hues, the dial's ridges |
| `MorphPart` | what fades in, or grows about the control's centre (`grows`) | a disc, the pad |
| `MorphSwing` | what swings to its place round the centre, upright; its content is drawn about (0, 0) | the reel's names |
| `ControlOrbit` | a button outside the rim | Back |

`ControlPiece` and `ControlSweep` are only there while it moves. The view draws the part itself when `morph.moving` is false, so a view looks the same with no morph at all.

## Rules

- **Animator types only.** They go on while this thread is busy; a `NumberAnimation` or a `Behavior` does not.
- **Nothing made or laid out again on the way.** `tests/morph_test.cpp` counts it.
- **The view is made one frame after the choice, never in the same step.** The pie's gather keeps moving during that work only if one frame went out first (`FrameGate`).
- **Input is never held back.** The model is there from the first moment.

A cross-fade of 120 ms, with no movement, replaces the morph with effects off, where the look has no ring (petals, no shaders, the software renderer), for a control opened from a list, and between a control and one opened from within it.
