// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The built-in binding for the keyboard's backlight: PowerDevil's
// KeyboardBrightnessControl action (org.kde.Solid.PowerManagement, the
// action Plasma's battery applet turns). For the Timepiece's Battery pie
// (missing tools 1, the maintainer approved 2026-12-22). Available while
// PowerDevil offers the action, which it does only when the keyboard has a
// backlight. Unlike the screen, it may go dark: 0 is off. One tick is one
// of the keyboard's own levels. PowerDevil's on-screen indicator is
// suppressed (setKeyboardBrightnessSilent), since the dial shows the value.
//
// Binding id: "keyboard-brightness".

#pragma once

#include <QDBusServiceWatcher>
#include <qqmlregistration.h>

#include <valuebinding.h>

class KeyboardBrightnessBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(KeyboardBrightness)

public:
    explicit KeyboardBrightnessBinding(QObject *parent = nullptr);

protected:
    void doRequestValue(double value) override;

private Q_SLOTS:
    void reload();
    void onBrightnessChanged(int brightness);
    void onMaxChanged(int max);

private:
    void applyRange();

    QDBusServiceWatcher m_watcher;
    int m_max = 0;
    int m_level = 0;
    int m_generation = 0; ///< Replies to an older reload() are dropped.
};
