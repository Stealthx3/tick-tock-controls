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
// step, select, back, zoom, quick-select) plus turn, twist and jump, and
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
#include <qqmlregistration.h>

#include "colorwheelcontroller.h"
#include "dialcontroller.h"
#include "hubpadcontroller.h"
#include "objectbinding.h"
#include "pullcontroller.h"
#include "reelcontroller.h"

#include <map>
#include <memory>

class ControlHost : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /// The PieController to drive.
    Q_PROPERTY(QObject *pie READ pie WRITE setPie NOTIFY pieChanged)
    /// The bindings controls can turn, found by bindingId (and flip slices
    /// also by toggleBindingId): MemoryBinding, the desktop's OutputVolume
    /// and ScreenBrightness, or any object with a binding's interface
    /// (docs/bindings.md).
    Q_PROPERTY(QQmlListProperty<QObject> bindings READ bindingsList)
    Q_CLASSINFO("DefaultProperty", "bindings")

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
    /// A pull slice being pulled past the rim, or springing back (rule 2.14).
    /// Unlike the other controls it is not in the pie's place: the pie stays.
    Q_PROPERTY(PullController *pull READ pull NOTIFY changed)
    /// The pie's screen origin: controls work in the intents' coordinates.
    Q_PROPERTY(QPointF origin READ origin NOTIFY changed)
    Q_PROPERTY(int tickCount READ tickCount NOTIFY ticked)

public:
    explicit ControlHost(QObject *parent = nullptr);
    ~ControlHost() override;

    QObject *pie() const;
    void setPie(QObject *pie);
    QQmlListProperty<QObject> bindingsList();
    /// The binding a control slice names, or null.
    Q_INVOKABLE QObject *binding(const QString &id) const;
    /// For hosts in C++.
    void addBinding(QObject *binding);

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
    PullController *pull() const;
    QPointF origin() const;
    int tickCount() const;

    // Intents, by the names the input layer calls (PieController's, plus
    // turn, twist and jump for controls).
    Q_INVOKABLE void pointerMoved(qreal x, qreal y);
    Q_INVOKABLE void pointerPressed(qreal x, qreal y);
    Q_INVOKABLE void pointerReleased(qreal x, qreal y);
    Q_INVOKABLE void step(int delta);
    Q_INVOKABLE void select();
    Q_INVOKABLE void back();
    Q_INVOKABLE void goHome();
    Q_INVOKABLE bool quickSelect(const QString &shortcut);
    Q_INVOKABLE void zoomBy(int notches);
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void turn(qreal notches);
    Q_INVOKABLE void twist(qreal degrees);
    Q_INVOKABLE void jump(int delta);

Q_SIGNALS:
    void pieChanged();
    void changed();
    /// One per step of a dial or name crossing a reel's marker: the haptic
    /// and audible tick (rule 2.9). No haptic route exists yet (docs/status.md,
    /// "Check first"); a host may play a sound here.
    void ticked(const QString &control, int direction);
    /// A pulse of the vibration that builds as a slice is pulled toward its
    /// notch (rule 2.14), strength 0 to 1. A host may buzz or play it.
    void pulsed(const QString &control, double strength);
    /// A flip slice flipped whose binding no ControlHost binding has: the
    /// host acts on it (for example by its action).
    void unboundToggled(const QStringList &path, bool checked, const QString &actionType, const QVariantMap &actionArgs);

private Q_SLOTS:
    void syncFromPie();
    void onToggled(const QStringList &path, bool checked, const QString &binding, const QString &actionType, const QVariantMap &actionArgs);

private:
    ObjectBinding *find(const QString &id) const;
    ObjectBinding *toggleBinding(const QString &id, bool *viaToggle) const;
    void clearControl();
    void syncFlips(const QVariantMap &level);
    void invokePie(const char *method);
    /// After the pie took a press or a move: a held press or stroke aiming a
    /// pull slice may start pulling it.
    void watchPull(QPointF p);
    /// Let go of the pull slice; `springBack` keeps it drawn while it returns.
    void dropPull(bool springBack = false);

    QPointer<QObject> m_pie;
    QList<QObject *> m_bindings;
    std::map<QObject *, std::unique_ptr<ObjectBinding>> m_adapters;
    QString m_key; ///< Which level the open control belongs to.
    QString m_type;
    QString m_title;
    QPointer<DialController> m_dial;
    QPointer<ReelController> m_reel;
    QPointer<ColorWheelController> m_color;
    QPointer<HubPadController> m_pad;
    QPointer<PullController> m_pull; ///< Held, or springing back.
    bool m_pulling = false; ///< m_pull is held and pulled out: the pointer is the pull's.
    QPointF m_origin;
    bool m_syncing = false;
    bool m_pointerDown = false;
    int m_ticks = 0;
};
