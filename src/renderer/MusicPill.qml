// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One player to choose, as a curved pill on the music control's orbit (the
// maintainer, 2026-12-16): as thick as Back, its glyph and its name along the
// arc. The name shows where it fits, else its short form, else the glyph
// alone; a phone's name is cut short before that (`elides`). The chosen one is filled with the accent; a dot marks a player that
// plays and is not the chosen one. Its highlight and press are ControlBack's:
// a wash of the accent, the accent edge, a little thicker; pressed, it dips
// and flashes.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: pill

    required property MusicController music
    required property point center
    required property real orbit ///< The radius of its middle line.
    required property real thickness
    required property real zoom
    /// Degrees from 12 o'clock, its round ends included.
    required property real from
    required property real to
    property real grown: 1

    property string name
    property string shortName: name
    /// The short form may be cut short with "…" where it doesn't fit, as long
    /// as `leastLetters` of it stay.
    property bool elides: false
    readonly property int leastLetters: 5 // PLACEHOLDER
    property string iconName
    property string iconFallback: "♪"
    property bool chosen: false
    property bool playing: false
    property bool aimed: false
    property bool pressed: false
    property bool more: false
    property real motionScale: 1
    /// For screen readers.
    property string status
    signal requested

    Accessible.role: pill.more ? Accessible.Button : Accessible.RadioButton
    Accessible.name: pill.name
    Accessible.description: pill.status
    Accessible.checkable: !pill.more
    Accessible.checked: !pill.more && pill.chosen
    Accessible.focusable: true
    Accessible.onPressAction: pill.requested()

    readonly property var tones: ActiveTheme.theme.colors
    readonly property var timing: ActiveTheme.theme.animation
    readonly property color accent: tones.accent
    function msOf(token, fallbackMs) {
        return (timing?.[token]?.duration ?? fallbackMs) * pill.motionScale
    }
    property real aim: aimed ? 1 : 0
    Behavior on aim {
        enabled: pill.motionScale > 0
        NumberAnimation { duration: pill.aimed ? pill.msOf("aimFill", 120) : pill.msOf("aimDrain", 180); easing.type: Easing.OutCubic }
    }
    property real press: pressed ? 1 : 0
    Behavior on press {
        enabled: pill.motionScale > 0
        NumberAnimation { duration: pill.msOf("selectFlash", 180) / 2; easing.type: Easing.OutCubic }
    }
    property real fill: chosen ? 1 : 0
    Behavior on fill {
        enabled: pill.motionScale > 0
        NumberAnimation { duration: pill.msOf("aimFill", 120) * 2; easing.type: Easing.OutCubic }
    }
    property real flashed: 0
    function flash() {
        if (pill.motionScale > 0)
            flashing.restart()
    }
    NumberAnimation { id: flashing; target: pill; property: "flashed"; from: 1; to: 0; duration: pill.msOf("selectFlash", 180) * 2; easing.type: Easing.OutCubic }

    opacity: Math.min(1, pill.grown * 1.5)
    visible: opacity > 0

    readonly property real wide: thickness * (1 + 0.06 * aim - 0.08 * press) * Math.min(1, 0.4 + 0.6 * grown)
    readonly property real cap: thickness / 2 / orbit * 180 / Math.PI
    readonly property real mid: (from + to) / 2
    readonly property real half: Math.max(0.005, (to - from) / 2 - cap)
    readonly property color ink: Qt.tint(tones.hubLabel, Qt.alpha(tones.accentLabel, fill))

    component Band: ShapePath {
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        PathAngleArc {
            centerX: pill.center.x; centerY: pill.center.y
            radiusX: pill.orbit; radiusY: pill.orbit
            startAngle: pill.mid - pill.half - 90
            sweepAngle: pill.half * 2
        }
    }
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        Band { // the edge: the disc's own tone at rest, the accent while aimed
            strokeWidth: pill.wide + (2 + 1.5 * pill.aim) * pill.zoom
            strokeColor: Qt.tint(Qt.tint(pill.tones.surface, pill.tones.hubEdge ?? pill.tones.surfaceEdge), Qt.alpha(pill.accent, pill.aim * (1 - pill.fill)))
        }
        Band {
            strokeWidth: pill.wide
            strokeColor: {
                const rest = Qt.tint(Qt.tint(pill.tones.surface, pill.tones.hub), Qt.alpha(pill.accent, 0.18 * pill.aim))
                return Qt.tint(Qt.tint(rest, Qt.alpha(pill.accent, pill.fill)), Qt.alpha(pill.tones.flash ?? pill.accent, 0.45 * Math.max(pill.press, pill.flashed)))
            }
        }
    }

    // ---- Glyph and name ----
    FontMetrics {
        id: metrics
        font.pixelSize: Math.max(1, Math.round(12 * pill.zoom))
        font.weight: Font.DemiBold
    }
    readonly property real iconSize: 17 * zoom
    readonly property real iconRoom: 20 * zoom
    readonly property real between: 5 * zoom
    /// Along the middle line, inside the round ends, which the words may
    /// enter a little (the drawing's).
    readonly property real room: (2 * half) * Math.PI / 180 * orbit + 10 * zoom
    readonly property string shown: {
        const fits = t => t.length > 0 && metrics.advanceWidth(t) + iconRoom + between <= room + 0.5
        if (fits(name) || fits(shortName))
            return fits(name) ? name : shortName
        if (!elides)
            return ""
        const cut = metrics.elidedText(shortName, Qt.ElideRight, Math.max(0, room - iconRoom - between)).replace(/\s+…$/, "…")
        return cut.length > leastLetters ? cut : ""
    }
    readonly property var pieces: music.pieces(shown)
    /// Each piece's middle, in px from the name's start, and its width.
    readonly property var places: {
        const out = []
        let at = 0
        for (const piece of pieces) {
            const w = metrics.advanceWidth(piece)
            out.push({ text: piece, at: at + w / 2 })
            at += w
        }
        return { pieces: out, width: at }
    }
    readonly property real lead: shown.length > 0 ? -(places.width + iconRoom + between) / 2 : -iconRoom / 2

    /// An item at `px` along the middle line from the pill's own middle, and
    /// turned with the arc unless `upright`.
    component OnArc: Item {
        property real px
        property bool upright: false
        property real out: 0 ///< Further out than the middle line.
        readonly property real angle: pill.mid + px / pill.orbit * 180 / Math.PI
        x: pill.center.x + (pill.orbit + out) * Math.sin(angle * Math.PI / 180)
        y: pill.center.y - (pill.orbit + out) * Math.cos(angle * Math.PI / 180)
        rotation: upright ? 0 : angle
    }
    OnArc {
        upright: true // as drawn
        px: pill.lead + pill.iconRoom / 2
        ThemeIcon {
            id: icon
            x: -width / 2
            y: -height / 2
            width: pill.iconSize
            height: width
            name: pill.iconName
            color: pill.ink
            visible: valid
        }
        ControlGlyph {
            x: -width / 2
            y: -height / 2
            width: size
            height: size
            size: pill.iconSize
            name: "tt-music"
            fallback: pill.iconFallback
            color: pill.ink
            visible: !icon.valid
        }
    }
    Repeater {
        model: pill.places.pieces
        delegate: OnArc {
            id: letter
            required property var modelData
            px: pill.lead + pill.iconRoom + pill.between + modelData.at
            Text {
                x: -width / 2
                y: -height / 2
                text: letter.modelData.text
                font: metrics.font
                color: pill.ink
                textFormat: Text.PlainText // from apps
            }
        }
    }
    OnArc { // plays, and is not the chosen one
        upright: true
        px: (pill.half * Math.PI / 180) * pill.orbit
        out: 14 * pill.zoom
        visible: pill.playing && !pill.chosen && pill.grown > 0.9
        Rectangle {
            objectName: "musicPillDot"
            antialiasing: true
            x: -width / 2
            y: -height / 2
            width: 9.5 * pill.zoom
            height: width
            radius: width / 2
            color: pill.tones.surface
            Rectangle { // not a border: without a GPU that rounds to whole pixels
                antialiasing: true
                anchors.centerIn: parent
                width: 6.5 * pill.zoom
                height: width
                radius: width / 2
                color: pill.accent
            }
        }
    }
}
