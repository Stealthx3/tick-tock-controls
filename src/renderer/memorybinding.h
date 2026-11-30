// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <qqmlregistration.h>

#include "valuebinding.h"

/// A binding that keeps its value: for tests, demos and values the shell
/// owns. Everything is writable from QML.
class MemoryValueBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MemoryBinding)

    // The base's read-only properties, writable here.
    Q_PROPERTY(double current READ value WRITE setCurrent NOTIFY changed)
    Q_PROPERTY(double minimum READ minimum WRITE setMinimum NOTIFY changed)
    Q_PROPERTY(double maximum READ maximum WRITE setMaximum NOTIFY changed)
    Q_PROPERTY(double step READ step WRITE setStep NOTIFY changed)
    Q_PROPERTY(double page READ page WRITE setPage NOTIFY changed)
    Q_PROPERTY(QString unit READ unit WRITE setUnit NOTIFY changed)
    Q_PROPERTY(QString text READ labelText WRITE setText NOTIFY changed)
    Q_PROPERTY(bool present READ available WRITE setPresent NOTIFY changed)
    Q_PROPERTY(bool hasToggle READ hasToggle WRITE setHasToggle NOTIFY changed)
    Q_PROPERTY(bool on READ toggled WRITE setOn NOTIFY changed)
    /// A color binding's value (with kind: "color").
    Q_PROPERTY(QColor currentColor READ qcolor WRITE setCurrentColorValue NOTIFY changed)
    /// A pair binding's second value (with kind: "pair").
    Q_PROPERTY(double current2 READ value2 WRITE setCurrent2 NOTIFY changed)

public:
    explicit MemoryValueBinding(QObject *parent = nullptr);

    void setCurrent(double v);
    void setMinimum(double v);
    void setMaximum(double v);
    void setStep(double v);
    void setPage(double v);
    void setUnit(const QString &u);
    void setText(const QString &t);
    void setPresent(bool p);
    void setHasToggle(bool t);
    void setOn(bool on);
    void setCurrentColorValue(const QColor &color);
    void setCurrent2(double v);

protected:
    void doRequestValue(double value) override;
    void doRequestToggled(bool on) override;
    void doRequestColor(const ticktock::controls::Hsv &color) override;
    void doRequestPair(double value, double value2) override;
};
