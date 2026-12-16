// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A part of a control's view that swings to its place round the control's
// centre, staying upright, in its share of the morph (ControlMorph): a reel's
// names from the marker, Back from the chosen slice. Its content is drawn
// about (0, 0), which is `place`. Without a morph it is simply there.

import QtQuick

Item {
    id: part

    property var morph: null
    property real begin: 0.2
    property real end: 0.7
    property real fadeBegin: begin
    property real fadeEnd: end
    property string shape: "out"
    /// The control's centre, and where the content's middle is.
    property point centre: Qt.point(0, 0)
    property point place: Qt.point(0, 0)
    /// It starts this many degrees round from its place, and this much nearer
    /// the centre (as a share of its distance).
    property real swing: 0
    property real nearer: 0
    default property alias content: upright.data

    x: centre.x
    y: centre.y
    transformOrigin: Item.TopLeft
    opacity: morph && morph.moving ? morph.unseen : 1

    Item {
        id: slide
        Item {
            id: upright
            x: part.place.x - part.centre.x
            y: part.place.y - part.centre.y
            transformOrigin: Item.TopLeft
        }
    }

    function play(on, ms) {
        stop();
        const curve = on ? morph.curveIn(begin, end, shape) : morph.curveOut(begin, end, shape);
        const way = (animator, away) => {
            if (away === 0)
                return;
            animator.from = on ? away : 0;
            animator.to = on ? 0 : away;
            animator.duration = ms;
            animator.easing.bezierCurve = curve;
            animator.start();
        };
        way(round, swing);
        way(back, -swing);
        way(slideX, -nearer * upright.x);
        way(slideY, -nearer * upright.y);
        fade.from = on ? morph.unseen : 1;
        fade.to = on ? 1 : 0;
        fade.duration = ms;
        fade.easing.bezierCurve = on ? morph.curveIn(fadeBegin, fadeEnd, "linear") : morph.curveOut(fadeBegin, fadeEnd, "linear");
        fade.start();
    }
    function stop() {
        for (const animator of [round, back, slideX, slideY, fade])
            animator.stop();
    }
    RotationAnimator { id: round; target: part; easing.type: Easing.BezierSpline }
    RotationAnimator { id: back; target: upright; easing.type: Easing.BezierSpline }
    XAnimator { id: slideX; target: slide; easing.type: Easing.BezierSpline }
    YAnimator { id: slideY; target: slide; easing.type: Easing.BezierSpline }
    OpacityAnimator { id: fade; target: part; easing.type: Easing.BezierSpline }
    Connections {
        target: part.morph
        function onCome() { part.play(true, part.morph.becomeMs); }
        function onGo() { part.play(false, part.morph.returnMs); }
        function onSettled() {
            part.stop();
            part.rotation = upright.rotation = 0;
            slide.x = slide.y = 0;
            part.opacity = 1;
        }
    }
}
