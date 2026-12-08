// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "dialcontroller.h"

#include <QTimerEvent>
#include <QVariantMap>

namespace
{
/// One step as a share of the range, in percent, for a screen reader's
/// value interface (audit CT-36).
double stepPercent(const ticktock::controls::BindingDescription &d, bool second)
{
    const double lo = second ? d.minimum2 : d.minimum;
    const double hi = second ? d.maximum2 : d.maximum;
    const double step = second ? d.step2 : d.step;
    return hi > lo && step > 0 ? step / (hi - lo) * 100 : 1;
}
} // namespace

using namespace ticktock::controls;

namespace
{
constexpr int frameMs = 16;
}

DialController::DialController(Binding *binding, const QString &bindingId, const QString &title, bool detent, QObject *parent)
    : QObject(parent)
    , m_bindingId(bindingId)
    , m_title(title)
{
    if (binding) {
        m_binding = binding;
    } else {
        BindingDescription d;
        d.id = bindingId.toStdString();
        m_missing = std::make_unique<MemoryBinding>(d, 0);
        m_missing->setAvailable(false);
        m_binding = m_missing.get();
    }
    DialMetrics metrics;
    metrics.detent = detent;
    m_model = std::make_unique<DialModel>(*m_binding, metrics);
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->ticked = [this](int d) {
        Q_EMIT ticked(d);
    };
    m_clock.start();
}

double DialController::now() const
{
    return double(m_clock.elapsed());
}

void DialController::animate()
{
    if (m_model->moving() && !m_frames.isActive()) {
        m_lastFrame = m_clock.elapsed();
        m_frames.start(frameMs, this);
    }
}

void DialController::advance(double ms)
{
    m_frames.stop();
    m_model->advance(ms);
}

void DialController::stop()
{
    m_frames.stop();
    if (m_model->moving()) {
        m_model->stop();
        Q_EMIT changed();
    }
}

void DialController::toggleMute()
{
    if (m_model->hasMute() && m_binding->available()) {
        m_binding->requestToggled(!m_binding->toggled());
    }
}

void DialController::timerEvent(QTimerEvent *event)
{
    if (event->timerId() != m_frames.timerId()) {
        QObject::timerEvent(event);
        return;
    }
    const qint64 t = m_clock.elapsed();
    const bool still = !m_model->advance(double(t - m_lastFrame));
    m_lastFrame = t;
    if (still) {
        m_frames.stop();
    }
}

DialController::~DialController()
{
    m_model.reset(); // unsubscribes before the binding may go
}

QString DialController::valueText() const
{
    // PLACEHOLDER wording, English until the shell has translations.
    return available() ? QString::fromStdString(m_model->valueText()) : QStringLiteral("Not available");
}
QString DialController::label() const
{
    const QString l = QString::fromStdString(m_binding->label());
    return l.isEmpty() ? m_title : l;
}
QString DialController::title() const
{
    return m_title;
}
bool DialController::available() const
{
    return m_binding->available();
}
double DialController::value() const
{
    return m_model->value();
}
double DialController::fraction() const
{
    return m_model->fraction();
}
double DialController::stepPercent() const
{
    return m_binding ? ::stepPercent(m_binding->description(), false) : 1;
}
bool DialController::detent() const
{
    return m_model->detent();
}

double DialController::arcStart() const
{
    return m_model->arcStart();
}

int DialController::stopCount() const
{
    return m_model->detentCount() + 1;
}

double DialController::arcAngle() const
{
    return m_model->arcAngle();
}

QVariantList DialController::labels() const
{
    QVariantList out;
    for (const DialLabel &l : m_model->labels()) {
        out << QVariantMap{{QStringLiteral("angle"), l.angle},
                           {QStringLiteral("text"), QString::fromStdString(l.text)},
                           {QStringLiteral("current"), l.current}};
    }
    return out;
}

double DialController::degreesPerStep() const
{
    return m_model->degreesPerStep();
}

double DialController::rotation() const
{
    return m_model->rotation();
}
bool DialController::hasMute() const
{
    return m_model->hasMute();
}
bool DialController::muted() const
{
    return m_binding->toggled();
}
QString DialController::muteLabel() const
{
    return QString::fromStdString(m_binding->description().toggleLabel);
}
QPointF DialController::center() const
{
    return {m_model->center().x, m_model->center().y};
}
double DialController::hubRadius() const
{
    return m_model->hubRadius();
}
double DialController::radius() const
{
    return m_model->radius();
}
QPointF DialController::backCenter() const
{
    return {m_model->backCenter().x, m_model->backCenter().y};
}
double DialController::backRadius() const
{
    return m_model->backRadius();
}
QPointF DialController::muteCenter() const
{
    return {m_model->muteCenter().x, m_model->muteCenter().y};
}
double DialController::muteRadius() const
{
    return m_model->muteRadius();
}
double DialController::barLeft() const
{
    return m_model->barLeft();
}
double DialController::barRight() const
{
    return m_model->barRight();
}
double DialController::barY() const
{
    return m_model->barY();
}
bool DialController::dragging() const
{
    return m_model->pressedPart() == DialPart::Bar || m_model->pressedPart() == DialPart::Rim;
}
bool DialController::moving() const
{
    return m_model->moving();
}
QString DialController::bindingId() const
{
    return m_bindingId;
}
