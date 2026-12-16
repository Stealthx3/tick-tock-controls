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
// (220 ms authored, guesses).
//
// With the morph, the hub widens into the pad, and the chosen slice becomes
// the preset in use.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property HubPadController pad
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

    readonly property real cx: pad.center.x
    readonly property real cy: pad.center.y
    readonly property real inner: pad.padRadius + 6
    /// How strong the accent is on the preset in use.
    readonly property real presetWash: 0.25

    ThemePalette { id: themePalette }

    /// The pad's words, scaled with zoom (audit CT-22).
    readonly property real wordSize: Math.max(9, (pad?.padRadius ?? 0) * 0.14)
    // The plate's physical colors (plate p. 46), in one place on purpose: the
    // pad shows cool to warm and bright to dark whatever the theme (audit
    // CT-22). Text and edges take the theme's palette.
    component Plate: QtObject {
        readonly property color cool: "#9cc3ff"
        readonly property color warm: "#ffb46b"
        readonly property color bright: "#00000000"
        readonly property color dim: "#bf000000"
        readonly property color axis: "#59ffffff"
        readonly property color word: "#ffffff"
        readonly property color wordHalo: "#99000000"
        readonly property color puck: "#ffffff"
    }
    readonly property Plate plate: Plate {}

    // The disc.
    MorphPart {
        morph: view.morph
        begin: 0.2
        end: 0.7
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
    }

    // The preset slices round the pad.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    // A fixed model, the preset count: a change in what the presets say
    // (current, pressed) updates the slices in place, so a preset's flash is
    // not cut short by the binding's answer rebuilding them (audit CT-14).
    MorphPart {
        morph: view.morph
        begin: 0.4
        end: 0.95
        Repeater {
            model: view.pad.presets.length
            delegate: Item {
                id: slice
                required property int index
                readonly property var modelData: view.pad?.presets[index] ?? ({ from: 0, to: 0, label: "", current: false, pressed: false })
                anchors.fill: parent
                property real flash: 0
                readonly property real mid: (modelData.from + modelData.to) / 2
                readonly property real labelR: (view.inner + (view.pad?.radius ?? 0)) / 2
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        fillColor: (slice.modelData.current && !view.morphing) || slice.modelData.pressed || slice.flash > 0
                                   ? Qt.rgba(themePalette.highlight.r, themePalette.highlight.g, themePalette.highlight.b, view.presetWash + 0.5 * slice.flash) : "transparent"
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
                    font.pixelSize: Math.max(9, (view.pad?.radius ?? 0) * 0.075) // scales with zoom (audit CT-22)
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
    }
    ControlPiece {
        readonly property var preset: view.pad.presets.find(p => p.current) ?? null
        morph: view.morph
        center: view.pad.center
        radius: view.pad.radius
        hubRadius: view.pad.padRadius
        rest: preset ? Qt.vector4d((preset.from + preset.to) / 2, (preset.to - preset.from) / 2, view.inner, view.pad.radius) : Qt.vector4d(0, 0, 0, 0)
        moves: preset ? Qt.vector2d(0, 1) : Qt.vector2d(2, 3)
        fades: preset ? Qt.vector3d(0.5, 1, view.presetWash) : Qt.vector3d(0, 0.5, 0)
    }

    // The pad.
    MorphPart {
        morph: view.morph
        begin: 0
        end: 1
        fadeBegin: 0.2
        fadeEnd: 0.8
        centre: view.pad.center
        grows: view.morphing && view.morph.from ? view.morph.levelAt(view.pad.center, view.pad.radius).hubRadius / view.pad.padRadius : 1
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
                    GradientStop { position: 0.0; color: view.plate.cool }
                    GradientStop { position: 1.0; color: view.plate.warm }
                }
            }
            Rectangle {
                antialiasing: true
                anchors.fill: parent
                anchors.margins: 2
                radius: width / 2
                gradient: Gradient {
                    GradientStop { position: 0.0; color: view.plate.bright }
                    GradientStop { position: 1.0; color: view.plate.dim }
                }
            }
            // The two axes, stopping short of the words at their ends, so no
            // dash runs through them (audit CT-13).
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: view.plate.axis
                    strokeWidth: 1
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [3, 5]
                    startX: leftWord.text !== "" ? leftWord.x + leftWord.width + 4 : 0
                    startY: padRect.height / 2
                    PathLine { x: rightWord.text !== "" ? rightWord.x - 4 : padRect.width; y: padRect.height / 2 }
                    PathMove { x: padRect.width / 2; y: topWord.text !== "" ? topWord.y + topWord.height + 2 : 0 }
                    PathLine { x: padRect.width / 2; y: bottomWord.text !== "" ? bottomWord.y - 2 : padRect.height }
                }
            }

            // The words on the plate's colors: white, with a dark halo so they
            // read on the light top and either end too (audit CT-13).
            Text { id: topWord; anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; anchors.topMargin: 3; text: view.pad.padTop; color: view.plate.word; style: Text.Outline; styleColor: view.plate.wordHalo; font.pixelSize: view.wordSize }
            Text { id: bottomWord; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 3; text: view.pad.padBottom; color: view.plate.word; style: Text.Outline; styleColor: view.plate.wordHalo; font.pixelSize: view.wordSize }
            Text { id: leftWord; anchors.verticalCenter: parent.verticalCenter; anchors.left: parent.left; anchors.leftMargin: 6; text: view.pad.padLeft; color: view.plate.word; style: Text.Outline; styleColor: view.plate.wordHalo; font.pixelSize: view.wordSize }
            Text { id: rightWord; anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; anchors.rightMargin: 6; text: view.pad.padRight; color: view.plate.word; style: Text.Outline; styleColor: view.plate.wordHalo; font.pixelSize: view.wordSize }
            Text { // only when there is no value to show (the plate has no readout)
                anchors.centerIn: parent
                visible: !view.pad.available
                text: "—"
                color: themePalette.windowText
            }
        }
    }

    // The puck.
    MorphPart {
        morph: view.morph
        begin: 0.6
        end: 1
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
            color: view.plate.puck
            border.color: themePalette.base
            border.width: 3
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    ControlOrbit {
        morph: view.morph
        radius: view.pad.radius
        from: view.pad.center
        to: view.pad.backCenter
        radiusOfButton: view.pad.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
