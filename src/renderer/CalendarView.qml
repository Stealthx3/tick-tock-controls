// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The calendar (calendarcontroller.h): a month in the pie's place, in the
// theme's colors (Ember's, by default). The disc as wide as the music
// control's ring; the month's name over the weekday names; six weeks of
// days, today filled with the accent, the aimed day ringed; the months before
// and after at 9 and 3 o'clock; a holiday's number in the theme's holiday
// red, a dot under a day with events; what the aimed day has under the grid.
// The ring of ticks is the year's clock: twelve marks, one a month (December
// at 12 o'clock), the shown month's lit; dragging round it turns the months.
// Enter or a tap on the aimed day shows its events in place of the grid.
//
// Sizes follow the grid's cells (calendar.h), so they zoom with it. Every
// edge is anti-aliased (audit CT-01): Shapes use the curve renderer.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import org.ticktock.themes

Item {
    id: view

    required property CalendarController calendar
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

    readonly property point c: calendar.center
    readonly property real r: calendar.radius
    readonly property real zf: calendar.zoom
    readonly property real cw: calendar.cellWidth
    readonly property var tones: ActiveTheme.theme.colors
    readonly property var spec: ActiveTheme.theme.shape
    readonly property real edge: (spec.edgeWidth ?? 1.5) * zf
    readonly property real tickInner: r + (spec.ticks?.band?.from ?? 9) * zf
    readonly property real tickOuter: r + (spec.ticks?.band?.to ?? 14) * zf
    readonly property real dimmed: spec.dimmedOpacity ?? 0.34
    /// The holiday red: the theme's, else a plain one.
    readonly property color holidayRed: tones.dangerLabel ?? "#ff8a8a"
    /// The day's events in place of the grid: 0 the month, 1 the day.
    property real dayShown: calendar.dayOpen ? 1 : 0
    Behavior on dayShown {
        enabled: view.motionScale > 0
        NumberAnimation { duration: 180 * view.motionScale; easing.type: Easing.OutCubic }
    }

    // ---- The disc ----
    MorphPart {
        morph: view.morph
        begin: 0.1
        end: 0.6
        Rectangle {
            antialiasing: true
            x: view.c.x - width / 2
            y: view.c.y - height / 2
            width: view.calendar.discRadius * 2
            height: width
            radius: width / 2
            color: view.tones.surface
            border.color: view.tones.surfaceEdge
            border.width: view.edge
        }
    }

    // ---- The year's clock: twelve marks round the rim ----
    /// The shown month's place on it, turning with the reel while dragged.
    readonly property real monthAngle: (view.calendar.shownMonth % 12) * 30 + view.calendar.reelTurn
    function marks(count, r0, r1) {
        const out = []
        for (let i = 0; i < count; ++i) {
            const a = i * 2 * Math.PI / count
            out.push([Qt.point(view.c.x + r0 * Math.sin(a), view.c.y - r0 * Math.cos(a)), Qt.point(view.c.x + r1 * Math.sin(a), view.c.y - r1 * Math.cos(a))])
        }
        return out
    }
    MorphPart {
        morph: view.morph
        begin: 0.5
        end: 1
        Item {
            id: ring
            anchors.fill: parent
            readonly property bool hot: view.calendar.pressed === "rim"
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: view.tones.tickMinor ?? view.tones.tick
                    strokeWidth: (view.spec.ticks?.width ?? 1) * view.zf
                    capStyle: ShapePath.FlatCap
                    PathMultiline { paths: view.marks(60, view.tickInner, view.tickOuter) }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: view.tones.tick
                    strokeWidth: (ring.hot ? 2.5 : 2) * view.zf
                    capStyle: ShapePath.FlatCap
                    PathMultiline { paths: view.marks(12, view.tickInner - 4 * view.zf, view.tickOuter) }
                }
            }
            // The shown month's mark.
            Shape {
                id: mark
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                readonly property real a: view.monthAngle * Math.PI / 180
                readonly property real r0: view.tickInner - 6 * view.zf
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: view.tones.accent
                    strokeWidth: 4 * view.zf
                    capStyle: ShapePath.RoundCap
                    startX: view.c.x + mark.r0 * Math.sin(mark.a)
                    startY: view.c.y - mark.r0 * Math.cos(mark.a)
                    PathLine { x: view.c.x + view.tickOuter * Math.sin(mark.a); y: view.c.y - view.tickOuter * Math.cos(mark.a) }
                }
            }
        }
    }

    // ---- The month ----
    MorphPart {
        morph: view.morph
        begin: 0.35
        end: 1
        Item {
            id: month
            anchors.fill: parent
            opacity: 1 - view.dayShown
            visible: opacity > 0

            // The month's name, and the months before and after.
            Text {
                x: view.calendar.titleCenter.x - width / 2
                y: view.calendar.titleCenter.y - height / 2
                // The disc's width at the title's height, less a margin.
                width: 2 * Math.sqrt(Math.max(0, Math.pow(view.r * 0.94, 2) - Math.pow(view.calendar.titleCenter.y - view.c.y, 2)))
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: view.calendar.monthTitle
                color: view.tones.label
                font.pixelSize: view.cw * 0.46
                font.weight: Font.DemiBold
            }
            Repeater {
                model: [{ part: "previous", at: view.calendar.previousCenter, glyph: -1 }, { part: "next", at: view.calendar.nextCenter, glyph: 1 }]
                delegate: Item {
                    id: button
                    required property var modelData
                    readonly property bool down: view.calendar.pressed === modelData.part
                    x: modelData.at.x - width / 2
                    y: modelData.at.y - height / 2
                    width: view.calendar.buttonRadius * 2
                    height: width
                    Rectangle {
                        antialiasing: true
                        anchors.fill: parent
                        radius: width / 2
                        color: button.down ? view.tones.accent : view.tones.fill
                        border.color: view.tones.fillEdge
                        border.width: 1
                    }
                    // A chevron, pointing the way it turns.
                    Shape {
                        id: chevron
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        readonly property real s: button.width * 0.18
                        readonly property real g: button.modelData.glyph
                        ShapePath {
                            fillColor: "transparent"
                            strokeColor: button.down ? view.tones.accentLabel : view.tones.label
                            strokeWidth: 1.6 * view.zf
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin
                            startX: button.width / 2 - chevron.g * chevron.s * 0.5
                            startY: button.height / 2 - chevron.s
                            PathLine { x: button.width / 2 + chevron.g * chevron.s * 0.5; y: button.height / 2 }
                            PathLine { x: button.width / 2 - chevron.g * chevron.s * 0.5; y: button.height / 2 + chevron.s }
                        }
                    }
                }
            }

            // The weekday names.
            Repeater {
                model: view.calendar.weekdays.length
                delegate: Text {
                    required property int index
                    readonly property point at: view.calendar.headerCenters[index] ?? Qt.point(0, 0)
                    x: at.x - width / 2
                    y: at.y - height / 2
                    text: view.calendar.weekdays[index] ?? ""
                    color: view.tones.labelMuted
                    font.pixelSize: view.cw * 0.29
                    font.capitalization: Font.AllUppercase
                    font.letterSpacing: 0.3 * view.zf
                }
            }

            // The days. A fixed count: a new month changes what they say, in place.
            Repeater {
                model: 42
                delegate: Item {
                    id: day
                    required property int index
                    readonly property var cell: view.calendar?.cells[index] ?? ({ label: "", x: 0, y: 0, inMonth: false, today: false, aimed: false, events: 0, holiday: false })
                    readonly property bool weekend: view.calendar?.weekendColumns.includes(index % 7) ?? false
                    readonly property real size: Math.min(view.cw, view.calendar.rowHeight) * 0.9
                    x: cell.x - width / 2
                    y: cell.y - height / 2
                    width: size
                    height: size
                    opacity: cell.inMonth ? 1 : view.dimmed

                    // Today: filled with the accent.
                    Rectangle {
                        antialiasing: true
                        anchors.fill: parent
                        radius: width / 2
                        visible: day.cell.today
                        color: view.tones.accent
                    }
                    // The aimed day: ringed (with today, a ring round its fill).
                    Rectangle {
                        antialiasing: true
                        anchors.fill: parent
                        anchors.margins: day.cell.today ? -3 * view.zf : 0
                        radius: width / 2
                        visible: day.cell.aimed
                        color: day.cell.today ? "transparent" : view.tones.fill
                        border.color: view.tones.accent
                        border.width: 1.5 * view.zf
                    }
                    Text {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: day.cell.events > 0 ? -view.cw * 0.04 : 0
                        text: day.cell.label
                        color: day.cell.today ? view.tones.accentLabel
                             : day.cell.holiday ? view.holidayRed
                             : day.weekend ? view.tones.labelMuted : view.tones.label
                        font.pixelSize: view.cw * 0.4
                        font.weight: day.cell.today || day.cell.holiday ? Font.DemiBold : Font.Normal
                        font.features: { "tnum": 1 }
                    }
                    // Events: a dot under the number (red for a holiday).
                    Rectangle {
                        antialiasing: true
                        visible: day.cell.events > 0
                        width: 4 * view.zf
                        height: width
                        radius: width / 2
                        x: (parent.width - width) / 2
                        y: parent.height * 0.78
                        color: day.cell.today ? view.tones.accentLabel : day.cell.holiday ? view.holidayRed : view.tones.accent
                    }
                }
            }

            // What the aimed day has.
            Text {
                x: view.calendar.summaryCenter.x - width / 2
                y: view.calendar.summaryCenter.y - height / 2
                width: view.cw * 5.2
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: view.calendar.summary
                color: view.calendar.summaryHoliday ? view.holidayRed : view.tones.labelMuted
                font.pixelSize: view.cw * 0.34
            }
        }
    }

    // ---- The aimed day's events, in place of the month ----
    Item {
        anchors.fill: parent
        opacity: view.dayShown
        visible: opacity > 0
        Text {
            x: view.calendar.titleCenter.x - width / 2
            y: view.calendar.titleCenter.y - height / 2
            width: view.r * 1.3
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: view.calendar.dayTitle
            color: view.tones.label
            font.pixelSize: view.cw * 0.42
            font.weight: Font.DemiBold
        }
        Column {
            id: events
            readonly property int shown: 4
            x: view.c.x - width / 2
            y: view.c.y - view.r * 0.5
            width: view.r * 1.45
            spacing: view.cw * 0.22
            Repeater {
                model: view.calendar.dayEvents.slice(0, events.shown)
                delegate: Row {
                    id: event
                    required property var modelData
                    spacing: view.cw * 0.22
                    width: events.width
                    Rectangle {
                        antialiasing: true
                        width: 3 * view.zf
                        height: titleText.height + (timeText.text.length > 0 ? timeText.height : 0)
                        radius: width / 2
                        color: event.modelData.holiday ? view.holidayRed
                             : event.modelData.color.length > 0 ? event.modelData.color : view.tones.accent
                    }
                    Column {
                        width: event.width - 3 * view.zf - event.spacing
                        Text {
                            id: titleText
                            width: parent.width
                            elide: Text.ElideRight
                            text: event.modelData.title
                            color: event.modelData.holiday ? view.holidayRed : view.tones.label
                            font.pixelSize: view.cw * 0.4
                        }
                        Text {
                            id: timeText
                            width: parent.width
                            visible: text.length > 0
                            elide: Text.ElideRight
                            text: event.modelData.time
                            color: view.tones.labelMuted
                            font.pixelSize: view.cw * 0.32
                        }
                    }
                }
            }
            Text {
                width: events.width
                horizontalAlignment: Text.AlignHCenter
                visible: view.calendar.dayEvents.length === 0 || view.calendar.dayEvents.length > events.shown
                text: view.calendar.dayEvents.length === 0 ? (view.calendar.hasEvents ? qsTr("No events") : qsTr("No calendar set up"))
                                                           : qsTr("%n more", "", view.calendar.dayEvents.length - events.shown)
                color: view.tones.labelMuted
                font.pixelSize: view.cw * 0.34
            }
        }
    }

    // Back, orbiting just outside the disc (rule 2.7).
    ControlOrbit {
        morph: view.morph
        radius: view.calendar.discRadius
        from: view.calendar.center
        to: view.calendar.backCenter
        radiusOfButton: view.calendar.backRadius
        motionScale: view.motionScale
        aimed: view.backAimed
        pressed: view.backPressed
        onActivated: view.backRequested()
    }
}
