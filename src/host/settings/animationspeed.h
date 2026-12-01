// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The animation speed setting for the controls, as ControlLayer's
// motionScale. Read from ~/.config/ticktockrc: [Controls] ControlsSpeed, or
// [Animation] AllEffects when it is absent (the shared key, owned by the
// shell's settings; never written here). Follows changes live.
//
// Speeds (tick-tock-themes' ticktockrc conventions; maintainer, 2026-12-01):
// standard is the default half-speed look, motionScale 1. Off 0 (instant),
// faster 0.5, fast 0.75, slow 1.5, slower 2. The reel's and the dial's
// momentum follow the finger and have no speed.
//
//     ControlLayer { host: controls; motionScale: AnimationSpeed.motionScale }

#pragma once

#include <KConfigWatcher>
#include <QObject>
#include <QString>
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

    QString speed() const;
    double motionScale() const;
    /// Read the file again (it also does so by itself when the file changes).
    Q_INVOKABLE void reload();

Q_SIGNALS:
    void changed();

private:
    std::unique_ptr<ControlsSettings> m_settings;
    KConfigWatcher::Ptr m_watcher;
    QString m_speed;
};
