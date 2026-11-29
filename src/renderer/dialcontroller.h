// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The dial (core dial.h) for QML: what DialView draws. ControlHost makes one
// when a dial slice opens and feeds it the input.

#pragma once

#include <QObject>
#include <QPointF>
#include <QString>
#include <qqmlregistration.h>

#include <dial.h>

#include <memory>

class ValueBinding;

class DialController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the dial")

    Q_PROPERTY(QString valueText READ valueText NOTIFY changed)
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(double value READ value NOTIFY changed)
    Q_PROPERTY(double fraction READ fraction NOTIFY changed)
    Q_PROPERTY(double rotation READ rotation NOTIFY changed)
    Q_PROPERTY(bool hasMute READ hasMute NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(QString muteLabel READ muteLabel NOTIFY changed)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double hubRadius READ hubRadius NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    Q_PROPERTY(QPointF muteCenter READ muteCenter NOTIFY changed)
    Q_PROPERTY(double muteRadius READ muteRadius NOTIFY changed)
    Q_PROPERTY(double barLeft READ barLeft NOTIFY changed)
    Q_PROPERTY(double barRight READ barRight NOTIFY changed)
    Q_PROPERTY(double barY READ barY NOTIFY changed)
    Q_PROPERTY(bool dragging READ dragging NOTIFY changed)
    Q_PROPERTY(QString bindingId READ bindingId CONSTANT)

public:
    /// `binding` may be null when the menu names a binding no host provides:
    /// the dial then shows the value as unavailable.
    DialController(ValueBinding *binding, const QString &bindingId, const QString &title, QObject *parent = nullptr);
    ~DialController() override;

    ticktock::controls::DialModel &model()
    {
        return *m_model;
    }

    QString valueText() const;
    QString label() const;
    QString title() const;
    bool available() const;
    double value() const;
    double fraction() const;
    double rotation() const;
    bool hasMute() const;
    bool muted() const;
    QString muteLabel() const;
    QPointF center() const;
    double hubRadius() const;
    double radius() const;
    QPointF backCenter() const;
    double backRadius() const;
    QPointF muteCenter() const;
    double muteRadius() const;
    double barLeft() const;
    double barRight() const;
    double barY() const;
    bool dragging() const;
    QString bindingId() const;

Q_SIGNALS:
    void changed();
    /// One per step (rule 2.9's tick): +1 up, -1 down.
    void ticked(int direction);

private:
    std::unique_ptr<ticktock::controls::MemoryBinding> m_missing; ///< Stands in for a binding no host has.
    ticktock::controls::Binding *m_binding;
    std::unique_ptr<ticktock::controls::DialModel> m_model;
    QString m_bindingId;
    QString m_title;
};
