// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A control near a screen edge moves just far enough to stay whole on screen
// (the engine moves it; open point 11), and the move is animated (maintainer
// decision 2026-12-01). Set as a control view's transform after its
// ControlFold: an opening view glides from the pie's place to its own, and a
// closing one glides back as it folds, so the pie blooms back where it was.
// The input is at the control's own place from the start.
//
// PLACEHOLDER timing and motion: 400 ms (200 ms authored, doubled for the
// default half-speed look), ease-out. The documents do not draw this move.

import QtQuick

Translate {
    id: shift

    /// From the control's centre to the pie's place (ControlHost.shift).
    property point from: Qt.point(0, 0)
    /// The fold's progress while closing: 0 open, 1 folded.
    property real foldProgress: 0
    /// True for a closing view: it glides back, and does not glide in.
    property bool folding: false
    property real authoredMs: 200
    /// 1 is the default half-speed look (twice the authored time); 0 turns it off.
    property real motionScale: 1
    /// 1 at the pie's place, 0 at the control's.
    property real away: 0

    x: from.x * Math.max(away, foldProgress)
    y: from.y * Math.max(away, foldProgress)

    property bool glided: false
    function glide() {
        if (glided || folding || (from.x === 0 && from.y === 0)) {
            return;
        }
        glided = true; // once, when it opens
        if (motionScale <= 0) {
            return;
        }
        away = 1;
        arrive.start();
    }
    Component.onCompleted: glide()
    onFromChanged: glide()

    readonly property NumberAnimation arrive: NumberAnimation {
        target: shift
        property: "away"
        from: 1
        to: 0
        duration: shift.authoredMs * 2 * shift.motionScale
        easing.type: Easing.OutCubic
    }
}
