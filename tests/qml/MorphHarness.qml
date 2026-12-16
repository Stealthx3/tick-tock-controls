// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A pie with a slice for each kind of control, in the theme's look and at its
// own speed, as a host puts them together. For morph_test.cpp, which adds the
// player.

import QtQuick
import org.ticktock.pieengine
import org.ticktock.themes
import org.ticktock.controls

Window {
    id: root
    width: 900; height: 800; visible: true
    color: "#16262b"
    property real speed: 1
    property alias pie: pie
    property alias host: host
    property alias layer: layer
    property alias look: view.lookItem
    property alias volume: volume

    function summon(x, y) {
        const leaf = id => ({ id: id, label: id, icon: "tt-apps", action: { type: "none" } });
        const names = ["Ardour", "Blender", "Calendar", "Dolphin", "Elisa", "Firefox", "GIMP", "Haruna", "Inkscape", "Kate", "Konsole", "Krita", "Okular", "Spectacle"];
        const menu = { format: "org.ticktock.menu", version: 2, menu: { id: "p", label: "Pie", items: [
            { id: "dial", label: "Volume", icon: "tt-volume", control: { type: "dial", binding: "volume" } },
            { id: "detent-dial", label: "Timer", icon: "tt-timer", control: { type: "detent-dial", binding: "timer" } },
            { id: "color-wheel", label: "Accent", icon: "tt-sun", control: { type: "color-wheel", binding: "accent" } },
            { id: "hub-pad", label: "Night light", icon: "tt-sun", control: { type: "hub-pad", binding: "night-light" } },
            { id: "reel", label: "All apps", icon: "tt-apps", items: names.map(leaf) },
            { id: "music", label: "Music", icon: "tt-music", control: { type: "music" } },
            leaf("plain")] } };
        return pie.summonJson(JSON.stringify(menu), x, y, PieController.NodeChain, false, false);
    }
    PieController { id: pie; screen: Qt.rect(0, 0, root.width, root.height); rememberZoom: false; recordDims: false }
    ControlHost {
        id: host
        pie: pie
        MemoryBinding { id: volume; bindingId: "volume"; toggleBindingId: "mute"; current: 0.64; step: 0.02; page: 0.1; hasToggle: true; text: "Speakers" }
        MemoryBinding { bindingId: "media-volume"; current: 0.5; step: 0.02; page: 0.1; text: "Elisa" }
        MemoryBinding { bindingId: "timer"; maximum: 60; step: 1; page: 5; unit: "min"; current: 25; text: "Tea" }
        MemoryBinding { bindingId: "accent"; kind: "color"; currentColor: Qt.hsva(37 / 360, 0.75, 1, 1); text: "Accent" }
        MemoryBinding {
            bindingId: "night-light"; kind: "pair"; text: "Night light"
            current: 0.6; current2: 0.7; step: 0.05; page: 0.2; step2: 0.05
            padTop: "brighter"; padLeft: "cool"; padRight: "warm"
            presets: [{ label: "Day", value: 1, value2: 0 }, { label: "Reading", value: 0.8, value2: 0.4 },
                      { label: "Evening", value: 0.6, value2: 0.7 }, { label: "Night", value: 0.3, value2: 1 }]
        }
    }
    PieView { id: view; anchors.fill: parent; controller: pie; motionScale: root.speed; soundMuted: true; look: Component { ThemedLook {} } }
    ControlLayer { id: layer; anchors.fill: parent; host: host; look: view.lookItem; motionScale: root.speed; soundMuted: true }
}
