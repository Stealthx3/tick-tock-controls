// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One of the theme's glyphs by name (rule 1.13), or a text fallback where the
// icon theme has none.

import QtQuick
import org.ticktock.themes

Item {
    id: glyph

    property string name
    property string fallback
    property color color
    property real size: 24

    implicitWidth: size
    implicitHeight: size

    ThemeIcon {
        id: icon
        anchors.fill: parent
        name: glyph.name
        color: glyph.color
        visible: valid
    }
    Text {
        anchors.centerIn: parent
        visible: !icon.valid
        text: glyph.fallback
        font.pixelSize: glyph.size
        color: glyph.color
    }
}
