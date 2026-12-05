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

    // The dotted arc outside the rim by the marker (plate "Spin through contacts").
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
                startAngle: view.reel.markerAngle - 90 - 17
                sweepAngle: 34 // short, centred on the marker (maintainer, 2026-12-04)
            }
        }
    }
    // The marker: a dot held in a brace, a saddle clamped across the rim like a
    // bezel's index in its clip, with a notch either side of the dot
    // (maintainer, 2026-12-04). Hairline rim; amber only for the live dot.
    Item {
        objectName: "reelBrace"
        readonly property real unit: view.reel.radius
        // The metal's faint white hairline (the theme's rim color is too dim at this size).
        readonly property color edge: Qt.alpha(themePalette.windowText, 0.45)
        x: view.reel.center.x + unit * Math.cos(view.rad(view.reel.markerAngle))
        y: view.reel.center.y + unit * Math.sin(view.rad(view.reel.markerAngle))
        // Its x axis points out along the radius.
        rotation: view.reel.markerAngle - 90
        Rectangle { // the saddle
            anchors.centerIn: parent
            width: Math.max(12, parent.unit * 0.13)
            height: Math.max(14, parent.unit * 0.16)
            radius: width * 0.28
            color: themePalette.window
            border.color: parent.edge
            border.width: 1
            antialiasing: true
            Rectangle { // the dot's seat
                anchors.centerIn: parent
                width: parent.width * 0.62
                height: width
                radius: width / 2
                color: themePalette.base
                border.color: Qt.alpha(themePalette.windowText, 0.25)
                border.width: 1
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.56
                    height: width
                    radius: width / 2
                    color: themePalette.highlight
                }
            }
            Repeater { // the notches, above and below the dot
                model: 2
                delegate: Rectangle {
                    required property int index
                    anchors.horizontalCenter: parent?.horizontalCenter
                    y: index === 0 ? 0 : (parent?.height ?? 0) - height
                    width: Math.max(2, (parent?.width ?? 0) * 0.18)
                    height: Math.max(2, (parent?.height ?? 0) * 0.14)
                    color: Qt.alpha(themePalette.windowText, 0.45)
                }
            }
        }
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

    // The hub (rule 1.3). A marked entry with an icon shows it large with
    // "Open" under it, so people know the hub opens it (maintainer,
    // 2026-12-04); one without shows its name and the count. The icon is the
    // item's `icon`: a theme icon name, or a file's path or file: URL.
    Rectangle {
        id: hub
        readonly property string icon: view.reel.markerIcon
        readonly property bool isFile: icon.startsWith("/") || icon.startsWith("file:")
        readonly property bool hasIcon: icon !== ""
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
            opacity: view.reel.markerEnabled ? 1 : 0.4
            Item {
                objectName: "reelHubIcon"
                property string name: hub.icon
                visible: hub.hasIcon
                anchors.horizontalCenter: parent.horizontalCenter
                width: hub.width * 0.46
                height: width
                ThemeIcon {
                    anchors.fill: parent
                    visible: !hub.isFile
                    name: hub.isFile ? "" : hub.icon
                    color: themePalette.windowText
                }
                Image {
                    anchors.fill: parent
                    visible: hub.isFile
                    source: !hub.isFile ? "" : hub.icon.startsWith("/") ? "file://" + hub.icon : hub.icon
                    sourceSize: Qt.size(width * 2, height * 2)
                    fillMode: Image.PreserveAspectFit
                }
            }
            Text {
                objectName: "reelHubText"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: hub.hasIcon ? qsTr("Open") : view.reel.markerLabel
                font.bold: true
                color: themePalette.windowText
            }
            Text {
                width: parent.width
                visible: !hub.hasIcon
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
