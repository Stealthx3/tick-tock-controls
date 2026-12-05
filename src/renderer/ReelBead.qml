// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The bead at 3 o'clock on the A to Z reel (maintainer, 2026-12-04): the
// marker on the rim, a small round disc with the icon of the item at the marker,
// crossfading as the reel steps. The icon is the slice's `icon`: a theme icon
// name, or a file's path or file: URL. PLACEHOLDER size: 44 px (about the
// notification bead's 40) at the reel's plain size (radius 150), scaling with
// the reel.

pragma ComponentBehavior: Bound

import QtQuick
import org.ticktock.themes

Rectangle {
    id: bead

    property string icon
    property real motionScale: 1

    radius: width / 2
    color: themePalette.window
    border.color: themePalette.highlight
    border.width: 2

    ThemePalette { id: themePalette }

    // Two faces taking turns, for the crossfade.
    property bool second: false
    property string firstName
    property string secondName
    function swap() {
        if ((second ? secondName : firstName) === icon) {
            return
        }
        if (second) {
            firstName = icon
        } else {
            secondName = icon
        }
        second = !second
    }
    onIconChanged: swap()
    Component.onCompleted: firstName = icon

    component Face: Item {
        id: face
        property string name
        property bool current
        readonly property bool isFile: name.startsWith("/") || name.startsWith("file:")
        anchors.fill: parent
        anchors.margins: parent.width * 0.16
        opacity: current ? 1 : 0
        // PLACEHOLDER: 60 ms authored, doubled for the default half-speed look.
        Behavior on opacity { NumberAnimation { duration: 120 * bead.motionScale } }
        ThemeIcon {
            anchors.fill: parent
            visible: !face.isFile
            name: face.isFile ? "" : face.name
            color: themePalette.windowText
        }
        Image {
            anchors.fill: parent
            visible: face.isFile
            source: !face.isFile ? "" : face.name.startsWith("/") ? "file://" + face.name : face.name
            sourceSize: Qt.size(width * 2, height * 2)
            fillMode: Image.PreserveAspectFit
        }
    }
    Face { name: bead.firstName; current: !bead.second }
    Face { name: bead.secondName; current: bead.second }
}
