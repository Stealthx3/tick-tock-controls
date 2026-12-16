# 2026-12-16: the music control folds away cleanly (in review, branch `music-fold`)

**Found** in tick-tock-home-search's end-to-end test: closing the music control logged about sixty QML errors ("Cannot read property 'volume' of null"). `ControlHost` deleted the controller just before its view, whose bindings then read nothing. Only noise in the log; nothing was drawn wrong.

**Fixed:** the music controller now outlives its view by 200 ms. The other controls are as they were, since their views read a missing controller safely.

**Test:** `renderer.musichost`, `itFoldsAwayWithoutAWord`, with the motions on: the dial, the reel, another reel, back, and opened again while it folds. It fails without the fix.

**Also:** the hub of More's reel says "Choose" instead of "Open" (decided through integration, 2026-12-16): `ReelController.chooses`. The app reel still says "Open".
