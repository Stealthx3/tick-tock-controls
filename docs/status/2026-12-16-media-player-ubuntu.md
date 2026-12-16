# 2026-12-16: the media player source builds on Ubuntu (in review, branch `media-player-ubuntu`)

`mediaplayersource.cpp` (#86) named a constant `daemon`. On Ubuntu 26.04 the C library's `daemon()` is visible there too, and the name is ambiguous, so the file didn't compile; Arch let it through. Renamed to `busDaemon`.
