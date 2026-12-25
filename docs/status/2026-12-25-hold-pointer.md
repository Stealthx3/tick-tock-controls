# Every e2e session that sends input keeps one fake input device (2026-12-25, branch `test/hold-pointer`)

tick-tock-table#141 and tick-tock-home-search#130 fixed two flakes with one cause: the nested KWin has no input device of its own. Each fake-input call adds a fake device (pointer, keyboard and touch) and removes it about 100 ms after its last event, so the seat gains and loses its pointer with every call. Qt then destroys and makes again its `wl_pointer` each time. It may drop an event it has not handed on yet (#141), and KWin sends the new pointer an old enter serial (#130).

- **Change (test only):** `atspi`, `dial-volume`, `pull-feel` and `reel-scrub` each start one `ticktock-fake-input sleep 600000` before their programs, as a computer keeps its mouse, and kill it with the session's other pids. `music-slices` sends no input.
- **Runs:** the whole-shell build (tick-tock-shell main, each component at its main with this branch), in the shell CI's Ubuntu 26.04 and 26.10 images. Per image: 3 unlimited runs, 1 run held to two CPUs and 1 to one CPU. Every controls e2e test passed in every run, apart from one: `pull-feel` on one CPU in the 26.04 image failed its frame-timing check once ("brought back: with the pointer=42/43"). That check fails without this change too: on one CPU, main's `pull-feel` failed 2 of 8 runs the same way, and 8 of 8 runs with this change passed.
- **Users:** not affected; a real seat keeps its mouse.

Open points: `pull-feel`'s frame-timing check can fail on one CPU (above, with or without this change). Interface needs: none.
