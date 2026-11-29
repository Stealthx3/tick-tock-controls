// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "binding.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace ticktock::controls
{

std::size_t Binding::subscribe(Listener listener)
{
    const std::size_t id = m_next++;
    m_listeners.emplace(id, std::move(listener));
    return id;
}

void Binding::unsubscribe(std::size_t id)
{
    m_listeners.erase(id);
}

void Binding::notifyChanged()
{
    // Listeners may unsubscribe while being told.
    std::vector<Listener> listeners;
    for (const auto &[id, l] : m_listeners) {
        listeners.push_back(l);
    }
    for (const Listener &l : listeners) {
        l();
    }
}

double Binding::clamped(double v) const
{
    const BindingDescription d = description();
    v = std::clamp(v, std::min(d.minimum, d.maximum), std::max(d.minimum, d.maximum));
    if (d.step > 0) {
        v = d.minimum + std::round((v - d.minimum) / d.step) * d.step;
        v = std::clamp(v, std::min(d.minimum, d.maximum), std::max(d.minimum, d.maximum));
    }
    return v;
}

MemoryBinding::MemoryBinding(BindingDescription description, double value)
    : m_description(std::move(description))
    , m_value(value)
{
}

BindingDescription MemoryBinding::description() const
{
    return m_description;
}
bool MemoryBinding::available() const
{
    return m_available;
}
double MemoryBinding::value() const
{
    return m_value;
}
std::string MemoryBinding::label() const
{
    return m_label;
}
bool MemoryBinding::toggled() const
{
    return m_toggled;
}

void MemoryBinding::requestValue(double v)
{
    ++m_requests;
    v = clamped(v);
    if (m_deferred) {
        m_pending = v;
        m_hasPending = true;
        return;
    }
    setValue(v);
}

void MemoryBinding::requestToggled(bool on)
{
    setToggled(on);
}

void MemoryBinding::setDescription(BindingDescription description)
{
    m_description = std::move(description);
    notifyChanged();
}

void MemoryBinding::setAvailable(bool available)
{
    if (available != m_available) {
        m_available = available;
        notifyChanged();
    }
}

void MemoryBinding::setLabel(std::string label)
{
    if (label != m_label) {
        m_label = std::move(label);
        notifyChanged();
    }
}

void MemoryBinding::setValue(double v)
{
    if (v != m_value) {
        m_value = v;
        notifyChanged();
    }
}

void MemoryBinding::setToggled(bool on)
{
    if (on != m_toggled) {
        m_toggled = on;
        notifyChanged();
    }
}

void MemoryBinding::setDeferred(bool deferred)
{
    m_deferred = deferred;
}

std::size_t MemoryBinding::deliver()
{
    if (!m_hasPending) {
        return 0;
    }
    m_hasPending = false;
    setValue(m_pending);
    return 1;
}

std::string formatValue(const BindingDescription &d, double value)
{
    char buf[64];
    if (d.unit == "%") {
        const double range = d.maximum - d.minimum;
        const double share = range != 0 ? (value - d.minimum) / range * 100 : 0;
        std::snprintf(buf, sizeof buf, "%d%%", int(std::lround(share)));
        return buf;
    }
    std::snprintf(buf, sizeof buf, "%g", value);
    return d.unit.empty() ? std::string(buf) : std::string(buf) + " " + d.unit;
}

} // namespace ticktock::controls
