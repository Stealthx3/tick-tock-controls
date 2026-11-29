// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The binding model in QML: a core Binding (binding.h) that QML can read and
// list. A host gives ControlHost its bindings; a menu's control slice names
// one by `bindingId` (menu format version 2, `control.binding`), and a flip
// slice may name a binding's switch by `toggleBindingId` (such as
// "output-mute" beside "output-volume").
//
// The built-in bindings for the desktop (output volume, screen brightness)
// are host code (src/host/bindings), because they talk to the system's
// services; MemoryBinding here keeps its value itself.

#pragma once

#include <QObject>
#include <QString>
#include <qqmlregistration.h>

#include <binding.h>

#include "ticktock_controls_qml_export.h"

class TICKTOCK_CONTROLS_QML_EXPORT ValueBinding : public QObject, public ticktock::controls::Binding
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ValueBinding is a base: use MemoryBinding or a host's built-in binding")

    Q_PROPERTY(QString bindingId READ bindingId WRITE setBindingId NOTIFY changed)
    Q_PROPERTY(QString toggleBindingId READ toggleBindingId WRITE setToggleBindingId NOTIFY changed)
    Q_PROPERTY(double value READ value NOTIFY changed)
    Q_PROPERTY(QString valueText READ valueText NOTIFY changed)
    Q_PROPERTY(QString label READ labelText NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool toggled READ toggled NOTIFY changed)

public:
    explicit ValueBinding(QObject *parent = nullptr);

    // ticktock::controls::Binding
    ticktock::controls::BindingDescription description() const override;
    bool available() const override;
    double value() const override;
    void requestValue(double value) override;
    std::string label() const override;
    bool toggled() const override;
    void requestToggled(bool on) override;

    QString bindingId() const;
    void setBindingId(const QString &id);
    QString toggleBindingId() const;
    void setToggleBindingId(const QString &id);
    QString valueText() const;
    QString labelText() const;

    Q_INVOKABLE void request(double value)
    {
        requestValue(value);
    }
    Q_INVOKABLE void requestSwitch(bool on)
    {
        requestToggled(on);
    }

Q_SIGNALS:
    void changed();

protected:
    /// The source: ask it for a new value or switch state. The value changes
    /// when the source confirms, through setCurrent*().
    virtual void doRequestValue(double value) = 0;
    virtual void doRequestToggled(bool on);

    void setDescription(const ticktock::controls::BindingDescription &description);
    ticktock::controls::BindingDescription &descriptionRef()
    {
        return m_description;
    }
    void setCurrentValue(double value);
    void setCurrentAvailable(bool available);
    void setCurrentLabel(const QString &label);
    void setCurrentToggled(bool on);
    /// Tell listeners (core and QML) that something changed.
    void publish();

private:
    ticktock::controls::BindingDescription m_description;
    double m_value = 0;
    bool m_available = false;
    QString m_label;
    bool m_toggled = false;
    QString m_toggleId;
};

/// A binding that keeps its value: for tests, demos and values the shell
/// owns. Everything is writable from QML.
class TICKTOCK_CONTROLS_QML_EXPORT MemoryValueBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MemoryBinding)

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

public:
    explicit MemoryValueBinding(QObject *parent = nullptr);

    double minimum() const;
    double maximum() const;
    double step() const;
    double page() const;
    QString unit() const;
    bool hasToggle() const;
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

protected:
    void doRequestValue(double value) override;
    void doRequestToggled(bool on) override;
};
