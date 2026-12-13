# 2026-12-13: exact volume steps, 150%, and the input volume

**Asked** (integration, from timepiece#155: scrolling over the Timepiece band's volume glyph):
1. The output volume snapped every request to its 2% grid, so Plasma's 5% scroll step became 6%.
2. It topped out at 100%, even with Plasma's "Raise maximum volume" on.
3. There was no binding for the microphone.

**Done.**
- **Exact requests:** `ValueBinding.requestExact(value)` keeps a request to the range but not to the step grid. A control's own input still takes `request()` and the 2% grid (rule 2.10); stepped bindings with listed stops still snap to a stop.
- **150%:** OutputVolume reads plasmaparc `[General] RaiseMaximumVolume` and follows it live (KConfigWatcher). On, the maximum is 1.5, as plasma-pa's sliders; off, 1, or a volume set higher elsewhere (audit CT-05).
- **`InputVolume`:** binding `input-volume`, its mute `input-mute`. It is the same binding on the default source (WirePlumber's `Audio/Source`, a virtual source too), with the same 150% rule.
- `docs/bindings.md` lists them.

**Tests** (`host.output-volume`, real PipeWire and WirePlumber; the script now adds a null source as a test microphone):
- `anExactRequestKeepsItsValue`: 55% stays 55%, where `request()` gives 56%; still clamped to the range.
- `plasmasRaisedMaximumReaches150`: on, 140% is kept and 200% stops at 150%; off, the maximum is back at 100%.
- `theInputVolumeIsTheDefaultSource`: the id, mute id and label; an exact 35% reaches the default source (wpctl); mute toggles; the output stays apart.

**Next.** The Timepiece uses `requestExact` for its scroll, and `InputVolume` for the microphone glyph (timepiece's side).

**Interface needs.** Additive: `ValueBinding.requestExact`, the `InputVolume` QML type, and `OutputVolume.ceiling()`.
