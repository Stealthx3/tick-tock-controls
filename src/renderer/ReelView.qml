// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M3): the A to Z reel (rule 2.15; plates pp. 38
// and 45). Names spin along the rim past a marker band; letters sit on the
// inner ring, dimmed where no name starts with them; the hub names the item at
// the marker and how many there are; Back orbits just outside the rim. System
// palette only; tick-tock-themes owns the look.
//
// Zoom (maintainer, 2026-12-13: "zoom is incredibly laggy"): everything is
// laid out at the reel's size at zoom 1 inside one Scale about its centre, so
// a zoom changes that transform and nothing else: no shape is rebuilt and no
// name laid out again (each notch rebuilt both before).
//
// With the morph, the chosen slice becomes the marker, the names fan out from
// it and the letters rise from the hub.
//
// Text (maintainer, 2026-12-22: "very jagged"): Qt Quick's default text is a
// distance field with subpixel anti-aliasing, whose colour fringes showed on
// every label at 125 % (tick-tock-timepiece's TP-13 is the same finding). The
// reel's text is drawn as curves instead (Text.CurveRendering): gray edges,
// and as sharp scaled by the zoom, the fold or a letter's pulse as at rest,
// with nothing to draw again once it stops.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property ReelController reel
    property real motionScale: 1
    /// How it comes out of the pie and goes back (ControlStage); null: it is
    /// simply there.
    property var morph: null
    readonly property bool morphing: morph !== null && morph.moving
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested
    /// More: the context pie of the item at the marker (ControlHost::more).
    signal moreRequested
    /// What picking the marked name does, in the hub.
    readonly property string pickWord: view.reel?.chooses ? qsTr("Choose") : qsTr("Open")
    signal openRequested
    /// The look leaves the tick ring round the reel to this view
    /// (tick-tock-themes' controlDrawsRing): it is drawn here, with the rest
    /// of the reel, so that it folds, fades, glides and zooms with it. Set by
    /// ControlLayer for a look that knows it; else the look draws it.
    property bool drawsRing: false
    /// The pie's ring is turning into this one, or this one back into the
    /// pie's (the look's MorphRing, `morphRingShown`): that one has it meanwhile.
    property bool ringElsewhere: false

    ThemePalette { id: themePalette }

    // The animation speed reaches the reel's letter spin and settling.
    Binding {
        target: view.reel
        property: "motionScale"
        value: view.motionScale
        when: view.reel !== null
    }

    function rad(deg) { return (deg - 90) * Math.PI / 180 }
    // The letters' band (maintainer, 2026-12-10, the approved mock-up).
    // Its parameters (integration, 2026-12-10), in shares of the band.
    readonly property real aimScale: 1.35
    readonly property real tapScale: 1.7
    readonly property real letterSize: Math.max(5, (bandOuter - bandInner) * 11 / 26)
    /// The names under the aimed letter: the accent, about 60% toward white.
    readonly property color aimTint: Qt.rgba(themePalette.highlight.r * 0.6 + 0.4, themePalette.highlight.g * 0.6 + 0.4, themePalette.highlight.b * 0.6 + 0.4, 1)
    /// The band letter a label is filed under: "#" for anything but A to Z.
    function letterOf(label) {
        const c = String(label).charAt(0).toUpperCase()
        return c >= "A" && c <= "Z" ? c : "#"
    }
    // Two rings that never meet (core reel.h): the letters' band by the hub,
    // the names' ring from it out to the rim, where the tick ring starts.
    // In the zoomed item's terms: the reel's geometry at zoom 1, about its
    // centre (`c`), which the Scale below takes to the pie's zoom (`zf`).
    readonly property real zf: zoomNow()
    // The reel's own, all of one moment: a binding on `zf` and the reel's
    // sizes would see a new size with the old zoom for an instant.
    function zoomNow() { return Math.max(0.01, view.reel?.zoom ?? 1) }
    readonly property point c: view.reel?.center ?? Qt.point(0, 0)
    // To a thousandth of a pixel: the same size at another zoom is the same
    // number, so no shape or name sees a change.
    function atOne(px) { return Math.round(px / zoomNow() * 1000) / 1000 }
    readonly property real rr: atOne(view.reel?.radius ?? 0)
    readonly property real hubR: atOne(view.reel?.hubRadius ?? 0)
    readonly property real bandInner: atOne(view.reel?.letterBandInner ?? 0)
    readonly property real bandOuter: atOne(view.reel?.letterBandOuter ?? 0)
    readonly property real nameRadius: (bandOuter + rr) / 2
    readonly property var letterFaces: view.reel?.letterFaces ?? []
    function slotItem(slot) {
        const r = view.reel
        if (!r || r.count === 0)
            return -1
        const n = r.nameSlots
        const half = r.namesSpan / 2 / r.degreesPerItem
        const first = Math.max(0, Math.ceil(r.position - half))
        const last = Math.min(r.count - 1, Math.floor(r.position + half))
        const i = first + (((slot - first) % n) + n) % n
        return i <= last ? i : -1
    }

    /// A point on the screen, in the zoomed item's terms.
    function local(p) {
        return Qt.point(c.x + atOne(p.x - c.x), c.y + atOne(p.y - c.y))
    }

    // The orbits sit a gap outside the theme's tick ring (maintainer,
    // 2026-12-13): tick-tock-themes' controlRingOuter(radius, zoom) says how
    // far the ring reaches. An older theme module has no such method: then
    // the reel places them as before.
    readonly property real ringOuter: view.reel && typeof ActiveTheme.theme.controlRingOuter === "function"
        ? ActiveTheme.theme.controlRingOuter(view.reel.radius, view.reel.zoom) : -1
    // Handed on after the binding settles: the reel's change notification
    // would otherwise re-enter it (a binding loop).
    function passRingOuter() {
        view.reel?.setRingOuter(view.ringOuter)
    }
    onRingOuterChanged: Qt.callLater(passRingOuter)
    Component.onCompleted: passRingOuter()

    Item {
        id: zoomed
        objectName: "reelZoomed"
        anchors.fill: parent
        transform: Scale { origin.x: view.c.x; origin.y: view.c.y; xScale: view.zf; yScale: view.zf }

        // The tick ring (rule 1.17), as ThemedLook's reelRing draws it, at the
        // reel's size at zoom 1: one object with the disc, the brace and the
        // names, under the same transforms and opacity in every transition
        // (maintainer, 2026-12-22: "it comes apart during transitions"; the
        // look's ring had timings and a place of its own). Paths round (0, 0).
        Shape {
            id: tickRing
            objectName: "reelTickRing"
            visible: view.drawsRing && !view.ringElsewhere
            readonly property var spec: ActiveTheme.theme.shape
            readonly property var tones: ActiveTheme.theme.colors
            readonly property var ticks: spec.ticks ?? null
            readonly property real r0: view.rr
            readonly property real r1: r0 * (spec.discOuter ?? 1)
            x: view.c.x
            y: view.c.y
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: tickRing.tones.surface
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                PathAngleArc { radiusX: tickRing.r1; radiusY: radiusX; startAngle: 0; sweepAngle: 360; moveToStart: true }
                PathAngleArc { radiusX: tickRing.r0; radiusY: radiusX; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: tickRing.tones.surfaceEdge
                strokeWidth: tickRing.spec.edgeWidth ?? 1
                PathAngleArc { radiusX: tickRing.r1; radiusY: radiusX; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: tickRing.ticks && tickRing.ticks.band !== undefined ? tickRing.tones.tickMinor : tickRing.tones.tick
                strokeWidth: tickRing.ticks ? tickRing.ticks.width : 1
                capStyle: ShapePath.RoundCap
                PathMultiline {
                    // The look's band is in pixels at zoom 1: so is this.
                    paths: {
                        const t = tickRing.ticks, R = tickRing.r0, outer = tickRing.r1
                        if (!t || t.count <= 0 || R <= 0)
                            return []
                        const band = outer - R
                        const ri = t.band !== undefined ? R + t.band.from : outer - band * 0.5
                        const ro = t.band !== undefined ? R + t.band.to : outer - band * 0.06
                        const out = []
                        for (let i = 0; i < t.count; ++i) {
                            const a = view.rad(i * 360 / t.count)
                            out.push([Qt.point(ro * Math.cos(a), ro * Math.sin(a)), Qt.point(ri * Math.cos(a), ri * Math.sin(a))])
                        }
                        return out
                    }
                }
            }
        }

        MorphPart {
            morph: view.morph
            begin: 0.2
            end: 0.7
            Rectangle { // the disc
                objectName: "reelDisc"
                antialiasing: true
                x: view.c.x - width / 2
                y: view.c.y - height / 2
                width: view.rr * 2
                height: width
                radius: width / 2
                color: themePalette.button
                border.color: themePalette.mid
            }

            // The letters' band: its own shade, with a hairline edge either side.
            Rectangle {
                antialiasing: true
                objectName: "reelLetterBand"
                x: view.c.x - width / 2
                y: view.c.y - height / 2
                width: view.bandOuter * 2
                height: width
                radius: width / 2
                color: themePalette.window
                opacity: 0.55
            }
            Repeater {
                model: [view.bandInner, view.bandOuter]
                delegate: Rectangle {
                    required property real modelData
                    antialiasing: true
                    x: view.c.x - width / 2
                    y: view.c.y - height / 2
                    width: modelData * 2
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: themePalette.mid
                }
            }
            Rectangle { // inside the band: the disc's own shade again, round the hub
                antialiasing: true
                x: view.c.x - width / 2
                y: view.c.y - height / 2
                width: view.bandInner * 2 - 2
                height: width
                radius: width / 2
                color: themePalette.button
            }
        }

        // The marker wedge at its fixed place, inside the rim.
        Shape {
            visible: !view.morphing // the chosen slice, till then
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: themePalette.highlight
                strokeColor: "transparent"
                PathAngleArc {
                    centerX: view.c.x; centerY: view.c.y
                    radiusX: view.rr * 0.97; radiusY: radiusX
                    startAngle: view.reel.markerAngle - 90 - 7
                    sweepAngle: 14
                }
                PathAngleArc {
                    moveToStart: false
                    centerX: view.c.x; centerY: view.c.y
                    radiusX: view.bandOuter + view.rr * 0.02; radiusY: radiusX
                    startAngle: view.reel.markerAngle - 90 + 7
                    sweepAngle: -14
                }
            }
        }

        ControlPiece {
            morph: view.morph
            center: view.c
            radius: view.rr
            hubRadius: view.hubR
            rest: Qt.vector4d(view.reel.markerAngle, 7, view.bandOuter + view.rr * 0.02, view.rr * 0.97)
            drawnScale: view.zf
        }

        MorphPart {
            morph: view.morph
            begin: 0.6
            end: 1
            // The dotted arc outside the rim by the marker (plate "Spin through contacts").
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: themePalette.highlight
                    strokeWidth: 2
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [2, 2]
                    PathAngleArc {
                        centerX: view.c.x; centerY: view.c.y
                        radiusX: view.rr * 1.18; radiusY: radiusX // outside the tick ring
                        startAngle: view.reel.markerAngle - 90 - 17
                        sweepAngle: 34 // short, centred on the marker (maintainer, 2026-12-04)
                    }
                }
            }
            // The marker: a dot held in a brace that follows the rim and melds into
            // the tick ring's outer edge (maintainer, 2026-12-04): an arc segment from
            // the reel's rim to the ring's rim, tapering smoothly into it at both ends,
            // in the ring's glass and hairline. Amber only for the live dot. The ring is
            // the theme's (ThemedLook draws it): from the reel's radius out to
            // discOuter times it.
            Shape {
                id: brace
                objectName: "reelBrace"
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                readonly property var spec: ActiveTheme.theme.shape
                readonly property var tones: ActiveTheme.theme.colors
                readonly property real inner: view.rr * 0.985
                readonly property real outer: view.rr * (spec.discOuter ?? 1.129)
                readonly property real halfSpan: 14 // degrees; PLACEHOLDER
                readonly property real flat: 5 // degrees either side at full depth
                function at(offset, r) {
                    const a = view.rad(view.reel.markerAngle + offset)
                    return Qt.point(view.c.x + r * Math.cos(a), view.c.y + r * Math.sin(a))
                }
                // The inner edge, easing from the ring's rim down to the reel's.
                readonly property var innerEdge: {
                    const out = []
                    for (let d = -halfSpan; d <= halfSpan; d += 1) {
                        const u = Math.min(1, (halfSpan - Math.abs(d)) / (halfSpan - flat))
                        out.push(at(d, outer - (outer - inner) * u * u * (3 - 2 * u)))
                    }
                    return out
                }
                readonly property var outline: {
                    const out = innerEdge.slice()
                    for (let d = halfSpan; d >= -halfSpan; d -= 1) {
                        out.push(at(d, outer))
                    }
                    return out
                }
                ShapePath {
                    fillColor: brace.tones.surface
                    strokeColor: "transparent"
                    PathPolyline { path: brace.outline }
                }
                ShapePath {
                    fillColor: brace.tones.fill
                    strokeColor: "transparent"
                    PathPolyline { path: brace.outline }
                }
                ShapePath { // the hairline, as the rim's
                    fillColor: "transparent"
                    strokeColor: brace.tones.surfaceEdge
                    strokeWidth: Math.max(1, (brace.spec.edgeWidth ?? 1.5) * view.rr / 150)
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: brace.innerEdge }
                }
            }
            Rectangle { // the live dot, midway across the brace
                readonly property point place: brace.at(0, (brace.inner + brace.outer) / 2)
                x: place.x - width / 2
                y: place.y - height / 2
                width: Math.max(4, view.rr * 0.06)
                height: width
                radius: width / 2
                color: themePalette.highlight
                antialiasing: true
            }
        }

        // The names along the rim. A fixed set of slots, each showing the
        // visible name whose sorted index is the slot's number modulo the slot
        // count, so a name keeps its Text while it is in view and only the
        // angles move as the reel spins (audit CT-07: a list model of the names
        // rebuilt every delegate every frame).
        // The delegates below may outlive the control by a moment as it closes,
        // so they read it null-safe.
        Repeater {
            model: view.reel.nameSlots
            delegate: MorphSwing {
                id: name
                required property int index
                readonly property int item: view.slotItem(index)
                readonly property bool atMarker: item >= 0 && item === (view.reel?.markerIndex ?? -1)
                /// Degrees round from the marker.
                readonly property real offset: (item - (view.reel?.position ?? 0)) * (view.reel?.degreesPerItem ?? 0)
                readonly property real a: view.rad((view.reel?.markerAngle ?? 0) + offset)
                // Upright (plate "Spin through contacts"), as wide as the free
                // chord of the ring at its row allows (live walk LW-22), and no
                // wider than keeps a neighbour clear when their rows overlap.
                readonly property real cx: view.nameRadius * Math.cos(a)
                readonly property real cy: view.nameRadius * Math.sin(a)
                readonly property real high: label.implicitHeight
                readonly property real depth: view.rr - view.bandOuter
                readonly property real rimIn: view.bandOuter + depth * 0.04
                readonly property real rimOut: view.rr - depth * 0.04
                readonly property real yFar: Math.abs(cy) + high / 2
                readonly property real yNear: Math.max(0, Math.abs(cy) - high / 2)
                readonly property real outerX: Math.sqrt(Math.max(0, rimOut * rimOut - yFar * yFar))
                readonly property real innerX: yNear < rimIn ? Math.sqrt(rimIn * rimIn - yNear * yNear) : -outerX
                readonly property real apart: view.nameRadius * (view.reel?.degreesPerItem ?? 18) * Math.PI / 180
                readonly property real clear: apart * Math.abs(Math.cos(a)) >= high ? Infinity : apart * Math.abs(Math.sin(a))
                readonly property real room: Math.max(0, Math.min(outerX - innerX, clear))
                // The names fan out from the marker, the nearest first.
                morph: view.morph
                readonly property real steps: view.morphing ? Math.abs(offset) / Math.max(1, view.reel.degreesPerItem) : 0
                begin: 0.28 + steps * 0.07
                end: Math.min(1, 0.62 + steps * 0.09)
                swing: view.morphing ? -offset : 0
                centre: view.c
                place: Qt.point(view.c.x + Math.max(innerX + label.width / 2, Math.min(cx, outerX - label.width / 2)), view.c.y + cy)
                visible: item >= 0
                Text {
                    id: label
                    objectName: "reelName"
                    renderType: Text.CurveRendering // see the top of the file
                    x: -width / 2
                    y: -height / 2
                    width: Math.min(implicitWidth, name.room)
                    font.pixelSize: Math.max(6 / view.zf, view.rr * 0.08)
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: name.item >= 0 ? (view.reel?.sortedLabels[name.item] ?? "") : ""
                    // Under the aimed letter, a name takes a lighter accent tint;
                    // and names fade with their distance from the marker (the
                    // approved mock-up): max(0.25, 1 - angle / 95 degrees).
                    readonly property bool underAim: (view.reel?.aimedLetterText ?? "") !== "" && view.letterOf(text) === view.reel.aimedLetterText
                    opacity: (name.item >= 0 && (view.reel?.sortedEnabled[name.item] ?? true) ? 1 : 0.35) * Math.max(0.25, 1 - Math.abs(name.offset) / 95)
                    font.bold: name.atMarker
                    color: name.atMarker ? themePalette.highlightedText : underAim ? view.aimTint : themePalette.buttonText
                    // A list item for screen readers, the marked one selected (decision 12).
                    Accessible.role: Accessible.ListItem
                    Accessible.name: text
                    Accessible.ignored: !visible
                    Accessible.selectable: true
                    Accessible.selected: name.atMarker
                }
            }
        }

        // The letters on the inner ring (maintainer, 2026-12-10, the approved
        // mock-up). The aimed letter grows x1.35 in the accent with a soft accent
        // plate behind it (90 ms); a tapped one pulses to x1.7 and settles back.
        // The model is a count, so the delegates (and a running pulse) stay
        // while the reel changes.
        Repeater {
            model: view.reel.letterCount
            delegate: MorphSwing {
                id: letterItem
                required property int index
                // The faces are constant for the reel's life: read once, not
                // on every spin or zoom (each read converted the whole list).
                readonly property var info: view.letterFaces[index] ?? ({})
                readonly property bool current: info.letter === view.letterOf(view.reel?.markerLabel ?? "")
                readonly property bool aimed: index === (view.reel?.aimedLetter ?? -1)
                readonly property real mid: (view.bandInner + view.bandOuter) / 2
                readonly property point at: Qt.point(view.c.x + mid * Math.cos(view.rad(info.angle ?? 0)), view.c.y + mid * Math.sin(view.rad(info.angle ?? 0)))
                // They rise from the hub, the ones by the marker first.
                morph: view.morph
                readonly property real far: view.morphing ? Math.abs(((info.angle ?? 0) - view.reel.markerAngle + 540) % 360 - 180) / 180 : 0
                begin: 0.35 + far * 0.3
                end: 0.65 + far * 0.35
                nearer: 1 - (view.hubR + 4) / Math.max(1, mid)
                centre: view.c
                place: at
                property real grow: aimed ? view.aimScale : 1
                Behavior on grow {
                    enabled: view.motionScale > 0
                    NumberAnimation { duration: 90 * view.motionScale; easing.type: Easing.OutCubic }
                }
                property real pulse: 1
                SequentialAnimation {
                    id: pulseAnim
                    NumberAnimation { target: letterItem; property: "pulse"; to: view.tapScale / view.aimScale; duration: 80 * view.motionScale; easing.type: Easing.OutCubic }
                    NumberAnimation { target: letterItem; property: "pulse"; to: 1; duration: 160 * view.motionScale; easing.type: Easing.OutCubic }
                }
                Connections {
                    target: view.reel
                    function onLetterLanded(letter: int, text: string, tapped: bool) {
                        if (tapped && letter === letterItem.index && view.motionScale > 0) {
                            pulseAnim.restart()
                        }
                    }
                }
                // The soft accent plate: a rounded rectangle 1.45 by 1.55 of the
                // letter's size, the accent at 22%.
                Rectangle {
                    objectName: "reelLetterPlate"
                    antialiasing: true
                    x: -width / 2
                    y: -height / 2
                    width: view.letterSize * 1.45
                    height: view.letterSize * 1.55
                    radius: view.letterSize * 0.36
                    color: themePalette.highlight
                    opacity: letterItem.aimed ? 0.22 : 0
                    Behavior on opacity {
                        enabled: view.motionScale > 0
                        NumberAnimation { duration: 90 * view.motionScale }
                    }
                }
                Text {
                    id: letterText
                    objectName: "reelLetter"
                    renderType: Text.CurveRendering // see the top of the file
                    x: -width / 2
                    y: -height / 2
                    text: letterItem.info.letter ?? ""
                    opacity: letterItem.info.present ? 1 : 0.3
                    font.pixelSize: view.letterSize
                    font.bold: letterItem.current || letterItem.aimed
                    scale: letterItem.grow * letterItem.pulse
                    antialiasing: true
                    color: letterItem.current || letterItem.aimed ? themePalette.highlight : themePalette.buttonText
                    // The ring of letters is a way to aim; the names carry the content.
                    Accessible.ignored: true
                }
            }
        }

        // A tap's accent sweep: an arc on the letters' centre line from the
        // letter clockwise to the marker, revealed from the letter end in 220 ms
        // (ease-out), then faded over 260 ms from 200 ms. None with reduced motion.
        Shape {
            id: sweep
            objectName: "reelSweep"
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            property real from: 0 // the letter's direction, degrees clockwise from 12
            property real span: 0 // clockwise to the marker
            property real head: 0 // 0 to 1: how much is revealed
            opacity: 0
            ShapePath {
                fillColor: "transparent"
                strokeColor: themePalette.highlight
                strokeWidth: Math.max(1.5, (view.bandOuter - view.bandInner) * 3 / 26)
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: view.c.x; centerY: view.c.y
                    radiusX: (view.bandInner + view.bandOuter) / 2; radiusY: radiusX
                    startAngle: sweep.from - 90
                    sweepAngle: Math.max(0.01, sweep.span * sweep.head)
                }
            }
            ParallelAnimation {
                id: sweepAnim
                NumberAnimation { target: sweep; property: "head"; from: 0; to: 1; duration: 220 * view.motionScale; easing.type: Easing.OutCubic }
                SequentialAnimation {
                    PropertyAction { target: sweep; property: "opacity"; value: 1 }
                    PauseAnimation { duration: 200 * view.motionScale }
                    NumberAnimation { target: sweep; property: "opacity"; to: 0; duration: 260 * view.motionScale }
                }
            }
            Connections {
                target: view.reel
                function onLetterLanded(letter: int, text: string, tapped: bool) {
                    if (!tapped || view.motionScale <= 0) {
                        return
                    }
                    const a = view.letterFaces[letter]?.angle ?? 0
                    sweep.from = a
                    sweep.span = ((view.reel.markerAngle - a) % 360 + 360) % 360
                    sweepAnim.restart()
                }
            }
        }

        // Sliding round the band: a ring on its outer edge, at 55%, from the
        // slide's start (maintainer, 2026-12-18: no hold, so it no longer
        // fills first); it fades out in 150 ms on release.
        Shape {
            id: slideRing
            objectName: "reelSlideRing"
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            readonly property bool sliding: view.reel?.scrubbing ?? false
            opacity: sliding ? 0.55 : 0
            Behavior on opacity {
                enabled: view.motionScale > 0 && !slideRing.sliding
                NumberAnimation { duration: 150 * view.motionScale }
            }
            visible: opacity > 0
            ShapePath {
                fillColor: "transparent"
                strokeColor: themePalette.highlight
                strokeWidth: Math.max(1.5, view.rr * 3 / 172)
                capStyle: ShapePath.FlatCap
                PathAngleArc {
                    centerX: view.c.x; centerY: view.c.y
                    radiusX: view.bandOuter; radiusY: radiusX
                    startAngle: -90
                    sweepAngle: 360
                }
            }
        }

        // The hub (rule 1.3): the marked entry's whole name (maintainer,
        // 2026-12-18), since the names round the rim are cut where there is no
        // room ("Move to …" for two entries). Over it the entry's icon, and
        // under it "Open", so people know the hub opens it (maintainer,
        // 2026-12-04); without an icon the count is there. The icon is the
        // item's `icon`: a theme icon name, or a file's path or file: URL.
        MorphPart {
            morph: view.morph
            begin: 0.1
            end: 0.6
            Rectangle {
                antialiasing: true
                id: hub
                readonly property string icon: view.reel.markerIcon
                // A file, or an image the host provides (image://, such as a
                // clipboard entry's thumbnail).
                readonly property bool isFile: icon.startsWith("/") || icon.startsWith("file:") || icon.startsWith("image:")
                // Only an icon that loads: one missing from the icon theme, or a
                // file that is not there, shows the name and count (audit CT-37).
                readonly property bool hasIcon: icon !== "" && (isFile ? hubImage.status === Image.Ready : hubThemeIcon.valid)
                // A mouse over the hub shows it can be clicked, and a tap or Enter
                // lights it while held (maintainer, 2026-12-04): thicker amber ring,
                // soft amber fill and glow, no growing. PLACEHOLDER amounts.
                readonly property bool highlighted: view.reel.hubLit && view.reel.markerEnabled
                property real lift: highlighted ? 1 : 0
                Behavior on lift {
                    enabled: view.motionScale > 0
                    NumberAnimation { duration: 140 * view.motionScale; easing.type: Easing.OutCubic }
                }
                objectName: "reelHub"
                // The hub opens the marked entry (rule 2.15): a button for screen readers.
                Accessible.role: Accessible.Button
                Accessible.name: view.reel.markerLabel.length === 0 ? view.pickWord : view.reel.chooses ? qsTr("Choose %1").arg(view.reel.markerLabel) : qsTr("Open %1").arg(view.reel.markerLabel)
                Accessible.onPressAction: view.openRequested()
                x: view.c.x - width / 2
                y: view.c.y - height / 2
                width: view.hubR * 2
                height: width
                radius: width / 2
                color: themePalette.window
                border.color: themePalette.highlight
                border.width: 2

                Repeater { // the glow: soft amber rings fading outwards
                    model: 4
                    delegate: Rectangle {
                        required property int index
                        antialiasing: true
                        anchors.centerIn: parent
                        width: hub.width + (index + 1) * 5
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.width: 3
                        border.color: themePalette.highlight
                        opacity: hub.lift * (0.28 - index * 0.065)
                    }
                }
                Rectangle { // the inner fill
                    antialiasing: true
                    anchors.fill: parent
                    radius: width / 2
                    color: themePalette.highlight
                    opacity: 0.18 * hub.lift
                }
                MouseArea { // the cursor only: it takes no buttons and no hover
                    objectName: "reelHubCursor"
                    anchors.fill: parent
                    visible: hub.highlighted
                    acceptedButtons: Qt.NoButton
                    cursorShape: Qt.PointingHandCursor
                }
                Shape { // the ring, thickening (a wide Rectangle border notches)
                    anchors.fill: parent
                    visible: hub.lift > 0
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        fillColor: "transparent"
                        strokeColor: themePalette.highlight
                        strokeWidth: 2 + 2 * hub.lift
                        PathAngleArc {
                            centerX: hub.width / 2; centerY: hub.height / 2
                            radiusX: hub.width / 2 - 1 - hub.lift; radiusY: radiusX
                            sweepAngle: 360
                        }
                    }
                }
                MorphPart {
                    morph: view.morph
                    begin: 0.6
                    end: 1
                    Item {
                        // Not a Column: it missed the name growing to a second
                        // line, and the line below was drawn over it.
                        anchors.centerIn: parent
                        width: parent.width * 0.85
                        height: hubName.y + hubName.height + hubLine.height
                        // While sliding, the hub shows the letter large instead.
                        opacity: view.reel.scrubbing ? 0 : (view.reel.markerEnabled ? 1 : 0.4)
                        Item {
                            id: hubIcon
                            objectName: "reelHubIcon"
                            property string name: hub.icon
                            visible: hub.hasIcon
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: hub.width * 0.26
                            height: width
                            ThemeIcon {
                                id: hubThemeIcon
                                anchors.fill: parent
                                visible: !hub.isFile
                                name: hub.isFile ? "" : hub.icon
                                color: themePalette.windowText
                            }
                            Image {
                                id: hubImage
                                anchors.fill: parent
                                visible: hub.isFile
                                source: hub.isFile ? view.reel.markerIconUrl : "" // encoded in C++ (audit CT-27)
                                sourceSize: Qt.size(width * 2, height * 2)
                                fillMode: Image.PreserveAspectFit
                                smooth: true
                                mipmap: true
                            }
                        }
                        Text {
                            // Whole: on up to three lines, smaller where it
                            // must be, cut only when even that has no room.
                            // No wider than the circle is at its last line.
                            id: hubName
                            objectName: "reelHubText"
                            renderType: Text.CurveRendering // see the top of the file
                            y: hub.hasIcon ? hubIcon.height : 0
                            Accessible.ignored: true // the hub's own name says it
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: hub.width * 0.78
                            height: Math.min(hub.width * (hub.hasIcon ? 0.32 : 0.5), implicitHeight)
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.Wrap
                            maximumLineCount: 3
                            lineHeight: 0.92
                            elide: Text.ElideRight
                            fontSizeMode: Text.Fit
                            minimumPixelSize: Math.max(8 / view.zf, view.hubR * 0.17)
                            text: view.reel.markerLabel
                            font.bold: true
                            font.pixelSize: Math.max(10 / view.zf, view.hubR * 0.23) // scales with zoom (audit CT-22)
                            color: themePalette.windowText
                        }
                        Text {
                            id: hubLine
                            objectName: "reelHubLine"
                            renderType: Text.CurveRendering // see the top of the file
                            y: hubName.y + hubName.height
                            width: parent.width
                            Accessible.ignored: true
                            horizontalAlignment: Text.AlignHCenter
                            text: view.reel.markerDescription !== "" ? view.reel.markerDescription : hub.hasIcon ? view.pickWord : view.reel.count
                            font.pixelSize: Math.max(8 / view.zf, view.hubR * 0.2) // scales with zoom (audit CT-22)
                            color: themePalette.placeholderText
                        }
                    }
                }
                // Sliding round the band (maintainer, 2026-12-10): the letter,
                // large (0.85 of the hub radius).
                Text {
                    objectName: "reelHubLetter"
                    renderType: Text.CurveRendering // see the top of the file
                    anchors.centerIn: parent
                    visible: view.reel.scrubbing
                    text: view.reel.aimedLetterText
                    font.bold: true
                    font.pixelSize: Math.max(12 / view.zf, view.hubR * 0.85)
                    color: themePalette.highlight
                    Accessible.ignored: true // announced on landing
                }
            }
        }

        // Back, orbiting just outside the rim (rule 2.7).
        ControlOrbit {
            morph: view.morph
            radius: view.rr
            named: "reelBack"
            from: view.c
            to: view.local(view.reel?.backCenter ?? view.c)
            radiusOfButton: view.atOne(view.reel?.backRadius ?? 0)
            motionScale: view.motionScale
            aimed: view.reel?.backAimed ?? false
            pressed: view.reel?.backPressed ?? false
            onActivated: view.backRequested()
        }

        // More, the second corner orbit (maintainer, 2026-12-13): the context pie
        // of the item at the marker, when the host has one (ControlHost::moreEnabled).
        // The reel can go a moment before this view does: read it null-safe.
        Loader {
            active: view.reel?.hasMore ?? false
            sourceComponent: ControlOrbit {
                morph: view.morph
                radius: view.rr
                named: "reelMore"
                from: view.c
                to: view.local(view.reel?.moreCenter ?? view.c)
                radiusOfButton: view.atOne(view.reel?.moreRadius ?? 0)
                motionScale: view.motionScale
                aimed: view.reel?.moreAimed ?? false
                pressed: view.reel?.morePressed ?? false
                // PLACEHOLDER: Ember has no "more" glyph yet (tt-context is the
                // context pie's mark); the "⋯" shows until tick-tock-themes adds tt-more.
                glyph: "tt-more"
                fallback: "⋯"
                label: qsTr("More")
                onActivated: view.moreRequested()
            }
        }
    }

    // Screen readers hear the letter the reel lands on.
    Item {
        id: letterVoice
        Accessible.role: Accessible.StaticText
        Accessible.ignored: true
        Connections {
            target: view.reel
            function onLetterLanded(letter: int, text: string, tapped: bool) {
                letterVoice.Accessible.announce(text === "#" ? qsTr("Other") : text)
            }
        }
    }

}
