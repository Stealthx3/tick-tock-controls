// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A part of a control's view that fades in, and may grow about the control's
// centre, in its share of the morph (ControlMorph). What is in it keeps its
// place and its bindings; without a morph it is simply there.

import QtQuick

Item {
    id: part

    property var morph: null
    /// Its share of the way in, and the same for the fade alone.
    property real begin: 0.2
    property real end: 0.7
    property real fadeBegin: begin
    property real fadeEnd: end
    /// It starts at this size, about `centre`.
    property point centre: Qt.point(0, 0)
    property real grows: 1
    default property alias content: inner.data

    x: centre.x
    y: centre.y
    transformOrigin: Item.TopLeft
    opacity: morph && morph.moving ? morph.unseen : 1

    Item {
        id: inner
        x: -part.centre.x
        y: -part.centre.y
        width: part.parent ? part.parent.width : 0
        height: part.parent ? part.parent.height : 0
    }

    function play(on, ms) {
        fade.stop();
        grow.stop();
        fade.from = on ? morph.unseen : 1;
        fade.to = on ? 1 : 0;
        fade.duration = ms;
        fade.easing.bezierCurve = on ? morph.curveIn(fadeBegin, fadeEnd, "linear") : morph.curveOut(fadeBegin, fadeEnd, "linear");
        fade.start();
        if (grows !== 1) {
            grow.from = on ? grows : 1;
            grow.to = on ? 1 : grows;
            grow.duration = ms;
            grow.easing.bezierCurve = on ? morph.curveIn(begin, end, "inout") : morph.curveOut(begin, end, "inout");
            grow.start();
        }
    }
    OpacityAnimator { id: fade; target: part; easing.type: Easing.BezierSpline }
    ScaleAnimator { id: grow; target: part; easing.type: Easing.BezierSpline }
    Connections {
        target: part.morph
        function onCome() { part.play(true, part.morph.becomeMs); }
        function onGo() { part.play(false, part.morph.returnMs); }
        function onSettled() {
            fade.stop();
            grow.stop();
            part.opacity = 1;
            part.scale = 1;
        }
    }
}
