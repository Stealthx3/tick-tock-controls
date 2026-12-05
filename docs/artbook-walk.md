<!--
SPDX-FileCopyrightText: Tick-Tock contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Artbook walk: the controls (plan task 7.5, 2026-12-04)

Method: each control rendered offscreen on the Dell (Ember, `motionScale` 0) beside its plate (`ctl-*`, `dial-desk`, artbook 5.13). The control drawing is ours, to the plates' geometry; colors come from tick-tock-themes (physical colors, such as hues and the pad's warmth, are the plates'). The pull uses the theme's `danger` role once it exists.

Glyphs come from tick-tock-themes (`tt-ret`, `tt-mute`, `tt-volume`, `tt-timer`, themes pull request 60). Without them, Back and Mute show a text mark and the hub shows no glyph.

## Plates

| Plate | Result | Fixed here | Differs still |
| --- | --- | --- | --- |
| dial-desk | matches (shape) | knurled knob body with a trail while turning, rim, glyphs, Back with its orbit | – |
| ctl-seek | not release 1 | – | seek and chapters come with the video pie; the caption's bumper jump was removed by the motion brief |
| ctl-detent | differs: needs a decision | timer glyph, Back | plate: 60 min round a full circle, thick arc, labels on the arc, "clicks each minute". Code: rule 2.11's five sixths with a gap, thin arc at the rim |
| ctl-toggles | engine and themes | – | flip slices are the pie's own slices: on/off pill, amber tint, "3 on / tap to flip" in the hub |
| ctl-color | differs (small) | dark outer rim, white knob ring, Back | one continuous hue-to-white disc (no separate band: the knob's softness mapping spans it); no inner softness mark; hub also names the target |
| ctl-pull | differs (engine, small) | danger red, dashed outline, "pull to here" | pointer line added 2026-12-04; hub says the slice's name, not the file and "release early to cancel" |
| ctl-reel | differs (small) | names upright, marker wedge, current letter in the accent | no contacts glyph or "spin to scroll" (the hub names the marked item, rule 1.3); dotted arc and marker button added 2026-12-04 |
| ctl-pad | matches | cool-to-warm and bright-to-dark fill, axis lines, amber preset text, white puck | no dotted drag trail |

Not judged: the pie under a pull rendered with the engine's plain look, not the themed one.

## Motion

Standard speed is twice the authored time.

| Motion | Study (authored) | Code | Result |
| --- | --- | --- | --- |
| Back orbits out | 220 ms, from the chosen slice | 440 ms, from the control's center | differs: start point. The reel's Back lacked it: fixed |
| Dial step | 6° with a tick | 6°, 120 ms turn (placeholder) | matches |
| Fold into the hub (dial, detent, color, pad) | 180 ms | 360 ms | matches; the bloom back is the engine's |
| Detent snap | 120 ms, slight overshoot | 240 ms OutBack | matches |
| Flip card turn, aim outline | 180 ms, 60 ms | engine and themes | not ours |
| Color knob and hub follow | 25 ms | 50 ms | matches |
| Pull: spring back | 180 ms | 360 ms | matches |
| Pull: pulses and tremble | 120 to 24 ms | same, tremble 1.5 px (placeholder) | matches |
| Pull: past the notch | 140 ms snap, flash, strong click | 280 ms OutBack, flash | matches |
| Reel momentum | 380 ms time constant | 760 ms | matches |
| Reel letter spin, fold | 320 ms, 220 ms | 640 ms, 440 ms | matches |
| Hub pad preset | 220 ms flash and glide | 120+320 ms flash, 440 ms glide | matches |

Timings were compared in the code, not filmed.
