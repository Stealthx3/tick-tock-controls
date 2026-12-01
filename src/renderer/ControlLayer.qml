// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M3): draws the control open in the pie's place,
// over the engine's PieView, in the system palette. The real look belongs to
// tick-tock-themes; do not design here. Put it above PieView and below the
// input area.

pragma ComponentBehavior: Bound

import QtQuick
import org.ticktock.themes

Item {
    id: root

    required property ControlHost host
    /// Effects speed: 1 is the default half-speed look; 0 turns animation off.
    property real motionScale: 1

    // The controls work in the intents' coordinates; draw them on the pie's screen.
    Item {
        x: -root.host.origin.x
        y: -root.host.origin.y
        width: root.width
        height: root.height

        // A model of the one open control: its view goes with it, and is never
        // left looking at a control that has closed.
        Repeater {
            model: root.host.dial && !root.host.dial.detent ? [root.host.dial] : []
            delegate: DialView {
                required property var modelData
                width: root.width
                height: root.height
                dial: modelData
                motionScale: root.motionScale
            }
        }
        Repeater {
            model: root.host.dial && root.host.dial.detent ? [root.host.dial] : []
            delegate: DetentDialView {
                required property var modelData
                width: root.width
                height: root.height
                dial: modelData
                motionScale: root.motionScale
            }
        }
        Repeater {
            model: root.host.colorWheel ? [root.host.colorWheel] : []
            delegate: ColorWheelView {
                required property var modelData
                width: root.width
                height: root.height
                wheel: modelData
                motionScale: root.motionScale
            }
        }
        Repeater {
            model: root.host.hubPad ? [root.host.hubPad] : []
            delegate: HubPadView {
                required property var modelData
                width: root.width
                height: root.height
                pad: modelData
                motionScale: root.motionScale
            }
        }
        Repeater {
            model: root.host.reel ? [root.host.reel] : []
            delegate: ReelView {
                required property var modelData
                width: root.width
                height: root.height
                reel: modelData
                motionScale: root.motionScale
            }
        }
        // A slice pulled past the rim (rule 2.14): over the pie, which stays.
        Repeater {
            model: root.host.pullSlice ? [root.host.pullSlice] : []
            delegate: PullView {
                required property var modelData
                width: root.width
                height: root.height
                pull: modelData
                motionScale: root.motionScale
            }
        }
        // A control type this host does not know (from a newer menu): its name and Back.
        Rectangle {
            // The engine's PieController, untyped here: this module does not link the engine.
            readonly property var pie: root.host.pie
            readonly property var lv: pie && pie.levels.length > 0 ? pie.levels[pie.levels.length - 1] : null
            visible: root.host.controlActive && root.host.dial === null && root.host.reel === null && root.host.colorWheel === null && root.host.hubPad === null && lv !== null
            x: lv ? lv.x + root.host.origin.x - width / 2 : 0
            y: lv ? lv.y + root.host.origin.y - height / 2 : 0
            width: lv ? lv.radius * 2 : 0
            height: width
            radius: width / 2
            color: themePalette.window
            border.color: themePalette.mid
            Text {
                anchors.centerIn: parent
                horizontalAlignment: Text.AlignHCenter
                text: root.host.activeTitle + "\n(" + root.host.activeType + ": not known here; Esc goes back)"
                color: themePalette.windowText
            }
        }
    }

    ThemePalette { id: themePalette }
}
