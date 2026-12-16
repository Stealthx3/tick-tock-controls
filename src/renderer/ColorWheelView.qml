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
// 50 ms (25 ms authored, guesses).
//
// With the morph, the hues unroll both ways from the chosen slice, which fades
// as they do, and the ring's mark runs from it to the hue.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property ColorWheelController wheel
    property real motionScale: 1
    /// How it comes out of the pie and goes back (ControlStage); null: it is
    /// simply there.
    property var morph: null
    readonly property bool morphing: morph !== null && morph.moving
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested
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

    Item {
        id: hues
        width: view.width
        height: view.height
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
    }
    ControlSweep {
        morph: view.morph
        part: hues
        center: view.wheel.center
        radius: view.r * 1.07
        opens: Qt.vector2d(0.05, 0.8)
        ends: Qt.vector2d(0.1, 0.1) // none of them by the slice it goes back into
        begins: Qt.vector2d(0, 0)
        hole: view.wheel.hubRadius
    }
    ControlPiece {
        morph: view.morph
        center: view.wheel.center
        radius: view.r
        hubRadius: view.wheel.hubRadius
        moves: Qt.vector2d(2, 3) // it stays where it is
        fades: Qt.vector3d(0, 0.35, 0)
    }

    // The ring's mark, on the chosen hue (plate: a white ring).
    MorphSwing {
        id: hueMark
        morph: view.morph
        begin: 0
        end: 1
        fadeBegin: 0.2
        fadeEnd: 0.5
        shape: "inout"
        centre: view.wheel.center
        place: at
        swing: view.morph ? -view.morph.awayFrom(view.wheel.hue) : 0
        visible: view.wheel.available
        property point at: view.wheel.hueMark
        Behavior on at { enabled: view.motionScale > 0; PropertyAnimation { duration: 50 * view.motionScale } }
        Rectangle {
            antialiasing: true
            x: -width / 2
            y: -height / 2
            width: view.wheel.dragging ? 26 : 20
            height: width
            radius: width / 2
            color: "transparent"
            border.color: view.plate.hueMark
            border.width: 3
            Rectangle { antialiasing: true; anchors.fill: parent; anchors.margins: -1; radius: width / 2; color: "transparent"; border.color: themePalette.shadow; border.width: 1 }
        }
    }

    // The disc's mark, on the chosen softness (plate: a thin dark ring).
    MorphPart {
        morph: view.morph
        begin: 0.5
        end: 0.8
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
    }

    // The hub: the chosen color and its code.
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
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
            MorphPart {
                morph: view.morph
                begin: 0.6
                end: 1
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
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    ControlOrbit {
        morph: view.morph
        radius: view.wheel.radius
        from: view.wheel.center
        to: view.wheel.backCenter
        radiusOfButton: view.wheel.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
