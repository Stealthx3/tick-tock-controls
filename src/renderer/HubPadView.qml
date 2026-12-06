// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): the hub pad (rule 2.16; plate p. 46). The
// hub grown into a round pad with a puck: up raises the first value, right
// the second; the binding's words on the pad's edges ("brighter", "cool",
// "warm"); its presets as slices round the pad; Back orbiting just outside
// the rim. System palette only; tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Hub pad"):
// choosing a preset flashes its slice and glides the puck there, 440 ms
// (220 ms authored, guesses); Back orbits out in 440 ms.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property HubPadController pad
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested
    /// Where Back's orbit starts (a point), or null: the control's center.
    property var backOrigin: null

    readonly property real cx: pad.center.x
    readonly property real cy: pad.center.y
    readonly property real inner: pad.padRadius + 6

    ThemePalette { id: themePalette }

    // The disc.
    Rectangle {
        antialiasing: true
        x: view.cx - width / 2
        y: view.cy - height / 2
        width: view.pad.radius * 2
        height: width
        radius: width / 2
        color: themePalette.button
        border.color: themePalette.mid
    }

    // The preset slices round the pad.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    Repeater {
        model: view.pad.presets
        delegate: Item {
            id: slice
            required property var modelData
            required property int index
            anchors.fill: parent
            property real flash: 0
            readonly property real mid: (modelData.from + modelData.to) / 2
            readonly property real labelR: (view.inner + (view.pad?.radius ?? 0)) / 2
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    fillColor: slice.modelData.current || slice.modelData.pressed || slice.flash > 0
                               ? Qt.rgba(themePalette.highlight.r, themePalette.highlight.g, themePalette.highlight.b, 0.25 + 0.5 * slice.flash) : "transparent"
                    strokeColor: themePalette.mid
                    strokeWidth: 1
                    PathAngleArc {
                        centerX: view.cx; centerY: view.cy
                        radiusX: (view.pad?.radius ?? 0); radiusY: (view.pad?.radius ?? 0)
                        startAngle: slice.modelData.from - 90
                        sweepAngle: slice.modelData.to - slice.modelData.from
                    }
                    PathAngleArc {
                        moveToStart: false
                        centerX: view.cx; centerY: view.cy
                        radiusX: view.inner; radiusY: view.inner
                        startAngle: slice.modelData.to - 90
                        sweepAngle: slice.modelData.from - slice.modelData.to
                    }
                }
            }
            Text {
                x: view.cx + slice.labelR * Math.sin(slice.mid * Math.PI / 180) - width / 2
                y: view.cy - slice.labelR * Math.cos(slice.mid * Math.PI / 180) - height / 2
                text: slice.modelData.label
                color: slice.modelData.current ? themePalette.highlight : themePalette.buttonText
                font.bold: slice.modelData.current
            }
            SequentialAnimation {
                id: flashAnim
                NumberAnimation { target: slice; property: "flash"; to: 1; duration: 120 * view.motionScale }
                NumberAnimation { target: slice; property: "flash"; to: 0; duration: 320 * view.motionScale }
            }
            Connections {
                target: view.pad
                function onPresetApplied(i) {
                    if (i === slice.index && view.motionScale > 0) {
                        flashAnim.restart()
                    }
                }
            }
        }
    }

    // The pad.
    Rectangle {
        antialiasing: true
        id: padRect
        x: view.cx - view.pad.padRadius
        y: view.cy - view.pad.padRadius
        width: view.pad.padRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        border.width: 2
        opacity: view.pad.available ? 1 : 0.35

        // Physical colors, from the plate: cool to warm, bright to dark.
        Rectangle {
            antialiasing: true
            anchors.fill: parent
            anchors.margins: 2
            radius: width / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#9cc3ff" }
                GradientStop { position: 1.0; color: "#ffb46b" }
            }
        }
        Rectangle {
            antialiasing: true
            anchors.fill: parent
            anchors.margins: 2
            radius: width / 2
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#00000000" }
                GradientStop { position: 1.0; color: "#bf000000" }
            }
        }
        Shape { // the two axes
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "#59ffffff"
                strokeWidth: 1
                strokeStyle: ShapePath.DashLine
                dashPattern: [3, 5]
                startX: 0; startY: padRect.height / 2
                PathLine { x: padRect.width; y: padRect.height / 2 }
                PathMove { x: padRect.width / 2; y: 0 }
                PathLine { x: padRect.width / 2; y: padRect.height }
            }
        }

        Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; anchors.topMargin: 3; text: view.pad.padTop; color: "#ffffff"; font.pixelSize: 11 }
        Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 3; text: view.pad.padBottom; color: "#ffffff"; font.pixelSize: 11 }
        Text { anchors.verticalCenter: parent.verticalCenter; anchors.left: parent.left; anchors.leftMargin: 6; text: view.pad.padLeft; color: "#ffffff"; font.pixelSize: 11 }
        Text { anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; anchors.rightMargin: 6; text: view.pad.padRight; color: "#ffffff"; font.pixelSize: 11 }
        Text { // only when there is no value to show (the plate has no readout)
            anchors.centerIn: parent
            visible: !view.pad.available
            text: "—"
            color: themePalette.windowText
        }
    }

    // The puck.
    Rectangle {
        antialiasing: true
        id: puck
        property point at: view.pad.puck
        Behavior on at {
            enabled: view.motionScale > 0 && !view.pad.dragging
            PropertyAnimation { duration: 440 * view.motionScale; easing.type: Easing.OutCubic }
        }
        visible: view.pad.available
        x: at.x - width / 2
        y: at.y - height / 2
        width: view.pad.dragging ? 22 : 18
        height: width
        radius: width / 2
        color: "#ffffff" // from the plate
        border.color: themePalette.base
        border.width: 3
    }

    // Back, orbiting just outside the rim (rule 2.7).
    ControlBack {
        from: view.pad.center
        origin: view.backOrigin
        to: view.pad.backCenter
        radiusOfButton: view.pad.backRadius
        motionScale: view.motionScale
        onPressed: view.backRequested()
    }
}
