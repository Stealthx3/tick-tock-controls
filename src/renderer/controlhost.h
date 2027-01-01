// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// ControlHost joins the pie and the controls. A host puts it between the input
// layer and the pie:
//
//     PieController { id: pie }
//     ControlHost { id: controls; pie: pie; MemoryBinding { bindingId: "x" } }
//     PieView { controller: pie }
//     ControlLayer { host: controls }
//     PieInputArea { controller: controls }
//
// It takes the same calls as tick-tock-pie-engine's PieController (pointer,
// step, select, back, zoom, quick-select) plus turn, twist, jump, aim, pull
// and step2 (tick-tock-input's matrix format version 3), and
// passes them to the pie, or, while a control is open in the pie's place, to
// that control: each control runs its own input until a selection or Back
// (rule 2.7). It also keeps flip slices and their bound values in step
// (rule 2.12). The pie is used through its QObject interface, as the input
// layer does, so this module needs no link to the engine.

#pragma once

#include <QList>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQmlListProperty>
#include <QTimer>
#include <QVariantAnimation>

#include <vector>
#include <qqmlregistration.h>

#include "calendarcontroller.h"
#include "colorwheelcontroller.h"
#include "dialcontroller.h"
#include "hubpadcontroller.h"
#include "musiccontroller.h"
#include "objectbinding.h"
#include "pullcontroller.h"
#include "reelcontroller.h"

#include <map>
#include <memory>
#include <optional>

