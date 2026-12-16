# 2026-12-16: the media player source (in review, branch `media-player`)

**Asked** (the maintainer, through integration): the part of the music control that has no look, behaving "like KDE's music widget does".

**Done.** `MediaPlayerSource` in `org.ticktock.controls.desktop`, in new files under `src/host/media/`. The interface is in `docs/media-player.md`.
- **The players and which one counts** follow Plasma's widget: `libkmpris` is the same in 6.6, 6.7 and 6.8. The automatic entry is first; a chosen player stays until it goes away.
- **Its own class, not `org.kde.plasma.private.mpris`:** reasons in `docs/media-player.md`.
- **Nothing blocks:** every call is asynchronous, with 3 s for an answer. A hung player gets no more calls until it answers again.
- **Position** from a clock, read over D-Bus only when something happens.
- **Covers** are always local files; those from the web go through a cache.
- **With no player:** the default app for `audio/mpeg`, as System Settings' page.
- New dependencies of the host layer: Qt Network, KF6 Service and KF6 KIO (the shell's package already has them).

**Tests.** `host.media-player`: 41 cases with fake players on a private bus, in the lab's Arch image (Qt 6.12). The same program against a real mpv, read only: the clock was 27 ms from the player's own position after 5 s.

**Open.**
1. With no app that plays audio, `openDefaultApp()` starts nothing: what the control shows is a design question.
2. `raise()` can't hand over an activation token (MPRIS has no place for one), so KWin may only mark the window as wanting attention.
3. Two additions to Plasma's list, which only take out exact repeats: one player under two bus names, and `playerctld`.
4. `docs/bindings.md` still says MPRIS comes after release 1: left to the controls thread, which is editing that file's neighbours.
