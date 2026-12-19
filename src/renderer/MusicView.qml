// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control (musiccontroller.h), as the maintainer's version A draws
// it (2026-12-16): the cover as the hub, with the song, the artist and the
// time on it; five slices round it; the tick ring as the song's progress; and
// Back as every control has it, a gap outside the ring. With two players or
// more, curved pills on Back's orbit choose one (MusicPill).
//
// Sizes are the drawing's, for a radius of 150 at zoom 1. Colors, timings and
// glyphs are the theme's. The ring covers the look's own tick ring, at the
// same place and with the same ticks.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes
import "levels.js" as Levels

Item {
    id: view

    required property MusicController music
    property real motionScale: 1
    /// How it comes out of the pie and goes back (ControlStage); null: it is
    /// simply there.
    property var morph: null
    readonly property bool morphing: morph !== null && morph.moving
    property bool backAimed: music.aimed === "back"
    property bool backPressed: music.pressed === "back"
    /// False for a closing control's view: it says nothing.
    property bool active: true

    readonly property point c: music.center
    readonly property real r: music.radius
    readonly property real zf: music.zoom
    readonly property var tones: ActiveTheme.theme.colors
    readonly property var spec: ActiveTheme.theme.shape
    readonly property real ringOuter: r * Math.max(1.129, spec.discOuter ?? 1)
    readonly property real edge: (spec.edgeWidth ?? 1.5) * zf
    readonly property real tickInner: r + (spec.ticks?.band?.from ?? 9) * zf
    readonly property real tickOuter: r + (spec.ticks?.band?.to ?? 14) * zf
    readonly property bool ringHot: music.aimed === "ring" || music.coasting
    readonly property real shownFraction: music.fraction

    Binding { view.music.coasts: view.motionScale > 0 }
    Binding { view.music.pillsEase: (ActiveTheme.theme.animation?.controlIn?.duration ?? 280) * view.motionScale }
    // After the binding settles: the control's change would re-enter it.
    function passRingOuter() { view.music.setRingOuter(view.ringOuter + view.edge / 2) }
    onRingOuterChanged: Qt.callLater(passRingOuter)
    Component.onCompleted: passRingOuter()

    // Screen readers: a group with the song's place and its buttons.
    Accessible.role: Accessible.Grouping
    Accessible.name: view.music.title.length > 0 ? view.music.title : qsTr("Music")
    Accessible.description: view.songText
    Accessible.ignored: !view.active
    readonly property string songText: [view.music.song, view.music.artist].filter(s => s.length > 0).join(", ")
    // Tab aims without moving any focus: say what at.
    readonly property string stopText: view.music.stopText
    onStopTextChanged: if (view.active && view.stopText.length > 0) Accessible.announce(view.stopText)
    onSongTextChanged: if (view.active && view.songText.length > 0) Accessible.announce(view.songText)

    Connections {
        target: view.music
        function onActivated(part) {
            if (part === "cover")
                coverFlash.restart()
            else
                for (let i = 0; i < slices.count; ++i)
                    if (slices.itemAt(i).modelData.part === part)
                        slices.itemAt(i).flash()
        }
        function onPillActivated(id) {
            for (let i = 0; i < pills.count; ++i)
                if (pills.itemAt(i).pillId === id)
                    pills.itemAt(i).flash()
        }
    }

    // ---- The disc and the ring ----
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
        Rectangle {
            antialiasing: true
            x: view.c.x - width / 2
            y: view.c.y - height / 2
            width: view.ringOuter * 2
            height: width
            radius: width / 2
            color: view.tones.surface
            border.color: view.tones.surfaceEdge
            border.width: view.edge
        }
    }

    /// Tick marks from mark `first` up to (not with) `last`, from r0 to r1.
    function marks(first, last, r0, r1) {
        const out = []
        for (let i = first; i < last; ++i) {
            const a = i * Math.PI / 30
            out.push([Qt.point(view.c.x + r0 * Math.sin(a), view.c.y - r0 * Math.cos(a)), Qt.point(view.c.x + r1 * Math.sin(a), view.c.y - r1 * Math.cos(a))])
        }
        return out
    }
    readonly property int passed: view.music.length > 0 && view.music.available ? Math.min(60, Math.floor(view.shownFraction * 60 + 1e-6) + 1) : 0
    MorphPart {
        morph: view.morph
        begin: 0.5
        end: 1
        Item {
            id: ring
            anchors.fill: parent
            opacity: view.music.seekable ? 1 : (view.spec.dimmedOpacity ?? 0.34)
            readonly property real from: view.tickInner - (view.ringHot ? 2 * view.zf : 0)

            Accessible.role: Accessible.Slider
            Accessible.name: qsTr("Position")
            Accessible.description: view.music.timeText
            Accessible.ignored: !view.active
            Accessible.focusable: view.music.seekable
            property real value: Math.round(view.music.position)
            readonly property real minimumValue: 0
            readonly property real maximumValue: Math.max(1, view.music.length)
            readonly property real stepSize: 10
            function accessibleIncreaseAction() { view.music.jump(1) }
            function accessibleDecreaseAction() { view.music.jump(-1) }

            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: view.tones.tickMinor ?? view.tones.tick
                    strokeWidth: (view.ringHot ? 2 : (view.spec.ticks?.width ?? 1)) * view.zf
                    capStyle: ShapePath.FlatCap
                    PathMultiline { paths: view.marks(view.passed, 60, ring.from, view.tickOuter) }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: view.passed > 0 ? view.tones.accent : "transparent"
                    strokeWidth: 2 * view.zf
                    capStyle: ShapePath.FlatCap
                    PathMultiline { paths: view.marks(0, Math.max(1, view.passed), ring.from, view.tickOuter) }
                }
            }
            Rectangle { // the place
                objectName: "musicKnob"
                antialiasing: true
                visible: view.passed > 0
                readonly property real angle: view.shownFraction * 2 * Math.PI
                readonly property real at: (view.tickInner + view.tickOuter) / 2
                x: view.c.x + at * Math.sin(angle) - width / 2
                y: view.c.y - at * Math.cos(angle) - height / 2
                width: (view.ringHot ? 16 : 12) * view.zf
                Behavior on width {
                    enabled: view.motionScale > 0
                    NumberAnimation { duration: (ActiveTheme.theme.animation?.aimFill?.duration ?? 120) * view.motionScale; easing.type: Easing.OutCubic }
                }
                height: width
                radius: width / 2
                color: view.tones.accent
                border.color: view.tones.surface
                border.width: 2 * view.zf
            }
        }
    }

    // ---- The slices ----
    function look(part) {
        const m = view.music
        switch (part) {
        case "volume": return { glyph: Levels.volumeGlyph(m.volume, false), size: 26, label: qsTr("Volume"), caption: Math.round(m.volume * 100) + "%" }
        case "next": return { glyph: "tt-next", size: 28, label: qsTr("Next song"), fallback: "»" }
        case "previous": return { glyph: "tt-previous", size: 28, label: qsTr("Previous song"), fallback: "«" }
        case "shuffle": return { glyph: "tt-shuffle", size: 22, label: qsTr("Shuffle"), on: m.shuffle, checkable: true }
        case "repeat": return { glyph: m.loop === "track" ? "tt-repeat-one" : "tt-repeat", size: 22, fallback: m.loop === "track" ? "↻1" : "↻", on: m.loop !== "off", checkable: true,
                                label: m.loop === "track" ? qsTr("Repeat this song") : m.loop === "list" ? qsTr("Repeat all") : qsTr("Repeat") }
        }
        return {}
    }
    Item {
        id: sectors
        width: view.width
        height: view.height
        Repeater {
            id: slices
            model: view.music.slices
            delegate: MusicSlice {
                id: piece
                required property var modelData
                readonly property string part: modelData.part
                readonly property var kind: view.look(part)
                objectName: "musicSlice-" + part
                anchors.fill: parent
                center: view.c
                radius: view.r
                zoom: view.zf
                inner: view.r * 0.64
                from: modelData.from
                to: modelData.to
                glyph: piece.kind.glyph ?? ""
                glyphSize: piece.kind.size ?? 20
                fallback: piece.kind.fallback ?? ""
                caption: piece.kind.caption ?? ""
                label: piece.kind.label ?? ""
                on: piece.kind.on === true
                checkable: piece.kind.checkable === true
                // Read again at every change of the control.
                usable: view.music.changes >= 0 && view.music.enabled(part)
                aimed: view.music.aimed === part
                pressed: view.music.pressed === part
                motionScale: view.motionScale
                Accessible.ignored: !view.active
                onRequested: view.music.activate(part)
            }
        }
    }
    ControlSweep {
        morph: view.morph
        part: sectors
        center: view.c
        radius: view.r
        begins: Qt.vector2d(0.15, 0.5)
        ends: Qt.vector2d(0.5, 0.95)
    }

    // With the morph, the chosen slice becomes the song's progress.
    ControlPiece {
        morph: view.morph
        center: view.c
        radius: view.r
        hubRadius: view.music.hubRadius
        rest: Qt.vector4d(view.shownFraction * 180, Math.max(1, view.shownFraction * 180), view.tickInner, view.tickOuter)
        moves: Qt.vector2d(0, 0.85)
        fades: Qt.vector3d(0.6, 1, 0)
    }

    // ---- The pills ----
    MorphPart {
        morph: view.morph
        begin: 0.5
        end: 1
        Repeater {
            id: pills
            model: view.music.pills
            delegate: MusicPill {
                id: one
                required property string pillId
                required property bool automatic
                required property bool leaving
                required property string through
                // Named here to come from the model.
                required name
                required shortName
                required iconName
                required grown
                required chosen
                required playing
                required more
                objectName: "musicPill"
                music: view.music
                anchors.fill: parent
                center: view.c
                orbit: view.music.orbitRadius
                thickness: view.music.backRadius * 2
                zoom: view.zf
                elides: through.length > 0
                iconFallback: automatic ? "A" : more ? "…" : "♪"
                aimed: view.music.aimed === "pill" && view.music.aimedPill === pillId && !leaving
                pressed: view.music.pressed === "pill" && view.music.pressedPill === pillId && !leaving
                motionScale: view.motionScale
                status: {
                    if (playing && !chosen)
                        return through.length > 0 ? qsTr("Playing through %1").arg(through) : qsTr("Playing")
                    return through.length > 0 ? qsTr("Through %1").arg(through) : ""
                }
                Accessible.ignored: !view.active || leaving
                onRequested: view.music.activatePill(pillId)
            }
        }
    }

    // ---- The cover ----
    MorphPart {
        morph: view.morph
        begin: 0.2
        end: 0.8
        Item {
            id: hub
            readonly property real d: view.music.hubRadius * 2
            x: view.c.x - d / 2
            y: view.c.y - d / 2
            width: d
            height: d

            readonly property bool hasCover: art.ready
            readonly property bool aimed: view.music.aimed === "cover"
            readonly property bool paused: view.music.available && !view.music.playing
            /// Words on a cover are white on its darkened foot; without one, the
            /// theme's own.
            readonly property color ink: hasCover ? "#ffffff" : view.tones.hubLabel
            function ms(token, fallbackMs) { return (ActiveTheme.theme.animation?.[token]?.duration ?? fallbackMs) * view.motionScale }

            Accessible.role: Accessible.Button
            Accessible.name: view.music.playing ? qsTr("Pause") : qsTr("Play")
            Accessible.description: view.songText
            Accessible.ignored: !view.active
            Accessible.focusable: true
            Accessible.onPressAction: view.music.activate("cover")

            Rectangle { // no cover
                antialiasing: true
                anchors.fill: parent
                radius: width / 2
                color: view.tones.raised ?? view.tones.hub
            }
            ThemeIcon {
                id: appIcon
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height * 0.5 - hub.d * 0.15 - height / 2
                width: hub.d * 0.3
                height: width
                name: view.music.playerIcon
                visible: !hub.hasCover && valid
                opacity: 1 - 0.85 * shade.opacity / 0.35
            }
            ControlGlyph { // no player's icon either
                anchors.centerIn: appIcon
                size: appIcon.width
                name: "tt-music"
                fallback: "♪"
                color: view.tones.labelMuted ?? view.tones.label
                visible: !hub.hasCover && !appIcon.valid
                opacity: appIcon.opacity
            }
            CoverImage {
                id: art
                anchors.fill: parent
                source: view.music.cover
                visible: ready
            }
            Rectangle { // dimmed under the mark
                id: shade
                antialiasing: true
                anchors.fill: parent
                radius: width / 2
                color: hub.hasCover ? "#000000" : view.tones.surface
                opacity: hub.aimed || hub.paused ? 0.35 : 0
                Behavior on opacity {
                    enabled: view.motionScale > 0
                    NumberAnimation { duration: hub.aimed ? hub.ms("aimFill", 120) : hub.ms("aimDrain", 180); easing.type: Easing.OutCubic }
                }
            }
            Rectangle { // the press's flash
                id: flash
                antialiasing: true
                anchors.fill: parent
                radius: width / 2
                color: view.tones.flash ?? view.tones.accent
                opacity: view.music.pressed === "cover" ? 0.15 : 0
                NumberAnimation { id: coverFlash; target: flash; property: "opacity"; from: view.motionScale > 0 ? 0.4 : 0; to: 0; duration: hub.ms("selectFlash", 180) * 2; easing.type: Easing.OutCubic }
            }
            Rectangle {
                antialiasing: true
                anchors.fill: parent
                radius: width / 2
                color: "transparent"
                border.color: view.tones.hubEdge ?? view.tones.surfaceEdge
                border.width: view.edge
            }

            ControlGlyph { // what a press does; always there while paused
                objectName: "musicMark"
                x: (parent.width - width) / 2
                y: parent.height / 2 - 8 * view.zf - height / 2
                size: 40 * view.zf
                width: size
                height: size
                name: view.music.playing ? "tt-pause" : "tt-play"
                fallback: view.music.playing ? "❚❚" : "▶"
                color: hub.ink
                opacity: shade.opacity / 0.35
                visible: opacity > 0
            }
            component Line: Text {
                property real at
                property real room
                x: (hub.d - width) / 2
                y: hub.d / 2 + at * view.zf - height / 2
                width: room * view.zf
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                maximumLineCount: 1
                textFormat: Text.PlainText // from apps and web pages
                color: hub.ink
            }
            Line {
                objectName: "musicTitle"
                at: 30
                room: 148
                text: view.music.hubTitle.length > 0 ? view.music.hubTitle : view.music.song.length > 0 ? view.music.song : view.music.available ? view.music.playerName : qsTr("Nothing is playing") // PLACEHOLDER words
                font.pixelSize: 15 * view.zf
                font.bold: true
            }
            Line {
                at: 48
                room: 130
                text: view.music.hubTitle.length > 0 ? view.music.hubLine : view.music.artist
                font.pixelSize: 11.5 * view.zf
                opacity: 0.8
            }
            Line {
                objectName: "musicTime"
                at: 65
                room: 108
                text: view.music.hubTitle.length > 0 ? view.music.hubStatus : view.music.timeText
                font.pixelSize: 10.5 * view.zf
                font.features: { "tnum": 1 }
                opacity: 0.72
            }
        }
    }

    ControlOrbit {
        morph: view.morph
        radius: view.r
        from: view.c
        to: view.music.backCenter
        radiusOfButton: view.music.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.music.activate("back")
    }
    ControlOrbit { // opens the player: opposite Back, as the reel's More
        morph: view.morph
        radius: view.r
        named: "musicOpen"
        usable: view.music.changes >= 0 && view.music.enabled("open")
        from: view.c
        to: view.music.openCenter
        radiusOfButton: view.music.backRadius
        motionScale: view.motionScale
        aimed: view.music.aimed === "open"
        pressed: view.music.pressed === "open"
        glyph: "tt-open"
        fallback: "↗"
        label: view.music.openLabel
        dimmed: ActiveTheme.theme.shape?.dimmedOpacity ?? 0.34
        speaks: view.active
        onActivated: view.music.activate("open")
    }
    Connections {
        target: view.music
        function onNoticeChanged() {
            if (view.active && view.music.notice.length > 0)
                view.Accessible.announce(view.music.notice)
        }
    }
}
