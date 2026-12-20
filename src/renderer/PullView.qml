// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M5): pull past the rim (rule 2.14). The slice
// stretches outward from the rim with the pointer; a notch mark shows how far
// it must go. System palette only; tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Pull past the
// rim", guesses): let go early, it springs back in 360 ms (180 authored);
// at the notch it snaps the rest of the way while the notch flashes, and the
// stretch ends there (the maintainer, 2026-12-16).
//
// The rotating pull (maintainer, 2026-12-10): everything is drawn along the
// pie's turn toward the pointer, which the engine owns; the words stay
// upright. The drawn pull lags the pointer along the resistance curve, and
// the red highlight shakes sideways with each pulse, harder as it nears the
// notch. Under reduced motion it pulses in colour instead (PLACEHOLDER:
// 70 ms brighter).
//
// The snap (maintainer, 2026-12-13): snapped, the shake stops, armed; brought
// back inside the notch the slice comes with the pointer and the shake
// resumes. The fill is steady at its strongest only while armed. Each
// pulse jumps the highlight to its offset at once and lets it settle back over
// `shakeSettle` ms, so every pulse is on screen for several frames at 120 Hz
// (a 12 + 12 ms jog reached the screen in one frame of fourteen, at under
// half its size: the Dell probe, 2026-12-13).
//
// Later and more abrupt (the maintainer, 2026-12-20): the snap takes a few
// frames (`snapMs`, it was 280 ms). In the frame that clicks and flashes the
// slice has already jumped the first part of the way (`snapAtOnce`), and the
// rest runs out in 75 ms. Brought back out of the snap, the flash and the
// armed fill end in that one frame. Reduced motion has no jump to
// see: the slice is at the notch in one frame, with no flash.
//
// Per frame (pull performance, 2026-12-13): the shapes are drawn unturned, in
// items at the pie's centre that turn with it, so a turn moves a transform and
// rebuilds no geometry; only a change of stretch does.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property PullController pull
    property real motionScale: 1
    /// The pie's turn, degrees clockwise: the engine's levels[].rotation, plus
    /// its ringTurn when the engine turns the ring by a transform.
    property real turn: 0

    // The pull may go (the pie closing) a moment before this view does, so
    // everything below reads it null-safe (notifications NT-41).
    readonly property bool held: pull?.held ?? false
    readonly property real cx: pull?.center.x ?? 0
    readonly property real cy: pull?.center.y ?? 0
    readonly property real grab: pull?.grab ?? 0
    readonly property real notchAt: pull?.notch ?? 0
    readonly property real angle: (pull?.angle ?? 0) + turn
    readonly property real from: (pull?.from ?? 0) + turn
    readonly property real to: (pull?.to ?? 0) + turn
    readonly property real innerRadius: pull?.innerRadius ?? 0
    // The same, unturned: the shapes' own frame (turnedBack, turnedFront).
    readonly property real ownAngle: pull?.angle ?? 0
    readonly property real ownFrom: pull?.from ?? 0
    readonly property real ownTo: pull?.to ?? 0
    /// The stretch drawn: the model's (the pointer's through the resistance
    /// curve, the notch once snapped, with the pointer on the way back), less
    /// what the snap has still to cover; 0 once let go.
    property real shown: !held ? 0 : Math.max(0, (pull?.drawn ?? 0) - snapLag)
    onShownChanged: if (held && !(pull?.locked ?? false)) beforeSnap = shown
    Behavior on shown { // the spring back
        enabled: view.motionScale > 0 && !view.held
        NumberAnimation { duration: 360 * view.motionScale; easing.type: Easing.OutCubic }
    }
    /// The snap covers the rest of the way and ends at the notch, never past
    /// it (the maintainer, 2026-12-16). It is a lag that runs out, not an
    /// animation of `shown`: a pointer that turns back meanwhile is followed
    /// with no leap.
    property real snapLag: 0
    property real beforeSnap: 0
    /// PLACEHOLDER (motion studies): how long the snap takes, ms, and how much
    /// of its way is jumped in the very frame that clicks.
    readonly property real snapMs: 75
    readonly property real snapAtOnce: 0.45
    NumberAnimation { id: snapAnim; target: view; property: "snapLag"; to: 0; duration: view.snapMs * view.motionScale; easing.type: Easing.OutCubic }
    readonly property bool locked: pull?.locked ?? false
    onLockedChanged: {
        if (!locked) {
            // The slice comes back with the pointer as it is (a snap still
            // under way runs out behind it, with no leap); what is left of the
            // flash goes at once.
            flashAnim.stop()
            notch.flash = 0
            return
        }
        snapAnim.stop()
        if (view.motionScale > 0) {
            snapLag = (1 - snapAtOnce) * Math.max(0, (pull?.drawn ?? 0) - beforeSnap)
            snapAnim.start()
        }
        // Snapped: the vibration stops.
        shakeSettleAnim.stop()
        shake = 0
        glow = 0
    }
    /// The shake, sideways (px), and the reduced-motion colour pulse (0 to 1).
    property real shake: 0
    property real glow: 0
    property int lastShakeSign: -1
    /// The last pulse's offset as set, before it settles (px): what a test
    /// reads when its frames miss the peak (a slow software renderer).
    property real shakePeak: 0
    /// PLACEHOLDER (motion studies): the shake at the notch, px, and how long
    /// each pulse's offset takes to settle. Haptic-like: not scaled by the
    /// animation speed.
    readonly property real shakeMax: 4
    readonly property real shakeSettle: 60
    readonly property real outer: grab + shown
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
    // danger fill, deepening toward the notch and shaking.
    Item {
        id: turnedBack
        x: view.cx
        y: view.cy
        rotation: view.turn
        Shape {
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: themePalette.button
                strokeColor: "transparent"
                PathAngleArc {
                    radiusX: view.baseOuter; radiusY: view.baseOuter
                    startAngle: view.ownFrom - 90
                    sweepAngle: view.ownTo - view.ownFrom
                }
                PathAngleArc {
                    moveToStart: false
                    radiusX: view.innerRadius; radiusY: view.innerRadius
                    startAngle: view.ownTo - 90
                    sweepAngle: view.ownFrom - view.ownTo
                }
            }
        }
        Shape {
            objectName: "pullHighlight"
            preferredRendererType: Shape.CurveRenderer
            // Across the pull's direction.
            transform: Translate {
                x: view.shake * Math.cos(view.ownAngle * Math.PI / 180)
                y: view.shake * Math.sin(view.ownAngle * Math.PI / 180)
            }
            ShapePath {
                fillColor: Qt.rgba(view.danger.r, view.danger.g, view.danger.b, Math.min(1, (view.locked ? 0.85 : 0.35 + 0.2 * (view.pull?.progress ?? 0)) + 0.3 * view.glow))
                strokeColor: view.danger
                strokeWidth: 2
                strokeStyle: ShapePath.DashLine
                dashPattern: [3, 2.5]
                PathAngleArc {
                    radiusX: view.outer; radiusY: view.outer
                    startAngle: view.ownFrom - 90
                    sweepAngle: view.ownTo - view.ownFrom
                }
                PathAngleArc {
                    moveToStart: false
                    radiusX: view.innerRadius; radiusY: view.innerRadius
                    startAngle: view.ownTo - 90
                    sweepAngle: view.ownFrom - view.ownTo
                }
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
    // by pulling past the rim"), and the notch.
    Item {
        id: turnedFront
        x: view.cx
        y: view.cy
        rotation: view.turn
        visible: view.held
        Shape {
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: "transparent"
                strokeColor: themePalette.highlight
                strokeWidth: 2
                strokeStyle: ShapePath.DashLine
                dashPattern: [2, 2]
                startX: view.innerRadius * Math.sin(view.ownAngle * Math.PI / 180)
                startY: -view.innerRadius * Math.cos(view.ownAngle * Math.PI / 180)
                PathLine {
                    x: view.outer * Math.sin(view.ownAngle * Math.PI / 180)
                    y: -view.outer * Math.cos(view.ownAngle * Math.PI / 180)
                }
            }
        }
        Shape {
            id: notch
            preferredRendererType: Shape.CurveRenderer
            objectName: "pullNotch"
            property real flash: 0
            ShapePath {
                fillColor: "transparent"
                strokeColor: view.danger
                strokeWidth: 3 + 4 * notch.flash
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    readonly property real r: view.grab + view.notchAt
                    radiusX: r; radiusY: r
                    startAngle: view.ownFrom - 90
                    sweepAngle: view.ownTo - view.ownFrom
                }
            }
            NumberAnimation {
                id: flashAnim
                target: notch; property: "flash"; to: 0
                duration: 180 * view.motionScale
                easing.type: Easing.OutQuad
            }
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

    NumberAnimation {
        id: shakeSettleAnim
        target: view; property: "shake"; to: 0
        duration: view.shakeSettle
        easing.type: Easing.OutQuad
    }
    Timer {
        id: glowOff
        interval: 70
        onTriggered: view.glow = 0
    }

    Connections {
        target: view.pull
        function onPulsed(strength) {
            // `strength`: the pointer's way to the notch, 0 to 1. None come
            // while snapped.
            if (view.locked) {
                return
            }
            if (view.motionScale > 0) {
                // Each pulse the other way, harder toward the notch: at once,
                // then settling back.
                view.shake = (view.lastShakeSign > 0 ? -1 : 1) * view.shakeMax * strength
                view.shakePeak = Math.abs(view.shake)
                view.lastShakeSign = view.shake >= 0 ? 1 : -1
                shakeSettleAnim.restart()
            } else {
                view.glow = strength
                glowOff.restart()
            }
        }
        function onClicked() {
            if (view.motionScale > 0) {
                notch.flash = 1 // at its brightest in the frame of the jump
                flashAnim.restart()
            }
        }
    }

    // Screen readers (plan 7.1): the pull as a progress bar named by its
    // slice, its value the way to the notch (not the tension, which hardly
    // rises before the snap), and the snap announced.
    // The engine reads the slice itself; its convention names no role for
    // the pull, so the role and the words are PLACEHOLDERS (English until the
    // shell has translations).
    Item {
        id: pullAccess
        objectName: "pullAccess"
        readonly property bool locked: view.held && (view.pull?.locked ?? false)
        // Read by Qt's value interface for a progress bar.
        readonly property real value: Math.round(100 * (view.pull?.progress ?? 0))
        readonly property real minimumValue: 0
        readonly property real maximumValue: 100
        x: view.cx - view.grab
        y: view.cy - view.grab
        width: view.grab * 2
        height: width
        Accessible.role: Accessible.ProgressBar
        Accessible.name: view.pull?.label ?? ""
        Accessible.description: locked ? qsTr("Release to confirm") : qsTr("%1%").arg(value)
        Accessible.ignored: !view.held
        onLockedChanged: if (locked) Accessible.announce(qsTr("%1, release to confirm").arg(Accessible.name))
    }
}
