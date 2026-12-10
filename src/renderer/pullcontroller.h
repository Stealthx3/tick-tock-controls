// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Pull past the rim (core pull.h) for QML: what PullView draws. ControlHost
// makes one when a held press or stroke pulls a pull slice outward past the
// rim, and keeps it while the slice springs back after an early release.

#pragma once

#include <QBasicTimer>
#include <QObject>
#include <QPointF>
#include <QString>
#include <qqmlregistration.h>

#include <pull.h>

#include <optional>

class PullController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the pull")

    Q_PROPERTY(QString label READ label CONSTANT)
    Q_PROPERTY(int index READ index CONSTANT)
    Q_PROPERTY(QPointF center READ center CONSTANT)
    /// The slice's direction and sector, degrees clockwise from 12.
    Q_PROPERTY(double angle READ angle CONSTANT)
    Q_PROPERTY(double from READ from CONSTANT)
    Q_PROPERTY(double to READ to CONSTANT)
    Q_PROPERTY(double innerRadius READ innerRadius CONSTANT)
    Q_PROPERTY(double rim READ rim CONSTANT)
    /// Where the slice was grabbed, from the center (at least the rim).
    Q_PROPERTY(double grab READ grab CONSTANT)
    /// The notch, past the grab.
    Q_PROPERTY(double notch READ notch CONSTANT)
    /// How far past the grab the pointer is; 0 after release.
    Q_PROPERTY(double stretch READ stretch NOTIFY changed)
    /// How far the slice is drawn pulled: the stretch through the resistance
    /// curve, the whole notch once locked.
    Q_PROPERTY(double drawn READ drawn NOTIFY changed)
    /// `drawn` as a share of the notch, 0 to 1: the shake follows it.
    Q_PROPERTY(double tension READ tension NOTIFY changed)
    /// Where the pointer is from the center once pulled (the slice's angle
    /// before); the pie engine turns the pie to it.
    Q_PROPERTY(double direction READ direction NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(bool locked READ locked NOTIFY changed)
    /// Held: false once let go (it springs back, then ControlHost drops it).
    Q_PROPERTY(bool held READ held NOTIFY changed)

public:
    PullController(int index, const QString &label, double from, double to, double innerRadius, ticktock::controls::PullModel model, QObject *parent = nullptr);

    ticktock::controls::PullModel &model()
    {
        return m_model;
    }
    void move(QPointF p);
    /// Let go: Confirm or Cancel; the controller then only springs back.
    ticktock::controls::PullModel::Outcome release();

    QString label() const
    {
        return m_label;
    }
    int index() const
    {
        return m_index;
    }
    QPointF center() const;
    double angle() const;
    double from() const
    {
        return m_from;
    }
    double to() const
    {
        return m_to;
    }
    double innerRadius() const
    {
        return m_inner;
    }
    double rim() const;
    double grab() const;
    double notch() const;
    double stretch() const;
    double drawn() const
    {
        return m_model.drawn();
    }
    double tension() const
    {
        return m_model.tension();
    }
    double direction() const
    {
        return m_model.direction();
    }
    double progress() const;
    bool locked() const;
    bool held() const
    {
        return m_held;
    }

    /// Frame timer step, for tests: advances the pulses by `ms`.
    Q_INVOKABLE void advance(double ms);

Q_SIGNALS:
    void changed();
    /// A pulse of the vibration that builds with the pull, strength 0 to 1.
    void pulsed(double strength);
    /// Locked into the notch: the one strong click (and sound).
    void clicked();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    void updateTimer();

    ticktock::controls::PullModel m_model;
    QString m_label;
    int m_index;
    double m_from;
    double m_to;
    double m_inner;
    bool m_held = true;
    QBasicTimer m_timer;
};
