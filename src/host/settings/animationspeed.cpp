// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "animationspeed.h"

#include "controlssettings.h"

#include <KConfigGroup>

AnimationSpeed::AnimationSpeed(QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<ControlsSettings>())
{
    m_watcher = KConfigWatcher::create(m_settings->sharedConfig());
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("Animation") || group.name() == QLatin1String("Controls")) {
            reload();
        }
    });
    reload();
}

AnimationSpeed::~AnimationSpeed() = default;

double AnimationSpeed::scaleFor(const QString &speed)
{
    const QString s = speed.trimmed().toLower();
    if (s == QLatin1String("off")) {
        return 0;
    }
    if (s == QLatin1String("faster")) {
        return 0.5;
    }
    if (s == QLatin1String("fast")) {
        return 0.75;
    }
    if (s == QLatin1String("slow")) {
        return 1.5;
    }
    if (s == QLatin1String("slower")) {
        return 2;
    }
    return 1; // standard, or a name this version does not know
}

QString AnimationSpeed::speed() const
{
    return m_speed;
}

double AnimationSpeed::motionScale() const
{
    return scaleFor(m_speed);
}

void AnimationSpeed::reload()
{
    m_settings->sharedConfig()->reparseConfiguration();
    m_settings->read();
    const QString own = m_settings->controlsSpeed().trimmed();
    QString speed = own.isEmpty() ? m_settings->allEffects().trimmed().toLower() : own.toLower();
    if (speed.isEmpty()) {
        speed = QStringLiteral("standard");
    }
    if (speed != m_speed) {
        m_speed = speed;
        Q_EMIT changed();
    }
}
