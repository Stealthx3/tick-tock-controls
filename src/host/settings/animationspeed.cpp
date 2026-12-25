// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "animationspeed.h"

#include "controlssettings.h"

#include <KConfigGroup>

#include <algorithm>
#include <cmath>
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

    // Plasma's global animation speed lives in kdeglobals (the full cascade).
    m_plasma = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
    m_plasmaWatcher = KConfigWatcher::create(m_plasma);
    connect(m_plasmaWatcher.data(), &KConfigWatcher::configChanged, this, &AnimationSpeed::reload);

    m_path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1String("/ticktockrc");
    m_settle.setSingleShot(true);
    m_settle.setInterval(50);
    connect(&m_settle, &QTimer::timeout, this, [this] {
        watchFile();
        reload();
    });
    connect(&m_files, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));
    connect(&m_files, &QFileSystemWatcher::directoryChanged, &m_settle, qOverload<>(&QTimer::start));
    m_plasmaPath = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1String("/kdeglobals");
    m_files.addPath(QFileInfo(m_path).absolutePath());
    watchFile();
    reload();
}

AnimationSpeed::~AnimationSpeed() = default;

void AnimationSpeed::watchFile()
{
    // A writer replaces the file (a rename), which ends a watch on it.
    for (const QString &path : {m_path, m_plasmaPath}) {
        if (QFileInfo::exists(path) && !m_files.files().contains(path)) {
            m_files.addPath(path);
        }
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
    return m_scale;
}

void AnimationSpeed::reload()
{
    m_settings->sharedConfig()->reparseConfiguration();
    m_settings->read();
    m_plasma->reparseConfiguration();

    // The controls' own key, when it names a speed; absent or unknown, it
    // follows the all-effects factor (tick-tock-themes
    // docs/settings-conventions.md; audit CT-25).
    const QString own = m_settings->controlsSpeed().trimmed().toLower();
    QString speed;
    double scale = 1;
    if (known(own)) {
        speed = own;
        scale = scaleFor(own);
    } else {
        const KConfigGroup kde = m_plasma->group(QStringLiteral("KDE"));
        if (kde.hasKey("AnimationDurationFactor")) {
            // Plasma's key wins; a negative value reads as 0 (off).
            scale = std::max(0.0, kde.readEntry("AnimationDurationFactor", 1.0));
            speed = nearestSpeed(scale);
        } else {
            const QString all = m_settings->allEffects().trimmed().toLower();
            if (!m_settings->movedToPlasma() && known(all)) {
                speed = all;
                scale = scaleFor(all);
            }
        }
    }
    if (speed.isEmpty()) {
        speed = QStringLiteral("standard");
    }
    if (speed != m_speed || scale != m_scale) {
        m_speed = speed;
        m_scale = scale;
        Q_EMIT changed();
    }
}

QString AnimationSpeed::nearestSpeed(double scale)
{
    // The name for Plasma's factor: the closest of the steps, for `speed`.
    // motionScale carries the exact factor.
    QString best = QStringLiteral("standard");
    double distance = std::abs(scale - 1);
    for (const char *name : {"off", "faster", "fast", "slower"}) {
        const double d = std::abs(scale - scaleFor(QLatin1String(name)));
        if (d < distance) {
            distance = d;
            best = QLatin1String(name);
        }
    }
    return best;
}
