// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One slice of the music control (MusicView): a sector with its glyph and,
// for Volume, its percentage. Aimed, it fills with the accent; on (Shuffle,
// Repeat), it has a wash of the accent and an accent edge at the rim, and its
// glyph takes the accent, so "on" never looks like "aimed"; what the player
// cannot do is dimmed. Colors and timings are the theme's.

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: slice

    /// The control's centre in this item, its radius and zoom.
    required property point center
    required property real radius
    required property real zoom
    required property real inner
    /// Degrees clockwise from 12 o'clock.
    required property real from
    required property real to

    property string glyph
    property string fallback
    property real glyphSize: 20 ///< At zoom 1.
    property string caption
    /// The GPU's curve renderer; tests compare it with the geometry one.
    property int rendererType: Shape.CurveRenderer

    property bool aimed: false
    property bool pressed: false
    property bool on: false
    property bool usable: true
    property real motionScale: 1
    /// What a screen reader reads, and its press.
    property string label
    property bool checkable: false
    property bool checked: on
    signal requested

    Accessible.role: Accessible.Button
    Accessible.name: slice.label
    Accessible.description: slice.caption
    Accessible.checkable: slice.checkable
    Accessible.checked: slice.checkable && slice.checked
    Accessible.focusable: slice.usable
    Accessible.onPressAction: if (slice.usable) slice.requested()

    readonly property var tones: ActiveTheme.theme.colors
    readonly property var timing: ActiveTheme.theme.animation
    readonly property var spec: ActiveTheme.theme.shape
    function msOf(token, fallbackMs) {
        return (timing?.[token]?.duration ?? fallbackMs) * slice.motionScale
    }

    property real aim: aimed ? 1 : 0
    Behavior on aim {
        enabled: slice.motionScale > 0
        NumberAnimation { duration: slice.aimed ? slice.msOf("aimFill", 120) : slice.msOf("aimDrain", 180); easing.type: Easing.OutCubic }
    }
    property real lit: on ? 1 : 0
    Behavior on lit {
        enabled: slice.motionScale > 0
        NumberAnimation { duration: slice.msOf("flip", 360); easing.type: Easing.InOutCubic }
    }
    /// The press's flash.
    property real flashed: 0
    function flash() {
        if (slice.motionScale > 0)
            flashing.restart()
    }
    NumberAnimation { id: flashing; target: slice; property: "flashed"; from: 1; to: 0; duration: slice.msOf("selectFlash", 180) * 2; easing.type: Easing.OutCubic }

    opacity: usable ? 1 : (spec.dimmedOpacity ?? 0.34)

    readonly property real gap: (spec.sliceGap ?? 1.4) > 4 ? 0.7 : (spec.sliceGap ?? 1.4) / 2 // a petal's gap is none between sectors
    readonly property real a0: from + gap - 90
    readonly property real sweep: to - from - 2 * gap
    readonly property color accent: tones.accent
    readonly property color ink: Qt.tint(Qt.tint(tones.label, Qt.alpha(accent, lit)), Qt.alpha(tones.accentLabel, aim))

    // Closed by a line back to its first point. A closing arc of 0.01°
    // there, as before, is a curve of almost no length on that point, and
    // Qt's curve renderer then filled Volume (and other wide slices) wrong:
    // wedges missing, a band past the rim (the maintainer, 2026-12-18).
    component Sector: ShapePath {
        property real r0
        property real r1
        strokeColor: "transparent"
        PathAngleArc { centerX: slice.center.x; centerY: slice.center.y; radiusX: r1; radiusY: r1; startAngle: slice.a0; sweepAngle: slice.sweep }
        PathAngleArc { moveToStart: false; centerX: slice.center.x; centerY: slice.center.y; radiusX: r0; radiusY: r0; startAngle: slice.a0 + slice.sweep; sweepAngle: -slice.sweep }
        PathLine { x: slice.center.x + r1 * Math.cos(slice.a0 * Math.PI / 180); y: slice.center.y + r1 * Math.sin(slice.a0 * Math.PI / 180) }
    }
    Shape { // lint-aa: allow rendererType defaults to Shape.CurveRenderer; only the musicview test switches it
        anchors.fill: parent
        preferredRendererType: slice.rendererType
        Sector {
            r0: slice.inner
            r1: slice.radius
            strokeWidth: 1
            strokeColor: slice.tones.fillEdge ?? slice.tones.surfaceEdge
            fillColor: {
                // Solid: tinting a translucent white with the accent gives gray.
                const rest = Qt.tint(slice.tones.surface, slice.tones.fill !== undefined && slice.tones.fill.a > 0 ? slice.tones.fill : Qt.alpha(slice.accent, 0.1))
                const washed = Qt.tint(rest, Qt.alpha(slice.accent, 0.24 * slice.lit))
                return Qt.tint(Qt.tint(washed, Qt.alpha(slice.accent, slice.aim)), Qt.alpha(slice.tones.flash ?? slice.accent, 0.5 * Math.max(slice.flashed, slice.pressed ? 0.5 : 0)))
            }
        }
        Sector { // on: the edge at the rim
            r0: slice.radius - 4 * slice.zoom
            r1: slice.radius
            strokeWidth: -1
            fillColor: Qt.alpha(slice.accent, slice.lit)
        }
    }

    Item {
        readonly property real mid: (slice.from + slice.to) / 2 * Math.PI / 180
        readonly property real at: (slice.inner + slice.radius) / 2
        x: slice.center.x + at * Math.sin(mid)
        y: slice.center.y - at * Math.cos(mid)
        ControlGlyph {
            id: mark
            x: -width / 2
            y: -height / 2 - (slice.caption.length > 0 ? 7 * slice.zoom : 0)
            width: size
            height: size
            size: slice.glyphSize * slice.zoom
            name: slice.glyph
            fallback: slice.fallback
            color: slice.ink
        }
        Text {
            anchors.horizontalCenter: parent.left
            y: 11 * slice.zoom - height / 2
            visible: slice.caption.length > 0
            text: slice.caption
            font.pixelSize: 10.5 * slice.zoom
            color: slice.ink
            textFormat: Text.PlainText
        }
    }
}
