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
        if (control === "pull")
            endSlide() // the snap's own sound takes over
        // A volume ticks with the volume's own fine glass tick wherever it is
        // turned: the Timepiece's wheel, a dial bound to a volume, the music
        // control's volume (maintainer, 2026-12-17).
        const volume = control === "music-volume"
            || (control === "dial" && root.host && root.host.dial && /-volume$/.test(root.host.dial.bindingId))
        const event = control === "detent-dial" || volume ? "detent" : control === "pull" ? "notch" : ""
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
    /// A slice being pulled sounds as it slides (the maintainer, 2026-12-20):
    /// the theme's "pull" sound follows the hand out and back in. It ends in the
    /// same call as the snap, before the notch's click, and as the slice is let
    /// go or is back at the rim; brought back out of the snap, it goes on.
    property var slideSound: null
    function soundSlide() {
        const pull = root.host ? root.host.pullSlice : null
        if (!pull || !pull.held || pull.locked || pull.stretch <= 0) {
            endSlide()
            return
        }
        const s = root.sound
        if (s !== slideSound)
            endSlide() // another player: the look changed
        if (!s || typeof s.slide !== "function")
            return // an older tick-tock-themes
        slideSound = s
        s.slide(pull.progress, root.soundCategory)
    }
    function endSlide() {
        if (slideSound)
            slideSound.endSlide()
        slideSound = null
    }
    Connections {
        target: root.host ? root.host.pullSlice : null
        function onChanged() {
            root.soundSlide()
        }
    }
    Connections {
        target: root.host
        function onChanged() {
            if (root.slideSound)
                root.soundSlide() // the pull may be gone with its pie
        }
    }
    Component.onDestruction: endSlide()

    // ControlHost reports each notch, reel step, hue, softness and pad step,
    // and the pull locking: never movement between them.
    Connections {
        target: root.host
        function onTicked(control: string, direction: int) {
            root.soundStep(control)
        }
        // Shuffle and Repeat turn over like every switch in a pie, with its
        // sound (maintainer, 2026-12-17).
        function onFlipped(control: string, on: bool) {
            const s = root.sound
            if (s && typeof s.play === "function")
                s.play(on || !(ActiveTheme.theme && ActiveTheme.theme.sounds && "flipOff" in ActiveTheme.theme.sounds) ? "flip" : "flipOff",
                       root.soundCategory)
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

    // The pie turns into the control (ControlStage): an engine that can wait
    // for it does, while this layer is here to say when it is ready.
    Binding {
        target: root.host ? root.host.pie : null
        property: "controlMorph"
        value: true
        when: root.host && root.host.pie !== null && "controlMorph" in root.host.pie
        restoreMode: Binding.RestoreBindingOrValue
    }
    // And the pie's tick ring stays round a reel opened from within another
    // control, the music control's players. Going back to the music control
    // (Back, or a player chosen) it stays until that control is wholly there
    // again, as it does coming from there: the music control draws its own
    // ring over it, fading in.
    property bool reelWasOpen: false
    property bool ringHeld: false
    Connections {
        target: root.host
        function onChanged() {
            const h = root.host
            if (h.reel !== null) {
                root.reelWasOpen = true
                root.ringHeld = false
            } else {
                // Only the players' reel gives way to the music control.
                root.ringHeld = h.music !== null && (root.ringHeld || root.reelWasOpen) && musicStage.phase !== ControlStage.There
                root.reelWasOpen = false
            }
        }
    }
    Connections {
        target: musicStage
        function onPhaseChanged() {
            if (musicStage.phase === ControlStage.There)
                root.ringHeld = false
        }
    }
    Binding {
        target: root.pieLook
        property: "controlRingShown"
        value: root.host !== null && (root.host.reel !== null || root.ringHeld)
        when: root.pieLook !== null && "controlRingShown" in root.pieLook
        restoreMode: Binding.RestoreNone
    }

    Binding {
        target: root.pieLook
        property: "controlDrawsRing"
        value: reelStage.item !== null && reelStage.item.drawsRing === true
        when: root.pieLook !== null && "controlDrawsRingChanged" in root.pieLook
        restoreMode: Binding.RestoreNone
    }

    // The controls work in the intents' coordinates; draw them on the pie's screen.
    Item {
        x: -root.host.origin.x
        y: -root.host.origin.y
        width: root.width
        height: root.height

        // Each kind of control: its model in the host, its view, and what a
        // screen reader gets. ControlStage does the rest; with the view gone
        // before its model, nothing here reads a control that is not there.
        // A control that another one is opened from comes before that one.
        ControlStage {
            id: musicStage
            stack: root
            open: root.host.music
            view: MusicView {
                music: musicStage.control
                motionScale: root.motionScale
                morph: musicStage.morph
                active: !musicStage.leaving // it is its own group for screen readers
            }
        }
        ControlStage {
            id: dialStage
            stack: root
            open: root.host.dial && !root.host.dial.detent ? root.host.dial : null
            view: DialView {
                dial: dialStage.control
                motionScale: root.motionScale
                morph: dialStage.morph
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                onMuteRequested: dialStage.control.toggleMute()
                ControlAccess {
                    control: dialStage.control
                    active: !dialStage.leaving
                    label: dialStage.control.title
                    text: dialStage.control.valueText
                    value: dialStage.control.fraction * 100
                    stepSize: dialStage.control.stepPercent
                    onIncrease: root.host.step(1)
                    onDecrease: root.host.step(-1)
                }
            }
        }
        ControlStage {
            id: detentStage
            stack: root
            open: root.host.dial && root.host.dial.detent ? root.host.dial : null
            view: DetentDialView {
                dial: detentStage.control
                motionScale: root.motionScale
                morph: detentStage.morph
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess {
                    control: detentStage.control
                    active: !detentStage.leaving
                    label: detentStage.control.title
                    text: detentStage.control.valueText
                    value: detentStage.control.fraction * 100
                    stepSize: 100 / Math.max(1, detentStage.control.stopCount - 1)
                    onIncrease: root.host.step(1)
                    onDecrease: root.host.step(-1)
                }
            }
        }
        ControlStage {
            id: wheelStage
            stack: root
            open: root.host.colorWheel
            view: ColorWheelView {
                wheel: wheelStage.control
                motionScale: root.motionScale
                morph: wheelStage.morph
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess { // two values: hue and softness (rule 2.13)
                    control: wheelStage.control
                    active: !wheelStage.leaving
                    role: Accessible.Grouping
                    label: wheelStage.control.title
                    ControlAccess {
                        nested: true
                        control: wheelStage.control
                        active: !wheelStage.leaving
                        role: Accessible.Slider
                        label: qsTr("Hue")
                        text: Math.round(wheelStage.control.hue) + "°"
                        value: wheelStage.control.hue
                        maximumValue: 360
                        stepSize: 5
                        onIncrease: root.host.step(1)
                        onDecrease: root.host.step(-1)
                    }
                    ControlAccess {
                        nested: true
                        control: wheelStage.control
                        active: !wheelStage.leaving
                        role: Accessible.Slider
                        label: qsTr("Softness")
                        text: Math.round(wheelStage.control.saturation * 100) + "%"
                        value: wheelStage.control.saturation * 100
                        stepSize: 10
                        onIncrease: root.host.step2(1)
                        onDecrease: root.host.step2(-1)
                    }
                }
            }
        }
        ControlStage {
            id: padStage
            stack: root
            open: root.host.hubPad
            view: HubPadView {
                pad: padStage.control
                motionScale: root.motionScale
                morph: padStage.morph
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess { // two values (rule 2.16)
                    control: padStage.control
                    active: !padStage.leaving
                    role: Accessible.Grouping
                    label: padStage.control.title
                    ControlAccess {
                        nested: true
                        control: padStage.control
                        active: !padStage.leaving
                        role: Accessible.Slider
                        // Named by the direction that raises it (the binding's word).
                        label: padStage.control.padTop.length > 0 ? padStage.control.padTop : qsTr("First value")
                        text: padStage.control.valueText
                        value: padStage.control.fraction * 100
                        stepSize: padStage.control.stepPercent
                        onIncrease: root.host.step(1)
                        onDecrease: root.host.step(-1)
                    }
                    ControlAccess {
                        nested: true
                        control: padStage.control
                        active: !padStage.leaving
                        role: Accessible.Slider
                        label: padStage.control.padRight.length > 0 ? padStage.control.padRight : qsTr("Second value")
                        text: padStage.control.valueText2
                        value: padStage.control.fraction2 * 100
                        stepSize: padStage.control.stepPercent2
                        onIncrease: root.host.step2(1)
                        onDecrease: root.host.step2(-1)
                    }
                }
            }
        }
        ControlStage {
            id: calendarStage
            stack: root
            open: root.host.calendar
            view: CalendarView {
                calendar: calendarStage.control
                motionScale: root.motionScale
                morph: calendarStage.morph
                backAimed: root.host.backAimed
                backPressed: root.host.backPressed
                onBackRequested: root.host.back()
                ControlAccess { // the aimed day; its arrows move the aim by a day
                    control: calendarStage.control
                    active: !calendarStage.leaving
                    role: Accessible.Grouping
                    label: calendarStage.control.title.length > 0 ? calendarStage.control.title + ", " + calendarStage.control.monthTitle : calendarStage.control.monthTitle
                    text: calendarStage.control.aimedText
                    onIncrease: root.host.step2(1)
                    onDecrease: root.host.step2(-1)
                }
            }
        }
        ControlStage {
            id: reelStage
            stack: root
            open: root.host.reel
            foldMs: 220
            view: ReelView {
                reel: reelStage.control
                motionScale: root.motionScale
                morph: reelStage.morph
                // The ring is drawn with the reel where the look leaves it so
                // (ReelView); not while the players' reel gives way to the
                // music control, round which the look keeps it (ringHeld).
                // Asked by its signal: reading the property would bind this to
                // what it sets (a binding loop).
                drawsRing: root.pieLook !== null && "controlDrawsRingChanged" in root.pieLook && root.pieLook.disc === "glass-disc" && !root.ringHeld
                // While MorphRing is on screen, from the frame it goes (an
                // older look: while it has the morph, a frame longer).
                ringElsewhere: root.pieLook === null ? false : "morphRingShownChanged" in root.pieLook ? root.pieLook.morphRingShown : root.pieLook.ringDrawn ?? false
                onBackRequested: root.host.back()
                onMoreRequested: root.host.more()
                onOpenRequested: root.host.select()
                ControlAccess { // a list; its names are the items (ReelView)
                    control: reelStage.control
                    active: !reelStage.leaving
                    role: Accessible.List
                    label: reelStage.control.title
                    text: reelStage.control.markerLabel
                }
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
            readonly property bool unknown: root.host.controlActive && root.host.dial === null && root.host.reel === null && root.host.colorWheel === null && root.host.hubPad === null && root.host.music === null && root.host.calendar === null
            readonly property var lv: unknown && pie && pie.levels.length > 0 ? pie.levels[pie.levels.length - 1] : null
            visible: unknown && lv !== null
            onUnknownChanged: {
                // Nothing to wait for: no stage is making a view of it.
                if (unknown && typeof pie.settleControl === "function")
                    pie.settleControl();
            }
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
