// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "animationspeed.h"

#include "controlssettings.h"

#include <KConfigGroup>
#include <QFileInfo>
#include <QStandardPaths>

AnimationSpeed::AnimationSpeed(QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<ControlsSettings>())
{
    // Any notified change reloads: reading two keys is cheap, and a group
    // filter would only add ways to miss one.
    m_watcher = KConfigWatcher::create(m_settings->sharedConfig());
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, &AnimationSpeed::reload);

    m_path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1String("/ticktockrc");
    m_settle.setSingleShot(true);
    m_settle.setInterval(50);
    connect(&m_settle, &QTimer::timeout, this, [this] {
        watchFile();
        reload();
    });
    connect(&m_files, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));
    connect(&m_files, &QFileSystemWatcher::directoryChanged, &m_settle, qOverload<>(&QTimer::start));
    m_files.addPath(QFileInfo(m_path).absolutePath());
    watchFile();
    reload();
}

AnimationSpeed::~AnimationSpeed() = default;

void AnimationSpeed::watchFile()
{
    // A writer replaces the file (a rename), which ends a watch on it.
    if (QFileInfo::exists(m_path) && !m_files.files().contains(m_path)) {
        m_files.addPath(m_path);
    }
}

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
        return 2.0 / 3; // 1.5x the speed
    }
    // "slow" is no longer offered: an old stored one is half speed.
    if (s == QLatin1String("slower") || s == QLatin1String("slow")) {
        return 2;
    }
    return 1; // standard, or a name this version does not know
}

bool AnimationSpeed::known(const QString &speed)
{
    static const QStringList names{QStringLiteral("off"), QStringLiteral("faster"), QStringLiteral("fast"), QStringLiteral("standard"), QStringLiteral("slow"), QStringLiteral("slower")};
    return names.contains(speed.trimmed().toLower());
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
    // The controls' own key, when it names a speed; absent or unknown, it
    // follows AllEffects (tick-tock-themes docs/settings-conventions.md;
    // audit CT-25).
    const QString own = m_settings->controlsSpeed().trimmed().toLower();
    QString speed = known(own) ? own : m_settings->allEffects().trimmed().toLower();
    if (speed.isEmpty()) {
        speed = QStringLiteral("standard");
    }
    if (speed != m_speed) {
        m_speed = speed;
        Q_EMIT changed();
    }
}
