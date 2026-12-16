// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The round button on a control's orbit (ControlOrbit; rules 2.7 and 2.15):
// Back, with the artbook's return arrow (themes' glyph "tt-ret"; "‹" where it
// is missing), or the reel's More with the "tt-more" glyph.
//
// Its highlight (maintainer, 2026-12-13: "the orbits need highlight
// animations too"): aimed, it fills with the accent and its edge thickens,
// in the look's aim timing (the theme's aimFill and aimDrain, as a pie
// slice); pressed, it dips and flashes (selectFlash).
// PLACEHOLDER colors; tick-tock-themes owns the look.

import QtQuick
import org.ticktock.themes

Rectangle {
    antialiasing: true
    id: back

    property real motionScale: 1
    /// The themes' glyph, the character drawn where it is missing, and the
    /// name a screen reader reads.
    property string glyph: "tt-ret"
    property string fallback: "‹"
    property string label: qsTr("Back")
    /// Aimed (hovered, or held pressed on it) and pressed: the control's
    /// model says (ReelController's backAimed, backPressed, ...).
    property bool aimed: false
    property bool pressed: false
    /// A screen reader pressed it (a pointer goes through ControlHost).
    signal activated

    // A button for screen readers (decision 12); its name is marked for translation.
    Accessible.role: Accessible.Button
    Accessible.name: back.label
    Accessible.onPressAction: back.activated()

    height: width
    radius: width / 2
    // The look's tokens (Ember's), with the palette where a theme has none.
    readonly property var tones: ActiveTheme.theme.colors
    readonly property var timing: ActiveTheme.theme.animation
    readonly property color accent: tones.accent ?? themePalette.highlight
    readonly property color flashTone: tones.flash ?? themePalette.highlight
    function msOf(token, fallback) {
        return (timing?.[token]?.duration ?? fallback) * back.motionScale
    }
    property real aim: aimed ? 1 : 0
    Behavior on aim {
        enabled: back.motionScale > 0
        NumberAnimation { duration: back.aimed ? back.msOf("aimFill", 120) : back.msOf("aimDrain", 180); easing.type: Easing.OutCubic }
    }
    property real press: pressed ? 1 : 0
    Behavior on press {
        enabled: back.motionScale > 0
        NumberAnimation { duration: back.msOf("selectFlash", 180) / 2; easing.type: Easing.OutCubic }
    }
    color: Qt.tint(Qt.tint(themePalette.window, Qt.alpha(back.accent, 0.3 * back.aim)), Qt.alpha(back.flashTone, 0.45 * back.press))
    border.color: Qt.tint(themePalette.light, Qt.alpha(back.accent, back.aim))
    border.width: 1 + back.aim // whole pixels at rest and aimed (audit CT-21)
    scale: 1 + 0.08 * back.aim - 0.1 * back.press

    ThemePalette { id: themePalette }
    ControlGlyph {
        anchors.centerIn: parent
        size: parent.width * 0.6
        name: back.glyph
        fallback: back.fallback
        color: themePalette.windowText
    }
}
