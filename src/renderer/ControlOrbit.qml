// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A button on the orbit just outside a control's rim (Back, the reel's More,
// the music control's opener; rules 2.7 and 2.15), with the faint stretches of
// orbit either side of it (plates ctl-*). With the morph it swings out from
// the chosen slice, and back into it.

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: orbit

    property var morph: null
    /// The control's centre and radius, and the button's place and radius.
    required property point from
    required property real radius
    required property point to
    required property real radiusOfButton
    property real motionScale: 1
    /// As ControlBack's.
    property alias glyph: button.glyph
    property alias fallback: button.fallback
    property alias label: button.label
    property alias aimed: button.aimed
    property alias pressed: button.pressed
    /// The button's object name.
    property alias named: button.objectName
    /// False: dimmed, and a screen reader hears that it can do nothing.
    property bool usable: true
    property real dimmed: 0.34
    /// False for a closing control: it says nothing.
    property bool speaks: true
    signal activated

    readonly property real reach: Math.hypot(to.x - from.x, to.y - from.y)
    readonly property real bearing: Math.atan2(to.y - from.y, to.x - from.x) * 180 / Math.PI
    /// The button and a little room, in degrees of the orbit.
    readonly property real clear: (radiusOfButton + 4) / Math.max(1, reach) * 180 / Math.PI

    MorphPart {
        morph: orbit.morph
        begin: 0.6
        end: 1
        Shape {
            x: orbit.from.x
            y: orbit.from.y
            opacity: orbit.usable ? 1 : orbit.dimmed
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: "transparent"
                strokeColor: themePalette.light
                strokeWidth: 1.5
                PathAngleArc { centerX: 0; centerY: 0; radiusX: orbit.reach; radiusY: orbit.reach; startAngle: orbit.bearing - 34; sweepAngle: Math.max(0.1, 34 - orbit.clear) }
                PathAngleArc { moveToStart: true; centerX: 0; centerY: 0; radiusX: orbit.reach; radiusY: orbit.reach; startAngle: orbit.bearing + orbit.clear; sweepAngle: Math.max(0.1, 34 - orbit.clear) }
            }
        }
    }
    MorphSwing {
        morph: orbit.morph
        begin: 0.25
        end: 1
        fadeEnd: 0.55
        shape: "inout"
        centre: orbit.from
        place: orbit.to
        swing: orbit.morph ? -orbit.morph.awayFrom(orbit.bearing + 90) : 0
        nearer: 1 - 0.7 * orbit.radius / Math.max(1, orbit.reach)
        ControlBack {
            id: button
            x: -width / 2
            y: -height / 2
            width: orbit.radiusOfButton * 2
            motionScale: orbit.motionScale
            opacity: orbit.usable ? 1 : orbit.dimmed
            enabled: orbit.usable
            Accessible.ignored: !orbit.speaks
            onActivated: orbit.activated()
        }
    }
    ThemePalette { id: themePalette }
}
