// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "dialcontroller.h"

#include "valuebinding.h"

using namespace ticktock::controls;

DialController::DialController(ValueBinding *binding, const QString &bindingId, const QString &title, QObject *parent)
    : QObject(parent)
    , m_bindingId(bindingId)
    , m_title(title)
{
    if (binding) {
        m_binding = binding;
    } else {
        BindingDescription d;
        d.id = bindingId.toStdString();
        m_missing = std::make_unique<MemoryBinding>(d, 0);
        m_missing->setAvailable(false);
        m_binding = m_missing.get();
    }
    m_model = std::make_unique<DialModel>(*m_binding);
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->ticked = [this](int d) {
        Q_EMIT ticked(d);
    };
}

DialController::~DialController()
{
    m_model.reset(); // unsubscribes before the binding may go
}

QString DialController::valueText() const
{
    // PLACEHOLDER wording, English until the shell has translations.
    return available() ? QString::fromStdString(m_model->valueText()) : QStringLiteral("Not available");
}
QString DialController::label() const
{
    const QString l = QString::fromStdString(m_binding->label());
    return l.isEmpty() ? m_title : l;
}
QString DialController::title() const
{
    return m_title;
}
bool DialController::available() const
{
    return m_binding->available();
}
double DialController::value() const
{
    return m_model->value();
}
double DialController::fraction() const
{
    return m_model->fraction();
}
double DialController::rotation() const
{
    return m_model->rotation();
}
bool DialController::hasMute() const
{
    return m_model->hasMute();
}
bool DialController::muted() const
{
    return m_binding->toggled();
}
QString DialController::muteLabel() const
{
    return QString::fromStdString(m_binding->description().toggleLabel);
}
QPointF DialController::center() const
{
    return {m_model->center().x, m_model->center().y};
}
double DialController::hubRadius() const
{
    return m_model->hubRadius();
}
double DialController::radius() const
{
    return m_model->radius();
}
QPointF DialController::backCenter() const
{
    return {m_model->backCenter().x, m_model->backCenter().y};
}
double DialController::backRadius() const
{
    return m_model->backRadius();
}
QPointF DialController::muteCenter() const
{
    return {m_model->muteCenter().x, m_model->muteCenter().y};
}
double DialController::muteRadius() const
{
    return m_model->muteRadius();
}
double DialController::barLeft() const
{
    return m_model->barLeft();
}
double DialController::barRight() const
{
    return m_model->barRight();
}
double DialController::barY() const
{
    return m_model->barY();
}
bool DialController::dragging() const
{
    return m_model->pressedPart() == DialPart::Bar || m_model->pressedPart() == DialPart::Rim;
}
QString DialController::bindingId() const
{
    return m_bindingId;
}
