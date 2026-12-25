// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The animation speed setting for the controls, as ControlLayer's
// motionScale. Read from ~/.config/ticktockrc: [Controls] ControlsSpeed, or
// [Animation] AllEffects when it is absent (the shared key, owned by the
// shell's settings; never written here). Follows changes live: through
// KConfigWatcher when a writer notifies (kwriteconfig6 --notify, the shell's
// settings page), and through the file itself when a notification is missed
// or comes before this object listens.
//
// Speeds (tick-tock-themes' ticktockrc conventions; maintainer, 2026-12-01):
// standard is the default half-speed look, motionScale 1. Off 0 (instant),
// faster 0.5, fast 2/3, slower 2; slow is no longer offered, and an old stored
// one is half speed, as slower (2026-12-16). The reel's and the dial's
// momentum follow the finger and have no speed.
//
//     ControlLayer { host: controls; motionScale: AnimationSpeed.motionScale }

#pragma once

#include <KConfigWatcher>
#include <KSharedConfig>
#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <qqmlregistration.h>

#include <memory>

class ControlsSettings;

class AnimationSpeed : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /// The speed in effect: off, faster, fast, standard, slow or slower.
    Q_PROPERTY(QString speed READ speed NOTIFY changed)
    /// For ControlLayer.motionScale: 1 is standard, 0 is off.
    Q_PROPERTY(double motionScale READ motionScale NOTIFY changed)

public:
    explicit AnimationSpeed(QObject *parent = nullptr);
    ~AnimationSpeed() override;

    /// The motionScale for a speed name; an unknown name is standard.
    static double scaleFor(const QString &speed);
    /// Whether `speed` names one of the speeds scaleFor() knows.
    static bool known(const QString &speed);
    /// The step name closest to a factor (for `speed`; motionScale keeps the factor).
    static QString nearestSpeed(double scale);

    QString speed() const;
    double motionScale() const;
    /// Read the file again (it also does so by itself when the file changes).
    Q_INVOKABLE void reload();

Q_SIGNALS:
    void changed();

private:
    std::unique_ptr<ControlsSettings> m_settings;
    void watchFile();
    KConfigWatcher::Ptr m_watcher;
    KConfigWatcher::Ptr m_plasmaWatcher; ///< kdeglobals, for Plasma's AnimationDurationFactor.
    KSharedConfigPtr m_plasma;
    QFileSystemWatcher m_files; ///< The file and its folder: a write replaces the file.
    QTimer m_settle; ///< One reload for a burst of file events.
    QString m_path;
    QString m_plasmaPath;
    QString m_speed;
    double m_scale = 1;
};
