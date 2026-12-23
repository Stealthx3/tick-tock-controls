<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# The calendar control

The Timepiece's Calendar slice (missing tools, line 24; the maintainer, 2026-12-22: "a month view in the pie's place, as the dial does, with events from KDE's calendar where one is set up"). A slice with `"control": {"type": "calendar"}` (menu format version 2, tick-tock-pie-engine#135) opens it in the pie's place. It needs no binding. `args.plugins` may name event plugins, comma separated.

## What it shows

- Six weeks of the month in a grid inside the disc. The week starts on the locale's first day (`QLocale::firstDayOfWeek`). Days of the months before and after are dimmed, and so are the weekend's numbers.
- Today is filled with the theme's accent. The aimed day is ringed: today when it opens.
- A holiday's number is in the theme's holiday red (`colors.dangerLabel`). A minor one, such as an eve, is not. A day with events has a dot under its number.
- Over the grid: the month and year. Under it: the aimed day's first event and how many more, else its weekday and date.
- At 9 and 3 o'clock: the month before and the month after.
- The tick ring is the year's clock: twelve marks, one a month, with December at 12 o'clock. The shown month's mark is lit.
- Enter, or a tap on the aimed day, shows that day's events in place of the grid: title, time ("All day" or from and to), and the event's color. Back or Enter returns to the month.

## Input

| Input | Does |
|---|---|
| Left, Right (`step2`) | the day before or after |
| Up, Down (`step`) | the week before or after |
| Wheel (`turn`) | away from you, the month before; toward you, the month after (as Plasma's calendar) |
| Page Up, Page Down (`jump`) | the month before or after |
| Twist, a stick turned round, a drag round the rim (the reel) | a month per 30°, clockwise later |
| A swipe across the grid | to the left or up, the next month; once a press |
| Tap a day | aims it; on the aimed day, shows its events |
| Enter (`select`) | the aimed day's events, or back to the month |
| Space (`primaryAction`) | back to today |
| Back | from a day's events to the month; from the month to the pie |

The aim moving into another month shows that month. Moving the month keeps the aimed day's number, held to a shorter month. Each day the aim moves and each month shown is a tick (`ticked("calendar", ±1)`). At midnight today moves on.

## Events: the calendar source

`ControlHost.calendarSource` is any object with this interface. This module needs no link to Plasma:

```qml
function show(year, month)            // load that month's events
function eventsOn(year, month, day)   // [{ title, description, holiday, minor,
                                      //    allDay, start, end, color }]
signal updated()                      // what eventsOn() gives has changed
function usePlugins(ids)              // optional: the slice's args.plugins
```

`PlasmaCalendarEvents` (`org.ticktock.controls.desktop`) is one. It takes holidays and events from the event plugins Plasma's Digital Clock uses, through Plasma's own calendar module `org.kde.plasma.workspace.calendar` (`Calendar`, `DaysModel.eventsForDate`, `EventPluginsManager`):

- `holidaysevents`: KHolidays, for the regions chosen in the Digital Clock's settings (`plasma_calendar_holiday_regions`).
- `pimevents`: KDE PIM's calendars, where kdepim-addons is installed.
- Any other installed plugin works the same way, such as `astronomicalevents`.

Its `plugins` are plugin ids. The host reads them from the Digital Clock's `enabledCalendarPlugins`. Unset, it uses the slice's `args.plugins`, else holidays. Only installed plugins are loaded, and a path from an older configuration counts by its base name. The module is loaded when the source is made, not linked. Without plasma-workspace, `available` is false and the month shows with no events.

The module and its API (`Calendar.displayedDate`, `DaysModel.eventsForDate`, `EventPluginsManager.enabledPlugins`, `EventDataDecorator.eventType` as `"Holidays"`, `"Event"` or `"Todo"`) are the same in plasma-workspace 6.6 (Ubuntu's image) and 6.8 (Arch's image). In Plasma 6 the plugins are named by id; `populateEnabledPluginsList()` only fills the settings page's list, and setting `enabledPlugins` loads them.

## Sizes

All are placeholders, for a radius of 150 at zoom 1 (`CalendarMetrics`). The grid's corners lie on 98 % of the radius, and a row is 0.8 of a column. That gives days 33 px wide. The disc reaches 1.129 of the radius, as the music control's ring does. Back orbits just outside it at 225°.
