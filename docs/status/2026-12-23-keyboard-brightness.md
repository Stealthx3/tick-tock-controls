# 2026-12-23 · Keyboard backlight binding (feat/keyboard-brightness)

**Status:** ready for review. For the Timepiece's Battery pie: missing tools line 1, "fold keyboard backlight into the Battery pie as a second dial" (the maintainer approved, 2026-12-22).

## What it does

- `KeyboardBrightness` in `org.ticktock.controls.desktop`, binding id `keyboard-brightness`: PowerDevil's KeyboardBrightnessControl action (`org.kde.Solid.PowerManagement`, the one Plasma's battery applet turns).
- Available only while PowerDevil offers the action, which it does when the keyboard has a backlight. Unlike the screen's, 0 (off) is allowed.
- One tick is one of the keyboard's levels (three on many laptops). A step goes toward the request, so it never rounds back (as CT-17).
- PowerDevil's on-screen indicator is suppressed (`setKeyboardBrightnessSilent`), as for the screen.
- A refused call is rejected, so the dial shows the keyboard's level again (as CT-08).

## Tests

- `host.keyboard-brightness`, against a stand-in for PowerDevil's action on a private bus: unavailable without it; one tick per level; off allowed; changes from the backlight key; more levels; gone when PowerDevil leaves; a refused request. Passes in `ticktock-dev:arch-plasma` (the Dell was unreachable).

## Interface needs

- tick-tock-timepiece creates `KeyboardBrightness` beside `ScreenBrightness` (its battery batch); an older controls has none, and the Timepiece leaves the dial out.
