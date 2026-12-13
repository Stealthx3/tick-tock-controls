# 2026-12-13: e2e.pull-feel's shake check, robust to slow rendering

**Asked.** Pins round 28 (tick-tock-shell#111) failed on the Arch whole-shell leg: `e2e.pull-feel` saw a largest drawn shake near the notch of exactly 2.00 px, where the check wanted more than 2. Everything else held: lag 36/36, still 82/82 while snapped, 66/66 following, 43/43 lagging again, and the drawn shake's mean near the notch was 0.84 px against 0.12 px far from it. CI renders in software at a low, irregular frame rate, so its frames often fall between a pulse's 4 px peak and the end of its 60 ms settle.

**Done.** PullView keeps each pulse's offset as set (`shakePeak`), and the demo logs it with each frame. The test now checks:
- that peak: at least 2.2 px near the notch (the design gives 4 px × 0.6 or more there) and larger than far from it;
- that the shown shake is clearly harder near the notch, with a mean more than twice the far mean and some frame over 0.5 px.

The 4 px pulse and its 60 ms settle are unchanged.

**Interface needs.** None (`PullView.shakePeak` is for tests).
