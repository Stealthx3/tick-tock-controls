// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): the color wheel (rule 2.13; plate p. 42).
// Hue around the ring (red at 12 o'clock, clockwise), softer tints toward the
// hub, a knob on the chosen color, and the hub filled with it and its code.
// Back orbits just outside the rim. tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Color wheel"):
// the knob follows the pen with a 50 ms lag and the hub follows the knob,
// 50 ms (25 ms authored, guesses); Back orbits out in 440 ms.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property ColorWheelController wheel
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested

    readonly property real cx: wheel.center.x
    readonly property real cy: wheel.center.y
    readonly property real r: wheel.radius

    ThemePalette { id: themePalette }

    // The ring: hue by direction. ConicalGradient runs counter-clockwise from
    // its start angle (3 o'clock is 0), so 90 starts at 12 and a stop for hue
    // h sits at 1 - h / 360.
    Shape {
        anchors.fill: parent
        opacity: view.wheel.available ? 1 : 0.35
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: themePalette.mid
            strokeWidth: 1
            fillGradient: ConicalGradient {
                centerX: view.cx; centerY: view.cy
                angle: 90
                GradientStop { position: 0.0; color: Qt.hsva(0, 1, view.wheel.brightness, 1) }
                GradientStop { position: 1 / 6; color: Qt.hsva(5 / 6, 1, view.wheel.brightness, 1) }
                GradientStop { position: 2 / 6; color: Qt.hsva(4 / 6, 1, view.wheel.brightness, 1) }
                GradientStop { position: 3 / 6; color: Qt.hsva(3 / 6, 1, view.wheel.brightness, 1) }
                GradientStop { position: 4 / 6; color: Qt.hsva(2 / 6, 1, view.wheel.brightness, 1) }
                GradientStop { position: 5 / 6; color: Qt.hsva(1 / 6, 1, view.wheel.brightness, 1) }
                GradientStop { position: 1.0; color: Qt.hsva(0, 1, view.wheel.brightness, 1) }
            }
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.r; radiusY: view.r
                startAngle: 0; sweepAngle: 360
            }
        }
        // Softer tints toward the hub: the grey of the same brightness, fading out
        // from the hub's rim to the ring's.
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: view.cx; centerY: view.cy
                centerRadius: view.r
                focalX: view.cx; focalY: view.cy
                focalRadius: view.wheel.hubRadius
                GradientStop { position: 0.0; color: Qt.hsva(0, 0, view.wheel.brightness, 1) }
                GradientStop { position: 1.0; color: Qt.hsva(0, 0, view.wheel.brightness, 0) }
            }
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.r; radiusY: view.r
                startAngle: 0; sweepAngle: 360
            }
        }
    }

    // The knob on the chosen color.
    Rectangle {
        id: knob
        property point at: view.wheel.knob
        Behavior on at { enabled: view.motionScale > 0; PropertyAnimation { duration: 50 * view.motionScale } }
        x: at.x - width / 2
        y: at.y - height / 2
        width: view.wheel.dragging ? 26 : 20
        height: width
        radius: width / 2
        color: view.wheel.color
        border.color: themePalette.window
        border.width: 3
        visible: view.wheel.available
        Rectangle { anchors.fill: parent; anchors.margins: -1; radius: width / 2; color: "transparent"; border.color: themePalette.shadow; border.width: 1 }
    }

    // The hub: the chosen color and its code.
    Rectangle {
        x: view.cx - width / 2
        y: view.cy - height / 2
        width: view.wheel.hubRadius * 2
        height: width
        radius: width / 2
        color: view.wheel.available ? view.wheel.color : themePalette.window
        Behavior on color { enabled: view.motionScale > 0; ColorAnimation { duration: 50 * view.motionScale } }
        border.color: themePalette.mid
        border.width: 2
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.9
            readonly property color ink: view.wheel.brightness > 0.6 && (view.wheel.saturation < 0.5 || (view.wheel.hue > 40 && view.wheel.hue < 200)) ? "black" : "white"
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.wheel.available ? view.wheel.code : "—"
                font.bold: true
                font.pixelSize: Math.max(10, view.wheel.hubRadius * 0.3)
                color: view.wheel.available ? parent.ink : themePalette.windowText
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.wheel.label !== "" ? view.wheel.label : view.wheel.title
                font.pixelSize: Math.max(9, view.wheel.hubRadius * 0.2)
                color: view.wheel.available ? parent.ink : themePalette.placeholderText
                elide: Text.ElideRight
            }
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    Rectangle {
        id: back
        // A button for screen readers (decision 12); its name is marked for translation.
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Back")
        Accessible.onPressAction: view.backRequested()
        property real progress: 0
        Component.onCompleted: orbitOut.start()
        NumberAnimation { id: orbitOut; target: back; property: "progress"; from: 0; to: 1; duration: 440 * view.motionScale; easing.type: Easing.OutCubic }
        x: view.cx + (view.wheel.backCenter.x - view.cx) * progress - width / 2
        y: view.cy + (view.wheel.backCenter.y - view.cy) * progress - height / 2
        width: view.wheel.backRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        Text { anchors.centerIn: parent; text: "‹"; font.pixelSize: parent.width * 0.7; color: themePalette.windowText }
    }
}
