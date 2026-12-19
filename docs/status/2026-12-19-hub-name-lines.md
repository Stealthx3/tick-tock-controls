# 2026-12-19: the reel's hub makes room for a second line

With the icon, the marked entry's whole name and "Open" in the hub (#109), a name that wrapped to a second line could be drawn over by "Open": the `Column` around them kept the place it had worked out for one line. Found by tick-tock-shell's combined build, on Ubuntu 26.04, 26.10 and Debian 13.

- **Fix:** the three are placed by bindings, not by a `Column` (`ReelView.qml`).
- **Test:** `renderer.controlhost` `theReelsHubHasTheWholeName` also checks that "Open" is below the name.
