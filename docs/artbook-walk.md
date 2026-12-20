<!--
SPDX-FileCopyrightText: Tick-Tock contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Artbook walk: the controls (plan task 7.5, 2026-12-04; closed out 2026-12-06)

Second pass (2026-12-11, main d5220e6): the audit touched the reel and the pull. Their rows are re-marked below, each with a note dated 2026-12-11. The other rows are unchanged.

Close-out (2026-12-06, main 17be10a): each row that said "differs" is re-marked below as fixed (PR), decided (decision cited) or still differs (why). Decisions are in `Decisions-answered-2026-12-01.md` (planning phase).

Method: each control rendered offscreen on the Dell (Ember, `motionScale` 0) beside its plate (`ctl-*`, `dial-desk`, artbook 5.13). The control drawing is ours, to the plates' geometry; colors come from tick-tock-themes (physical colors, such as hues and the pad's warmth, are the plates'). The pull uses the theme's `danger` role once it exists.

Glyphs come from tick-tock-themes (`tt-ret`, `tt-mute`, `tt-volume`, `tt-timer`, themes pull request 60). Without them, Back and Mute show a text mark and the hub shows no glyph.

## Plates

| Plate | Result | Fixed here | Differs still |
| --- | --- | --- | --- |
| dial-desk | matches (shape) | knurled knob body with a trail while turning, rim, glyphs, Back with its orbit | – |
| ctl-seek | not release 1 | – | seek and chapters come with the video pie; the caption's bumper jump was removed by the motion brief |
| ctl-detent | decided | timer glyph, Back | Plates vs written rules (maintainer, 2026-12-04): the rule wins, so the detent dial keeps rule 2.11's five sixths with a gap. Not a difference |
| ctl-toggles | engine and themes | – | flip slices are the pie's own slices: on/off pill, amber tint, "3 on / tap to flip" in the hub |
| ctl-color | fixed (merged, 2026-12-04) | dark outer rim, white knob ring, Back, separate hue ring around a softness disc, each with its mark | decided: Colour wheel (maintainer, 2026-12-04) "build the plate". The hub also names the target (placeholder wording) |
| ctl-pull | matches (engine's words) | danger red, dashed outline, "pull to here", pointer line | rendered with the pull held (2026-12-06, engine main d0946b1): the hub shows the pie's name with "Release early to cancel" (pie-engine#55), as the plate; at 1x the line elides to "Release early to …" in the engine's plain look (the engine's hub width). **2026-12-11, decided:** the rotating pull (decision 17 refined, 2026-12-10). The pie turns so the pulled slice follows the pointer, where the plate pulls straight out. The red highlight shakes sideways instead of trembling. Drawing, words and the notch otherwise as the plate |
| ctl-reel | decided | names upright, marker wedge and brace, current letter in the accent, letters on an inner ring and names on an outer one, dotted arc, hub with the entry's icon, whole name (the maintainer, 2026-12-18) and "Open" | decided: A–Z reel pivot and reel rings (maintainer, 2026-12-04) replace the plate's contacts glyph and "spin to scroll"; the hub names the marked item (rule 1.3). **2026-12-11, decided:** A-Z reel inner ring (maintainer, 2026-12-10, mock-up approved). The letters' band aims, pulses and sweeps, as the decision lists, and slides from the press on, with no hold first (maintainer, 2026-12-18) |
| ctl-pad | matches | cool-to-warm and bright-to-dark fill, axis lines, amber preset text, white puck | no dotted drag trail |

Not judged: the pie under a pull rendered with the engine's plain look, not the themed one.

## Motion

Standard speed is twice the authored time.

| Motion | Study (authored) | Code | Result |
| --- | --- | --- | --- |
| Back orbits out | 220 ms, from the chosen slice | 440 ms, from the chosen slice | fixed (this PR): Back starts at the middle of the slice that opened the control (the engine's `openedFromX/Y`, pie-engine#75), the control's center when no slice did. Since 2026-12-16 it comes with the morph (`docs/control-views.md`). |
| Dial step | 6° with a tick | 6°, 120 ms turn (placeholder) | matches |
| Fold into the hub (dial, detent, color, pad) | 180 ms | 360 ms | matches; the bloom back is the engine's. Since 2026-12-16 only when the whole pie closes; Back is the morph. |
| Detent snap | 120 ms, slight overshoot | 240 ms OutBack | matches |
| Flip card turn, aim outline | 180 ms, 60 ms | engine and themes | not ours |
| Color knob and hub follow | 25 ms | 50 ms | matches |
| Pull: spring back | 180 ms | 360 ms | matches |
| Pull: pulses and shake | 120 to 24 ms | same; a sideways shake up to 3 px with the tension, or a 70 ms colour pulse under reduced motion (placeholders) | decided (2026-12-11): the pull feel, 2026-12-10, replaced the tremble; sizes await the motion studies |
| Pull: past the notch | 140 ms snap, flash, strong click | 75 ms OutCubic, 45 % of it in the frame that clicks and flashes, after the resistance curve (a sixth drawn at the notch, resistance 5, placeholder); the stretch ends at the notch, 150 px out, with no shake, and it unsnaps 4 px back inside the notch and comes in with the pointer (the maintainer, 2026-12-13 and 2026-12-16) | matches (re-checked 2026-12-11) |
| Reel letters' band: aim, tap, slide | decision 2026-12-10: about 90 ms; ×1.7 pulse settling to ×1.35, sweep about 220–260 ms; decision 2026-12-18: no hold before a slide | 90 ms; 80 + 160 ms pulse, 220 ms sweep (scaled by motion speed); a slide from 4 px or the next letter, at once | matches (2026-12-18) |
| Reel momentum | 380 ms time constant | 760 ms | matches |
| Reel letter spin, fold | 320 ms, 220 ms | 640 ms, 440 ms | matches |
| Hub pad preset | 220 ms flash and glide | 120+320 ms flash, 440 ms glide | matches |

Timings were compared in the code, not filmed.
