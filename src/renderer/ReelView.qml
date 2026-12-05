// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PLACEHOLDER LOOK (milestone M3): the A to Z reel (rule 2.15; plates pp. 38
// and 45). Names spin along the rim past a marker band; letters sit on the
// inner ring, dimmed where no name starts with them; the hub names the item at
// the marker and how many there are; Back orbits just outside the rim. System
// palette only; tick-tock-themes owns the look.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property ReelController reel
    property real motionScale: 1
    /// A screen reader pressed Back (a pointer goes through ControlHost).
    signal backRequested

    ThemePalette { id: themePalette }

    // The animation speed reaches the reel's letter spin and settling.
    Binding {
        target: view.reel
        property: "motionScale"
        value: view.motionScale
        when: view.reel !== null
    }

    function rad(deg) { return (deg - 90) * Math.PI / 180 }
    readonly property real nameRadius: reel.radius * 0.785

    Rectangle { // the disc
        x: view.reel.center.x - width / 2
        y: view.reel.center.y - height / 2
        width: view.reel.radius * 2
        height: width
        radius: width / 2
        color: themePalette.button
        border.color: themePalette.mid
    }

    // The marker wedge at its fixed place, inside the rim.
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: themePalette.highlight
            strokeColor: "transparent"
            PathAngleArc {
                centerX: view.reel.center.x; centerY: view.reel.center.y
                radiusX: view.reel.radius * 0.97; radiusY: radiusX
                startAngle: view.reel.markerAngle - 90 - 7
                sweepAngle: 14
            }
            PathAngleArc {
                moveToStart: false
                centerX: view.reel.center.x; centerY: view.reel.center.y
                radiusX: view.reel.radius * 0.6; radiusY: radiusX
                startAngle: view.reel.markerAngle - 90 + 7
                sweepAngle: -14
            }
        }
    }

    // The dotted arc outside the rim by the marker, and the marker's button
    // on the rim (plate "Spin through contacts").
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "transparent"
            strokeColor: themePalette.highlight
            strokeWidth: 2
            strokeStyle: ShapePath.DashLine
            dashPattern: [2, 2]
            PathAngleArc {
                centerX: view.reel.center.x; centerY: view.reel.center.y
                radiusX: view.reel.radius * 1.08; radiusY: radiusX
                startAngle: view.reel.markerAngle - 90 - 50
                sweepAngle: 100
            }
        }
    }
    Rectangle {
        visible: !view.reel.hasIcons // the bead stands there instead
        x: view.reel.center.x + view.reel.radius * Math.cos(view.rad(view.reel.markerAngle)) - width / 2
        y: view.reel.center.y + view.reel.radius * Math.sin(view.rad(view.reel.markerAngle)) - height / 2
        width: Math.max(12, view.reel.radius * 0.13)
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.windowText
        border.width: 2
        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.3
            height: width
            radius: width / 2
            color: themePalette.windowText
        }
    }

    // The bead with the marked item's icon, just outside the rim at the marker.
    ReelBead {
        objectName: "reelBead"
        visible: view.reel.hasIcons
        width: view.reel.radius * 40 / 150
        height: width
        readonly property real out: view.reel.radius + width / 2
        x: view.reel.center.x + out * Math.cos(view.rad(view.reel.markerAngle)) - width / 2
        y: view.reel.center.y + out * Math.sin(view.rad(view.reel.markerAngle)) - height / 2
        icon: view.reel.markerIcon
        motionScale: view.motionScale
    }

    // The names along the rim.
    // The delegates below may outlive the control by a moment as it closes,
    // so they read it null-safe.
    Repeater {
        model: view.reel.names
        delegate: Text {
            required property var modelData
            readonly property real a: view.rad(modelData.angle)
            x: (view.reel?.center.x ?? 0) + view.nameRadius * Math.cos(a) - width / 2
            y: (view.reel?.center.y ?? 0) + view.nameRadius * Math.sin(a) - height / 2
            width: (view.reel?.radius ?? 0) * 0.34 // upright (plate "Spin through contacts")
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: modelData.label
            opacity: modelData.enabled ? 1 : 0.35
            font.bold: modelData.atMarker
            color: modelData.atMarker ? themePalette.highlightedText : themePalette.buttonText
            // A list item for screen readers, the marked one selected (decision 12).
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.label
            Accessible.selectable: true
            Accessible.selected: modelData.atMarker
        }
    }

    // The letters on the inner ring.
    Repeater {
        model: view.reel.letters
        delegate: Text {
            required property var modelData
            readonly property bool current: modelData.letter === String(view.reel?.markerLabel ?? "").charAt(0).toUpperCase()
            x: modelData.x - width / 2
            y: modelData.y - height / 2
            text: modelData.letter
            opacity: modelData.present ? 1 : 0.3
            font.pixelSize: 11
            font.bold: current
            color: current ? themePalette.highlight : themePalette.buttonText
        }
    }

    // The hub: the name at the marker (rule 1.3) and the count.
    Rectangle {
        x: view.reel.center.x - width / 2
        y: view.reel.center.y - height / 2
        width: view.reel.hubRadius * 2
        height: width
        radius: width / 2
        color: themePalette.window
        border.color: themePalette.highlight
        border.width: 2
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.85
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: view.reel.markerLabel
                font.bold: true
                color: themePalette.windowText
                opacity: view.reel.markerEnabled ? 1 : 0.4
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: view.reel.count
                font.pixelSize: 10
                color: themePalette.placeholderText
            }
        }
    }

    // Back, orbiting just outside the rim (rule 2.7).
    ControlBack {
        from: view.reel.center
        to: view.reel.backCenter
        radiusOfButton: view.reel.backRadius
        motionScale: view.motionScale
        onPressed: view.backRequested()
    }
}
