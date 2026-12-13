// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Back, orbiting just outside a control's rim (rules 2.7 and 2.15), with the
// artbook's return arrow (themes' glyph "tt-ret"; "‹" where it is missing).
// The reel's More orbit is the same button with the "tt-context" glyph.
// It orbits out from the chosen slice (the control's place without one) in 440 ms (220 ms authored, path a
// guess). PLACEHOLDER colors; tick-tock-themes owns the look.

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Rectangle {
    antialiasing: true
    id: back

    /// The control's center and Back's place.
    required property point from
    /// Where the orbit starts: the chosen slice's middle (the engine's openedFrom), else `from`.
    property var origin: null
    readonly property point start: origin ?? from
    required property point to
    required property real radiusOfButton
    property real motionScale: 1
    /// The themes' glyph, the character drawn where it is missing, and the
    /// name a screen reader reads.
    property string glyph: "tt-ret"
    property string fallback: "‹"
    property string label: qsTr("Back")
    /// A screen reader pressed it (a pointer goes through ControlHost).
    signal pressed

    // A button for screen readers (decision 12); its name is marked for translation.
    Accessible.role: Accessible.Button
    Accessible.name: back.label
    Accessible.onPressAction: back.pressed()

    property real progress: 0
    Component.onCompleted: orbitOut.start()
    NumberAnimation { id: orbitOut; target: back; property: "progress"; from: 0; to: 1; duration: 440 * back.motionScale; easing.type: Easing.OutCubic }

    x: start.x + (to.x - start.x) * progress - width / 2
    y: start.y + (to.y - start.y) * progress - height / 2
    width: radiusOfButton * 2
    height: width
    radius: width / 2
    color: themePalette.window
    border.color: themePalette.light
    border.width: 1 // whole pixels (audit CT-21)

    // The faint stretches of orbit either side (plates ctl-*).
    readonly property real orbit: Math.hypot(to.x - from.x, to.y - from.y)
    readonly property real bearing: Math.atan2(to.y - from.y, to.x - from.x) * 180 / Math.PI
    readonly property real clear: (radiusOfButton + 4) / Math.max(1, orbit) * 180 / Math.PI
    Shape {
        x: back.from.x - back.x
        y: back.from.y - back.y
        opacity: back.progress
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "transparent"
            strokeColor: themePalette.light
            strokeWidth: 1.5
            PathAngleArc { centerX: 0; centerY: 0; radiusX: back.orbit; radiusY: back.orbit; startAngle: back.bearing - 34; sweepAngle: Math.max(0.1, 34 - back.clear) }
            PathAngleArc { moveToStart: true; centerX: 0; centerY: 0; radiusX: back.orbit; radiusY: back.orbit; startAngle: back.bearing + back.clear; sweepAngle: Math.max(0.1, 34 - back.clear) }
        }
    }

    ThemePalette { id: themePalette }
    ControlGlyph {
        anchors.centerIn: parent
        size: parent.width * 0.6
        name: back.glyph
        fallback: back.fallback
        color: themePalette.windowText
    }
}
