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

    /// The host's look (tick-tock-themes' ThemedLook), when it has one. Its
    /// feedback player then plays the controls' sounds too, with the host's
    /// volume, levels and mute: one player and one gate for rule 1.18 (audit
    /// CT-26, themes TH-02), and no second preload of every theme sound.
    property var look: null
    /// Without a look: the controls' own player is silent while this is true
    /// (a host binds its rule 1.18 gate here).
    property bool soundMuted: false

    /// What sounds each step: its tick() once per step, the theme's ratchet
    /// where the motion studies have a haptic tick (maintainer, 2026-12-04);
    /// and, where it has play(), the detent dial's "detent" and the pull's
    /// "notch" (themes TH-04), else the tick: the look's player, else the
    /// controls' own.
    readonly property var sound: tickSound ? tickSound : look && look.sounds ? look.sounds : ownSounds.item
    /// Set to use another player in place of those (a test puts a spy here).
    property var tickSound: null

    Loader {
        id: ownSounds
        active: !(root.look && root.look.sounds)
        sourceComponent: FeedbackSounds {
            theme: ActiveTheme.theme
            muted: root.soundMuted
        }
    }
    // The theme's own events, kept to the tick's pace (FeedbackSounds
    // limits only "tick" to one per TickIntervalMs).
    property var lastPlayed: ({})
    /// Every control sound follows the Controls volume under the All sounds
    /// master (tick-tock-themes#116), on the host look's player too, which
    /// is set to the pies' category.
    readonly property string soundCategory: "controls"
    function soundStep(control) {
        const s = root.sound
        if (!s)
            return
        const event = control === "detent-dial" ? "detent" : control === "pull" ? "notch" : ""
        if (event !== "" && typeof s.play === "function") {
            const now = Date.now()
            if (now - (lastPlayed[event] ?? -1e9) < 28)
                return
            if (s.play(event, root.soundCategory)) {
                lastPlayed[event] = now
                return
            }
        }
        s.tick(root.soundCategory)
    }
    // ControlHost reports each notch, reel step, hue, softness and pad step,
    // and the pull locking: never movement between them.
    Connections {
        target: root.host
        function onTicked(control: string, direction: int) {
            root.soundStep(control)
        }
    }

    /// The look that draws the pie under these controls, and with it the tick
    /// ring round the reel: the host's `look`, else that of the PieView beside
    /// this layer for the same pie.
    readonly property var pieLook: {
        if (root.look) {
            return root.look
        }
        const siblings = root.parent ? root.parent.children : []
        for (let i = 0; i < siblings.length; ++i) {
            const view = siblings[i]
            if (view.lookItem && root.host && view.controller === root.host.pie) {
                return view.lookItem
            }
        }
        return null
    }
    // The ring is drawn with the control: at its eased zoom and place, frame
    // by frame (tick-tock-themes' controlRingZoom and controlRingCenter, the
    // latter in the pie's coordinates). With no control open both go back to
    // "not set", which leaves the ring to the pie: 0, and undefined. Whether a
    // look has them is asked by name, never by value: the centre is undefined
    // until it is set. An older look has neither and is left alone.
    Binding {
        target: root.pieLook
        property: "controlRingZoom"
        value: root.host && root.host.controlActive ? root.host.shownZoom : 0
        when: root.pieLook !== null && "controlRingZoom" in root.pieLook
        restoreMode: Binding.RestoreNone
    }
    Binding {
        target: root.pieLook
        property: "controlRingCenter"
        value: root.host && root.host.controlActive ? Qt.point(root.host.shownCenter.x - root.host.origin.x, root.host.shownCenter.y - root.host.origin.y) : undefined
        when: root.pieLook !== null && "controlRingCenter" in root.pieLook
        restoreMode: Binding.RestoreNone
    }

    // A control zooms as the pie does: the theme's zoom motion at the
    // effects' speed, run by the host, which holds the eased value.
    readonly property var zoomMotion: ActiveTheme.theme.animation.zoom ?? null
    Binding {
        target: root.host
        property: "zoomMs"
        value: Math.round((root.zoomMotion?.duration ?? 240) * root.motionScale)
        when: root.host !== null
    }
    Binding {
        target: root.host
        property: "zoomCurve"
        value: root.zoomMotion?.curve ?? []
        when: root.host !== null
    }

    /// The model for one control type's view: the open control, else the
    /// one of that type folding away, else nothing.
    function shown(open: var, type: string): var {
        if (open) {
            return [open];
        }
        return root.host.closing && root.host.closingType === type ? [root.host.closing] : [];
    }

    // The controls work in the intents' coordinates; draw them on the pie's screen.
    Item {
        x: -root.host.origin.x
        y: -root.host.origin.y
        width: root.width
        height: root.height

        // A model of the one open control: its view goes with it. A control
        // that has just closed stays as host.closing while its view folds
        // into the hub (ControlFold), then goes too.
        Repeater {
            model: root.shown(root.host.dial && !root.host.dial.detent ? root.host.dial : null, "dial")
            delegate: DialView {
                id: dialView
                required property var modelData
                width: root.width
                height: root.height
                dial: modelData
                motionScale: root.motionScale
                backOrigin: root.host.backOrigin
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                onMuteRequested: dialView.modelData.toggleMute()
                ControlAccess {
                    control: dialView.modelData
                    active: dialView.modelData !== root.host.closing
                    label: dialView.modelData.title
                    text: dialView.modelData.valueText
                    value: dialView.modelData.fraction * 100
                    stepSize: dialView.modelData.stepPercent
                    onIncrease: root.host.step(1)
                    onDecrease: root.host.step(-1)
                }
                opacity: 1 - dialFold.progress
                transform: [
                    ControlFold {
                        id: dialFold
                        control: dialView.modelData
                        folding: dialView.modelData === root.host.closing
                        authoredMs: 180
                        motionScale: root.motionScale
                        onDone: root.host.folded()
                    },
                    ControlShift {
                        from: dialView.modelData === root.host.closing ? root.host.closingShift : root.host.shift
                        folding: dialView.modelData === root.host.closing
                        foldProgress: dialFold.progress
                        motionScale: root.motionScale
                    },
                    ControlPlace {
                        scale: dialView.modelData === root.host.closing ? root.host.closingScale : root.host.shownScale
                        offset: dialView.modelData === root.host.closing ? root.host.closingOffset : root.host.shownOffset
                    }
                ]
            }
        }
        Repeater {
            model: root.shown(root.host.dial && root.host.dial.detent ? root.host.dial : null, "detent-dial")
            delegate: DetentDialView {
                id: detentView
                required property var modelData
                width: root.width
                height: root.height
                dial: modelData
                motionScale: root.motionScale
                backOrigin: root.host.backOrigin
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess {
                    control: detentView.modelData
                    active: detentView.modelData !== root.host.closing
                    label: detentView.modelData.title
                    text: detentView.modelData.valueText
                    value: detentView.modelData.fraction * 100
                    stepSize: 100 / Math.max(1, detentView.modelData.stopCount - 1)
                    onIncrease: root.host.step(1)
                    onDecrease: root.host.step(-1)
                }
                opacity: 1 - detentFold.progress
                transform: [
                    ControlFold {
                        id: detentFold
                        control: detentView.modelData
                        folding: detentView.modelData === root.host.closing
                        authoredMs: 180
                        motionScale: root.motionScale
                        onDone: root.host.folded()
                    },
                    ControlShift {
                        from: detentView.modelData === root.host.closing ? root.host.closingShift : root.host.shift
                        folding: detentView.modelData === root.host.closing
                        foldProgress: detentFold.progress
                        motionScale: root.motionScale
                    },
                    ControlPlace {
                        scale: detentView.modelData === root.host.closing ? root.host.closingScale : root.host.shownScale
                        offset: detentView.modelData === root.host.closing ? root.host.closingOffset : root.host.shownOffset
                    }
                ]
            }
        }
        Repeater {
            model: root.shown(root.host.colorWheel, "color-wheel")
            delegate: ColorWheelView {
                id: wheelView
                required property var modelData
                width: root.width
                height: root.height
                wheel: modelData
                motionScale: root.motionScale
                backOrigin: root.host.backOrigin
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess { // two values: hue and softness (rule 2.13)
                    control: wheelView.modelData
                    active: wheelView.modelData !== root.host.closing
                    role: Accessible.Grouping
                    label: wheelView.modelData.title
                    ControlAccess {
                        nested: true
                        control: wheelView.modelData
                        active: wheelView.modelData !== root.host.closing
                        role: Accessible.Slider
                        label: qsTr("Hue")
                        text: Math.round(wheelView.modelData.hue) + "°"
                        value: wheelView.modelData.hue
                        maximumValue: 360
                        stepSize: 5
                        onIncrease: root.host.step(1)
                        onDecrease: root.host.step(-1)
                    }
                    ControlAccess {
                        nested: true
                        control: wheelView.modelData
                        active: wheelView.modelData !== root.host.closing
                        role: Accessible.Slider
                        label: qsTr("Softness")
                        text: Math.round(wheelView.modelData.saturation * 100) + "%"
                        value: wheelView.modelData.saturation * 100
                        stepSize: 10
                        onIncrease: root.host.step2(1)
                        onDecrease: root.host.step2(-1)
                    }
                }
                opacity: 1 - wheelFold.progress
                transform: [
                    ControlFold {
                        id: wheelFold
                        control: wheelView.modelData
                        folding: wheelView.modelData === root.host.closing
                        authoredMs: 180
                        motionScale: root.motionScale
                        onDone: root.host.folded()
                    },
                    ControlShift {
                        from: wheelView.modelData === root.host.closing ? root.host.closingShift : root.host.shift
                        folding: wheelView.modelData === root.host.closing
                        foldProgress: wheelFold.progress
                        motionScale: root.motionScale
                    },
                    ControlPlace {
                        scale: wheelView.modelData === root.host.closing ? root.host.closingScale : root.host.shownScale
                        offset: wheelView.modelData === root.host.closing ? root.host.closingOffset : root.host.shownOffset
                    }
                ]
            }
        }
        Repeater {
            model: root.shown(root.host.hubPad, "hub-pad")
            delegate: HubPadView {
                id: padView
                required property var modelData
                width: root.width
                height: root.height
                pad: modelData
                motionScale: root.motionScale
                backOrigin: root.host.backOrigin
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess { // two values (rule 2.16)
                    control: padView.modelData
                    active: padView.modelData !== root.host.closing
                    role: Accessible.Grouping
                    label: padView.modelData.title
                    ControlAccess {
                        nested: true
                        control: padView.modelData
                        active: padView.modelData !== root.host.closing
                        role: Accessible.Slider
                        // Named by the direction that raises it (the binding's word).
                        label: padView.modelData.padTop.length > 0 ? padView.modelData.padTop : qsTr("First value")
                        text: padView.modelData.valueText
                        value: padView.modelData.fraction * 100
                        stepSize: padView.modelData.stepPercent
                        onIncrease: root.host.step(1)
                        onDecrease: root.host.step(-1)
                    }
                    ControlAccess {
                        nested: true
                        control: padView.modelData
                        active: padView.modelData !== root.host.closing
                        role: Accessible.Slider
                        label: padView.modelData.padRight.length > 0 ? padView.modelData.padRight : qsTr("Second value")
                        text: padView.modelData.valueText2
                        value: padView.modelData.fraction2 * 100
                        stepSize: padView.modelData.stepPercent2
                        onIncrease: root.host.step2(1)
                        onDecrease: root.host.step2(-1)
                    }
                }
                opacity: 1 - padFold.progress
                transform: [
                    ControlFold {
                        id: padFold
                        control: padView.modelData
                        folding: padView.modelData === root.host.closing
                        authoredMs: 180
                        motionScale: root.motionScale
                        onDone: root.host.folded()
                    },
                    ControlShift {
                        from: padView.modelData === root.host.closing ? root.host.closingShift : root.host.shift
                        folding: padView.modelData === root.host.closing
                        foldProgress: padFold.progress
                        motionScale: root.motionScale
                    },
                    ControlPlace {
                        scale: padView.modelData === root.host.closing ? root.host.closingScale : root.host.shownScale
                        offset: padView.modelData === root.host.closing ? root.host.closingOffset : root.host.shownOffset
                    }
                ]
            }
        }
        Repeater {
            model: root.shown(root.host.reel, "reel")
            delegate: ReelView {
                id: reelView
                required property var modelData
                width: root.width
                height: root.height
                reel: modelData
                motionScale: root.motionScale
                backOrigin: root.host.backOrigin
                onBackRequested: root.host.back()
                onMoreRequested: root.host.more()
                onOpenRequested: root.host.select()
                ControlAccess { // a list; its names are the items (ReelView)
                    control: reelView.modelData
                    active: reelView.modelData !== root.host.closing
                    role: Accessible.List
                    label: reelView.modelData.title
                    text: reelView.modelData.markerLabel
                }
                opacity: 1 - reelFold.progress
                transform: [
                    ControlFold {
                        id: reelFold
                        control: reelView.modelData
                        folding: reelView.modelData === root.host.closing
                        authoredMs: 220
                        motionScale: root.motionScale
                        onDone: root.host.folded()
                    },
                    ControlShift {
                        from: reelView.modelData === root.host.closing ? root.host.closingShift : root.host.shift
                        folding: reelView.modelData === root.host.closing
                        foldProgress: reelFold.progress
                        motionScale: root.motionScale
                    },
                    ControlPlace {
                        scale: reelView.modelData === root.host.closing ? root.host.closingScale : root.host.shownScale
                        offset: reelView.modelData === root.host.closing ? root.host.closingOffset : root.host.shownOffset
                    }
                ]
            }
        }
        Repeater {
            model: root.shown(root.host.music, "music")
            delegate: MusicView {
                id: musicView
                required property var modelData
                width: root.width
                height: root.height
                music: modelData
                motionScale: root.motionScale
                backOrigin: root.host.backOrigin
                active: musicView.modelData !== root.host.closing // it is its own group for screen readers
                opacity: 1 - musicFold.progress
                transform: [
                    ControlFold {
                        id: musicFold
                        control: musicView.modelData
                        folding: musicView.modelData === root.host.closing
                        authoredMs: 180
                        motionScale: root.motionScale
                        onDone: root.host.folded()
                    },
                    ControlShift {
                        from: musicView.modelData === root.host.closing ? root.host.closingShift : root.host.shift
                        folding: musicView.modelData === root.host.closing
                        foldProgress: musicFold.progress
                        motionScale: root.motionScale
                    },
                    ControlPlace {
                        scale: musicView.modelData === root.host.closing ? root.host.closingScale : root.host.shownScale
                        offset: musicView.modelData === root.host.closing ? root.host.closingOffset : root.host.shownOffset
                    }
                ]
            }
        }
        // A slice pulled past the rim (rule 2.14): over the pie, which stays.
        Repeater {
            model: root.host.pullSlice ? [root.host.pullSlice] : []
            delegate: PullView {
                required property var modelData
                // The engine's PieController, untyped here: this module does not link the engine.
                readonly property var pie: root.host.pie
                // The last level and its index, from one read of the levels.
                readonly property var lastLevel: {
                    const levels = pie ? pie.levels : []
                    return levels.length > 0 ? { level: levels[levels.length - 1], index: levels.length - 1 } : null
                }
                width: root.width
                height: root.height
                pull: modelData
                // The pie's turn toward the pointer, easing back after (pie-engine#104).
                // An engine that turns the ring by a transform keeps the turn
                // out of the levels, in ringTurn (ringTurnTransform, for the
                // level ringTurnLevel); an older engine has neither property.
                turn: (lastLevel?.level.rotation ?? 0)
                      + (pie && pie.ringTurnTransform === true && lastLevel && pie.ringTurnLevel === lastLevel.index ? (pie.ringTurn ?? 0) : 0)
                motionScale: root.motionScale
            }
        }
        // A control type this host does not know (from a newer menu): its name and Back.
        Rectangle {
            antialiasing: true
            // The engine's PieController, untyped here: this module does not link the engine.
            readonly property var pie: root.host.pie
            // The levels are read only while an unknown control is up: they
            // change on every move of a turning pie.
            readonly property bool unknown: root.host.controlActive && root.host.dial === null && root.host.reel === null && root.host.colorWheel === null && root.host.hubPad === null && root.host.music === null
            readonly property var lv: unknown && pie && pie.levels.length > 0 ? pie.levels[pie.levels.length - 1] : null
            visible: unknown && lv !== null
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
