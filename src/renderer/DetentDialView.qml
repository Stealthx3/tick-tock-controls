// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): the detent dial (rule 2.11; plates p. 40
// and p. 42). The stops spread over five sixths of the ring, a tick mark
// each, with the gap at the bottom marking both ends; labels as the model
// gives them, the current one marked; an arc fills from the first stop to
// the value; the hub shows the value with its unit and what it belongs to;
// Back orbits just outside the rim. System palette only; tick-tock-themes
// owns the look.
//
// Timings at the default half-speed look (motion studies, "Detent dial"):
// the arc snaps to each detent with a slight overshoot, 240 ms (120 ms
// authored); Back orbits out in 440 ms, as on the dial.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property DialController dial
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested

    readonly property real cx: dial.center.x
    readonly property real cy: dial.center.y
    readonly property real arcRadius: dial.radius - 10

    ThemePalette { id: themePalette }

    // The face.
    Rectangle {
        x: view.cx - width / 2
        y: view.cy - height / 2
        width: view.dial.radius * 2
        height: width
        radius: width / 2
        color: themePalette.button
        border.color: themePalette.mid
        border.width: 1
    }

    // A tick mark per stop, when they are far enough apart to draw; those
    // the arc has reached are lit.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    Repeater {
        model: view.dial.degreesPerStep >= 3 ? view.dial.stopCount : 0
        delegate: Rectangle {
            id: tick
            required property int index
            readonly property real along: index * (view.dial?.degreesPerStep ?? 0)
            width: 1.5
            height: 6
            color: along <= (view.dial?.arcAngle ?? 0) + 0.01 ? themePalette.highlight : themePalette.mid
            x: view.cx - width / 2
            y: view.cy - (view.dial?.radius ?? 0) + 3
            transform: Rotation { origin.x: 0.75; origin.y: (view.dial?.radius ?? 0) - 3; angle: (view.dial?.arcStart ?? 0) + tick.along }
        }
    }

    // The labels round the ring.
    Repeater {
        model: view.dial.labels
        delegate: Rectangle {
            id: stop
            required property var modelData
            readonly property real r: (view.dial?.radius ?? 0) - 28
            // The current stop's label sits on a highlight disc (plate p. 42).
            width: Math.max(label.implicitWidth, label.implicitHeight) + (modelData.current ? 10 : 0)
            height: modelData.current ? width : label.implicitHeight
            radius: width / 2
            color: modelData.current ? themePalette.highlight : "transparent"
            x: view.cx + r * Math.sin(modelData.angle * Math.PI / 180) - width / 2
            y: view.cy - r * Math.cos(modelData.angle * Math.PI / 180) - height / 2
            Text {
                id: label
                anchors.centerIn: parent
                text: stop.modelData.text
                font.bold: stop.modelData.current
                color: stop.modelData.current ? themePalette.highlightedText : themePalette.buttonText
                font.pixelSize: Math.max(10, (view.dial?.hubRadius ?? 0) * 0.26)
            }
        }
    }

    // The arc, from the first stop to the value.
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
            strokeColor: themePalette.highlight
            strokeWidth: 6
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.arcRadius; radiusY: view.arcRadius
                startAngle: view.dial.arcStart - 90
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
        color: themePalette.window
        border.color: themePalette.highlight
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
                color: themePalette.windowText
                elide: Text.ElideRight
                opacity: view.dial.available ? 1 : 0.35
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.dial.label !== "" ? view.dial.label : view.dial.title
                font.pixelSize: Math.max(9, view.dial.hubRadius * 0.2)
                color: themePalette.placeholderText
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
        x: view.cx + (view.dial.backCenter.x - view.cx) * progress - width / 2
        y: view.cy + (view.dial.backCenter.y - view.cy) * progress - height / 2
        width: view.dial.backRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        Text { anchors.centerIn: parent; text: "‹"; font.pixelSize: parent.width * 0.7; color: themePalette.windowText }
    }
}
