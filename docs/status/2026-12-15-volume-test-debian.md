# 2026-12-15: the volume tests on Debian 13, and no microphone means no input volume

**Asked.** Pins round 29 (tick-tock-shell#112) failed on the Debian 13 leg (Qt 6.8.2, PipeWire 1.4.2, WirePlumber 0.5.8): three of `host.output-volume`'s tests, new in #81.

**Found** (reproduced in the Debian 13 image):
- **A bug in `InputVolume`.** With no microphone, WirePlumber's default source is the output's own monitor, which is the same node as the default output. The binding then read and set the speakers' volume, so a microphone glyph would have turned the speakers up and down. The empty label in the failing test was this.
- **The test's setup did not take.** PipeWire 1.4 drops a volume set on a suspended null node (`wpctl set-volume` has no effect either), and a null node of class `Audio/Source` goes into an error state.

**Done.**
- `InputVolume` is available only when the default source is a real source node. With no microphone it is unavailable and refuses requests; one plugged in later is picked up.
- `outputvolume-real.sh` keeps its nodes running (`node.always-process`). Its microphone is a virtual source with a real one's priority.
- New test `withoutAMicrophoneTheSpeakersStayAlone`: the microphone removed, the binding is unavailable and the speakers keep their volume and mute; put back, it is available again. It fails without the fix.
- No check was loosened and nothing skips: `aTurnKeepsTheBalance`, which skipped on Debian 13, now runs there too.

**Interface needs.** None. Hosts showing a microphone glyph see `available` false when there is no microphone.
