// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The built-in pair binding for the hub pad (rule 2.16, plate p. 46;
// maintainer decision 2026-11-30): night light as brightness (up) and warmth
// (right). Brightness is PowerDevil's, through ScreenBrightness; warmth is
// KWin's night light colour temperature (org.kde.KWin.NightLight).
//
// Warmth runs from 0 (6500 K, no tint) to 1 (1000 K), linear in kelvin: the
// range of the Night Light settings page (PLACEHOLDER mapping). A change is
// applied as that page applies its sliders: KWin's preview() tints the
// screen at once, and the temperature is saved to kwinrc's [NightColor]
// group with Notify, which KWin reloads; the preview then stops.
//
// Which temperature is saved (PLACEHOLDER, docs/status.md open point 34):
// the one in effect now, NightTemperature at night or with night light
// always on, DayTemperature by day. With night light off, a warmth above 0
// turns it on, always on.
//
// Presets from the plate: Day, Reading, Evening, Night (PLACEHOLDER values).
//
// Binding id: "night-light".

#pragma once

#include <KSharedConfig>
#include <QDBusServiceWatcher>
#include <QTimer>
#include <qqmlregistration.h>

#include <optional>

#include <valuebinding.h>

#include "screenbrightness.h"

class NightLightBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(NightLight)

    /// KWin's night light is there (its D-Bus service).
    Q_PROPERTY(bool nightLightPresent READ nightLightPresent NOTIFY changed)
    /// The colour temperature shown as warmth, in kelvin.
    Q_PROPERTY(int temperature READ temperature NOTIFY changed)

public:
    explicit NightLightBinding(QObject *parent = nullptr);

    static constexpr int coolest = 6500; ///< Warmth 0 (KWin's day default, no tint).
    static constexpr int warmest = 1000; ///< Warmth 1 (KWin's minimum).
    static int temperatureFor(double warmth);
    static double warmthFor(int temperature);

    bool nightLightPresent() const;
    int temperature() const;

    /// How long after the last change the temperature is saved (PLACEHOLDER).
    static constexpr int saveDelayMs = 600;

protected:
    void doRequestValue(double value) override;
    void doRequestPair(double value, double value2) override;

private Q_SLOTS:
    void reloadNightLight();
    void onPropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &invalidated);

private:
    void requestWarmth(double warmth);
    void save();
    void stopPreview();
    void update();

    ScreenBrightnessBinding m_brightness;
    QDBusServiceWatcher m_watcher;
    KSharedConfigPtr m_kwinrc;
    QTimer m_saveTimer;
    QTimer m_stopTimer;
    bool m_present = false;
    bool m_enabled = false;
    bool m_daylight = false;
    uint m_mode = 1; ///< KWin's NightLightMode: 0 always on (Constant), 1 by the time of day (DarkLight).
    int m_target = coolest; ///< KWin's targetTemperature.
    std::optional<int> m_preview; ///< Being previewed or saved.
    int m_generation = 0;
};
