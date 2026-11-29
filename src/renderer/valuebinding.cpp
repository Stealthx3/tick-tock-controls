// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "valuebinding.h"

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

void ValueBinding::publish()
{
    notifyChanged();
    Q_EMIT changed();
}

MemoryValueBinding::MemoryValueBinding(QObject *parent)
    : ValueBinding(parent)
{
    setCurrentAvailable(true);
}

double MemoryValueBinding::minimum() const
{
    return description().minimum;
}
double MemoryValueBinding::maximum() const
{
    return description().maximum;
}
double MemoryValueBinding::step() const
{
    return description().step;
}
double MemoryValueBinding::page() const
{
    return description().page;
}
QString MemoryValueBinding::unit() const
{
    return QString::fromStdString(description().unit);
}
bool MemoryValueBinding::hasToggle() const
{
    return description().hasToggle;
}
void MemoryValueBinding::setCurrent(double v)
{
    setCurrentValue(v);
}
void MemoryValueBinding::setMinimum(double v)
{
    descriptionRef().minimum = v;
    publish();
}
void MemoryValueBinding::setMaximum(double v)
{
    descriptionRef().maximum = v;
    publish();
}
void MemoryValueBinding::setStep(double v)
{
    descriptionRef().step = v;
    publish();
}
void MemoryValueBinding::setPage(double v)
{
    descriptionRef().page = v;
    publish();
}
void MemoryValueBinding::setUnit(const QString &u)
{
    descriptionRef().unit = u.toStdString();
    publish();
}
void MemoryValueBinding::setText(const QString &t)
{
    setCurrentLabel(t);
}
void MemoryValueBinding::setPresent(bool p)
{
    setCurrentAvailable(p);
}
void MemoryValueBinding::setHasToggle(bool t)
{
    descriptionRef().hasToggle = t;
    if (t && descriptionRef().toggleLabel.empty()) {
        descriptionRef().toggleLabel = "Mute"; // PLACEHOLDER wording
    }
    publish();
}
void MemoryValueBinding::setOn(bool on)
{
    setCurrentToggled(on);
}
void MemoryValueBinding::doRequestValue(double v)
{
    setCurrentValue(v);
}
void MemoryValueBinding::doRequestToggled(bool on)
{
    setCurrentToggled(on);
}
