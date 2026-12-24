// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "reelcontroller.h"

#include <QVariantMap>

#include <algorithm>
#include <cmath>

using namespace ticktock::controls;

ReelController::ReelController(const QList<Entry> &entries, const QString &title, QObject *parent, ReelOrder order)
    : QObject(parent)
    , m_entries(entries)
    , m_title(title)
{
    std::vector<ReelItem> items;
    for (const Entry &e : entries) {
        items.push_back({e.label.toStdString(), e.enabled, std::size_t(e.menuIndex)});
    }
    m_model = std::make_unique<ReelModel>(std::move(items), ReelMetrics{}, order);
    for (const Entry &e : entries) {
        m_icons.insert(e.menuIndex, e.icon);
        if (!e.description.isEmpty()) {
            m_descriptions.insert(e.menuIndex, e.description);
        }
    }
    for (std::size_t i = 0; i < m_model->size(); ++i) {
        m_sortedLabels << QString::fromStdString(m_model->item(i).label);
        m_sortedEnabled << m_model->item(i).enabled;
    }
    for (const ReelLetter &l : m_model->letters()) {
        m_letterFaces << QVariantMap{{QStringLiteral("letter"), QString::fromStdString(l.letter)},
                                     {QStringLiteral("present"), l.present},
                                     {QStringLiteral("angle"), l.angle}};
    }
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->letterLanded = [this](std::size_t letter, bool tapped) {
        const auto &ls = m_model->letters();
        Q_EMIT letterLanded(int(letter), letter < ls.size() ? QString::fromStdString(ls[letter].letter) : QString(), tapped);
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
    if (m_model->moving()) {
        m_frames.run();
    }
}

void ReelController::advance(double ms)
{
    m_frames.halt();
    m_model->advance(ms);
}

void ReelController::frame(double ms)
{
    if (!m_model->advance(ms)) {
        m_frames.halt();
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
    return m_icons.value(markerMenuIndex());
}
QUrl ReelController::markerIconUrl() const
{
    const QString icon = markerIcon();
    if (icon.startsWith(QLatin1Char('/'))) {
        return QUrl::fromLocalFile(icon); // "#", "%" and "?" in a path stay part of it (audit CT-27)
    }
    // A file, or an image the host provides (image://<provider>/<id>, such
    // as the clipboard history's thumbnails, which never touch the disk).
    return icon.startsWith(QLatin1String("file:")) || icon.startsWith(QLatin1String("image:")) ? QUrl(icon) : QUrl();
}
QString ReelController::markerDescription() const
{
    return m_model->size() ? m_descriptions.value(markerMenuIndex()) : QString();
}
int ReelController::markerIndex() const
{
    return m_model->size() ? int(m_model->marker()) : -1;
}
int ReelController::nameSlots() const
{
    return int(std::floor(namesSpan() / degreesPerItem())) + 2;
}
double ReelController::namesSpan() const
{
    return m_model->metrics().namesSpan;
}
double ReelController::degreesPerItem() const
{
    return std::max(1.0, m_model->metrics().degreesPerItem);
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
        out << QVariantMap{{QStringLiteral("label"), QString::fromStdString(item.label)},
                           {QStringLiteral("icon"), m_icons.value(int(item.index))},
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
                           {QStringLiteral("angle"), l.angle},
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
QPointF ReelController::moreCenter() const
{
    return {m_model->moreCenter().x, m_model->moreCenter().y};
}
double ReelController::moreRadius() const
{
    return m_model->moreRadius();
}

int ReelController::aimedLetter() const
{
    const auto k = m_model->aimedLetter();
    return k ? int(*k) : -1;
}
QString ReelController::aimedLetterText() const
{
    const auto k = m_model->aimedLetter();
    return k ? QString::fromStdString(m_model->letters()[*k].letter) : QString();
}
bool ReelController::scrubbing() const
{
    return m_model->scrubbing();
}
