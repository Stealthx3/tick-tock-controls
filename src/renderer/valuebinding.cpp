// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "valuebinding.h"

#include <algorithm>
#include <cmath>

using ticktock::controls::BindingDescription;

ValueBinding::ValueBinding(QObject *parent)
    : QObject(parent)
{
}

BindingDescription ValueBinding::description() const
{
    return m_description;
}
bool ValueBinding::available() const
{
    return m_available;
}
double ValueBinding::value() const
{
    return m_value;
}
std::string ValueBinding::label() const
{
    return m_label.toStdString();
}
bool ValueBinding::toggled() const
{
    return m_toggled;
}

void ValueBinding::requestValue(double v)
{
    if (m_available) {
        doRequestValue(clamped(v));
    }
}

void ValueBinding::requestToggled(bool on)
{
    if (m_available) {
        doRequestToggled(on);
    }
}

void ValueBinding::doRequestToggled(bool on)
{
    (void)on;
}

QString ValueBinding::bindingId() const
{
    return QString::fromStdString(m_description.id);
}

void ValueBinding::setBindingId(const QString &id)
{
    if (id.toStdString() != m_description.id) {
        m_description.id = id.toStdString();
        publish();
    }
}

QString ValueBinding::toggleBindingId() const
{
    return m_toggleId;
}

void ValueBinding::setToggleBindingId(const QString &id)
{
    if (id != m_toggleId) {
        m_toggleId = id;
        publish();
    }
}

QString ValueBinding::valueText() const
{
    return QString::fromStdString(ticktock::controls::formatValue(m_description, m_value));
}

QString ValueBinding::labelText() const
{
    return m_label;
}

void ValueBinding::setDescription(const BindingDescription &description)
{
    const std::string id = m_description.id;
    m_description = description;
    if (m_description.id.empty()) {
        m_description.id = id;
    }
    publish();
}

void ValueBinding::setCurrentValue(double v)
{
    if (v != m_value) {
        m_value = v;
        publish();
    }
}

void ValueBinding::setCurrentAvailable(bool a)
{
    if (a != m_available) {
        m_available = a;
        publish();
    }
}

void ValueBinding::setCurrentLabel(const QString &l)
{
    if (l != m_label) {
        m_label = l;
        publish();
    }
}

void ValueBinding::setCurrentToggled(bool on)
{
    if (on != m_toggled) {
        m_toggled = on;
        publish();
    }
}

ticktock::controls::Hsv ValueBinding::color() const
{
    return m_color;
}

void ValueBinding::requestColor(const ticktock::controls::Hsv &color)
{
    if (m_available) {
        doRequestColor(color);
    }
}

void ValueBinding::doRequestColor(const ticktock::controls::Hsv &color)
{
    (void)color;
}

void ValueBinding::setCurrentColor(const ticktock::controls::Hsv &color)
{
    if (!(color == m_color)) {
        m_color = color;
        publish();
    }
}

QString ValueBinding::kindName() const
{
    return m_description.kind == ticktock::controls::BindingKind::Color ? QStringLiteral("color") : QStringLiteral("value");
}

void ValueBinding::setKindName(const QString &kind)
{
    const auto k = kind == QLatin1String("color") ? ticktock::controls::BindingKind::Color : ticktock::controls::BindingKind::Value;
    if (k != m_description.kind) {
        m_description.kind = k;
        publish();
    }
}

QColor ValueBinding::qcolor() const
{
    return toQColor(m_color);
}

QColor ValueBinding::toQColor(const ticktock::controls::Hsv &c)
{
    double h = std::fmod(c.h, 360);
    if (h < 0) {
        h += 360;
    }
    return QColor::fromHsvF(float(h / 360), float(std::clamp(c.s, 0.0, 1.0)), float(std::clamp(c.v, 0.0, 1.0)));
}

ticktock::controls::Hsv ValueBinding::fromQColor(const QColor &color)
{
    float h = 0, s = 0, v = 0;
    color.toHsv().getHsvF(&h, &s, &v);
    return {h < 0 ? 0.0 : double(h) * 360, double(s), double(v)}; // a grey has no hue (-1)
}

void ValueBinding::publish()
{
    notifyChanged();
    Q_EMIT changed();
}

double ValueBinding::minimum() const
{
    return m_description.minimum;
}
double ValueBinding::maximum() const
{
    return m_description.maximum;
}
double ValueBinding::step() const
{
    return m_description.step;
}
double ValueBinding::page() const
{
    return m_description.page;
}
QString ValueBinding::unit() const
{
    return QString::fromStdString(m_description.unit);
}
bool ValueBinding::hasToggle() const
{
    return m_description.hasToggle;
}
QString ValueBinding::toggleLabel() const
{
    return QString::fromStdString(m_description.toggleLabel);
}
