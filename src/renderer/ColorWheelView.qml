// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): the color wheel (rule 2.13; plate p. 42).
// A hue ring (red at 12 o'clock, clockwise) around a softness disc of the
// chosen hue, whiter toward the hub; a mark on each, and the hub filled with
// the chosen color and its code.
// Back orbits just outside the rim. tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Color wheel"):
// the marks follow the pen with a 50 ms lag and the hub follows them,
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
    /// Where Back's orbit starts (a point), or null: the control's center.
    property var backOrigin: null
    /// Back under the pointer, and held pressed on it (ControlHost).
    property bool backAimed: false
    property bool backPressed: false

    readonly property real cx: wheel.center.x
    readonly property real cy: wheel.center.y
    readonly property real r: wheel.radius

    ThemePalette { id: themePalette }

    // The plate's marks (plate p. 45): a white ring on the hue, a thin dark
    // ring on the softness, whatever the theme, as the ring and disc are the
    // colors themselves (audit CT-22).
    component Plate: QtObject {
        readonly property color hueMark: "#ffffff"
        readonly property color softMark: "#000000"
    }
    readonly property Plate plate: Plate {}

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
    }

    // The softness disc: the chosen hue at its edge, none at the hub.
    Shape {
        anchors.fill: parent
        opacity: view.wheel.available ? 1 : 0.35
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: view.cx; centerY: view.cy
                centerRadius: view.wheel.discRadius
                focalX: view.cx; focalY: view.cy
                focalRadius: view.wheel.hubRadius
                GradientStop { position: 0.0; color: Qt.hsva(0, 0, view.wheel.brightness, 1) }
                GradientStop { position: 1.0; color: Qt.hsva(view.wheel.hue / 360, 1, view.wheel.brightness, 1) }
            }
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.wheel.discRadius; radiusY: view.wheel.discRadius
                startAngle: 0; sweepAngle: 360
            }
        }
    }

    // The dark outer rim around the hues (plate "Pick a color").
    Rectangle {
        antialiasing: true
        x: view.cx - width / 2
        y: view.cy - height / 2
        width: view.r * 2 + 2 * border.width
        height: width
        radius: width / 2
        color: "transparent"
        border.color: themePalette.base
        border.width: Math.max(4, view.r * 0.06)
    }

    // The ring's mark, on the chosen hue (plate: a white ring).
    Rectangle {
        antialiasing: true
        property point at: view.wheel.hueMark
        Behavior on at { enabled: view.motionScale > 0; PropertyAnimation { duration: 50 * view.motionScale } }
        x: at.x - width / 2
        y: at.y - height / 2
        width: view.wheel.dragging ? 26 : 20
        height: width
        radius: width / 2
        color: "transparent"
        border.color: view.plate.hueMark
        border.width: 3
        visible: view.wheel.available
        Rectangle { antialiasing: true; anchors.fill: parent; anchors.margins: -1; radius: width / 2; color: "transparent"; border.color: themePalette.shadow; border.width: 1 }
    }

    // The disc's mark, on the chosen softness (plate: a thin dark ring).
    Rectangle {
        antialiasing: true
        property point at: view.wheel.softMark
        Behavior on at { enabled: view.motionScale > 0; PropertyAnimation { duration: 50 * view.motionScale } }
        x: at.x - width / 2
        y: at.y - height / 2
        width: view.wheel.softening ? 18 : 12
        height: width
        radius: width / 2
        color: "transparent"
        border.color: view.plate.softMark
        border.width: 2
        visible: view.wheel.available
    }

    // The hub: the chosen color and its code.
    Rectangle {
        antialiasing: true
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
    ControlBack {
        from: view.wheel.center
        origin: view.backOrigin
        to: view.wheel.backCenter
        radiusOfButton: view.wheel.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
