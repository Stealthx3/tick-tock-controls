// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Back, orbiting just outside a control's rim (rules 2.7 and 2.15), with the
// artbook's return arrow (themes' glyph "tt-ret"; "‹" where it is missing).
// It orbits out from the control's place in 440 ms (220 ms authored, path a
// guess). PLACEHOLDER colors; tick-tock-themes owns the look.

import QtQuick
import org.ticktock.themes

Rectangle {
    id: back

    /// The control's center and Back's place.
    required property point from
    required property point to
    required property real radiusOfButton
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal pressed

    // A button for screen readers (decision 12); its name is marked for translation.
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Back")
    Accessible.onPressAction: back.pressed()

    property real progress: 0
    Component.onCompleted: orbitOut.start()
    NumberAnimation { id: orbitOut; target: back; property: "progress"; from: 0; to: 1; duration: 440 * back.motionScale; easing.type: Easing.OutCubic }

    x: from.x + (to.x - from.x) * progress - width / 2
    y: from.y + (to.y - from.y) * progress - height / 2
    width: radiusOfButton * 2
    height: width
    radius: width / 2
    color: themePalette.window
    border.color: themePalette.highlight

    ThemePalette { id: themePalette }
    ControlGlyph {
        anchors.centerIn: parent
        size: parent.width * 0.6
        name: "tt-ret"
        fallback: "‹"
        color: themePalette.windowText
    }
}
