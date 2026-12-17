// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One kind of control in the pie's place: it makes the control's view, brings
// it in, takes it out again, and keeps it for as long as that takes.
//
//     ControlStage {
//         id: dialStage
//         stack: root; open: root.host.dial
//         view: DialView { dial: dialStage.control; morph: dialStage.morph; ... }
//     }
//
// **The way in** (the morph approved by the maintainer, 2026-12-16;
// tick-tock-pie-engine docs/looks.md, "The morph to a control"). The host has
// the control's model from the first moment, so input works throughout. Its
// view is made one frame after the choice, since the pie's gather goes on
// while this thread is busy only once such a frame is out; it is drawn once
// next to unseen, so that its text and pictures are ready; then the engine is
// told (controlReady), the pie's ring gives way, and the view's parts come in
// (ControlMorph). Any input finishes it at once: the host settles the engine,
// and that arrives here.
//
// **The way out:** Back plays it backwards, into the slice. A control that
// closes with the whole pie folds into its hub (motion studies, "the reel
// folds back into its hub once the name is chosen").
//
// Where the look has no ring for it (petals, a list, an older engine), where a
// control comes in from another one (the music control's volume dial), and with
// effects off: a cross-fade of 120 ms, the motion study's, and no movement.

import QtQuick
import org.ticktock.themes