class ControlHost : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /// The PieController to drive.
    Q_PROPERTY(QObject *pie READ pie WRITE setPie NOTIFY pieChanged)
    /// The input in use, as tick-tock-input's PieInputArea reports it
    /// ("mouse", "keyboard", "touch", "pen", ...): passed on to the pie,
    /// whose hub words follow it (input IN-1; plate ctl-toggles).
    Q_PROPERTY(QString input READ input WRITE setInput NOTIFY inputChanged)
    /// The bindings controls can turn, found by bindingId (and flip slices
    /// also by toggleBindingId): MemoryBinding, the desktop's OutputVolume
    /// and ScreenBrightness, or any object with a binding's interface
    /// (docs/bindings.md).
    Q_PROPERTY(QQmlListProperty<QObject> bindings READ bindingsList)
    Q_CLASSINFO("DefaultProperty", "bindings")

    /// Whatever is playing (the desktop's MediaPlayerSource): what a slice
    /// with the control type "music" controls. The music control's volume dial
    /// turns the binding "media-volume".
    Q_PROPERTY(QObject *mediaSource READ mediaSource WRITE setMediaSource NOTIFY mediaSourceChanged)
    /// The desktop's calendar events (PlasmaCalendarEvents, or any object with
    /// its interface; calendarcontroller.h): what a slice with the control
    /// type "calendar" shows on its days. Null: the month with no events.
    Q_PROPERTY(QObject *calendarSource READ calendarSource WRITE setCalendarSource NOTIFY calendarSourceChanged)

    // As PieController, for the input layer.
    Q_PROPERTY(bool open READ isOpen NOTIFY changed)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(bool controlActive READ controlActive NOTIFY changed)

    /// The control open in the pie's place: "dial", "reel", another type
    /// not built yet, or empty.
    Q_PROPERTY(QString activeType READ activeType NOTIFY changed)
    Q_PROPERTY(QString activeTitle READ activeTitle NOTIFY changed)
    Q_PROPERTY(DialController *dial READ dial NOTIFY changed)
    Q_PROPERTY(ReelController *reel READ reel NOTIFY changed)
    Q_PROPERTY(ColorWheelController *colorWheel READ colorWheel NOTIFY changed)
    Q_PROPERTY(HubPadController *hubPad READ hubPad NOTIFY changed)
    /// The music control. Null while its volume dial (`dial`) or the reel of
    /// its further players (`reel`) is up in its place; Back there returns.
    Q_PROPERTY(MusicController *music READ music NOTIFY changed)
    /// The calendar: a month in the pie's place (the Timepiece's Calendar slice).
    Q_PROPERTY(CalendarController *calendar READ calendar NOTIFY changed)
    /// A pull slice being pulled past the rim, or springing back (rule 2.14).
    /// Unlike the other controls it is not in the pie's place: the pie stays.
    /// (Named pullSlice so that pull(amount), the input layer's intent, is free.)
    Q_PROPERTY(PullController *pullSlice READ pullSlice NOTIFY changed)
    /// True while the open pie's aimed slice is an enabled pull slice (and no
    /// control is open): a trigger then pulls it instead of zooming
    /// (tick-tock-input's matrix format version 4, `when: pull-slice`).
    Q_PROPERTY(bool pullAimed READ pullAimed NOTIFY changed)
    /// A control that has just closed, kept for its view to fold away (rule
    /// 2.7; motion studies: "the dial folds into the hub", "the reel folds
    /// back into its hub"), with its type as activeType had it. It takes no
    /// input. The view calls folded() when done; it is dropped then, when
    /// another control opens, or after foldTimeoutMs without a view.
    Q_PROPERTY(QObject *closing READ closing NOTIFY closingChanged)
    Q_PROPERTY(QString closingType READ closingType NOTIFY closingChanged)
    /// From the open control's centre to the place of the pie it opened from.
    /// Not zero when the control moved to stay whole on screen (the engine
    /// moves it); its view glides in from there with the morph (maintainer
    /// decision 2026-12-01: the move is animated).
    Q_PROPERTY(QPointF shift READ shift NOTIFY changed)
    /// The pie's level the open control replaced, as the engine gives it (its
    /// slice with `chosen` is the one it was opened from); empty without one.
    /// For the morph from the pie to the control (ControlStage). It stays
    /// while the control closes.
    Q_PROPERTY(QVariantMap openedFrom READ openedFrom NOTIFY changed)
    /// The same for closing(), in its own geometry: its view glides back there.
    Q_PROPERTY(QPointF closingShift READ closingShift NOTIFY closingChanged)
    /// The pie's screen origin: controls work in the intents' coordinates.
    Q_PROPERTY(QPointF origin READ origin NOTIFY changed)
    Q_PROPERTY(int tickCount READ tickCount NOTIFY ticked)
    /// The host can open an item's context pie (for an app, the app-icon pie
    /// of tick-tock-context-pies): the reel then shows its More orbit, and
    /// more() emits moreRequested() (maintainer, 2026-12-13). Off by default:
    /// a host that sets it handles moreRequested().
    Q_PROPERTY(bool moreEnabled READ moreEnabled WRITE setMoreEnabled NOTIFY moreEnabledChanged)
    /// The open dial's, colour wheel's or hub pad's Back under the pointer
    /// (aimed), and held pressed on it (pressed): its highlight, as the
    /// reel's orbits (maintainer, 2026-12-13). The reel reports its own.
    Q_PROPERTY(bool backAimed READ backAimed NOTIFY backHighlightChanged)
    /// The open control's size and place as drawn this frame, easing to what
    /// the pie says (the maintainer, 2026-12-16: a control zooms as smoothly as
    /// the pie). The one eased value: whatever is drawn with the control (a
    /// theme's tick ring) follows these. `shownZoom` is the zoom,
    /// `shownRadius` the outer radius, `shownCenter` the centre in the
    /// intents' coordinates; shownChanged() once a frame while easing, and no
    /// other signal. The controllers keep the geometry they opened with until
    /// the zoom has settled, so nothing is laid out again on the way.
    Q_PROPERTY(qreal shownZoom READ shownZoom NOTIFY shownChanged)
    Q_PROPERTY(qreal shownRadius READ shownRadius NOTIFY shownChanged)
    Q_PROPERTY(QPointF shownCenter READ shownCenter NOTIFY shownChanged)
    /// What takes the controllers' geometry to the drawn one: p * shownScale +
    /// shownOffset (ControlLayer); the same for closing(), as it closed.
    Q_PROPERTY(qreal shownScale READ shownScale NOTIFY shownChanged)
    Q_PROPERTY(QPointF shownOffset READ shownOffset NOTIFY shownChanged)
    Q_PROPERTY(qreal closingScale READ closingScale NOTIFY closingChanged)
    Q_PROPERTY(QPointF closingOffset READ closingOffset NOTIFY closingChanged)
    /// How long a zoom eases (ms; 0: at once) and along which cubic Bezier
    /// curve (as easing.bezierCurve; empty: ease-out cubic). ControlLayer
    /// sets the theme's, the pie's own.
    Q_PROPERTY(int zoomMs READ zoomMs WRITE setZoomMs NOTIFY zoomMotionChanged)
    Q_PROPERTY(QVariantList zoomCurve READ zoomCurve WRITE setZoomCurve NOTIFY zoomMotionChanged)
    Q_PROPERTY(bool backPressed READ backPressed NOTIFY backHighlightChanged)
    /// A press on the reel's letters' band is down: the pointer is the
    /// slide's until it is let go, wherever it goes (maintainer, 2026-12-18).
    /// Every other intent does nothing meanwhile, except back() (Esc) and
    /// dismiss(). The input layer reads it to hold back what it would turn
    /// into Back or a release: other buttons, a second finger, a touch hold.
    Q_PROPERTY(bool ownsPointer READ ownsPointer NOTIFY ownsPointerChanged)

