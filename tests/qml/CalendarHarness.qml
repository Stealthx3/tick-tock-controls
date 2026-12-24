// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A pie with a Calendar slice, the controls, the theme's look and a stand-in
// calendar source with a few holidays and events, as a host puts them
// together. For calendarhost_test.cpp.

import QtQuick
import org.ticktock.pieengine
import org.ticktock.themes
import org.ticktock.controls
Window {
    id: root
    width: 1280; height: 800; visible: true
    color: "#16262b"
    property alias pie: pie
    property alias host: host
    property alias layer: layer
    property alias source: source
    readonly property var menu: ({ format: "org.ticktock.menu", version: 2, menu: { id: "tray", label: "Timepiece", items: [
        { id: "calendar", label: "Calendar", control: { type: "calendar", args: { plugins: "holidaysevents,pimevents" } } },
        { id: "a", label: "A", action: { type: "a" } }, { id: "b", label: "B", action: { type: "b" } }] } })
    function summon(x, y) {
        return pie.summonJson(JSON.stringify(menu), x, y, PieController.NodeChain, true, false)
    }
    // The calendar source's interface (calendarcontroller.h), with fixed days.
    QtObject {
        id: source
        signal updated
        property var shown: []
        property var plugins: []
        property var days: ({
            "2026-12-24": [{ title: "Christmas Eve", holiday: true, minor: true, allDay: true }],
            "2026-12-25": [{ title: "Christmas Day", holiday: true, allDay: true },
                           { title: "Dinner at home", description: "Bring the pie", start: new Date(2026, 11, 25, 18, 0), end: new Date(2026, 11, 25, 21, 30), color: "#5aa9ff" }],
            "2026-12-31": [{ title: "New Year's Eve", holiday: true, minor: true, allDay: true }],
            "2027-01-01": [{ title: "New Year's Day", holiday: true, allDay: true }]
        })
        function key(y, m, d) { return y + "-" + String(m).padStart(2, "0") + "-" + String(d).padStart(2, "0") }
        function show(year, month) { shown = shown.concat([key(year, month, 1)]) }
        function eventsOn(year, month, day) { return days[key(year, month, day)] ?? [] }
        function usePlugins(ids) { plugins = ids }
    }
    PieController { id: pie; screen: Qt.rect(0, 0, 1280, 800); rememberZoom: false; recordDims: false }
    ControlHost { id: host; pie: pie; calendarSource: source }
    PieView { id: view; anchors.fill: parent; controller: pie; motionScale: 0; look: Component { ThemedLook {} } }
    ControlLayer { id: layer; anchors.fill: parent; host: host; look: view.lookItem; motionScale: 0 }
}
