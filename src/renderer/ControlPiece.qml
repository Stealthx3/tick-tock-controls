// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The chosen slice becoming the control's accent part (tick-tock-themes'
// MorphPiece), there only while the morph is under way (ControlMorph). The
// view puts it where that part is drawn, says where it ends (`rest`, a sector,
// or `bar`), and shows the part itself while there is no `morph.moving`.

import QtQuick
import org.ticktock.themes

Loader {
    id: holder

    property var morph: null
    /// The control's place and size in the view.
    required property point center
    required property real radius
    required property real hubRadius
    /// As MorphPiece's.
    property vector4d rest: Qt.vector4d(0, 0, 0, 0)
    property vector4d bar: Qt.vector4d(0, 0, 0, 0)
    property vector2d moves: Qt.vector2d(0, 1)
    property vector3d fades: Qt.vector3d(0, 1, 1)
    property real drawnScale: 1

    active: morph !== null && morph.moving && morph.from !== null
    sourceComponent: MorphPiece {
        opacity: holder.morph?.unseen ?? 1 // the ring has the slice till it comes
        theme: ActiveTheme.theme
        center: holder.center
        controlRadius: holder.radius
        controlHubRadius: holder.hubRadius
        rest: holder.rest
        bar: holder.bar
        moves: holder.moves
        fades: holder.fades
        drawnScale: holder.drawnScale
        from: holder.morph?.levelAt(holder.center, holder.radius) ?? null
        slice: holder.morph?.slice ?? null
        zoom: holder.morph && holder.morph.from ? holder.morph.zoom * holder.radius / holder.morph.from.radius : 1
        gatherMs: holder.morph?.gatherMs ?? 200
        becomeMs: holder.morph?.becomeMs ?? 320
        returnMs: holder.morph?.returnMs ?? 360
    }
    Connections {
        target: holder.morph
        function onCome(elapsed) {
            if (holder.item) {
                holder.item.opacity = 1;
                holder.item.become(elapsed);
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
