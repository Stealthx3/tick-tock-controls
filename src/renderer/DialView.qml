// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M3): the endless dial (rule 2.9; plates pp. 38
// to 40). The whole dial turns, one tick mark per step; the hub shows the
// value and what it belongs to above a short bar with a handle; Mute sits on
// the rim at the bottom; Back orbits just outside the rim. No radial progress
// bar: the dial is endless. System palette only; tick-tock-themes owns the look.
//
// Timings at the default half-speed look (motion studies, "Dial: volume"):
// each tick turns the dial in 120 ms (PLACEHOLDER).
//
// With the morph, the chosen slice turns level and drops into the hub as the
// bar, and the ridges appear both ways round from it.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes
import "levels.js" as Levels

Item {
    id: view

    required property DialController dial
    property real motionScale: 1
    /// How it comes out of the pie and goes back (ControlStage); null: it is
    /// simply there.
    property var morph: null
    readonly property bool morphing: morph !== null && morph.moving
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested
    /// Back under the pointer, and held pressed on it (ControlHost).
    property bool backAimed: false
    property bool backPressed: false
    /// A screen reader pressed Mute.
    signal muteRequested

    ThemePalette { id: themePalette }

    /// Radial strokes for PathMultiline: count of them from r0 to r1 round
    /// (cx, cy), the first at start degrees clockwise from 12 o'clock, every
    /// step degrees.
    function spokes(cx, cy, r0, r1, count, start, step) {
        const out = []
        for (let i = 0; i < count; ++i) {
            const a = (start + i * step) * Math.PI / 180
            const s = Math.sin(a), c = Math.cos(a)
            out.push([Qt.point(cx + r0 * s, cy - r0 * c), Qt.point(cx + r1 * s, cy - r1 * c)])
        }
        return out
    }

    // The fixed rim, and inside it the knurled knob body, which turns as a
    // whole with the value (plate "turn the volume"; rule 2.9).
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
        Rectangle {
            antialiasing: true
            x: view.dial.center.x - width / 2
            y: view.dial.center.y - height / 2
            width: view.dial.radius * 2
            height: width
            radius: width / 2
            color: themePalette.base
            border.color: themePalette.light
            border.width: 1 // whole pixels stay crisp at 1x (CT-21)
        }
    }
    MorphPart {
        morph: view.morph
        begin: 0
        end: 1
        fadeBegin: 0.1
        fadeEnd: 0.6
        centre: view.dial.center
        grows: 1 / 0.84 // from the rim
        Rectangle {
            antialiasing: true
            x: view.dial.center.x - width / 2
            y: view.dial.center.y - height / 2
            width: disc.width
            height: width
            radius: width / 2
            color: themePalette.button
            border.color: themePalette.light
            border.width: 2
        }
    }
    Item {
        id: ridges
        width: view.width
        height: view.height
        Item {
            id: disc
            x: view.dial.center.x - width / 2
            y: view.dial.center.y - height / 2
            width: view.dial.radius * 1.68
            height: width
            rotation: view.dial.rotation
            Behavior on rotation { NumberAnimation { id: turning; duration: 120 * view.motionScale; easing.type: Easing.OutCubic } }

            readonly property real inner: view.dial.hubRadius + view.dial.radius * 0.04
            readonly property real outer: width / 2 * 0.98

            // The trail: fainter copies of the knurl just behind, while turning.
            Repeater {
                model: [{ lag: 5, alpha: 0.12 }, { lag: 2.5, alpha: 0.2 }, { lag: 0, alpha: 1 }]
                delegate: Item {
                    id: layer
                    required property var modelData
                    anchors.fill: parent
                    rotation: -modelData.lag
                    visible: modelData.lag === 0 || turning.running
                    // A ridge every 6°: one per step (GUESS). One curve-rendered
                    // path for all sixty, so every ridge is anti-aliased and the
                    // same weight at any angle (audit CT-01).
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeWidth: 1.5
                            strokeColor: layer.modelData.lag === 0 ? themePalette.mid : themePalette.highlight
                            fillColor: "transparent"
                            capStyle: ShapePath.FlatCap
                            PathMultiline { paths: view.spokes(disc.width / 2, disc.height / 2, disc.inner, disc.outer, 60, 0, 6) }
                        }
                        opacity: layer.modelData.alpha
                    }
                }
            }
        }
    }
    ControlSweep {
        morph: view.morph
        part: ridges
        center: view.dial.center
        radius: view.dial.radius
        begins: Qt.vector2d(0.1, 0.55)
        ends: Qt.vector2d(0.45, 0.95)
        grows: Qt.vector2d(disc.outer, disc.inner)
    }

    // The hub: value, label and the bar.
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
        Rectangle {
            antialiasing: true
            id: hub
            x: view.dial.center.x - width / 2
            y: view.dial.center.y - height / 2
            width: view.dial.hubRadius * 2
            height: width
            radius: width / 2
            color: themePalette.window
            border.color: themePalette.highlight
            border.width: 2
            MorphPart {
                morph: view.morph
                begin: 0.6
                end: 1
                Column {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.1
                    width: parent.width * 0.9
                    ControlGlyph { // what the value is (plates pp. 38 to 40)
                        anchors.horizontalCenter: parent.horizontalCenter
                        size: view.dial.hubRadius * 0.3
                        visible: view.dial.bindingId === "output-volume" || view.dial.bindingId === "media-volume"
                        objectName: "dialVolumeGlyph"
                        name: view.dial.available ? Levels.volumeGlyph(view.dial.value, view.dial.muted) : "tt-volume"
                        color: themePalette.windowText
                    }
                    Text {
                        objectName: "dialHubValue"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        // Unavailable: a dash, and the words on the smaller line
                        // below, where they fit (audit CT-31: "Not ava…").
                        text: view.dial.available ? view.dial.valueText : "—"
                        font.bold: true
                        font.pixelSize: Math.max(11, view.dial.hubRadius * 0.38)
                        color: themePalette.windowText
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        objectName: "dialHubLabel"
                        text: view.dial.available ? view.dial.label : qsTr("Not available")
                        font.pixelSize: Math.max(9, view.dial.hubRadius * 0.2)
                        // Shrinks to fit before it elides, whatever the font (CT-31).
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 7
                        color: themePalette.placeholderText
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
    Item { // the bar
        id: bar
        x: view.dial.barLeft
        y: view.dial.barY - height / 2
        width: view.dial.barRight - view.dial.barLeft
        height: 4
        opacity: view.dial.available ? 1 : 0.35
        Rectangle {
            antialiasing: true
            visible: !view.morphing // the chosen slice, till then
            anchors.fill: parent
            radius: 2
            color: themePalette.highlight
        }
        MorphPart {
            morph: view.morph
            begin: 0.7
            end: 1
            Rectangle { // its handle
                antialiasing: true
                width: 12; height: 12; radius: 6
                x: view.dial.fraction * parent.width - width / 2
                y: parent.height / 2 - height / 2
                color: themePalette.window
                border.color: themePalette.highlight
                border.width: 2
            }
        }
    }

    ControlPiece {
        morph: view.morph
        center: view.dial.center
        radius: view.dial.radius
        hubRadius: view.dial.hubRadius
        bar: Qt.vector4d(bar.x + bar.width / 2 - view.dial.center.x, view.dial.barY - view.dial.center.y, bar.width, bar.height)
        moves: Qt.vector2d(0.1, 0.85)
        fades: Qt.vector3d(0.5, 1, bar.opacity)
    }

    // Mute, on the rim at the bottom (plate p. 39).
    MorphPart {
        morph: view.morph
        begin: 0.6
        end: 1
        Rectangle {
            antialiasing: true
            visible: view.dial.hasMute
            Accessible.role: Accessible.Button
            Accessible.name: view.dial.muteLabel.length > 0 ? view.dial.muteLabel : qsTr("Mute")
            Accessible.checkable: true
            Accessible.checked: view.dial.muted
            Accessible.ignored: !visible
            Accessible.onPressAction: view.muteRequested()
            x: view.dial.muteCenter.x - width / 2
            y: view.dial.muteCenter.y - height / 2
            width: view.dial.muteRadius * 2
            height: width
            radius: width / 2
            color: view.dial.muted ? themePalette.highlight : themePalette.window
            border.color: themePalette.mid
            ControlGlyph {
                anchors.centerIn: parent
                size: parent.width * 0.55
                name: "tt-mute"
                fallback: "×"
                color: view.dial.muted ? themePalette.highlightedText : themePalette.windowText
            }
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    ControlOrbit {
        morph: view.morph
        radius: view.dial.radius
        from: view.dial.center
        to: view.dial.backCenter
        radiusOfButton: view.dial.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
