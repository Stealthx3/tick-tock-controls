# 2026-12-24 · PlasmaCalendarEvents without a binding loop (fix/calendar-events-wiring)

**Status:** ready for review. Found by the Timepiece's e2e `traypie` run (2026-12-24), which fails on any QML warning: "QML PlasmaCalendarEvents: Binding loop detected for property "_wiring"".

## What changed

- `PlasmaCalendarEvents` now makes and wires Plasma's calendar objects once, when it is complete, not in property bindings. Making them changed what those bindings read. `plasma` is a plain property, null until then and without the module.

## Tests

- `host.calendar-events` fails on any warning that names PlasmaCalendarEvents or a binding loop. It also sets `plugins` after making the source, as the Timepiece does.
