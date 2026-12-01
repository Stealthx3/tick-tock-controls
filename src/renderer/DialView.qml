// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M3): the endless dial (rule 2.9; plates pp. 38
// to 40). The whole dial turns, one tick mark per step; the hub shows the
// value and what it belongs to above a short bar with a handle; Mute sits on
// the rim at the bottom; Back orbits just outside the rim. No radial progress
// bar: the dial is endless. System palette only; tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Dial: volume"):
// Back orbits out from the dial's place in 440 ms (220 ms authored, path a
// guess); each tick turns the dial in 120 ms (PLACEHOLDER).

pragma ComponentBehavior: Bound

import QtQuick
import org.ticktock.themes

Item {
    id: view

    required property DialController dial
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested
    /// A screen reader pressed Mute.
    signal muteRequested

    ThemePalette { id: themePalette }

    // The disc and its tick marks, turning with the value.
    Item {
        id: disc
        x: view.dial.center.x - width / 2
        y: view.dial.center.y - height / 2
        width: view.dial.radius * 2
        height: width
        rotation: view.dial.rotation
        Behavior on rotation { NumberAnimation { duration: 120 * view.motionScale; easing.type: Easing.OutCubic } }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: themePalette.button
            border.color: themePalette.mid
            border.width: 1
        }
        Repeater {
            model: 60 // a mark every 6°: one per step (GUESS)
            delegate: Rectangle {
                id: mark
                required property int index
                width: index % 5 === 0 ? 3 : 1.5
                height: index % 5 === 0 ? 14 : 8
                color: themePalette.mid
                x: disc.width / 2 - width / 2
                y: 4
                transform: Rotation { origin.x: mark.width / 2; origin.y: disc.height / 2 - 4; angle: mark.index * 6 }
            }
        }
    }

    // The hub: value, label and the bar.
    Rectangle {
        id: hub
        x: view.dial.center.x - width / 2
        y: view.dial.center.y - height / 2
        width: view.dial.hubRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        border.width: 2
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height * 0.18
            width: parent.width * 0.9
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.dial.valueText
                font.bold: true
                font.pixelSize: Math.max(11, view.dial.hubRadius * 0.38)
                color: themePalette.windowText
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.dial.label
                font.pixelSize: Math.max(9, view.dial.hubRadius * 0.2)
                color: themePalette.placeholderText
                elide: Text.ElideRight
            }
        }
    }
    Rectangle { // the bar
        x: view.dial.barLeft
        y: view.dial.barY - height / 2
        width: view.dial.barRight - view.dial.barLeft
        height: 4
        radius: 2
        color: themePalette.highlight
        opacity: view.dial.available ? 1 : 0.35
        Rectangle { // its handle
            width: 12; height: 12; radius: 6
            x: view.dial.fraction * parent.width - width / 2
            y: parent.height / 2 - height / 2
            color: themePalette.window
            border.color: themePalette.highlight
            border.width: 2
        }
    }

    // Mute, on the rim at the bottom (plate p. 39).
    Rectangle {
        visible: view.dial.hasMute
        Accessible.role: Accessible.Button
        Accessible.name: view.dial.muteLabel.length > 0 ? view.dial.muteLabel : qsTr("Mute")
        Accessible.checkable: true
        Accessible.checked: view.dial.muted
        Accessible.ignored: !visible
        Accessible.onPressAction: view.muteRequested()
        x: view.dial.muteCenter.x - width / 2
        y: view.dial.muteCenter.y - height / 2
        width: view.dial.muteRadius * 2
        height: width
        radius: width / 2
        color: view.dial.muted ? themePalette.highlight : themePalette.window
        border.color: themePalette.mid
        Text {
            anchors.centerIn: parent
            text: view.dial.muted ? "🔇" : "🔈"
            font.pixelSize: parent.width * 0.5
        }
    }

    // Back, orbiting just outside the rim (rule 2.7): it orbits out from the
    // dial's place when the dial opens.
    Rectangle {
        id: back
        // A button for screen readers (decision 12); its name is marked for translation.
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Back")
        Accessible.onPressAction: view.backRequested()
        property real progress: 0
        Component.onCompleted: orbitOut.start()
        NumberAnimation { id: orbitOut; target: back; property: "progress"; from: 0; to: 1; duration: 440 * view.motionScale; easing.type: Easing.OutCubic }
        x: view.dial.center.x + (view.dial.backCenter.x - view.dial.center.x) * progress - width / 2
        y: view.dial.center.y + (view.dial.backCenter.y - view.dial.center.y) * progress - height / 2
        width: view.dial.backRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        Text { anchors.centerIn: parent; text: "‹"; font.pixelSize: parent.width * 0.7; color: themePalette.windowText }
    }
}
