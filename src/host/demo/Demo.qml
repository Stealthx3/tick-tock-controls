// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The pie, the controls and the input layer put together the way a host does
// (src/renderer/controlhost.h). The menu opens at the centre at start and on
// every context summon (right-click, press and hold).

import QtQuick
import QtQuick.Window
import org.ticktock.pieengine
import org.ticktock.input
import org.ticktock.controls
import org.ticktock.controls.desktop
import org.ticktock.themes

Window {
    id: window
    visible: true
    visibility: Window.FullScreen
    title: "tick-tock-controls-demo"
    color: palette.window

    SystemPalette { id: palette }

    required property string menu
    /// TICKTOCK_PULL_LOG=1: every frame of a held pull is logged as "TT
    /// pullframe <ms> <stretch> <drawn> <notch> <snapped> <shake> <shown>
    /// <peak>" (shown: the stretch the view draws; peak: the last pulse's
    /// offset as set), what the end-to-end test of the pull's feel reads
    /// (test-pull-feel.sh).
    property bool pullLog: false
    function summon(x, y, mode, held) {
        if (!pie.summonJson(menu, x, y, mode, false, held)) {
            console.log("TT error", pie.lastError)
        }
    }

    PieController { id: pie; screen: Qt.rect(0, 0, window.width, window.height) }
    ControlHost {
        id: controls
        pie: pie
        OutputVolume { id: volume }
        ScreenBrightness { id: brightness }
        MemoryBinding { id: demoSwitch; bindingId: "demo-switch"; hasToggle: true }
        onTicked: (control, direction) => console.log("TT tick", control, direction)
        // The reel's More orbit: a real host opens the item's context pie here.
        moreEnabled: true
        onMoreRequested: (menuIndex, at) => console.log("TT more", menuIndex, Math.round(at.x), Math.round(at.y))
    }

    // The active theme's look, Ember by default, as every shipped host draws
    // the pie (home-search, context-pies, the Table, notifications).
    PieView { anchors.fill: parent; controller: pie; look: ActiveTheme.look }
    ControlLayer { anchors.fill: parent; host: controls; motionScale: AnimationSpeed.motionScale }
    PieInputArea {
        id: input
        anchors.fill: parent
        controller: controls
        focus: true
        onSummonRequested: (kind, x, y, held, mode) => window.summon(x, y, mode, held)
    }

    Connections {
        target: pie
        function onActivated(path, actionType, actionArgs) {
            console.log("TT activated", path.join("/"), actionType)
            if (actionType === "demo.close") {
                Qt.quit()
            }
        }
        function onClosed(reason) { console.log("TT closed", reason) }
        function onToggled(path, checked, binding) { console.log("TT flip", path.join("/"), checked) }
    }
    property bool lastPull: false
    Connections {
        target: controls
        function onChanged() {
            // A slice pulled past the rim, for profiling (TICKTOCK_FRAME_LOG).
            const pulling = controls.pullSlice !== null && controls.pullSlice.held
            if (pulling !== window.lastPull) {
                window.lastPull = pulling
                console.log("TT pull", pulling ? "on" : "off")
            }
            const type = controls.activeType
            if (type !== window.lastType) {
                window.lastType = type
                console.log("TT control", type === "" ? "none" : type, controls.activeTitle)
                if (type === "reel" && controls.reel) {
                    // Where the letters' band lies, for the end-to-end test's touches.
                    const r = controls.reel
                    console.log("TT reelgeom", r.center.x.toFixed(1), r.center.y.toFixed(1), ((r.letterBandInner + r.letterBandOuter) / 2).toFixed(1))
                    for (const l of r.letters) {
                        console.log("TT letter", l.letter, l.present ? "present" : "empty", l.angle.toFixed(2))
                    }
                }
            }
        }
    }
    property string lastType: ""
    property bool lastScrub: false
    // Frames drawn while a scrub runs, for the e2e test's log: a window that
    // draws none gets its touch moves only at the lift (Qt Quick sends them
    // with the next frame).
    property int scrubFrames: 0
    onFrameSwapped: if (lastScrub) ++scrubFrames
    property string lastMarker: ""
    Connections {
        target: controls.reel
        ignoreUnknownSignals: true
        function onLetterLanded(letter, text, tapped) { console.log("TT landed", text, tapped ? "tap" : "scrub") }
        function onChanged() {
            const r = controls.reel
            if (r.scrubbing !== window.lastScrub) {
                window.lastScrub = r.scrubbing
                console.log("TT scrub", r.scrubbing ? "on" : "off", r.aimedLetterText)
                if (!r.scrubbing)
                    console.log("TT scrubframes", window.scrubFrames)
                window.scrubFrames = 0
            }
            if (!r.moving && r.markerLabel !== window.lastMarker) {
                window.lastMarker = r.markerLabel
                console.log("TT marker", r.markerLabel)
            }
        }
    }
    Connections {
        target: volume
        function onChanged() { console.log("TT volume", volume.value.toFixed(2), volume.toggled ? "muted" : "unmuted", volume.label) }
    }

    // Open the menu once the window fills the screen, at its centre.
    Timer {
        interval: 50
        repeat: true
        running: true
        onTriggered: {
            if (window.width !== Screen.width || window.height !== Screen.height || !window.active) {
                return
            }
            running = false
            window.summon(window.width / 2, window.height / 2, PieController.NodeChain, false)
            console.log("TT ready", window.width, window.height, pie.levels.length > 0 ? pie.levels[0].x + "," + pie.levels[0].y : "",
                        pie.levels.length > 0 ? pie.levels[0].radius : "")
        }
    }

    // The pull, frame by frame (pullLog): the stretch the pointer makes, the
    // stretch drawn (the resistance), and the red highlight's sideways offset
    // (the shake), as shown.
    function findNamed(item, name) {
        if (item.objectName === name)
            return item
        for (let i = 0; i < item.children.length; ++i) {
            const found = findNamed(item.children[i], name)
            if (found)
                return found
        }
        return null
    }
    property var pullHighlight: null
    Connections {
        target: window.pullLog ? window : null
        function onFrameSwapped() {
            const p = controls.pullSlice
            if (!p || !p.held) {
                window.pullHighlight = null
                return
            }
            if (!window.pullHighlight)
                window.pullHighlight = window.findNamed(window.contentItem, "pullHighlight")
            const h = window.pullHighlight
            const shift = h && h.transform.length > 0 ? h.transform[0] : null
            const view = h && h.parent ? h.parent.parent : null // PullView
            console.log("TT pullframe", Date.now(), p.stretch.toFixed(2), p.drawn.toFixed(2), p.notch.toFixed(2), p.locked ? 1 : 0,
                        shift ? Math.hypot(shift.x, shift.y).toFixed(2) : "0", view ? view.shown.toFixed(2) : "-1",
                        view ? view.shakePeak.toFixed(2) : "0")
        }
    }
}
