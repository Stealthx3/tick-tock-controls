// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The dial (core dial.h) for QML: what DialView, or DetentDialView for the
// detent dial (rule 2.11), draws. ControlHost makes one when a dial or a
// detent dial slice opens and feeds it the input.

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QString>
#include <QVariantList>
#include <qqmlregistration.h>

#include "frameclock.h"

#include <dial.h>

#include <memory>


class DialController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the dial")

    Q_PROPERTY(QString valueText READ valueText NOTIFY changed)
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(double value READ value NOTIFY changed)
    Q_PROPERTY(double fraction READ fraction NOTIFY changed)
    /// One step as a share of the range, in percent (for screen readers).
    Q_PROPERTY(double stepPercent READ stepPercent NOTIFY changed)
    Q_PROPERTY(double rotation READ rotation NOTIFY changed)
    Q_PROPERTY(bool hasMute READ hasMute NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(QString muteLabel READ muteLabel NOTIFY changed)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double hubRadius READ hubRadius NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    Q_PROPERTY(QPointF muteCenter READ muteCenter NOTIFY changed)
    Q_PROPERTY(double muteRadius READ muteRadius NOTIFY changed)
    Q_PROPERTY(double barLeft READ barLeft NOTIFY changed)
    Q_PROPERTY(double barRight READ barRight NOTIFY changed)
    Q_PROPERTY(double barY READ barY NOTIFY changed)
    Q_PROPERTY(bool dragging READ dragging NOTIFY changed)
    /// A fling of the grip is carrying the dial on.
    Q_PROPERTY(bool moving READ moving NOTIFY changed)
    /// The detent dial (rule 2.11): a scale round the ring, an arc to the value.
    Q_PROPERTY(bool detent READ detent CONSTANT)
    /// Detent dial: where the first stop and the arc start, degrees clockwise
    /// from 12 (210: 7 o'clock; the stops span 300°, the gap at the bottom).
    Q_PROPERTY(double arcStart READ arcStart CONSTANT)
    /// Detent dial: how far the arc reaches from arcStart, in degrees.
    Q_PROPERTY(double arcAngle READ arcAngle NOTIFY changed)
    /// Detent dial: the stops, as many as detents plus one, from arcStart.
    Q_PROPERTY(int stopCount READ stopCount NOTIFY changed)
    /// Detent dial: the labeled stops, each {angle, text, current}; angle
    /// clockwise from 12.
    Q_PROPERTY(QVariantList labels READ labels NOTIFY changed)
    /// Detent dial: the angle between stops (a tick mark each).
    Q_PROPERTY(double degreesPerStep READ degreesPerStep NOTIFY changed)
    Q_PROPERTY(QString bindingId READ bindingId CONSTANT)

public:
    /// `binding` may be null when the menu names a binding no host provides:
    /// the dial then shows the value as unavailable.
    DialController(ticktock::controls::Binding *binding, const QString &bindingId, const QString &title, bool detent = false, QObject *parent = nullptr);
    ~DialController() override;

    ticktock::controls::DialModel &model()
    {
        return *m_model;
    }
    /// Milliseconds on the dial's clock, for its press, move and release.
    double now() const;
    /// Start the frame timer if the dial is spinning on after a fling.
    void animate();
    /// Run the fling forward by hand (tests); stops the frame timer.
    Q_INVOKABLE void advance(double ms);
    /// Stop a fling where it is.
    void stop();
    /// Flip Mute (a screen reader's press; a pointer goes through the model).
    Q_INVOKABLE void toggleMute();

    QString valueText() const;
    QString label() const;
    QString title() const;
    bool available() const;
    double value() const;
    double fraction() const;
    double stepPercent() const;
    double rotation() const;
    bool hasMute() const;
    bool muted() const;
    QString muteLabel() const;
    QPointF center() const;
    double hubRadius() const;
    double radius() const;
    QPointF backCenter() const;
    double backRadius() const;
    QPointF muteCenter() const;
    double muteRadius() const;
    double barLeft() const;
    double barRight() const;
    double barY() const;
    bool dragging() const;
    bool moving() const;
    QString bindingId() const;
    bool detent() const;
    double arcStart() const;
    double arcAngle() const;
    int stopCount() const;
    QVariantList labels() const;
    double degreesPerStep() const;

Q_SIGNALS:
    void changed();
    /// One per step (rule 2.9's tick): +1 up, -1 down.
    void ticked(int direction);

protected:
    /// One frame of a motion the model works out (FrameClock).
    void frame(double ms);

private:
    std::unique_ptr<ticktock::controls::MemoryBinding> m_missing; ///< Stands in for a binding no host has.
    ticktock::controls::Binding *m_binding;
    std::unique_ptr<ticktock::controls::DialModel> m_model;
    QString m_bindingId;
    QString m_title;
    QElapsedTimer m_clock;
    FrameClock m_frames{[this](double ms) {
        frame(ms);
    }};
};
