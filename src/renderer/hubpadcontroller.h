// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The hub pad (core hubpad.h) for QML: what HubPadView draws. ControlHost
// makes one when a hub-pad slice opens and feeds it the input.

#pragma once

#include <QObject>
#include <QPointF>
#include <QString>
#include <QVariantList>
#include <qqmlregistration.h>

#include <hubpad.h>

#include <memory>

class HubPadController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the hub pad")

    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    /// The two values as the pad writes them: vertical, then horizontal.
    Q_PROPERTY(QString valueText READ valueText NOTIFY changed)
    Q_PROPERTY(QString valueText2 READ valueText2 NOTIFY changed)
    Q_PROPERTY(double fraction READ fraction NOTIFY changed)
    Q_PROPERTY(double fraction2 READ fraction2 NOTIFY changed)
    /// One step of each value as a share of its range, in percent (for screen readers).
    Q_PROPERTY(double stepPercent READ stepPercent NOTIFY changed)
    Q_PROPERTY(double stepPercent2 READ stepPercent2 NOTIFY changed)
    Q_PROPERTY(QPointF puck READ puck NOTIFY changed)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    /// The round pad's radius (rule 2.16).
    Q_PROPERTY(double padRadius READ padRadius NOTIFY changed)
    Q_PROPERTY(QString padTop READ padTop NOTIFY changed)
    Q_PROPERTY(QString padBottom READ padBottom NOTIFY changed)
    Q_PROPERTY(QString padLeft READ padLeft NOTIFY changed)
    Q_PROPERTY(QString padRight READ padRight NOTIFY changed)
    /// The preset slices: label, from, to (degrees clockwise from 12),
    /// current (the values match it), pressed.
    Q_PROPERTY(QVariantList presets READ presets NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    Q_PROPERTY(bool dragging READ dragging NOTIFY changed)

public:
    /// `binding` may be null, or not a pair binding: the pad then shows as
    /// unavailable.
    HubPadController(ticktock::controls::Binding *binding, const QString &title, QObject *parent = nullptr);
    ~HubPadController() override;

    ticktock::controls::HubPadModel &model()
    {
        return *m_model;
    }

    QString title() const
    {
        return m_title;
    }
    QString label() const;
    bool available() const;
    QString valueText() const;
    QString valueText2() const;
    double fraction() const;
    double fraction2() const;
    double stepPercent() const;
    double stepPercent2() const;
    QPointF puck() const;
    QPointF center() const;
    double radius() const;
    double padRadius() const;
    QString padTop() const;
    QString padBottom() const;
    QString padLeft() const;
    QString padRight() const;
    QVariantList presets() const;
    QPointF backCenter() const;
    double backRadius() const;
    bool dragging() const;

Q_SIGNALS:
    void changed();
    void ticked(int direction);
    /// A preset slice was chosen: the view flashes it (motion studies).
    void presetApplied(int index);

private:
    std::unique_ptr<ticktock::controls::MemoryBinding> m_missing;
    ticktock::controls::Binding *m_binding;
    std::unique_ptr<ticktock::controls::HubPadModel> m_model;
    QString m_title;
};
