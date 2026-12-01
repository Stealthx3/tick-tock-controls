// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A closing control folds into its hub (rule 2.7; motion studies, "Dial:
// volume": "Back: the dial folds into the hub and the pie's slices bloom
// back"; "Reel": "the reel folds back into its hub once the name is
// chosen"). Set as a control view's transform; the view fades with
// `progress`. The pie's slices blooming back belong to the engine.
//
// PLACEHOLDER timings, the motion studies' guesses doubled for the default
// half-speed look: the dial folds in 360 ms (180 ms authored); the reel in
// 440 ms (220 ms authored). The detent dial, the color wheel and the hub pad
// fold as the dial does, and the reel the same way on Back (interpretation:
// the studies show only those two). The motion itself (straight in, ease-in)
// is a guess.

import QtQuick

Scale {
    id: fold

    /// The controller: its center, hubRadius (or the hub pad's padRadius) and radius.
    required property var control
    /// True once the control has closed: the fold runs once.
    property bool folding: false
    /// Authored duration in ms, before motionScale.
    property real authoredMs: 180
    /// 1 is the default half-speed look (twice the authored time); 0 turns it off.
    property real motionScale: 1
    /// 0 open, 1 folded into the hub.
    property real progress: 0
    signal done

    readonly property real hub: control ? (control.hubRadius !== undefined ? control.hubRadius : control.padRadius) : 0
    readonly property real ratio: control && control.radius > 0 ? Math.min(1, hub / control.radius) : 1

    origin.x: control ? control.center.x : 0
    origin.y: control ? control.center.y : 0
    xScale: 1 - fold.progress * (1 - fold.ratio)
    yScale: fold.xScale

    function start() {
        if (motionScale <= 0) {
            progress = 1;
            Qt.callLater(fold.done); // not while the view is still being made
            return;
        }
        anim.start();
    }
    onFoldingChanged: if (folding) start()
    Component.onCompleted: if (folding) start()

    readonly property NumberAnimation anim: NumberAnimation {
        target: fold
        property: "progress"
        from: 0
        to: 1
        duration: fold.authoredMs * 2 * fold.motionScale
        easing.type: Easing.InCubic
        onFinished: fold.done()
    }
}
