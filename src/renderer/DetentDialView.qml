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
    /// Where Back's orbit starts (a point), or null: the control's center.
    property var backOrigin: null
    /// Back under the pointer, and held pressed on it (ControlHost).
    property bool backAimed: false
    property bool backPressed: false

    readonly property real cx: dial.center.x
    readonly property real cy: dial.center.y
    readonly property real arcRadius: dial.radius - 10

    ThemePalette { id: themePalette }

    // The face.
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

    // A tick mark per stop, when they are far enough apart to draw; those
    // the arc has reached are lit.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    // One curve-rendered path per colour (unlit and lit), so every tick is
    // anti-aliased at its angle (audit CT-01).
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
        antialiasing: true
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

    // Back, orbiting just outside the rim (rule 2.7).
    ControlBack {
        from: view.dial.center
        origin: view.backOrigin
        to: view.dial.backCenter
        radiusOfButton: view.dial.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
