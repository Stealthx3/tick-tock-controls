// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "reelcontroller.h"

#include <QTimerEvent>
#include <QVariantMap>

using namespace ticktock::controls;

namespace
{
constexpr int frameMs = 16;
}

ReelController::ReelController(const QList<Entry> &entries, const QString &title, QObject *parent)
    : QObject(parent)
    , m_entries(entries)
    , m_title(title)
{
    std::vector<ReelItem> items;
    for (const Entry &e : entries) {
        items.push_back({e.label.toStdString(), e.enabled, std::size_t(e.menuIndex)});
    }
    m_model = std::make_unique<ReelModel>(std::move(items));
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->ticked = [this](int d) {
        Q_EMIT ticked(d);
    };
    m_clock.start();
}

double ReelController::now() const
{
    return double(m_clock.elapsed());
}

void ReelController::animate()
{
    if (m_model->moving() && !m_frames.isActive()) {
        m_lastFrame = m_clock.elapsed();
        m_frames.start(frameMs, this);
    }
}

void ReelController::advance(double ms)
{
    m_frames.stop();
    m_model->advance(ms);
}

void ReelController::timerEvent(QTimerEvent *event)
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

int ReelController::count() const
{
    return int(m_model->size());
}
QString ReelController::title() const
{
    return m_title;
}
QString ReelController::markerLabel() const
{
    return m_model->size() ? QString::fromStdString(m_model->item(m_model->marker()).label) : QString();
}
QString ReelController::markerIcon() const
{
    const int i = markerMenuIndex();
    for (const Entry &e : m_entries) {
        if (e.menuIndex == i) {
            return e.icon;
        }
    }
    return {};
}
bool ReelController::hasIcons() const
{
    for (const Entry &e : m_entries) {
        if (!e.icon.isEmpty()) {
            return true;
        }
    }
    return false;
}
bool ReelController::markerEnabled() const
{
    return m_model->pick().has_value();
}
int ReelController::markerMenuIndex() const
{
    return m_model->size() ? int(m_model->item(m_model->marker()).index) : -1;
}
double ReelController::position() const
{
    return m_model->position();
}
double ReelController::markerAngle() const
{
    return m_model->metrics().markerAngle;
}
bool ReelController::moving() const
{
    return m_model->moving();
}
double ReelController::motionScale() const
{
    return m_model->motionScale();
}
void ReelController::setMotionScale(double scale)
{
    if (scale != m_model->motionScale()) {
        m_model->setMotionScale(scale);
        Q_EMIT changed();
    }
}

QVariantList ReelController::names() const
{
    QVariantList out;
    const std::size_t marker = m_model->marker();
    for (std::size_t i = 0; i < m_model->size(); ++i) {
        if (!m_model->itemVisible(i)) {
            continue;
        }
        const ReelItem &item = m_model->item(i);
        QString icon;
        for (const Entry &e : m_entries) {
            if (e.menuIndex == int(item.index)) {
                icon = e.icon;
                break;
            }
        }
        out << QVariantMap{{QStringLiteral("label"), QString::fromStdString(item.label)},
                           {QStringLiteral("icon"), icon},
                           {QStringLiteral("angle"), m_model->itemAngle(i)},
                           {QStringLiteral("enabled"), item.enabled},
                           {QStringLiteral("atMarker"), i == marker}};
    }
    return out;
}

QVariantList ReelController::letters() const
{
    QVariantList out;
    for (std::size_t k = 0; k < m_model->letters().size(); ++k) {
        const ReelLetter &l = m_model->letters()[k];
        const Point p = m_model->letterCenter(k);
        out << QVariantMap{{QStringLiteral("letter"), QString::fromStdString(l.letter)},
                           {QStringLiteral("present"), l.present},
                           {QStringLiteral("x"), p.x},
                           {QStringLiteral("y"), p.y}};
    }
    return out;
}

QPointF ReelController::center() const
{
    return {m_model->center().x, m_model->center().y};
}
double ReelController::hubRadius() const
{
    return m_model->hubRadius();
}
double ReelController::radius() const
{
    return m_model->radius();
}
QPointF ReelController::backCenter() const
{
    return {m_model->backCenter().x, m_model->backCenter().y};
}
double ReelController::backRadius() const
{
    return m_model->backRadius();
}
