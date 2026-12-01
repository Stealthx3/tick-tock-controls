// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M3): the A to Z reel (rule 2.15; plates pp. 38
// and 45). Names spin along the rim past a marker band; letters sit on the
// inner ring, dimmed where no name starts with them; the hub names the item at
// the marker and how many there are; Back orbits just outside the rim. System
// palette only; tick-tock-themes owns the look.

pragma ComponentBehavior: Bound

import QtQuick
import org.ticktock.themes

Item {
    id: view

    required property ReelController reel
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested

    ThemePalette { id: themePalette }

    // The animation speed reaches the reel's letter spin and settling.
    Binding {
        target: view.reel
        property: "motionScale"
        value: view.motionScale
        when: view.reel !== null
    }

    function rad(deg) { return (deg - 90) * Math.PI / 180 }
    readonly property real nameRadius: reel.radius - 24

    Rectangle { // the disc
        x: view.reel.center.x - width / 2
        y: view.reel.center.y - height / 2
        width: view.reel.radius * 2
        height: width
        radius: width / 2
        color: themePalette.button
        border.color: themePalette.mid
    }

    // The marker band at its fixed place.
    Rectangle {
        readonly property real a: view.rad(view.reel.markerAngle)
        width: 120 * Math.max(0.5, view.reel.radius / 150)
        height: 26
        radius: 13
        x: view.reel.center.x + view.nameRadius * Math.cos(a) - width / 2
        y: view.reel.center.y + view.nameRadius * Math.sin(a) - height / 2
        rotation: view.reel.markerAngle - 90
        color: themePalette.highlight
        opacity: 0.85
    }

    // The names along the rim.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    Repeater {
        model: view.reel.names
        delegate: Text {
            required property var modelData
            readonly property real a: view.rad(modelData.angle)
            x: (view.reel?.center.x ?? 0) + view.nameRadius * Math.cos(a) - width / 2
            y: (view.reel?.center.y ?? 0) + view.nameRadius * Math.sin(a) - height / 2
            width: 110
            horizontalAlignment: Text.AlignHCenter
            rotation: modelData.angle - 90
            elide: Text.ElideRight
            text: modelData.label
            opacity: modelData.enabled ? 1 : 0.35
            font.bold: modelData.atMarker
            color: modelData.atMarker ? themePalette.highlightedText : themePalette.buttonText
            // A list item for screen readers, the marked one selected (decision 12).
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.label
            Accessible.selectable: true
            Accessible.selected: modelData.atMarker
        }
    }

    // The letters on the inner ring.
    Repeater {
        model: view.reel.letters
        delegate: Text {
            required property var modelData
            x: modelData.x - width / 2
            y: modelData.y - height / 2
            text: modelData.letter
            opacity: modelData.present ? 1 : 0.3
            font.pixelSize: 11
            color: themePalette.buttonText
        }
    }

    // The hub: the name at the marker (rule 1.3) and the count.
    Rectangle {
        x: view.reel.center.x - width / 2
        y: view.reel.center.y - height / 2
        width: view.reel.hubRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        border.width: 2
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.85
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: view.reel.markerLabel
                font.bold: true
                color: themePalette.windowText
                opacity: view.reel.markerEnabled ? 1 : 0.4
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.reel.count
                font.pixelSize: 10
                color: themePalette.placeholderText
            }
        }
    }

    // Back, orbiting just outside the rim (rule 2.15).
    Rectangle {
        // A button for screen readers (decision 12); its name is marked for translation.
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Back")
        Accessible.onPressAction: view.backRequested()
        x: view.reel.backCenter.x - width / 2
        y: view.reel.backCenter.y - height / 2
        width: view.reel.backRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        Text { anchors.centerIn: parent; text: "‹"; font.pixelSize: parent.width * 0.7; color: themePalette.windowText }
    }
}