public:
    explicit ControlHost(QObject *parent = nullptr);
    ~ControlHost() override;

    QObject *pie() const;
    void setPie(QObject *pie);
    QString input() const;
    void setInput(const QString &input);
    QQmlListProperty<QObject> bindingsList();
    /// The binding a control slice names, or null.
    Q_INVOKABLE QObject *binding(const QString &id) const;
    /// For hosts in C++.
    void addBinding(QObject *binding);
    /// A haptic backend for the pull's tension and snap (a hook: no device
    /// is driven yet). Not owned; null for none.
    void setHaptics(ticktock::controls::Haptics *haptics)
    {
        m_haptics = haptics;
    }

    bool isOpen() const;
    int mode() const;
    void setMode(int mode);
    bool controlActive() const;
    QString activeType() const;
    QString activeTitle() const;
    DialController *dial() const;
    ReelController *reel() const;
    ColorWheelController *colorWheel() const;
    HubPadController *hubPad() const;
    MusicController *music() const;
    QObject *mediaSource() const;
    void setMediaSource(QObject *source);
    CalendarController *calendar() const;
    QObject *calendarSource() const;
    void setCalendarSource(QObject *source);
    PullController *pullSlice() const;
    bool pullAimed() const;
    QPointF origin() const;
    int tickCount() const;

    // Intents, by the names the input layer calls (PieController's, plus
    // turn, twist, jump, aim, pull and step2 for controls; matrix format
    // version 3 in tick-tock-input).
    Q_INVOKABLE void pointerMoved(qreal x, qreal y);
    Q_INVOKABLE void pointerPressed(qreal x, qreal y);
    Q_INVOKABLE void pointerReleased(qreal x, qreal y);
    /// The press ended with no release (IN-2: a touch hold that became
    /// another gesture). A control ends its press with no outcome; a pull
    /// springs back; with no control up, the pie is told.
    Q_INVOKABLE void pointerCancelled();
    Q_INVOKABLE void step(int delta);
    Q_INVOKABLE void select();
    Q_INVOKABLE void back();
    /// More on the open reel (its orbit, or a screen reader's press): asks the
    /// host for the context pie of the item at the marker. Does nothing with
    /// no reel up or moreEnabled off.
    Q_INVOKABLE void more();
    bool moreEnabled() const
    {
        return m_moreEnabled;
    }
    void setMoreEnabled(bool enabled);
    qreal shownZoom() const
    {
        return m_shown.zoom;
    }
    qreal shownRadius() const
    {
        return m_shown.radius;
    }
    QPointF shownCenter() const
    {
        return m_shown.center;
    }
    qreal shownScale() const;
    QPointF shownOffset() const;
    qreal closingScale() const
    {
        return m_closingScale;
    }
    QPointF closingOffset() const
    {
        return m_closingOffset;
    }
    int zoomMs() const
    {
        return m_zoomMs;
    }
    void setZoomMs(int ms);
    QVariantList zoomCurve() const
    {
        return m_zoomCurve;
    }
    void setZoomCurve(const QVariantList &curve);
    bool backAimed() const
    {
        return m_backAimed;
    }
    bool backPressed() const
    {
        return m_backPressed;
    }
    bool ownsPointer() const
    {
        return m_ownsPointer;
    }
    Q_INVOKABLE void goHome();
    Q_INVOKABLE bool quickSelect(const QString &shortcut);
    /// A letter typed while a reel is open (LW-53): the reel spins to the
    /// first name under it. Returns whether it was taken: false with no reel
    /// up or no name under that letter, so the host may start a search; true,
    /// doing nothing, while ownsPointer.
    Q_INVOKABLE bool typeLetter(const QString &text);
    Q_INVOKABLE void zoomBy(int notches);
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void turn(qreal notches);
    Q_INVOKABLE void twist(qreal degrees);
    Q_INVOKABLE void jump(int delta);
    /// A stick's direction (degrees clockwise from 12) and tilt (0 to 1).
    /// Tilted past half way, it sets the color wheel's hue, and turning it
    /// round turns a dial or the reel as a twist does; nearer the middle it
    /// is let go (PLACEHOLDER threshold).
    Q_INVOKABLE void aim(qreal angle, qreal tilt);
    /// An analog trigger, 0 (let go) to 1: pulls the aimed pull slice past
    /// the rim, 1 being the notch. Eased back it unlocks; let go at once from
    /// the notch, the action runs (motion studies, gamepad row).
    Q_INVOKABLE void pull(qreal amount);
    /// A step on an open control's second axis (Right and Left): the hub
    /// pad's second value, the color wheel's softness; a step elsewhere.
    Q_INVOKABLE void step2(int delta);
    /// Tab and Shift+Tab: the next stop of a control that has some (the music
    /// control's pills, bead and Back). Nothing on any other.
    Q_INVOKABLE void stepStop(int delta);
    /// Space: the control's own main action (the music control's play and
    /// pause, whatever is aimed; the calendar's today). Nothing on any other.
    Q_INVOKABLE void primaryAction();
    /// Ctrl+Enter: its second action (the music control's player comes to the
    /// front). Nothing on any other.
    Q_INVOKABLE void secondaryAction();
    /// An activation that selects on release (a gamepad's A, Enter) went down
    /// or came up: lights the reel's hub while held.
    Q_INVOKABLE void activationHeld(bool held);
    /// The closing control's view has folded away: drop it.
    Q_INVOKABLE void folded();

    QObject *closing() const;
    QString closingType() const;
    QPointF shift() const;
    QVariantMap openedFrom() const
    {
        return m_openedFrom;
    }
    QPointF closingShift() const;
    /// Without a view to say folded(), the closing control is dropped after this.
    static constexpr int foldTimeoutMs = 1500;
    /// After a zoom's ease, with no further notch, the controllers take the
    /// new size (as ThemedLook waits for the pie's).
    static constexpr int zoomSettleMs = 120;

