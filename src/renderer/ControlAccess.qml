// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A control as a screen reader sees it (decision 12, 2026-12-01; the pie
// engine's convention, tick-tock-pie-engine docs/accessibility.md, "For
// tick-tock-controls"). ControlLayer puts one over each open control:
// - dials and detent dials: a Dial named by the slice's label, valueText as
//   its description, the value as a share of the range (0 to 100);
// - the reel: a List named by its title (its names are list items, ReelView);
// - the color wheel and the hub pad: a group of two values (nested ones).
// Increase and decrease do what the keys do. A value or marker change is
// announced as the engine announces the aim: "name, description"; while it
// keeps changing (a spin, a fast turn) only the last one, once it rests for
// a moment (audit CT-11).
//
// Back and Mute are buttons in the views themselves.

import QtQuick

Item {
    id: access

    /// The controller: its center and radius place this item over it.
    property var control: null
    property int role: Accessible.Dial
    property string label
    property string text
    property real value: 0
    property real minimumValue: 0
    property real maximumValue: 100
    property real stepSize: 1
    /// False for a closing control's view: it says nothing.
    property bool active: true
    /// Inside another ControlAccess (a group's values): it covers its parent,
    /// which is already placed over the control (audit CT-10).
    property bool nested: false
    signal increase
    signal decrease

    x: nested || !control ? 0 : control.center.x - control.radius
    y: nested || !control ? 0 : control.center.y - control.radius
    width: control ? control.radius * 2 : 0
    height: width

    Accessible.role: role
    Accessible.name: label
    Accessible.description: text
    Accessible.focusable: role !== Accessible.Grouping
    Accessible.ignored: !active
    // Increase and decrease (audit CT-36). Qt lists them itself for a
    // slider and then calls these functions; a dial needs the attached
    // handlers, which a slider must not have too (it listed them twice); a
    // group has neither.
    function accessibleIncreaseAction() { access.increase() }
    function accessibleDecreaseAction() { access.decrease() }

    property bool ready: false
    function say(what) {
        if (ready && active && what.length > 0) {
            Accessible.announce(what);
        }
    }
    // The last text, once it has rested (PLACEHOLDER: 300 ms).
    Timer {
        id: settle
        interval: 300
        onTriggered: access.say(access.text)
    }
    onTextChanged: if (ready) settle.restart()
    Component.onCompleted: {
        if (role === Accessible.Dial) {
            Accessible.increaseAction.connect(access.increase);
            Accessible.decreaseAction.connect(access.decrease);
        }
        ready = true;
        if (role !== Accessible.Grouping) {
            say(text.length > 0 ? label + ", " + text : label);
        }
    }
}
