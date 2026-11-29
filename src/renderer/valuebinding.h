// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A helper base for bindings written in C++ (a static library, linked by the
// renderer and the host layer). What ControlHost needs from a binding is only
// its QObject interface, read by name (docs/bindings.md):
//
//   properties  bindingId, toggleBindingId, value, minimum, maximum, step,
//               page, unit, label, available, hasToggle, toggled, toggleLabel
//   signal      changed()
//   methods     request(double), requestSwitch(bool)
//
// A menu's control slice names a binding by `bindingId` (menu format version
// 2, `control.binding`), and a flip slice may name a binding's switch by
// `toggleBindingId` (such as "output-mute" beside "output-volume").
// MemoryBinding (renderer) and the desktop's built-in bindings (host:
// OutputVolume, ScreenBrightness) derive from this base.

#pragma once

#include <QObject>
#include <QString>

#include <binding.h>

class ValueBinding : public QObject, public ticktock::controls::Binding
{
    Q_OBJECT

    Q_PROPERTY(QString bindingId READ bindingId WRITE setBindingId NOTIFY changed)
    Q_PROPERTY(QString toggleBindingId READ toggleBindingId WRITE setToggleBindingId NOTIFY changed)
    Q_PROPERTY(double value READ value NOTIFY changed)
    Q_PROPERTY(QString valueText READ valueText NOTIFY changed)
    Q_PROPERTY(QString label READ labelText NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool toggled READ toggled NOTIFY changed)
    Q_PROPERTY(double minimum READ minimum NOTIFY changed)
    Q_PROPERTY(double maximum READ maximum NOTIFY changed)
    Q_PROPERTY(double step READ step NOTIFY changed)
    Q_PROPERTY(double page READ page NOTIFY changed)
    Q_PROPERTY(QString unit READ unit NOTIFY changed)
    Q_PROPERTY(bool hasToggle READ hasToggle NOTIFY changed)
    Q_PROPERTY(QString toggleLabel READ toggleLabel NOTIFY changed)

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
    double minimum() const;
    double maximum() const;
    double step() const;
    double page() const;
    QString unit() const;
    bool hasToggle() const;
    QString toggleLabel() const;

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

