# Phase 7, second pass (2026-12-11, in review)

Re-run on main d5220e6 against the Dell's live build from every main (tick-tock-shell c856c39, pins round 24).

- **7.6, exit check** (`docs/exit-check.md`): every row passes. The pull and reel rows are re-marked for the audit's changes, and the hand checks gain three: 6, the rotating pull; 7, the reel's letters' band; 8, Orca.
- **7.1, accessibility** (`docs/accessibility.md`): `e2e.atspi` passes.
  - **New:** the pull is a ProgressBar named by its slice, with the tension as its value and "Release to confirm" once locked; the snap is announced. The role and words are placeholders, since the engine's convention names none for the pull. Checked in `thePieTurnsWithThePull`.
  - The reel's press-and-hold scrub exposes nothing new: the letter is announced on landing, and the list's marked name follows.
- **7.2:** n/a (the controls own no process).
- **7.5, artbook walk** (`docs/artbook-walk.md`): ctl-pull and ctl-reel are re-marked as decided (2026-12-10). The pull's shake is decided, with placeholder sizes. The reel band's timings match the decision.
- **Restored:** `aPieAtTheBottomEdgePullsUpward` and the harness's `summonRing`. Integration asked for them for the Table's bug 1, but they were pushed to #68 after it was queued, and it merged without them.
  - The test can't put a pull's notch off the bottom of the screen with today's engine. A hollow ring keeps the whole pull's room, and a pie summoned at a point becomes a fan facing up.
  - So it proves the upward pull with the ring turned 180°, not the Table's own geometry.

Open: the pull's resistance, shake and screen-reader words are placeholders. Hand checks 6 to 8 go on the maintainer's sheet.