Item {
    id: stage

    /// The ControlLayer it is in: its host, size, speed and look.
    required property var stack
    readonly property ControlHost host: stack.host
    readonly property real motionScale: stack.motionScale
    readonly property var look: stack.pieLook
    width: stack.width
    height: stack.height
    /// The kind's control that is open in the host, or null.
    property var open: null
    property Component view: null
    /// Authored time of the fold into the hub, in ms; twice that at the
    /// default half-speed look. PLACEHOLDER, the motion studies' guess.
    property real foldMs: 180

    /// The control its view shows: the open one, or the one going.
    property var control: null
    readonly property bool leaving: phase === ControlStage.Leaving
    readonly property ControlMorph morph: ControlMorph {}
    readonly property Item item: loader.item

    enum Phase { Nothing, Choosing, Making, Coming, There, Leaving }
    property int phase: ControlStage.Nothing
    /// It comes out of the pie's ring, and not by a cross-fade.
    property bool rides: false

    /// PieController.ControlState, untyped here: this module does not link the engine.
    readonly property int stateWaiting: 1
    readonly property int stateReady: 2
    readonly property int stateSettled: 3
    readonly property int crossFadeMs: 120
    function engineState() { return host.pie?.controlState ?? stateSettled; }
    function msOf(key, standard) {
        // The look's own, so that both take the same time.
        return Math.max(1, typeof look?.morphMs === "function" ? look.morphMs(key, standard) : Math.round(standard * motionScale));
    }

    onOpenChanged: {
        if (open && open === control && leaving && !closes)
            comeBack(); // back before it had faded out (the music control, under its volume dial or players)
        else if (open && open !== control)
            arrive();
        else if (!open && control && !leaving)
            leave(); // it is under another one (the music control), not closed
    }
    Connections {
        target: stage.host
        function onClosingChanged() {
            if (stage.control && stage.host.closing === stage.control) {
                if (!stage.leaving)
                    stage.leave();
            } else if (stage.leaving && stage.closes) {
                stage.drop(); // the host has let it go: another one opened
            }
        }
    }
    Connections {
        target: stage.host.pie
        ignoreUnknownSignals: true // an engine before controlState
        function onControlStateChanged() {
            if (stage.phase === ControlStage.Nothing || stage.leaving || stage.phase === ControlStage.There)
                return;
            if (stage.engineState() === stage.stateReady)
                stage.come();
            else if (stage.engineState() === stage.stateSettled)
                stage.settle();
        }
    }

    Connections {
        target: stage.look
        ignoreUnknownSignals: true // an older look
        function onRingDrawnChanged() {
            // Later: left in the middle, the look ends one motion and begins the next.
            if (stage.leaving && stage.morph.moving && !stage.look.ringDrawn)
                Qt.callLater(stage.goneWithRing);
        }
    }

    function arrive() {
        const instead = control !== null && !leaving; // a new one of the same: the list of players changed
        drop();
        control = open;
        if (instead) {
            settle();
            return;
        }
        const from = host.openedFrom, waiting = engineState() === stateWaiting;
        const slice = waiting && from.slices ? from.slices.find(s => s.chosen === true) : undefined;
        // The look starts by the same event, before or after this one: ask it
        // what it will do, not what it does.
        rides = motionScale > 0 && slice !== undefined && typeof look?.ringFits === "function" && look.ringFits(from, slice);
        if (!rides) {
            // Nothing moves meanwhile: the view can be made at once.
            phase = ControlStage.Making;
            content.opacity = morph.unseen;
            loader.active = true;
            gate.wait();
            return;
        }
        morph.from = from;
        morph.slice = slice;
        morph.zoom = host.pie.zoom;
        morph.gatherMs = msOf("controlGather", 200);
        morph.becomeMs = msOf("controlBecome", 320);
        morph.returnMs = msOf("controlReturn", 360);
        phase = ControlStage.Choosing;
        gate.wait();
    }
    /// When the pie's ring began to move, by the stage's clock.
    property real began: 0
    FrameGate {
        id: gate
        item: stage
        onPassed: {
            if (stage.phase === ControlStage.Choosing) {
                stage.began = Date.now() - since();
                stage.phase = ControlStage.Making;
                stage.morph.moving = true;
                content.opacity = stage.morph.unseen;
                loader.active = true;
                wait();
            } else if (stage.phase === ControlStage.Making) {
                const token = ActiveTheme.theme.animation.controlBecome;
                const early = stage.rides ? (token?.delay ?? 130) * stage.morph.becomeMs / (token?.duration ?? 320) - (Date.now() - stage.began) : 0;
                if (early > 0) {
                    soon.interval = early;
                    soon.start();
                } else {
                    stage.ready();
                }
            }
        }
    }
    Timer { id: soon; onTriggered: stage.ready() }
    /// The view is there: the pie gives way to it.
    function ready() {
        if (engineState() === stateWaiting)
            host.pie.controlReady(); // come(), by the engine's word
        else
            come();
    }
    function come() {
        soon.stop();
        gate.cancel();
        phase = ControlStage.Coming;
        content.opacity = 1;
        if (rides) {
            const elapsed = Date.now() - began, start = morph.grownAt(elapsed, 0), curve = morph.growthIn(elapsed);
            travel(host.shift, morph.from.radius / control.radius, start, 1, morph.becomeMs, curve);
            morph.come(elapsed);
            over.interval = morph.becomeMs + 16;
        } else {
            fade.from = morph.unseen;
            fade.to = 1;
            fade.duration = crossFadeMs;
            fade.start();
            over.interval = crossFadeMs + 16;
        }
        over.start();
    }
    /// Its control is shown again while it fades out under another one: it
    /// fades back in from where it is.
    function comeBack() {
        halt();
        phase = ControlStage.Coming;
        fade.from = content.opacity;
        fade.to = 1;
        fade.duration = crossFadeMs;
        fade.start();
        over.interval = crossFadeMs + 16;
        over.start();
    }
    /// All there at once, wherever it was.
    function settle() {
        halt();
        phase = ControlStage.There;
        loader.active = true;
        morph.settled();
        morph.moving = false;
        rest();
    }

    /// Its control has closed, or another one is over it.
    property bool closes: false
    function leave() {
        const was = phase;
        halt();
        phase = ControlStage.Leaving;
        closes = host.closing === control;
        if (was === ControlStage.Choosing || was === ControlStage.Making) {
            gone(); // never seen: the pie's ring goes back by itself
        } else if (closes && !host.open) {
            if (motionScale > 0)
                foldIn();
            else
                gone();
        } else if (closes && rides && motionScale > 0) {
            morph.settled(); // from its end, as the pie's ring does
            morph.moving = true;
            travel(host.closingShift, morph.from.radius / (control.radius * host.closingScale), 1, 0, morph.returnMs, morph.growthOut());
            morph.go();
            // It goes with the pie's ring (goneWithRing); the timer is for a
            // look that never says so.
            over.interval = morph.returnMs + 200;
            over.start();
        } else {
            fade.from = content.opacity;
            fade.to = 0;
            fade.duration = crossFadeMs;
            fade.start();
            over.interval = crossFadeMs + 16;
            over.start();
        }
    }
    function foldIn() {
        morph.settled();
        morph.moving = false;
        const ms = foldMs * 2 * motionScale, hub = control.hubRadius ?? control.padRadius ?? 0;
        fade.from = 1;
        fade.to = 0;
        fade.duration = ms;
        fade.easing.bezierCurve = morph.curveIn(0, 1, "in");
        fade.start();
        grow.from = 1;
        grow.to = control.radius > 0 ? Math.min(1, hub / control.radius) : 1;
        grow.duration = ms;
        grow.easing.bezierCurve = morph.curveIn(0, 1, "in");
        grow.start();
        over.interval = ms;
        over.start();
    }
    function goneWithRing() {
        if (leaving && morph.moving && !look.ringDrawn)
            gone();
    }
    function gone() {
        const closed = closes;
        drop();
        if (closed)
            Qt.callLater(host.folded); // not while the host is still closing it
    }
    /// The view first, then what it shows.
    function drop() {
        halt();
        loader.active = false;
        rest();
        phase = ControlStage.Nothing;
        control = null;
        closes = false;
        morph.moving = false;
        morph.from = null;
        morph.slice = null;
    }
    Timer {
        id: over
        onTriggered: {
            if (stage.leaving)
                stage.gone();
            else if (stage.engineState() === stage.stateReady)
                stage.host.pie.settleControl(); // settle(), by the engine's word
            else
                stage.settle();
        }
    }
    function halt() {
        for (const running of [soon, over, fade, glideX, glideY, grow])
            running.stop();
        gate.cancel();
        fade.easing.bezierCurve = morph.curveIn(0, 1, "linear");
    }
    function rest() {
        glider.x = glider.y = 0;
        grower.scale = 1;
        content.opacity = 1;
    }

    /// The whole view between the pie's place and size and its own, with the
    /// ring (MorphRing): `share` of the way from there, 0 at the pie's.
    function travel(shift, size, from, to, ms, curve) {
        const way = (animator, at) => {
            animator.from = at(from);
            animator.to = at(to);
            animator.duration = ms;
            animator.easing.bezierCurve = curve;
            animator.start();
        };
        if (shift.x !== 0)
            way(glideX, g => shift.x * (1 - g));
        if (shift.y !== 0)
            way(glideY, g => shift.y * (1 - g));
        if (Math.abs(size - 1) > 0.001)
            way(grow, g => size + (1 - size) * g);
    }
    XAnimator { id: glideX; target: glider; easing.type: Easing.BezierSpline }
    YAnimator { id: glideY; target: glider; easing.type: Easing.BezierSpline }
    ScaleAnimator { id: grow; target: grower; easing.type: Easing.BezierSpline }
    OpacityAnimator { id: fade; target: content; easing.type: Easing.BezierSpline }

    Item {
        id: content
        width: stage.width
        height: stage.height
        transform: ControlPlace { // last of all: where the zoom has it
            scale: stage.leaving && stage.closes ? stage.host.closingScale : stage.host.shownScale
            offset: stage.leaving && stage.closes ? stage.host.closingOffset : stage.host.shownOffset
        }
        Item {
            id: glider
            Item {
                id: grower
                x: stage.control?.center?.x ?? 0
                y: stage.control?.center?.y ?? 0
                transformOrigin: Item.TopLeft
                Loader {
                    id: loader
                    x: -grower.x
                    y: -grower.y
                    width: stage.width
                    height: stage.height
                    active: false
                    sourceComponent: stage.view
                }
            }
        }
    }
}
