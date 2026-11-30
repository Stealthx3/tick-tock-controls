// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A helper base for bindings written in C++ (a static library, linked by the
// renderer and the host layer). What ControlHost needs from a binding is only
// its QObject interface, read by name (docs/bindings.md):
//
//   properties  bindingId, toggleBindingId, value, minimum, maximum, step,
//               page, unit, label, available, hasToggle, toggled, toggleLabel,
//               kind ("value" or "color"), color (a QColor, for color bindings)
//   signal      changed()
//   methods     request(double), requestSwitch(bool), requestColor(QColor)
//
// A menu's control slice names a binding by `bindingId` (menu format version
// 2, `control.binding`), and a flip slice may name a binding's switch by
// `toggleBindingId` (such as "output-mute" beside "output-volume").
// MemoryBinding (renderer) and the desktop's built-in bindings (host:
// OutputVolume, ScreenBrightness) derive from this base.

#pragma once

#include <QColor>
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
    /// "value" (a number) or "color" (the color wheel's, rule 2.13).
    Q_PROPERTY(QString kind READ kindName WRITE setKindName NOTIFY changed)
    /// A color binding's value.
    Q_PROPERTY(QColor color READ qcolor NOTIFY changed)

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
    ticktock::controls::Hsv color() const override;
    void requestColor(const ticktock::controls::Hsv &color) override;

    QString kindName() const;
    void setKindName(const QString &kind);
    QColor qcolor() const;
    static QColor toQColor(const ticktock::controls::Hsv &color);
    static ticktock::controls::Hsv fromQColor(const QColor &color);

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
    Q_INVOKABLE void requestColor(const QColor &color)
    {
        requestColor(fromQColor(color));
    }

Q_SIGNALS:
    void changed();

protected:
    /// The source: ask it for a new value or switch state. The value changes
    /// when the source confirms, through setCurrent*().
    virtual void doRequestValue(double value) = 0;
    virtual void doRequestToggled(bool on);
    virtual void doRequestColor(const ticktock::controls::Hsv &color);

    void setDescription(const ticktock::controls::BindingDescription &description);
    ticktock::controls::BindingDescription &descriptionRef()
    {
        return m_description;
    }
    void setCurrentValue(double value);
    void setCurrentAvailable(bool available);
    void setCurrentLabel(const QString &label);
    void setCurrentToggled(bool on);
    void setCurrentColor(const ticktock::controls::Hsv &color);
    /// Tell listeners (core and QML) that something changed.
    void publish();

private:
    ticktock::controls::BindingDescription m_description;
    double m_value = 0;
    bool m_available = false;
    QString m_label;
    bool m_toggled = false;
    ticktock::controls::Hsv m_color;
    QString m_toggleId;
};

