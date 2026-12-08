// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The built-in binding for screen brightness (case study p. 40, "Built-in
// bindings"): PowerDevil's org.kde.ScreenBrightness D-Bus service (Plasma 6.2
// and later). PLACEHOLDER choices, listed in docs/status.md: the first
// internal display (else the first display PowerDevil lists) is the one
// turned; one tick is 5% of its range; PowerDevil's own on-screen indicator
// is suppressed, since the dial shows the value.
//
// Binding id: "screen-brightness".

#pragma once

#include <QDBusServiceWatcher>
#include <qqmlregistration.h>

#include <valuebinding.h>

class ScreenBrightnessBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ScreenBrightness)

    /// The display being turned (PowerDevil's D-Bus name for it, "display0").
    Q_PROPERTY(QString display READ display NOTIFY changed)

public:
    explicit ScreenBrightnessBinding(QObject *parent = nullptr);

    QString display() const;

protected:
    void doRequestValue(double value) override;

private Q_SLOTS:
    void reload();
    void onBrightnessChanged(const QString &display, int brightness, const QString &sourceClient, const QString &sourceContext);
    void onRangeChanged(const QString &display, int maxBrightness, int brightness);

private:
    void readDisplay(const QStringList &names, int index, const QString &fallback);
    void readValues();
    void applyRange();

    QDBusServiceWatcher m_watcher;
    QString m_display;
    int m_max = 0;
    int m_generation = 0; ///< Replies to an older reload() are dropped.
};