Q_SIGNALS:
    void pieChanged();
    void inputChanged();
    void mediaSourceChanged();
    void calendarSourceChanged();
    void changed();
    void closingChanged();
    /// One per step of a dial or name crossing a reel's marker: the haptic
    /// and audible tick (rule 2.9). No haptic route exists yet (docs/status.md,
    /// "Check first"); a host may play a sound here.
    void ticked(const QString &control, int direction);
    /// The music control's Shuffle or Repeat switched: on, or off (its sound
    /// is a flip slice's).
    void flipped(const QString &control, bool on);
    /// A pulse of the vibration that builds as a slice is pulled toward its
    /// notch (rule 2.14), strength 0 to 1. A host may buzz or play it.
    void pulsed(const QString &control, double strength);
    /// A flip slice flipped whose binding no ControlHost binding has: the
    /// host acts on it (for example by its action).
    void unboundToggled(const QStringList &path, bool checked, const QString &actionType, const QVariantMap &actionArgs);
    /// More was chosen on the reel: open the context pie of the open menu's
    /// item `menuIndex` (its slice index in the engine's level), at `at` (the
    /// More orbit, in the intents' coordinates). The reel stays open.
    void moreRequested(int menuIndex, const QPointF &at);
    void moreEnabledChanged();
    void backHighlightChanged();
    void ownsPointerChanged();
    void shownChanged();
    void zoomMotionChanged();

