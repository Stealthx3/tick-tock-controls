// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "screenbrightness.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(lcBrightness, "org.ticktock.controls.brightness", QtWarningMsg)

namespace
{
const QString service = QStringLiteral("org.kde.ScreenBrightness");
const QString rootPath = QStringLiteral("/org/kde/ScreenBrightness");
const QString rootInterface = QStringLiteral("org.kde.ScreenBrightness");
const QString displayInterface = QStringLiteral("org.kde.ScreenBrightness.Display");
const QString properties = QStringLiteral("org.freedesktop.DBus.Properties");
// PowerDevil's ScreenBrightnessDisplay::SetBrightness flags: 1 suppresses
// its own on-screen indicator.
constexpr uint suppressIndicator = 0x1;

QString displayPath(const QString &name)
{
    return rootPath + QLatin1Char('/') + name;
}

QDBusMessage get(const QString &path, const QString &interface, const QString &property)
{
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, properties, QStringLiteral("Get"));
    m << interface << property;
    return m;
}
/// The lowest brightness the dial sets (maintainer decision on CT-16).
constexpr double floorShare = 0.05;
} // namespace

ScreenBrightnessBinding::ScreenBrightnessBinding(QObject *parent)
    : ValueBinding(parent)
    , m_watcher(service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange)
{
    ticktock::controls::BindingDescription desc;
    desc.id = "screen-brightness";
    // A floor of 5%, read as 5% (maintainer decision on CT-16, 2026-12-08):
    // the dial never turns the panel dark.
    desc.minimum = floorShare;
    desc.percentFromZero = true;
    desc.maximum = 1;
    desc.step = 0.05; // PLACEHOLDER: 5% a tick; no document sets it
    desc.page = 0.2; // PLACEHOLDER
    desc.unit = "%";
    setDescription(desc);

    QDBusConnection bus = QDBusConnection::sessionBus();
    connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &ScreenBrightnessBinding::reload);
    bus.connect(service, rootPath, rootInterface, QStringLiteral("BrightnessChanged"), this, SLOT(onBrightnessChanged(QString, int, QString, QString)));
    bus.connect(service, rootPath, rootInterface, QStringLiteral("BrightnessRangeChanged"), this, SLOT(onRangeChanged(QString, int, int)));
    bus.connect(service, rootPath, rootInterface, QStringLiteral("DisplayAdded"), this, SLOT(reload()));
    bus.connect(service, rootPath, rootInterface, QStringLiteral("DisplayRemoved"), this, SLOT(reload()));
    reload();
}

QString ScreenBrightnessBinding::display() const
{
    return m_display;
}

void ScreenBrightnessBinding::reload()
{
    const int generation = ++m_generation;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(get(rootPath, rootInterface, QStringLiteral("DisplaysDBusNames"))), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, generation] {
        w->deleteLater();
        if (generation != m_generation) {
            return;
        }
        const QDBusPendingReply<QDBusVariant> reply = *w;
        const QStringList names = reply.isValid() ? reply.value().variant().toStringList() : QStringList();
        if (names.isEmpty()) {
            qCDebug(lcBrightness) << "no PowerDevil displays" << reply.error().message();
            m_display.clear();
            m_max = 0;
            setCurrentAvailable(false);
            setCurrentLabel(QString());
            return;
        }
        readDisplay(names, 0, names.first());
    });
}

void ScreenBrightnessBinding::readDisplay(const QStringList &names, int index, const QString &fallback)
{
    // The first internal display, else the first one (PLACEHOLDER).
    if (index >= names.size()) {
        m_display = fallback;
        readValues();
        return;
    }
    const int generation = m_generation;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(get(displayPath(names[index]), displayInterface, QStringLiteral("IsInternal"))), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, names, index, fallback, generation] {
        w->deleteLater();
        if (generation != m_generation) {
            return;
        }
        const QDBusPendingReply<QDBusVariant> reply = *w;
        if (reply.isValid() && reply.value().variant().toBool()) {
            m_display = names[index];
            readValues();
        } else {
            readDisplay(names, index + 1, fallback);
        }
    });
}

void ScreenBrightnessBinding::readValues()
{
    const int generation = m_generation;
    QDBusMessage m = QDBusMessage::createMethodCall(service, displayPath(m_display), properties, QStringLiteral("GetAll"));
    m << displayInterface;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, generation] {
        w->deleteLater();
        if (generation != m_generation) {
            return;
        }
        const QDBusPendingReply<QVariantMap> reply = *w;
        if (!reply.isValid()) {
            qCDebug(lcBrightness) << "cannot read" << m_display << reply.error().message();
            setCurrentAvailable(false);
            return;
        }
        const QVariantMap p = reply.value();
        m_max = p.value(QStringLiteral("MaxBrightness")).toInt();
        applyRange();
        setCurrentLabel(p.value(QStringLiteral("Label")).toString());
        setCurrentValue(m_max > 0 ? double(p.value(QStringLiteral("Brightness")).toInt()) / m_max : 0);
        setCurrentAvailable(m_max > 0);
        Q_EMIT changed();
    });
}

void ScreenBrightnessBinding::onBrightnessChanged(const QString &display, int brightness, const QString &, const QString &)
{
    if (display == m_display && m_max > 0) {
        setCurrentValue(double(brightness) / m_max);
    }
}

void ScreenBrightnessBinding::onRangeChanged(const QString &display, int maxBrightness, int brightness)
{
    if (display == m_display) {
        m_max = maxBrightness;
        applyRange();
        setCurrentAvailable(m_max > 0);
        setCurrentValue(m_max > 0 ? double(brightness) / m_max : 0);
    }
}

void ScreenBrightnessBinding::doRequestValue(double value)
{
    if (m_display.isEmpty() || m_max <= 0) {
        rejectRequest(); // no display to set (audit CT-08)
        return;
    }
    // Round toward where the request goes from the panel's level: to the
    // nearest level, a coarse backlight would round a step back to where it
    // is, and the step would stick (audit CT-17).
    const double raw = std::clamp(value, 0.0, 1.0) * m_max;
    const double now = this->value() * m_max;
    const int level = raw < now - 1e-9 ? int(std::floor(raw + 1e-9)) : raw > now + 1e-9 ? int(std::ceil(raw - 1e-9)) : int(std::lround(raw));
    QDBusMessage m = QDBusMessage::createMethodCall(service, displayPath(m_display), displayInterface, QStringLiteral("SetBrightness"));
    // Never under the floor, rounding included (CT-16).
    const int lowest = int(std::ceil(floorShare * m_max - 1e-9));
    m << std::clamp(level, lowest, m_max) << suppressIndicator;
    // A refused or failed call: the control shows the panel's level again
    // (audit CT-08).
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        if (w->isError()) {
            qCWarning(lcBrightness) << "SetBrightness failed:" << w->error().message();
            rejectRequest();
        }
    });
}

void ScreenBrightnessBinding::applyRange()
{
    // A step is at least one of the panel's own levels (audit CT-17): with
    // ten levels, 10% a tick.
    ticktock::controls::BindingDescription desc = description();
    const double step = m_max > 0 ? std::max(0.05, 1.0 / m_max) : 0.05;
    // The floor (5%) is one step: on a coarse panel its first level, so the
    // step grid from it falls on the panel's own levels.
    if (desc.step != step || desc.minimum != step) {
        desc.step = step;
        desc.page = std::max(0.2, step);
        desc.minimum = step;
        setDescription(desc);
    }
}
