// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A helper base for bindings written in C++ (a static library, linked by the
// renderer and the host layer). What ControlHost needs from a binding is only
// its QObject interface, read by name (docs/bindings.md):
//
//   properties  bindingId, toggleBindingId, value, minimum, maximum, step,
//               page, unit, label, available, hasToggle, toggled, toggleLabel,
//               kind ("value", "color" or "pair"), color (a QColor, for
//               color bindings); for pair bindings value2, minimum2,
//               maximum2, step2, page2, unit2, padTop, padBottom, padLeft,
//               padRight, presets (a list of {label, value, value2});
//               detents (optional: a list of numbers, uneven stops)
//   signal      changed(); optional: rejected() (a request was refused)
//   methods     request(double), requestSwitch(bool), requestColor(QColor),
//               requestPair(double, double)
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
#include <QVariantList>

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
    // A pair binding's second value and its description (the hub pad's
    // horizontal axis), the pad's edge words and its presets.
    Q_PROPERTY(double value2 READ value2 NOTIFY changed)
    /// For "%": the value written as 100% when it is not the maximum, and
    /// whether to count from 0 rather than the minimum (interface version 6).
    Q_PROPERTY(double fullScale READ fullScale WRITE setFullScale NOTIFY changed)
    Q_PROPERTY(bool percentFromZero READ percentFromZero WRITE setPercentFromZero NOTIFY changed)
    Q_PROPERTY(double minimum2 READ minimum2 WRITE setMinimum2 NOTIFY changed)
    Q_PROPERTY(double maximum2 READ maximum2 WRITE setMaximum2 NOTIFY changed)
    Q_PROPERTY(double step2 READ step2 WRITE setStep2 NOTIFY changed)
    Q_PROPERTY(double page2 READ page2 WRITE setPage2 NOTIFY changed)
    Q_PROPERTY(QString unit2 READ unit2 WRITE setUnit2 NOTIFY changed)
    Q_PROPERTY(QString padTop READ padTop WRITE setPadTop NOTIFY changed)
    Q_PROPERTY(QString padBottom READ padBottom WRITE setPadBottom NOTIFY changed)
    Q_PROPERTY(QString padLeft READ padLeft WRITE setPadLeft NOTIFY changed)
    Q_PROPERTY(QString padRight READ padRight WRITE setPadRight NOTIFY changed)
    /// Each {label, value, value2}.
    Q_PROPERTY(QVariantList presets READ presets WRITE setPresets NOTIFY changed)
    /// Uneven detent stops (interface version 4); empty for the step grid.
    Q_PROPERTY(QVariantList detents READ detents WRITE setDetents NOTIFY changed)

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

    double value2() const override;
    Q_INVOKABLE void requestPair(double value, double value2) override;
    double fullScale() const;
    void setFullScale(double v);
    bool percentFromZero() const;
    void setPercentFromZero(bool v);
    double minimum2() const;
    void setMinimum2(double v);
    double maximum2() const;
    void setMaximum2(double v);
    double step2() const;
    void setStep2(double v);
    double page2() const;
    void setPage2(double v);
    QString unit2() const;
    void setUnit2(const QString &u);
    QString padTop() const;
    void setPadTop(const QString &t);
    QString padBottom() const;
    void setPadBottom(const QString &t);
    QString padLeft() const;
    void setPadLeft(const QString &t);
    QString padRight() const;
    void setPadRight(const QString &t);
    QVariantList presets() const;
    void setPresets(const QVariantList &presets);
    QVariantList detents() const;
    void setDetents(const QVariantList &detents);
    /// Detents as a binding object lists them, for the core.
    static std::vector<double> detentsFrom(const QVariantList &list);
    /// Presets as a binding object lists them, for the core.
    static std::vector<ticktock::controls::BindingPreset> presetsFrom(const QVariantList &list);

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
    /// The value as asked, kept to the range but not to the step grid: for a
    /// host's own steps (the Timepiece's scroll over its volume glyph takes
    /// Plasma's 5% step, which the 2% grid made 6%). A control's own input
    /// still goes through request() and the grid (rule 2.10).
    Q_INVOKABLE void requestExact(double value);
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
    /// A request was refused or failed (interface version 5): controls drop
    /// what they were showing and show `value` again.
    void rejected();

protected:
    /// The source: ask it for a new value or switch state. The value changes
    /// when the source confirms, through setCurrent*().
    virtual void doRequestValue(double value) = 0;
    virtual void doRequestToggled(bool on);
    virtual void doRequestColor(const ticktock::controls::Hsv &color);
    virtual void doRequestPair(double value, double value2);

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
    void setCurrentPair(double value, double value2);
    /// Tell listeners (core and QML) that something changed.
    void publish();
    /// The source refused or failed to apply a request (audit CT-08).
    void rejectRequest();

private:
    ticktock::controls::BindingDescription m_description;
    double m_value = 0;
    bool m_available = false;
    QString m_label;
    bool m_toggled = false;
    ticktock::controls::Hsv m_color;
    double m_value2 = 0;
    QString m_toggleId;
};