private Q_SLOTS:
    void syncFromPie();
    /// The open control's own zoom changed (the pie's controlGeometryChanged).
    void syncControlGeometry();
    void onToggled(const QStringList &path, bool checked, const QString &binding, const QString &actionType, const QVariantMap &actionArgs);

private:
    bool overReelHub(qreal x, qreal y) const;
    /// A control's size and place, in the intents' coordinates.
    struct Placed {
        QPointF center;
        double hub = 0;
        double radius = 0;
        double zoom = 1;
        bool operator==(const Placed &) const = default;
    };
    /// The pie's word for the open control: its own zoom where the engine has
    /// one (controlZoom and the rest), else the level's.
    Placed pieGeometry(const QVariantMap &level) const;
    bool pieHasControlZoom() const;
    /// The open control goes to `to`: at once when it opens, else easing.
    void place(const Placed &to, bool opening);
    /// The controllers take the drawn geometry: once, when a zoom has settled.
    void settleZoom(bool opening = false);
    /// A pointer position in the controllers' geometry: the drawn transform
    /// undone, so what is hit is what is drawn, in the middle of a zoom too.
    ticktock::controls::Point laid(qreal x, qreal y) const;
    void forwardInput();
    /// Tells the open reel or dial whether a pointer (mouse, touchpad) or a
    /// finger or pen drags it: their fling thresholds differ.
    void applyFlingInput();

    ObjectBinding *find(const QString &id) const;
    /// Whether a control made with an adapter is left: open, folding, or
    /// dropped and waiting for the event loop to delete it.
    bool hasBoundControl() const;
    void openDial(const QString &type, const QString &bindingId, const QString &title);
    void openReel(const QList<ReelController::Entry> &entries, const QString &title,
                  ticktock::controls::ReelOrder order = ticktock::controls::ReelOrder::AToZ);
    void openMusic();
    /// The volume dial, or the reel of the players behind More, in the music
    /// control's place; closeInner() returns to it.
    void openMusicVolume();
    void openMorePlayers();
    void placeInner();
    void closeInner();
    /// The pie keeps the music control's orbits on screen (its controlRoom).
    void askForRoom();
    ObjectBinding *toggleBinding(const QString &id, bool *viaToggle) const;
    /// Close the open control. `fold`: keep it as closing() for its view to
    /// fold away; else delete it at once, with any closing one (this host
    /// is going, and the adapters with it).
    void clearControl(bool fold = true);
    /// Keeps a control that has closed as closing(), for its view to go.
    void letGo(QObject *control, const QString &type, const QPointF &shift);
    /// The person uses the open control: the morph to it is over at once
    /// (the engine's settleControl()). Not on a hover, a release or Back.
    void settleMorph();
    /// Deletes a closed control.
    void drop(QObject *control);
    void syncFlips(const QVariantMap &level);
    void invokePie(const char *method);
    /// After the pie took a press or a move: a held press or stroke aiming a
    /// pull slice may start pulling it. `byTrigger`: grab the aimed pull
    /// slice at the rim for a trigger, held or not; returns whether one is held.
    bool watchPull(QPointF p, bool byTrigger = false);
    /// A pull of `slice` on `level` (levels[] entries), grabbed at
    /// `grabbedAt` (or the rim, if inside it), with the reach and the notch
    /// at the pie's zoom now.
    PullController *makePull(const QVariantMap &level, const QVariantMap &slice, QPointF grabbedAt);
    /// The pie was laid out again under a held pull (a zoom, a change of
    /// layout mode): the pull is measured again on the new level, from its
    /// rim, with the pointer (or the trigger) where it is.
    void followPull(const QVariantList &levels);
    /// Let go of a pulled slice: at the notch its action runs, else it
    /// springs back. `pointer`: the pie then takes the release on the slice.
    void finishPull(bool pointer);
    /// The newest level and its aimed slice when that is an enabled pull
    /// slice on a ring (not a list) with no control open; else empty maps.
    QVariantMap aimedPullSlice(QVariantMap *level = nullptr) const;
    void moveTriggerPull(double amount);
    /// Let go of the pull slice; `springBack` keeps it drawn while it returns.
    /// The pie turns back.
    void dropPull(bool springBack = false);
    /// The pie turns so the pulled slice points at the pointer (pie-engine#104).
    void turnPie();

    QPointer<QObject> m_pie;
    QList<QObject *> m_bindings;
    std::map<QObject *, std::unique_ptr<ObjectBinding>> m_adapters;
    /// Adapters of bindings that went while a control used them: kept until
    /// this host goes, since controls are deleted later.
    std::vector<std::unique_ptr<ObjectBinding>> m_retired;
    QString m_key; ///< Which level the open control belongs to.
    QString m_type;
    QString m_title;
    QPointer<DialController> m_dial;
    QPointer<ReelController> m_reel;
    QPointer<ColorWheelController> m_color;
    QPointer<HubPadController> m_pad;
    QPointer<MusicController> m_music; ///< Open, or under its dial or reel.
    QPointer<QObject> m_mediaSource;
    QPointer<CalendarController> m_cal;
    QPointer<QObject> m_calendarSource;
    QStringList m_morePlayers; ///< The ids in the reel over the music control.
    QPointF m_musicShift; ///< shift(), for when it closes.
    QPointer<QObject> m_closing;
    QString m_closingType;
    QPointF m_shift;
    QVariantMap m_openedFrom;
    QPointF m_closingShift;
    Placed m_laid; ///< The open controller's geometry.
    Placed m_shown; ///< As drawn, easing from m_from to m_target.
    Placed m_from, m_target;
    qreal m_closingScale = 1;
    QPointF m_closingOffset;
    QVariantAnimation m_zoomAnim;
    QTimer m_zoomSettle; ///< After the last notch's ease, before the controllers take it.
    int m_zoomMs = 0;
    QVariantList m_zoomCurve;
    QTimer m_foldTimeout;
    QPointer<PullController> m_pull; ///< Held, or springing back.
    ticktock::controls::Haptics *m_haptics = nullptr;
    bool m_pulling = false; ///< m_pull is held and pulled out: the pointer is the pull's.
    bool m_triggerPull = false; ///< m_pull is pulled by a trigger, not the pointer.
    std::optional<double> m_easedTo; ///< A trigger easing back from the notch, not yet applied.
    QTimer m_letGo; ///< How long the trigger has to reach 0 from the notch to count as let go.
    std::optional<double> m_aimAngle; ///< The stick's last direction while tilted.
    QString m_input; ///< The input in use (input()); empty until the input layer says.
    QPointF m_origin;
    bool m_syncing = false;
    bool m_pointerDown = false;
    bool m_moreEnabled = false;
    bool m_backAimed = false;
    bool m_backPressed = false;
    bool m_pressedOnBack = false;
    bool m_ownsPointer = false;
    void setOwnsPointer(bool owns);
    /// The slide's release will not come (the grab was lost, the reel
    /// closes): it lands on its letter.
    void endSlide();
    /// Back's highlight from the pointer at (x, y): `press` a press there,
    /// `release` the press let go.
    void trackBack(qreal x, qreal y, bool press, bool release);
    int m_ticks = 0;
};
