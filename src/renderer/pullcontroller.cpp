// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "pullcontroller.h"

#include <QTimerEvent>

using namespace ticktock::controls;

namespace
{
constexpr int frameMs = 16;
}

PullController::PullController(int index, const QString &label, double from, double to, double innerRadius, PullModel model, QObject *parent)
    : QObject(parent)
    , m_model(std::move(model))
    , m_label(label)
    , m_index(index)
    , m_from(from)
    , m_to(to)
    , m_inner(innerRadius)
{
    m_model.pulsed = [this](double strength) {
        Q_EMIT pulsed(strength);
    };
    m_model.lockChanged = [this](bool locked) {
        if (locked) {
            Q_EMIT clicked();
        }
    };
}

void PullController::move(QPointF p)
{
    if (!m_held) {
        return;
    }
    m_model.move(Point{p.x(), p.y()});
    updateTimer();
    Q_EMIT changed();
}

PullModel::Outcome PullController::release()
{
    m_held = false;
    const PullModel::Outcome o = m_model.release();
    updateTimer();
    Q_EMIT changed();
    return o;
}

void PullController::advance(double ms)
{
    m_model.advance(ms);
}

void PullController::updateTimer()
{
    if (m_held && m_model.pulseInterval() > 0) {
        if (!m_timer.isActive()) {
            m_timer.start(frameMs, this);
        }
    } else {
        m_timer.stop();
    }
}

void PullController::timerEvent(QTimerEvent *event)
{
    if (event->timerId() != m_timer.timerId()) {
        QObject::timerEvent(event);
        return;
    }
    m_model.advance(frameMs);
}

QPointF PullController::center() const
{
    return {m_model.center().x, m_model.center().y};
}

double PullController::angle() const
{
    return m_model.angle();
}

double PullController::rim() const
{
    return m_model.rim();
}

double PullController::grab() const
{
    return m_model.grab();
}

double PullController::notch() const
{
    return m_model.notch();
}

double PullController::stretch() const
{
    return m_model.stretch();
}

double PullController::progress() const
{
    return m_model.progress();
}

bool PullController::locked() const
{
    return m_model.locked();
}
