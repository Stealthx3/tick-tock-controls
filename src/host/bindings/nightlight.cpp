// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "nightlight.h"

#include <KConfigGroup>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(lcNightLight, "org.ticktock.controls.nightlight", QtWarningMsg)

namespace
{
const QString service = QStringLiteral("org.kde.KWin.NightLight");
const QString path = QStringLiteral("/org/kde/KWin/NightLight");
const QString interface = QStringLiteral("org.kde.KWin.NightLight");
const QString properties = QStringLiteral("org.freedesktop.DBus.Properties");
const QString group = QStringLiteral("NightColor"); // kwinrc's group, as KWin and its settings page name it
constexpr uint constantMode = 0;
// PLACEHOLDER: how long after saving the preview is stopped, once KWin has
// had time to reload the new temperature.
constexpr int stopDelayMs = 400;

QDBusMessage call(const QString &method)
{
    return QDBusMessage::createMethodCall(service, path, interface, method);
}
} // namespace

NightLightBinding::NightLightBinding(QObject *parent)
    : ValueBinding(parent)
    , m_watcher(service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange)
    , m_kwinrc(KSharedConfig::openConfig(QStringLiteral("kwinrc"), KConfig::NoGlobals))
{
    ticktock::controls::BindingDescription desc;
    desc.id = "night-light";
    desc.kind = ticktock::controls::BindingKind::Pair;
    // Brightness, as ScreenBrightness describes it.
    // Brightness never below 5%, read as 5% (maintainer decision on CT-16).
    desc.minimum = 0.05;
    desc.percentFromZero = true;
    desc.maximum = 1;
    desc.step = 0.05; // Rule 2.16 (edition 5.13): 5% of brightness a step
    desc.page = 0.2; // PLACEHOLDER
    desc.unit = "%";
    // Warmth.
    desc.minimum2 = 0;
    desc.maximum2 = 1;
    desc.step2 = 100.0 / (coolest - warmest); // Rule 2.16 (edition 5.13): 100 K a step
    desc.page2 = 1000.0 / (coolest - warmest); // PLACEHOLDER: 1000 K
    desc.unit2 = "%";
    // The pad's words (plate p. 46), marked for translation: screen readers
    // name the pad's values by them (decision on open point 37, 2026-12-01).
    const auto word = [](const char *w) {
        return QCoreApplication::translate("NightLightBinding", w).toStdString();
    };
    desc.padTop = word("brighter");
    desc.padLeft = word("cool");
    desc.padRight = word("warm");
    // The plate's presets at 12, 3, 6 and 9 o'clock (rule 2.16, edition
    // 5.13); their values are PLACEHOLDERS: brightness, and warmth on the
    // 100 K grid (6500, 4900, 3200 and 1800 K).
    desc.presets = {{"Day", 1.0, warmthFor(6500)}, {"Reading", 0.8, warmthFor(4900)}, {"Evening", 0.6, warmthFor(3200)}, {"Night", 0.3, warmthFor(1800)}};
    setDescription(desc);
    setCurrentLabel(QStringLiteral("Night light")); // PLACEHOLDER: English until the shell has translations

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(saveDelayMs);
    connect(&m_saveTimer, &QTimer::timeout, this, &NightLightBinding::save);
    m_stopTimer.setSingleShot(true);
    m_stopTimer.setInterval(stopDelayMs);
    connect(&m_stopTimer, &QTimer::timeout, this, &NightLightBinding::stopPreview);

    connect(&m_brightness, &ValueBinding::changed, this, &NightLightBinding::update);
    connect(&m_brightness, &ValueBinding::rejected, this, &NightLightBinding::rejectRequest);
    connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &NightLightBinding::reloadNightLight);
    QDBusConnection::sessionBus().connect(service, path, properties, QStringLiteral("PropertiesChanged"), this,
                                          SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    reloadNightLight();
}

int NightLightBinding::temperatureFor(double warmth)
{
    return int(std::lround(coolest + std::clamp(warmth, 0.0, 1.0) * (warmest - coolest)));
}

double NightLightBinding::warmthFor(int temperature)
{
    return std::clamp(double(temperature - coolest) / (warmest - coolest), 0.0, 1.0);
}

