// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A pie with a Music slice, the controls and the theme's look, as a host puts
// them together. For musichost_test.cpp, which adds the player.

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
    property alias volume: volume
    property alias layer: layer
    readonly property var menu: ({ format: "org.ticktock.menu", version: 2, menu: { id: "home", label: "Home", items: [
        { id: "music", label: "Music", control: { type: "music" } },
        { id: "a", label: "A", action: { type: "a" } }, { id: "b", label: "B", action: { type: "b" } }] } })
    function summon(x, y) {
        return pie.summonJson(JSON.stringify(menu), x, y, PieController.NodeChain, true, false)
    }
    PieController { id: pie; screen: Qt.rect(0, 0, 1280, 800); rememberZoom: false; recordDims: false }
    ControlHost {
        id: host
        pie: pie
        MemoryBinding { id: volume; bindingId: "media-volume"; current: 0.5; step: 0.02; page: 0.1; text: "Elisa" }
    }
    PieView { id: view; anchors.fill: parent; controller: pie; motionScale: 0; look: Component { ThemedLook {} } }
    ControlLayer { id: layer; anchors.fill: parent; host: host; look: view.lookItem; motionScale: 0 }
}
