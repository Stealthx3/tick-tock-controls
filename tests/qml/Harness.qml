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
    property alias nightLight: nightLight
    property alias controlLayer: controlLayer

    function summon(json) {
        return pie.summonJson(json, 640, 400, PieController.NodeChain, false, false)
    }
    function summonAt(json, x, y) {
        return pie.summonJson(json, x, y, PieController.NodeChain, false, false)
    }
    // Submenus as child rings round the pie, in place of the node chain.
    function summonRingsAt(json, x, y) {
        return pie.summonJson(json, x, y, PieController.ChildRing, false, false)
    }
    // A hollow ring around content, as a small widget's (rules 2.32, 2.39).
    function summonRing(json, x, y, width, height) {
        return pie.summonRingJson(json, x, y, width, height, false, PieController.NodeChain, false)
    }

    PieController { id: pie; screen: Qt.rect(0, 0, 1280, 800) }
    ControlHost {
        id: host
        pie: pie
        MemoryBinding { id: volume; bindingId: "output-volume"; toggleBindingId: "output-mute"; current: 0.5; step: 0.02; page: 0.1; hasToggle: true; text: "Speakers" }
        MemoryBinding { id: wifi; bindingId: "wifi"; hasToggle: true; on: true }
        MemoryBinding { id: accent; bindingId: "accent"; kind: "color"; currentColor: Qt.hsva(200 / 360, 0.5, 0.8, 1); text: "Accent" }
        MemoryBinding {
            id: nightLight; bindingId: "night-light"; kind: "pair"; text: "Night light"
            current: 0.5; current2: 0.5; step: 0.05; page: 0.2; step2: 0.05
            padTop: "brighter"; padLeft: "cool"; padRight: "warm"
            presets: [{ label: "Day", value: 1, value2: 0 }, { label: "Reading", value: 0.8, value2: 0.4 },
                      { label: "Evening", value: 0.6, value2: 0.7 }, { label: "Night", value: 0.3, value2: 1 }]
        }
        MemoryBinding { id: timer; bindingId: "timer"; maximum: 60; step: 1; page: 5; unit: "min"; current: 25; text: "Tea" }
    }
    PieView { anchors.fill: parent; controller: pie; motionScale: 0 }
    ControlLayer { id: controlLayer; anchors.fill: parent; host: host; motionScale: 0 }
}
