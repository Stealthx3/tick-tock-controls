// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "keyboardbrightness.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>
#include <memory>

Q_LOGGING_CATEGORY(lcKeyboard, "org.ticktock.controls.keyboardbrightness", QtWarningMsg)

namespace
{
const QString service = QStringLiteral("org.kde.Solid.PowerManagement");
const QString path = QStringLiteral("/org/kde/Solid/PowerManagement/Actions/KeyboardBrightnessControl");
const QString interface = QStringLiteral("org.kde.Solid.PowerManagement.Actions.KeyboardBrightnessControl");
} // namespace

KeyboardBrightnessBinding::KeyboardBrightnessBinding(QObject *parent)
    : ValueBinding(parent)
    , m_watcher(service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange)
{
    ticktock::controls::BindingDescription desc;
    desc.id = "keyboard-brightness";
    desc.minimum = 0;
    desc.maximum = 1;
    desc.step = 0.25; // until the keyboard's levels are read
    desc.page = 0.5; // PLACEHOLDER
    desc.unit = "%";
    setDescription(desc);
    setCurrentLabel(QStringLiteral("Keyboard"));

    QDBusConnection bus = QDBusConnection::sessionBus();
    connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &KeyboardBrightnessBinding::reload);
    bus.connect(service, path, interface, QStringLiteral("keyboardBrightnessChanged"), this, SLOT(onBrightnessChanged(int)));
    bus.connect(service, path, interface, QStringLiteral("keyboardBrightnessMaxChanged"), this, SLOT(onMaxChanged(int)));
    reload();
}

void KeyboardBrightnessBinding::reload()
{
    const int generation = ++m_generation;
    // The levels first, then where it is: both answers before it shows.
    auto max = std::make_shared<int>(-1);
    auto level = std::make_shared<int>(-1);
    auto left = std::make_shared<int>(2);
    const auto done = [this, generation, max, level, left] {
        if (--*left > 0 || generation != m_generation) {
            return;
        }
        if (*max <= 0 || *level < 0) {
            qCDebug(lcKeyboard) << "no keyboard backlight from PowerDevil";
            m_max = 0;
            setCurrentAvailable(false);
            return;
        }
        m_max = *max;
        m_level = *level;
        applyRange();
        setCurrentValue(double(m_level) / m_max);
        setCurrentAvailable(true);
        Q_EMIT changed();
    };
    for (const auto &[method, out] : {std::pair{QStringLiteral("keyboardBrightnessMax"), max}, std::pair{QStringLiteral("keyboardBrightness"), level}}) {
        auto *w = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(service, path, interface, method)), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [w, out, done] {
            w->deleteLater();
            const QDBusPendingReply<int> reply = *w;
            if (reply.isValid()) {
                *out = reply.value();
            }
            done();
        });
    }
}

void KeyboardBrightnessBinding::onBrightnessChanged(int brightness)
{
    if (m_max > 0) {
        m_level = brightness;
        setCurrentValue(double(brightness) / m_max);
    }
}

void KeyboardBrightnessBinding::onMaxChanged(int max)
{
    m_max = max;
    applyRange();
    setCurrentAvailable(m_max > 0);
    if (m_max > 0) {
        setCurrentValue(double(std::min(m_level, m_max)) / m_max);
    }
}

void KeyboardBrightnessBinding::doRequestValue(double value)
{
    if (m_max <= 0) {
        rejectRequest(); // no backlight to set
        return;
    }
    // Toward where the request goes from the current level, so a step never
    // rounds back to where it is (as the screen's, audit CT-17).
    const double raw = std::clamp(value, 0.0, 1.0) * m_max;
    const double now = this->value() * m_max;
    const int level = raw < now - 1e-9 ? int(std::floor(raw + 1e-9)) : raw > now + 1e-9 ? int(std::ceil(raw - 1e-9)) : int(std::lround(raw));
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, interface, QStringLiteral("setKeyboardBrightnessSilent"));
    m << std::clamp(level, 0, m_max);
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        if (w->isError()) {
            qCWarning(lcKeyboard) << "setKeyboardBrightnessSilent failed:" << w->error().message();
            rejectRequest();
        }
    });
}

void KeyboardBrightnessBinding::applyRange()
{
    // One tick is one of the keyboard's levels (three on many laptops).
    ticktock::controls::BindingDescription desc = description();
    desc.step = m_max > 0 ? 1.0 / m_max : 0.25;
    desc.page = std::max(desc.step, 0.5);
    setDescription(desc);
}
