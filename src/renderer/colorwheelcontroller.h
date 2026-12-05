// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The color wheel (core colorwheel.h) for QML: what ColorWheelView draws.
// ControlHost makes one when a color-wheel slice opens and feeds it the input.

#pragma once

#include <QColor>
#include <QObject>
#include <QPointF>
#include <QString>
#include <qqmlregistration.h>

#include <colorwheel.h>

#include <memory>

class ColorWheelController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the color wheel")

    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    /// The chosen color, and its code for the hub ("#3A7BD5").
    Q_PROPERTY(QColor color READ color NOTIFY changed)
    Q_PROPERTY(QString code READ code NOTIFY changed)
    Q_PROPERTY(double hue READ hue NOTIFY changed)
    Q_PROPERTY(double saturation READ saturation NOTIFY changed)
    /// The wheel's brightness (HSV value), kept while picking.
    Q_PROPERTY(double brightness READ brightness NOTIFY changed)
    /// The ring's mark (the hue) and the disc's (the softness).
    Q_PROPERTY(QPointF hueMark READ hueMark NOTIFY changed)
    Q_PROPERTY(QPointF softMark READ softMark NOTIFY changed)
    Q_PROPERTY(double discRadius READ discRadius NOTIFY changed)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double hubRadius READ hubRadius NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    /// A drag on the ring, or on the disc.
    Q_PROPERTY(bool dragging READ dragging NOTIFY changed)
    Q_PROPERTY(bool softening READ softening NOTIFY changed)

public:
    /// `binding` may be null, or not a color binding: the wheel then shows
    /// as unavailable.
    ColorWheelController(ticktock::controls::Binding *binding, const QString &title, QObject *parent = nullptr);
    ~ColorWheelController() override;

    ticktock::controls::ColorWheelModel &model()
    {
        return *m_model;
    }

    QString title() const
    {
        return m_title;
    }
    QString label() const;
    bool available() const;
    QColor color() const;
    QString code() const;
    double hue() const;
    double saturation() const;
    double brightness() const;
    QPointF hueMark() const;
    QPointF softMark() const;
    double discRadius() const;
    QPointF center() const;
    double hubRadius() const;
    double radius() const;
    QPointF backCenter() const;
    double backRadius() const;
    bool dragging() const;
    bool softening() const;

Q_SIGNALS:
    void changed();
    void ticked(int direction);

private:
    std::unique_ptr<ticktock::controls::MemoryBinding> m_missing;
    ticktock::controls::Binding *m_binding;
    std::unique_ptr<ticktock::controls::ColorWheelModel> m_model;
    QString m_title;
};
