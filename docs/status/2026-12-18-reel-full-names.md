# The reel's hub has the whole name (2026-12-18, branch `feat/reel-full-names`)

The maintainer, 2026-12-18, on the file pie's More, whose reel showed "Move to …" for both "Move to Trash" and "Move to New Folder…", with only "Open" in the middle.

- **The hub** shows the marked entry's whole name, on up to three lines and smaller where it must be, so nothing is cut that has room, and its box stays inside the circle in any font. Above it the entry's icon (0.26 of the hub, before 0.46), below it "Open" or "Choose" (the maintainer, 2026-12-04: so people know the hub opens it); without an icon the count stays there.
- Every reel has it: long menus, apps, recent files, the Timepiece's.
- **Tests:** `renderer.controlhost` `theReelsHubHasTheWholeName` (whole, and inside the hub's circle) and `theReelsHubShowsTheMarkedIconAndOpen`.

## Open points

- The sizes are PLACEHOLDERS for the looks spec.

## Interface needs

None.
