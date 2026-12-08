// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): pull past the rim (rule 2.14). The slice
// stretches outward from the rim with the pointer; a notch mark shows how far
// it must go. System palette only; tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Pull past the
// rim", guesses): let go early, it springs back in 360 ms (180 authored);
// past the notch it snaps a little beyond and settles back while the notch
// flashes, 280 ms (140 authored); it trembles with each pulse (PLACEHOLDER:
// 1.5 px at full strength).

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property PullController pull
    property real motionScale: 1

    // The pull may go (the pie closing) a moment before this view does, so
    // everything below reads it null-safe (notifications NT-41).
    readonly property bool held: pull?.held ?? false
    readonly property real cx: pull?.center.x ?? 0
    readonly property real cy: pull?.center.y ?? 0
    readonly property real grab: pull?.grab ?? 0
    readonly property real notchAt: pull?.notch ?? 0
    readonly property real angle: pull?.angle ?? 0
    readonly property real from: pull?.from ?? 0
    readonly property real to: pull?.to ?? 0
    readonly property real innerRadius: pull?.innerRadius ?? 0
    /// The stretch drawn: the pointer's, the notch while locked, 0 once let go.
    property real shown: !held ? 0 : ((pull?.locked ?? false) ? notchAt : (pull?.stretch ?? 0))
    Behavior on shown {
        enabled: view.motionScale > 0 && (!view.held || (view.pull?.locked ?? false))
        NumberAnimation {
            duration: (view.held ? 280 : 360) * view.motionScale
            easing.type: view.held ? Easing.OutBack : Easing.OutCubic
        }
    }
    property real tremble: 0
    readonly property real outer: grab + shown + tremble
    /// The base covers the whole slice, out to the rim at least.
    readonly property real baseOuter: Math.max(outer, pull?.rim ?? 0)

    function px(angle, r) { return cx + r * Math.sin(angle * Math.PI / 180) }
    function py(angle, r) { return cy - r * Math.cos(angle * Math.PI / 180) }

    ThemePalette { id: themePalette }
    // The theme's danger role. A theme without its own has come out black
    // (audit CT-30, Petal), and a pull drawn black is lost on a dark screen:
    // then the plate's red (PLACEHOLDER until every theme has the token).
    readonly property color plateDanger: "#ff5a5a"
    readonly property color themeDanger: themePalette.danger
    readonly property color danger: themeDanger.a === 0 || themeDanger.r + themeDanger.g + themeDanger.b < 0.05 ? plateDanger : themeDanger
    // The slice's label, drawn here over the fill (audit CT-12): the pie draws
    // it in the danger color, which the fill hides. White with a dark halo, as
    // the hub pad's words (PLACEHOLDER: tick-tock-themes owns the look).
    readonly property color labelColor: "#ffffff"
    readonly property color labelHalo: "#99000000"

    // The stretched slice: an opaque base over the pie's own slice, then the
    // danger fill, deepening toward the notch.
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: themePalette.button
            strokeColor: "transparent"
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.baseOuter; radiusY: view.baseOuter
                startAngle: view.from - 90
                sweepAngle: view.to - view.from
            }
            PathAngleArc {
                moveToStart: false
                centerX: view.cx; centerY: view.cy
                radiusX: view.innerRadius; radiusY: view.innerRadius
                startAngle: view.to - 90
                sweepAngle: view.from - view.to
            }
        }
        ShapePath {
            fillColor: Qt.rgba(view.danger.r, view.danger.g, view.danger.b, 0.35 + 0.5 * (view.pull?.progress ?? 0))
            strokeColor: view.danger
            strokeWidth: 2
            strokeStyle: ShapePath.DashLine
            dashPattern: [3, 2.5]
            PathAngleArc {
                centerX: view.cx; centerY: view.cy
                radiusX: view.outer; radiusY: view.outer
                startAngle: view.from - 90
                sweepAngle: view.to - view.from
            }
            PathAngleArc {
                moveToStart: false
                centerX: view.cx; centerY: view.cy
                radiusX: view.innerRadius; radiusY: view.innerRadius
                startAngle: view.to - 90
                sweepAngle: view.from - view.to
            }
        }
    }

    // The slice's label, where the pie draws it: half way between the hub
    // and the rim.
    Text {
        objectName: "pullLabel"
        readonly property real at: (view.innerRadius + (view.pull?.rim ?? 0)) / 2
        x: view.px(view.angle, at) - width / 2
        y: view.py(view.angle, at) - height / 2
        text: view.pull?.label ?? ""
        color: view.labelColor
        style: Text.Outline
        styleColor: view.labelHalo
        font.bold: true
    }

    // The pointer line, along the slice to as far as it is pulled (plate "Delete
    // by pulling past the rim").
    Shape {
        anchors.fill: parent
        visible: view.held
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "transparent"
            strokeColor: themePalette.highlight
            strokeWidth: 2
            strokeStyle: ShapePath.DashLine
            dashPattern: [2, 2]
            startX: view.px(view.angle, view.innerRadius)
            startY: view.py(view.angle, view.innerRadius)
            PathLine { x: view.px(view.angle, view.outer); y: view.py(view.angle, view.outer) }
        }
    }

    // The notch.
    Shape {
        id: notch
        anchors.fill: parent
        visible: view.held
        preferredRendererType: Shape.CurveRenderer
        property real flash: 0
        ShapePath {
            fillColor: "transparent"
            strokeColor: view.danger
            strokeWidth: 3 + 4 * notch.flash
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                readonly property real r: view.grab + view.notchAt
                centerX: view.cx; centerY: view.cy
                radiusX: r; radiusY: r
                startAngle: view.from - 90
                sweepAngle: view.to - view.from
            }
        }
        SequentialAnimation {
            id: flashAnim
            NumberAnimation { target: notch; property: "flash"; to: 1; duration: 80 * view.motionScale }
            NumberAnimation { target: notch; property: "flash"; to: 0; duration: 200 * view.motionScale }
        }
    }

    Text {
        id: hint
        objectName: "pullHint"
        // Past the notch by half its own diagonal, so the arc never runs
        // through it at any angle, and kept inside the view near a screen
        // edge (audit CT-12).
        readonly property real at: view.grab + view.notchAt + 8 + Math.hypot(width, height) / 2
        x: Math.max(2, Math.min(view.width - width - 2, view.px(view.angle, at) - width / 2))
        y: Math.max(2, Math.min(view.height - height - 2, view.py(view.angle, at) - height / 2))
        text: qsTr("pull to here") // by the notch (plate "Delete by pulling past the rim")
        color: view.danger
        font.bold: true
        opacity: view.held ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 360 * view.motionScale } }
    }

    SequentialAnimation {
        id: trembleAnim
        property real amount: 0
        NumberAnimation { target: view; property: "tremble"; to: trembleAnim.amount; duration: 12 }
        NumberAnimation { target: view; property: "tremble"; to: 0; duration: 12 }
    }

    Connections {
        target: view.pull
        function onPulsed(strength) {
            if (view.motionScale > 0) {
                trembleAnim.amount = 1.5 * strength
                trembleAnim.restart()
            }
        }
        function onClicked() {
            if (view.motionScale > 0) {
                flashAnim.restart()
            }
        }
    }
}
