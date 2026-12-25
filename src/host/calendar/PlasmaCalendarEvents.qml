// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The desktop's calendar events, for the calendar control
// (ControlHost.calendarSource; calendarcontroller.h has the interface): the
// same event plugins Plasma's Digital Clock shows, holidays (KHolidays,
// "holidaysevents") and, where KDE PIM is set up, its events ("pimevents"),
// through Plasma's own calendar module (org.kde.plasma.workspace.calendar,
// plasma-workspace 6.6 and later: Calendar, DaysModel, EventPluginsManager).
//
// That module is loaded when this is made, not linked: without it (a desktop
// with no plasma-workspace) `available` is false and the month shows with no
// events. Which plugins: `plugins` (plugin ids; the host reads the Digital
// Clock's), else the slice's args.plugins (usePlugins()), else holidays; of
// those, the installed ones.

import QtQuick

QtObject {
    id: source

    /// The event plugins' ids, as Plasma's Digital Clock lists them in its
    /// enabledCalendarPlugins ("holidaysevents", "pimevents", ...); empty: no
    /// events. Null (unset): the slice's args.plugins, else holidays.
    property var plugins: null
    /// Plasma's calendar module was found.
    readonly property bool available: plasma !== null
    /// What eventsOn() gives has changed: plugins answered, or changed.
    signal updated

    /// The month whose events to load (the calendar control calls it).
    function show(year, month) {
        if (!plasma) {
            return
        }
        // The first of the month: the module lays out its own six weeks
        // from the locale's first weekday, as the control does.
        plasma.backend.displayedDate = new Date(year, month - 1, 1, 12)
    }

    /// The events of one day, plain: [{ title, description, holiday, minor,
    /// allDay, start, end, color }].
    function eventsOn(year, month, day) {
        if (!plasma) {
            return []
        }
        const found = plasma.backend.daysModel.eventsForDate(new Date(year, month - 1, day, 12))
        const out = []
        for (let i = 0; i < found.length; ++i) {
            const e = found[i]
            out.push({
                title: e.title,
                description: e.description,
                // "Holidays", "Event" or "Todo" (EventDataDecorator).
                holiday: String(e.eventType).startsWith("Holiday"),
                minor: e.isMinor,
                allDay: e.isAllDay,
                start: e.startDateTime,
                end: e.endDateTime,
                color: e.eventColor ? String(e.eventColor) : ""
            })
        }
        return out
    }

    /// The slice's args.plugins, unless `plugins` says otherwise.
    function usePlugins(ids) {
        if (source.plugins === null) {
            source.slicePlugins = ids
        }
    }

    property var slicePlugins: []
    readonly property var enabled: source.plugins !== null && source.plugins !== undefined ? source.plugins
                                   : source.slicePlugins.length > 0 ? source.slicePlugins : ["holidaysevents"]
    onEnabledChanged: if (plasma) plasma.manager.enabledPlugins = installed(enabled)

    /// Plasma's calendar objects, made once this is complete; null without
    /// the module. Not a binding: making and wiring them changes what a
    /// binding would read (a binding loop, found by the Timepiece's e2e run).
    property var plasma: null
    function make() {
        try {
            return Qt.createQmlObject(`
                import QtQuick
                import org.kde.plasma.workspace.calendar as PlasmaCalendar
                QtObject {
                    readonly property PlasmaCalendar.EventPluginsManager manager: PlasmaCalendar.EventPluginsManager {}
                    readonly property PlasmaCalendar.Calendar backend: PlasmaCalendar.Calendar {
                        days: 7
                        weeks: 6
                        firstDayOfWeek: Qt.locale().firstDayOfWeek
                        today: new Date()
                    }
                }`, source, "PlasmaCalendarEvents")
        } catch (e) {
            console.info("tick-tock-controls: no calendar events (Plasma's calendar module is missing):", e.message ?? e)
            return null
        }
    }

    /// Those of `ids` that are installed: the manager's list of plugins
    /// names each by its id (and a missing one would be loaded from no file).
    /// A path or a file name, as older configurations have them, counts by
    /// its base name.
    function installed(ids, from) {
        const model = (from ?? plasma).manager.model
        const known = []
        for (let i = 0; i < model.rowCount(); ++i)
            for (let role = 256; role < 262; ++role) {
                const v = model.data(model.index(i, 0), role)
                if (typeof v === "string" && v.length > 0)
                    known.push(v)
            }
        return ids.map(id => String(id).replace(/^.*\//, "").replace(/\.so$/, "")).filter(id => known.includes(id))
    }

    Component.onCompleted: {
        const made = make()
        if (made) {
            wire(made)
            plasma = made
        }
    }
    function wire(plasma) {
        plasma.backend.daysModel.setPluginsManager(plasma.manager)
        plasma.manager.enabledPlugins = installed(source.enabled, plasma) // loads them
        const tell = () => Qt.callLater(source.updated)
        plasma.backend.daysModel.agendaUpdated.connect(tell)
        plasma.backend.daysModel.modelReset.connect(tell)
        plasma.backend.daysModel.dataChanged.connect(tell)
        plasma.manager.pluginsChanged.connect(tell)
    }
}
