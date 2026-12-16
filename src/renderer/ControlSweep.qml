// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A part of a control unrolling both ways round from the chosen slice
// (tick-tock-themes' MorphSweep), there only while the morph is under way
// (ControlMorph). It covers `part`, an item in the same place, meanwhile.

import QtQuick
import org.ticktock.themes

Loader {
    id: holder

    property var morph: null
    required property Item part
    required property point center
    required property real radius
    /// As MorphSweep's.
    property vector2d opens: Qt.vector2d(-1, 0)
    property vector2d begins: Qt.vector2d(-1, -1)
    property vector2d ends: Qt.vector2d(0, 0)
    property vector2d grows: Qt.vector2d(0, 0)
    property real hole: 0

    active: morph !== null && morph.moving && morph.from !== null
    sourceComponent: MorphSweep {
        part: holder.part
        center: holder.center
        radius: holder.radius
        angle: holder.morph?.angle ?? 0
        halfFrom: holder.morph?.halfSpan ?? 180
        opens: holder.opens
        begins: holder.begins
        ends: holder.ends
        grows: holder.grows
        hole: holder.hole
        opacity: holder.morph?.unseen ?? 1 // till it comes
        becomeMs: holder.morph?.becomeMs ?? 320
        returnMs: holder.morph?.returnMs ?? 360
        Component.onCompleted: cover()
    }
    Connections {
        target: holder.morph
        function onCome() {
            if (holder.item) {
                holder.item.opacity = 1;
                holder.item.become();
            }
        }
        function onGo() {
            if (holder.item) {
                holder.item.opacity = 1;
                holder.item.giveBack();
            }
        }
    }
}
