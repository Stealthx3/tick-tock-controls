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
// authored).
//
// With the morph, the chosen slice becomes the arc, and the ticks appear both
// ways round from it.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property DialController dial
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

    readonly property real cx: dial.center.x
    readonly property real cy: dial.center.y
    readonly property real arcRadius: dial.radius - 10

    ThemePalette { id: themePalette }

    // The face.
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
        Rectangle {
            antialiasing: true
            x: view.cx - width / 2
            y: view.cy - height / 2
            width: view.dial.radius * 2
            height: width
            radius: width / 2
            color: themePalette.button
            border.color: themePalette.mid
            border.width: 1
        }
    }

    // A tick mark per stop, when they are far enough apart to draw; those
    // the arc has reached are lit.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    // One curve-rendered path per colour (unlit and lit), so every tick is
    // anti-aliased at its angle (audit CT-01).
    Item {
        id: ticksRound
        width: view.width
        height: view.height
        Repeater {
            model: [false, true]
            delegate: Shape {
                id: ticks
                required property bool modelData
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                visible: (view.dial?.degreesPerStep ?? 0) >= 3
                ShapePath {
                    strokeWidth: 2
                    strokeColor: ticks.modelData ? themePalette.highlight : themePalette.mid
                    fillColor: "transparent"
                    capStyle: ShapePath.FlatCap
                    PathMultiline { paths: view.tickPaths(ticks.modelData) }
                }
            }
        }
    }
    ControlSweep {
        morph: view.morph
        part: ticksRound
        center: view.dial.center
        radius: view.dial.radius
        begins: Qt.vector2d(0.1, 0.55)
        ends: Qt.vector2d(0.45, 0.95)
    }
    /// The stop ticks for PathMultiline: those the arc has reached (lit) or
    /// the others, each 6 px long, 3 px inside the rim.
    function tickPaths(lit) {
        const d = view.dial
        const out = []
        if (!d || d.degreesPerStep < 3)
            return out
        const r0 = d.radius - 9, r1 = d.radius - 3
        for (let i = 0; i < d.stopCount; ++i) {
            const along = i * d.degreesPerStep
            if ((along <= d.arcAngle + 0.01) !== lit)
                continue
            const a = (d.arcStart + along) * Math.PI / 180
            const s = Math.sin(a), c = Math.cos(a)
            out.push([Qt.point(view.cx + r0 * s, view.cy - r0 * c), Qt.point(view.cx + r1 * s, view.cy - r1 * c)])
        }
        return out
    }

    // The labels round the ring.
    MorphPart {
        morph: view.morph
        begin: 0.5
        end: 0.95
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
                antialiasing: true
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
    }

    // The arc, from the first stop to the value.
    Shape {
        id: arc
        visible: !view.morphing // the chosen slice, till then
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

    ControlPiece {
        morph: view.morph
        center: view.dial.center
        radius: view.dial.radius
        hubRadius: view.dial.hubRadius
        rest: Qt.vector4d(view.dial.arcStart + view.dial.arcAngle / 2, Math.max(0.5, view.dial.arcAngle / 2), view.arcRadius - 3, view.arcRadius + 3)
    }

    // The hub: the value with its unit, and what it belongs to.
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
        Rectangle {
            antialiasing: true
            x: view.cx - width / 2
            y: view.cy - height / 2
            width: view.dial.hubRadius * 2
            height: width
            radius: width / 2
            color: themePalette.window
            border.color: themePalette.highlight
            border.width: 2
            MorphPart {
                morph: view.morph
                begin: 0.6
                end: 1
                Column {
                    anchors.centerIn: parent
                    width: parent.width * 0.9
                    ControlGlyph {
                        anchors.horizontalCenter: parent.horizontalCenter
                        size: view.dial.hubRadius * 0.3
                        visible: view.dial.bindingId === "timer"
                        name: "tt-timer"
                        color: themePalette.windowText
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: view.dial.available ? view.dial.valueText : "—" // audit CT-31
                        font.bold: true
                        font.pixelSize: Math.max(11, view.dial.hubRadius * 0.38)
                        color: themePalette.windowText
                        elide: Text.ElideRight
                        opacity: view.dial.available ? 1 : 0.35
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: !view.dial.available ? qsTr("Not available") : view.dial.label !== "" ? view.dial.label : view.dial.title
                        font.pixelSize: Math.max(9, view.dial.hubRadius * 0.2)
                        color: themePalette.placeholderText
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    ControlOrbit {
        morph: view.morph
        radius: view.dial.radius
        from: view.dial.center
        to: view.dial.backCenter
        radiusOfButton: view.dial.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
