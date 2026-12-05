// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "colorwheelcontroller.h"

#include "valuebinding.h"

using namespace ticktock::controls;

namespace
{
QPointF q(Point p)
{
    return {p.x, p.y};
}
}

ColorWheelController::ColorWheelController(Binding *binding, const QString &title, QObject *parent)
    : QObject(parent)
    , m_title(title)
{
    if (binding && binding->description().kind == BindingKind::Color) {
        m_binding = binding;
    } else {
        // No such binding, or a number: nothing to pick (shown unavailable).
        m_missing = std::make_unique<MemoryBinding>();
        m_missing->setAvailable(false);
        m_binding = m_missing.get();
    }
    m_model = std::make_unique<ColorWheelModel>(*m_binding);
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->ticked = [this](int d) {
        Q_EMIT ticked(d);
    };
}

ColorWheelController::~ColorWheelController()
{
    m_model.reset(); // unsubscribes before the binding may go
}

QString ColorWheelController::label() const
{
    return QString::fromStdString(m_binding->label());
}
bool ColorWheelController::available() const
{
    return m_binding->available();
}
QColor ColorWheelController::color() const
{
    return ValueBinding::toQColor(m_model->color());
}
QString ColorWheelController::code() const
{
    return QString::fromStdString(m_model->code());
}
double ColorWheelController::hue() const
{
    return m_model->color().h;
}
double ColorWheelController::saturation() const
{
    return m_model->color().s;
}
double ColorWheelController::brightness() const
{
    return m_model->color().v;
}
QPointF ColorWheelController::hueMark() const
{
    return q(m_model->hueMark());
}
QPointF ColorWheelController::softMark() const
{
    return q(m_model->softMark());
}
double ColorWheelController::discRadius() const
{
    return m_model->discRadius();
}
QPointF ColorWheelController::center() const
{
    return q(m_model->center());
}
double ColorWheelController::hubRadius() const
{
    return m_model->hubRadius();
}
double ColorWheelController::radius() const
{
    return m_model->radius();
}
QPointF ColorWheelController::backCenter() const
{
    return q(m_model->backCenter());
}
double ColorWheelController::backRadius() const
{
    return m_model->backRadius();
}
bool ColorWheelController::dragging() const
{
    return m_model->pressedPart() == ColorWheelModel::Part::Ring;
}
bool ColorWheelController::softening() const
{
    return m_model->pressedPart() == ColorWheelModel::Part::Disc;
}
