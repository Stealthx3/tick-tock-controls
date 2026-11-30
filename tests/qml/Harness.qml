// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The pie, the controls and two memory bindings, as a host would put them
// together (src/renderer/controlhost.h). For controlhost_test.cpp.

import QtQuick
import org.ticktock.pieengine
import org.ticktock.controls

Item {
    width: 1280
    height: 800
    property alias pie: pie
    property alias host: host
    property alias volume: volume
    property alias wifi: wifi
    property alias timer: timer
    property alias accent: accent
    property alias controlLayer: controlLayer

    function summon(json) {
        return pie.summonJson(json, 640, 400, PieController.NodeChain, false, false)
    }

    PieController { id: pie; screen: Qt.rect(0, 0, 1280, 800) }
    ControlHost {
        id: host
        pie: pie
        MemoryBinding { id: volume; bindingId: "output-volume"; toggleBindingId: "output-mute"; current: 0.5; step: 0.02; page: 0.1; hasToggle: true; text: "Speakers" }
        MemoryBinding { id: wifi; bindingId: "wifi"; hasToggle: true; on: true }
        MemoryBinding { id: accent; bindingId: "accent"; kind: "color"; currentColor: Qt.hsva(200 / 360, 0.5, 0.8, 1); text: "Accent" }
        MemoryBinding { id: timer; bindingId: "timer"; maximum: 60; step: 1; page: 5; unit: "min"; current: 25; text: "Tea" }
    }
    PieView { anchors.fill: parent; controller: pie; motionScale: 0 }
    ControlLayer { id: controlLayer; anchors.fill: parent; host: host; motionScale: 0 }
}
