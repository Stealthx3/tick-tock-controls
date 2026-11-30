// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "hubpadcontroller.h"

#include <QVariantMap>

using namespace ticktock::controls;

namespace
{
QPointF q(Point p)
{
    return {p.x, p.y};
}
QString s(const std::string &t)
{
    return QString::fromStdString(t);
}
}

HubPadController::HubPadController(Binding *binding, const QString &title, QObject *parent)
    : QObject(parent)
    , m_title(title)
{
    if (binding && binding->description().kind == BindingKind::Pair) {
        m_binding = binding;
    } else {
        m_missing = std::make_unique<MemoryBinding>();
        m_missing->setAvailable(false);
        m_binding = m_missing.get();
    }
    m_model = std::make_unique<HubPadModel>(*m_binding);
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->ticked = [this](int d) {
        Q_EMIT ticked(d);
    };
}

HubPadController::~HubPadController()
{
    m_model.reset();
}

QString HubPadController::label() const
{
    return s(m_binding->label());
}
bool HubPadController::available() const
{
    return m_binding->available();
}
QString HubPadController::valueText() const
{
    return s(formatValue(m_binding->description(), m_model->value()));
}
QString HubPadController::valueText2() const
{
    return s(formatValue(m_binding->description().secondAxis(), m_model->value2()));
}
double HubPadController::fraction() const
{
    return m_model->fraction();
}
double HubPadController::fraction2() const
{
    return m_model->fraction2();
}
QPointF HubPadController::puck() const
{
    return q(m_model->puck());
}
QPointF HubPadController::center() const
{
    return q(m_model->center());
}
double HubPadController::radius() const
{
    return m_model->radius();
}
double HubPadController::padRadius() const
{
    return m_model->padRadius();
}
QString HubPadController::padTop() const
{
    return s(m_binding->description().padTop);
}
QString HubPadController::padBottom() const
{
    return s(m_binding->description().padBottom);
}
QString HubPadController::padLeft() const
{
    return s(m_binding->description().padLeft);
}
QString HubPadController::padRight() const
{
    return s(m_binding->description().padRight);
}
QVariantList HubPadController::presets() const
{
    QVariantList out;
    const BindingDescription d = m_binding->description();
    const auto current = m_model->currentPreset();
    const auto pressed = m_model->pressedPart() == HubPadModel::Part::Preset ? m_model->pressedPreset() : std::nullopt;
    for (std::size_t i = 0; i < d.presets.size(); ++i) {
        out << QVariantMap{{QStringLiteral("label"), s(d.presets[i].label)},
                           {QStringLiteral("from"), m_model->presetFrom(i)},
                           {QStringLiteral("to"), m_model->presetTo(i)},
                           {QStringLiteral("current"), current == i},
                           {QStringLiteral("pressed"), pressed == i}};
    }
    return out;
}
QPointF HubPadController::backCenter() const
{
    return q(m_model->backCenter());
}
double HubPadController::backRadius() const
{
    return m_model->backRadius();
}
bool HubPadController::dragging() const
{
    return m_model->pressedPart() == HubPadModel::Part::Pad;
}