bool NightLightBinding::nightLightPresent() const
{
    return m_present;
}

int NightLightBinding::temperature() const
{
    return m_preview.value_or(m_target);
}

void NightLightBinding::reloadNightLight()
{
    const int generation = ++m_generation;
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, properties, QStringLiteral("GetAll"));
    m << interface;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, generation] {
        w->deleteLater();
        if (generation != m_generation) {
            return;
        }
        const QDBusPendingReply<QVariantMap> reply = *w;
        if (!reply.isValid()) {
            qCDebug(lcNightLight) << "no night light" << reply.error().message();
            m_present = false;
            update();
            return;
        }
        m_present = true;
        onPropertiesChanged(interface, reply.value(), {});
    });
}

void NightLightBinding::onPropertiesChanged(const QString &iface, const QVariantMap &changed, const QStringList &)
{
    if (iface != interface) {
        return;
    }
    if (changed.contains(QStringLiteral("enabled"))) {
        m_enabled = changed.value(QStringLiteral("enabled")).toBool();
    }
    if (changed.contains(QStringLiteral("daylight"))) {
        m_daylight = changed.value(QStringLiteral("daylight")).toBool();
    }
    if (changed.contains(QStringLiteral("mode"))) {
        m_mode = changed.value(QStringLiteral("mode")).toUInt();
    }
    if (changed.contains(QStringLiteral("targetTemperature"))) {
        m_target = int(changed.value(QStringLiteral("targetTemperature")).toUInt());
    }
    update();
}

void NightLightBinding::update()
{
    setCurrentPair(m_brightness.value(), warmthFor(temperature()));
    setCurrentAvailable(m_present || m_brightness.available());
    Q_EMIT changed();
}

void NightLightBinding::doRequestValue(double value)
{
    if (!m_brightness.available()) {
        rejectRequest(); // warmth only: no brightness to set (audit CT-18)
        return;
    }
    m_brightness.requestValue(value);
}

void NightLightBinding::doRequestPair(double value, double value2)
{
    // A half with no service behind it (no PowerDevil, or no KWin night
    // light) is refused, so the pad shows the value in use again (audits
    // CT-08 and CT-18). The other half still goes.
    bool refused = false;
    if (std::abs(value - m_brightness.value()) > 1e-9) {
        if (m_brightness.available()) {
            m_brightness.requestValue(value);
        } else {
            refused = true;
        }
    }
    if (std::abs(value2 - warmthFor(temperature())) > 1e-9) {
        if (m_present) {
            requestWarmth(value2);
        } else {
            refused = true;
        }
    }
    if (refused) {
        rejectRequest();
    }
}

void NightLightBinding::requestWarmth(double warmth)
{
    const int t = temperatureFor(warmth);
    // At once on screen, as the settings page's slider does.
    QDBusMessage m = call(QStringLiteral("preview"));
    m << uint(t);
    QDBusConnection::sessionBus().send(m);
    m_preview = t;
    m_stopTimer.stop();
    m_saveTimer.start(); // saved once the turning pauses
    update();
}

void NightLightBinding::save()
{
    if (!m_preview) {
        return;
    }
    const int t = *m_preview;
    KConfigGroup g = m_kwinrc->group(group);
    if (!m_enabled) {
        if (t == coolest) {
            m_stopTimer.start(); // no tint asked for: night light stays off
            return;
        }
        // Off: turning the warmth up turns it on, always on (PLACEHOLDER).
        g.writeEntry("Active", true, KConfig::Notify);
        g.writeEntry("Mode", QStringLiteral("Constant"), KConfig::Notify);
        g.writeEntry("NightTemperature", t, KConfig::Notify);
    } else if (m_mode != constantMode && m_daylight) {
        g.writeEntry("DayTemperature", t, KConfig::Notify);
    } else {
        g.writeEntry("NightTemperature", t, KConfig::Notify);
    }
    m_kwinrc->sync();
    qCDebug(lcNightLight) << "saved" << t;
    m_stopTimer.start();
}

void NightLightBinding::stopPreview()
{
    QDBusConnection::sessionBus().send(call(QStringLiteral("stopPreview")));
    m_preview.reset();
    reloadNightLight();
}
