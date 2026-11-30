// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): the detent dial (rule 2.11; plate p. 40).
// A scale round the ring, a tick mark per detent and a label every few; an
// arc fills from 12 o'clock to the value like a kitchen timer; the hub shows
// the value with its unit and what it belongs to; Back orbits just outside
// the rim. System palette only; tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Detent dial"):
// the arc snaps to each detent with a slight overshoot, 240 ms (120 ms
// authored); Back orbits out in 440 ms, as on the dial.

import QtQuick
import QtQuick.Shapes

Item {
    id: view

    required property DialController dial
    property real motionScale: 1

    readonly property real cx: dial.center.x
    readonly property real cy: dial.center.y
    readonly property real arcRadius: dial.radius - 10

    SystemPalette { id: palette; colorGroup: SystemPalette.Active }

    // The face.
    Rectangle {
        x: view.cx - width / 2
        y: view.cy - height / 2
        width: view.dial.radius * 2
        height: width
        radius: width / 2
        color: palette.button
        border.color: palette.mid
        border.width: 1
    }

    // A tick mark per detent, when they are far enough apart to draw.
    Repeater {
        model: view.dial.degreesPerStep >= 3 ? Math.round(360 / view.dial.degreesPerStep) : 0
        delegate: Rectangle {
            required property int index
            width: 1.5
            height: 6
            color: palette.mid
            x: view.cx - width / 2
            y: view.cy - view.dial.radius + 3
            transform: Rotation { origin.x: 0.75; origin.y: view.dial.radius - 3; angle: index * view.dial.degreesPerStep }
        }
    }

    // The labels round the ring.
    Repeater {
        model: view.dial.labels
        delegate: Text {
            required property var modelData
            readonly property real r: view.dial.radius - 28
            x: view.cx + r * Math.sin(modelData.angle * Math.PI / 180) - width / 2
            y: view.cy - r * Math.cos(modelData.angle * Math.PI / 180) - height / 2
            text: modelData.text
            color: palette.buttonText
            font.pixelSize: Math.max(10, view.dial.hubRadius * 0.26)
        }
    }

    // The arc, from 12 o'clock to the value.
    Shape {
        id: arc
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        property real sweep: view.dial.arcAngle
        Behavior on sweep {
            enabled: view.motionScale > 0
            NumberAnimation { duration: 240 * view.motionScale; easing.type: Easing.OutBack }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: palette.highlight
            strokeWidth: 6
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.arcRadius; radiusY: view.arcRadius
                startAngle: -90
                sweepAngle: Math.max(0.01, arc.sweep)
            }
        }
    }

    // The hub: the value with its unit, and what it belongs to.
    Rectangle {
        x: view.cx - width / 2
        y: view.cy - height / 2
        width: view.dial.hubRadius * 2
        height: width
        radius: width / 2
        color: palette.window
        border.color: palette.highlight
        border.width: 2
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.9
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.dial.valueText
                font.bold: true
                font.pixelSize: Math.max(11, view.dial.hubRadius * 0.38)
                color: palette.windowText
                elide: Text.ElideRight
                opacity: view.dial.available ? 1 : 0.35
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.dial.label !== "" ? view.dial.label : view.dial.title
                font.pixelSize: Math.max(9, view.dial.hubRadius * 0.2)
                color: palette.placeholderText
                elide: Text.ElideRight
            }
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    Rectangle {
        id: back
        property real progress: 0
        Component.onCompleted: orbitOut.start()
        NumberAnimation { id: orbitOut; target: back; property: "progress"; from: 0; to: 1; duration: 440 * view.motionScale; easing.type: Easing.OutCubic }
        x: view.cx + (view.dial.backCenter.x - view.cx) * progress - width / 2
        y: view.cy + (view.dial.backCenter.y - view.cy) * progress - height / 2
        width: view.dial.backRadius * 2
        height: width
        radius: width / 2
        color: palette.window
        border.color: palette.highlight
        Text { anchors.centerIn: parent; text: "‹"; font.pixelSize: parent.width * 0.7; color: palette.windowText }
    }
}
