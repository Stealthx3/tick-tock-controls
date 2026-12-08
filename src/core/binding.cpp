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

void Binding::notifyRejected()
{
    ++m_rejections;
    notifyChanged();
}

namespace
{
double clampTo(const BindingDescription &d, double v);
}

double Binding::clamped(double v) const
{
    return clampTo(description(), v);
}

double Binding::clamped2(double v) const
{
    return clampTo(description().secondAxis(), v);
}

std::vector<double> BindingDescription::stops() const
{
    std::vector<double> out = detents;
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::size_t BindingDescription::nearestStop(double value) const
{
    const std::vector<double> s = stops();
    std::size_t best = 0;
    for (std::size_t i = 1; i < s.size(); ++i) {
        if (std::abs(s[i] - value) < std::abs(s[best] - value)) {
            best = i;
        }
    }
    return best;
}

BindingDescription BindingDescription::secondAxis() const
{
    BindingDescription d;
    d.id = id;
    d.minimum = minimum2;
    d.maximum = maximum2;
    d.step = step2;
    d.page = page2;
    d.unit = unit2;
    return d;
}

namespace
{
double clampTo(const BindingDescription &d, double v)
{
    if (!d.detents.empty()) {
        return d.stops()[d.nearestStop(v)];
    }
    v = std::clamp(v, std::min(d.minimum, d.maximum), std::max(d.minimum, d.maximum));
    if (d.step > 0) {
        v = d.minimum + std::round((v - d.minimum) / d.step) * d.step;
        v = std::clamp(v, std::min(d.minimum, d.maximum), std::max(d.minimum, d.maximum));
    }
    return v;
}
} // namespace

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

Hsv MemoryBinding::color() const
{
    return m_color;
}

void MemoryBinding::requestColor(const Hsv &color)
{
    ++m_requests;
    if (m_deferred) {
        m_pendingColor = color;
        m_hasPendingColor = true;
        return;
    }
    setColor(color);
}

void MemoryBinding::setColor(const Hsv &color)
{
    if (!(color == m_color)) {
        m_color = color;
        notifyChanged();
    }
}

double MemoryBinding::value2() const
{
    return m_value2;
}

void MemoryBinding::requestPair(double v, double v2)
{
    ++m_requests;
    v = clamped(v);
    v2 = clamped2(v2);
    if (m_deferred) {
        m_pendingPair[0] = v;
        m_pendingPair[1] = v2;
        m_hasPendingPair = true;
        return;
    }
    if (v != m_value || v2 != m_value2) {
        m_value = v;
        m_value2 = v2;
        notifyChanged();
    }
}

void MemoryBinding::setValue2(double v)
{
    if (v != m_value2) {
        m_value2 = v;
        notifyChanged();
    }
}

void MemoryBinding::setDeferred(bool deferred)
{
    m_deferred = deferred;
}

void MemoryBinding::reject()
{
    m_hasPending = false;
    m_hasPendingPair = false;
    m_hasPendingColor = false;
    notifyRejected();
}

std::size_t MemoryBinding::deliver()
{
    std::size_t n = 0;
    if (m_hasPending) {
        m_hasPending = false;
        setValue(m_pending);
        ++n;
    }
    if (m_hasPendingPair) {
        m_hasPendingPair = false;
        m_value = m_pendingPair[0];
        m_value2 = m_pendingPair[1];
        notifyChanged();
        ++n;
    }
    if (m_hasPendingColor) {
        m_hasPendingColor = false;
        setColor(m_pendingColor);
        ++n;
    }
    return n;
}

void toRgb(const Hsv &c, double &r, double &g, double &b)
{
    const double h = std::fmod(std::fmod(c.h, 360) + 360, 360) / 60;
    const double s = std::clamp(c.s, 0.0, 1.0);
    const double v = std::clamp(c.v, 0.0, 1.0);
    const double chroma = v * s;
    const double x = chroma * (1 - std::abs(std::fmod(h, 2) - 1));
    double r1 = 0, g1 = 0, b1 = 0;
    switch (int(h)) {
    case 0: r1 = chroma; g1 = x; break;
    case 1: r1 = x; g1 = chroma; break;
    case 2: g1 = chroma; b1 = x; break;
    case 3: g1 = x; b1 = chroma; break;
    case 4: r1 = x; b1 = chroma; break;
    default: r1 = chroma; b1 = x; break;
    }
    const double m = v - chroma;
    r = r1 + m;
    g = g1 + m;
    b = b1 + m;
}

std::string colorCode(const Hsv &c)
{
    double r, g, b;
    toRgb(c, r, g, b);
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%02X%02X%02X", int(std::lround(r * 255)), int(std::lround(g * 255)), int(std::lround(b * 255)));
    return buf;
}

std::string formatValue(const BindingDescription &d, double value)
{
    char buf[64];
    if (d.unit == "%") {
        const double from = d.percentFromZero ? 0 : d.minimum;
        const double range = (d.fullScale > from ? d.fullScale : d.maximum) - from;
        const double share = range != 0 ? (value - from) / range * 100 : 0;
        std::snprintf(buf, sizeof buf, "%d%%", int(std::lround(share)));
        return buf;
    }
    std::snprintf(buf, sizeof buf, "%g", value);
    return d.unit.empty() ? std::string(buf) : std::string(buf) + " " + d.unit;
}

} // namespace ticktock::controls
