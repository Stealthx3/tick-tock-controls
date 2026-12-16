// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What a control's view needs to know of the morph it comes in and goes out
// with (approved by the maintainer, 2026-12-16; tick-tock-pie-engine
// docs/looks.md, "The morph to a control"). ControlStage has one per control
// and drives it; the view hands it to its parts:
//
// - ControlPiece: the chosen slice becoming the control's accent part;
// - ControlSweep: a drawing unrolling both ways round from that slice;
// - MorphPart, MorphSwing: whatever else fades, grows or swings into place.
//
// Each part names its share of the way in, 0 to 1; on the way out it plays the
// same backwards. They use Animator types alone, so they go on while this
// thread is busy.

import QtQuick

QtObject {
    id: morph

    /// Under way: from the view's making until the control is there, and as it
    /// goes back. Parts that only stand in meanwhile are there only then.
    property bool moving: false
    /// The pie's level, its chosen slice and its zoom, as the engine has them.
    property var from: null
    property var slice: null
    property real zoom: 1
    /// The person's speed included. PLACEHOLDER: the motion study's, approved
    /// as shown; ControlStage gives the look's own.
    property int gatherMs: 200
    property int becomeMs: 320
    property int returnMs: 360
    /// What a part shows before its turn: next to nothing, but drawn, so that
    /// its text and icons are ready when it moves.
    readonly property real unseen: 0.004

    /// The control comes, `elapsed` ms after the choice.
    signal come(real elapsed)
    /// Back into the slice.
    signal go
    /// It is all there, at once.
    signal settled

    /// The chosen slice's middle (degrees clockwise from 12) and half its span.
    readonly property real angle: slice ? slice.center : 0
    readonly property real halfSpan: from && from.slices.length > 0 ? from.span / from.slices.length / 2 : 180
    /// How far it is from there to `angle`, the short way round: -180 to 180.
    function awayFrom(angle) {
        const d = (angle - morph.angle) % 360;
        return d > 180 ? d - 360 : d < -180 ? d + 360 : d;
    }
    /// The pie's level as it lies in a control of `radius` about `center`:
    /// ControlStage moves and scales the whole view from the pie's place.
    function levelAt(center, radius) {
        if (!from)
            return null;
        const k = radius / from.radius;
        return Object.assign({}, from, { x: center.x, y: center.y, radius: radius, hubRadius: from.hubRadius * k,
                                         innerRadius: from.innerRadius * k, anchorRadius: (from.anchorRadius ?? 0) * k });
    }

    // ---- the parts' easing curves, for an animator over the whole way ----
    readonly property var _shapes: ({
        "linear": [[1 / 3, 1 / 3, 2 / 3, 2 / 3, 1, 1]],
        "out": [[1 / 3, 1, 2 / 3, 1, 1, 1]], // out-cubic
        "in": [[1 / 3, 0, 2 / 3, 0, 1, 1]],
        "inout": [[1 / 6, 0, 1 / 3, 0, 0.5, 0.5], [2 / 3, 1, 5 / 6, 1, 1, 1]]
    })
    function _curve(begin, end, shape) {
        const out = [], span = Math.max(0.001, end - begin);
        if (begin > 0)
            out.push(begin / 3, 0, begin * 2 / 3, 0, begin, 0);
        for (const s of _shapes[shape])
            for (let i = 0; i < 6; i += 2)
                out.push(Math.min(1, begin + s[i] * span), s[i + 1]);
        if (end < 1)
            out.push(end + (1 - end) / 3, 1, end + (1 - end) * 2 / 3, 1, 1, 1);
        return out;
    }
    /// Over `becomeMs`, moving in its share of it.
    function curveIn(begin, end, shape) {
        return _curve(Math.max(0, begin), Math.min(1, end), shape);
    }
    /// Over `returnMs`: the same backwards, in the first 70 % of it (the study's).
    function curveOut(begin, end, shape) {
        return _curve(0.7 * (1 - Math.min(1, end)), 0.7 * (1 - Math.max(0, begin)), shape === "out" ? "in" : shape);
    }

    // ---- the whole control's way from the pie's place and size ----
    // growth() of tick-tock-themes' shaders/morph.glsl, which moves the ring.
    function _ease(t) { return t < 0.5 ? 4 * t * t * t : 1 - Math.pow(2 - 2 * t, 3) / 2; }
    function grownAt(elapsed, share) {
        return _ease(Math.min(1, (elapsed + share * becomeMs) / Math.max(1, gatherMs)) * 0.45 + share * 0.55);
    }
    function _smooth(value) {
        // A curve through `value` in eight pieces, from 0 to 1.
        const n = 8, first = value(0), all = value(1) - first, at = t => (value(t) - first) / all, out = [];
        const slope = t => (at(Math.min(1, t + 0.005)) - at(Math.max(0, t - 0.005))) / (Math.min(1, t + 0.005) - Math.max(0, t - 0.005));
        for (let i = 0; i < n; ++i) {
            const a = i / n, b = (i + 1) / n, h = 1 / n / 3;
            out.push(a + h, at(a) + slope(a) * h, b - h, at(b) - slope(b) * h, b, i === n - 1 ? 1 : at(b));
        }
        return out;
    }
    function growthIn(elapsed) {
        return _smooth(t => grownAt(elapsed, t));
    }
    function growthOut() {
        const part = (u, a, b) => Math.min(1, Math.max(0, (u - a) / (b - a)));
        return _smooth(t => -_ease(part(1 - t, 0, 0.5) * 0.45 + part(1 - t, 0.3, 1) * 0.55));
    }
}
