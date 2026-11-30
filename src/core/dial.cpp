// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "dial.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

namespace
{
// Whole ticks in `amount` steps, forgiving rounding: thirty 1° moves are 30°.
int wholeTicks(double amount)
{
    return int(std::trunc(amount + (amount > 0 ? 1e-6 : -1e-6)));
}
} // namespace

DialModel::DialModel(Binding &binding, DialMetrics metrics)
    : m_binding(binding)
    , m_metrics(metrics)
{
    m_subscription = m_binding.subscribe([this] {
        // The source caught up with the last request: show its value again.
        if (m_target && stepsBetween(m_binding.value(), *m_target) == 0) {
            m_target.reset();
        }
        notify();
    });
}

DialModel::~DialModel()
{
    m_binding.unsubscribe(m_subscription);
}

void DialModel::setGeometry(Point center, double hubRadius, double radius, double zoom)
{
    m_center = center;
    m_hubRadius = hubRadius;
    m_radius = radius;
    m_zoom = zoom;
    notify();
}

double DialModel::value() const
{
    return m_target.value_or(m_binding.value());
}

double DialModel::fraction() const
{
    const BindingDescription d = m_binding.description();
    const double range = d.maximum - d.minimum;
    return range != 0 ? std::clamp((value() - d.minimum) / range, 0.0, 1.0) : 0;
}

std::string DialModel::valueText() const
{
    return formatValue(m_binding.description(), value());
}

Point DialModel::backCenter() const
{
    return pointAt(m_center, m_metrics.backAngle, m_radius + m_metrics.backOrbit * m_zoom);
}

double DialModel::backRadius() const
{
    return m_metrics.backRadius * m_zoom;
}

bool DialModel::hasMute() const
{
    return !m_metrics.detent && m_binding.description().hasToggle;
}

int DialModel::detentCount() const
{
    const BindingDescription d = m_binding.description();
    if (!d.detents.empty()) {
        return std::max(1, int(d.stops().size()) - 1);
    }
    if (d.step <= 0 || d.maximum <= d.minimum) {
        return 1;
    }
    return std::max(1, int(std::lround((d.maximum - d.minimum) / d.step)));
}

double DialModel::arcAngle() const
{
    const BindingDescription d = m_binding.description();
    if (!d.detents.empty()) {
        return 360.0 * double(d.nearestStop(value())) / detentCount();
    }
    return fraction() * 360;
}

int DialModel::stepsBetween(double from, double to) const
{
    const BindingDescription d = m_binding.description();
    if (!d.detents.empty()) {
        return int(d.nearestStop(to)) - int(d.nearestStop(from));
    }
    if (d.step <= 0) {
        return 0;
    }
    return int(std::lround((to - from) / d.step));
}

double DialModel::degreesPerStep() const
{
    return m_metrics.detent ? 360.0 / detentCount() : m_metrics.degreesPerTick;
}

std::vector<DialLabel> DialModel::labels() const
{
    std::vector<DialLabel> out;
    if (!m_metrics.detent) {
        return out;
    }
    const BindingDescription d = m_binding.description();
    const int count = detentCount();
    // Every n-th detent, n a round number (1, 2, 5, 10, 20, 50, ...), so at
    // most maxLabels show (PLACEHOLDER).
    const int most = std::max(1, m_metrics.maxLabels);
    int every = 1;
    for (int scale = 1; (count + every - 1) / every > most; scale *= 10) {
        for (int m : {1, 2, 5}) {
            every = m * scale;
            if ((count + every - 1) / every <= most) {
                break;
            }
        }
    }
    // A full turn: the maximum shares 12 o'clock with the minimum, which is labelled.
    const std::vector<double> stops = d.stops();
    for (int i = 0; i < count; i += every) {
        DialLabel l;
        l.value = stops.empty() ? d.minimum + i * d.step : stops[std::size_t(i)];
        l.angle = 360.0 * i / count;
        BindingDescription plain = d;
        plain.unit = d.unit == "%" ? "%" : "";
        l.text = formatValue(plain, l.value);
        out.push_back(l);
    }
    return out;
}

Point DialModel::muteCenter() const
{
    return pointAt(m_center, m_metrics.muteAngle, m_radius - m_metrics.muteRadius * m_zoom);
}

double DialModel::muteRadius() const
{
    return m_metrics.muteRadius * m_zoom;
}

double DialModel::barLeft() const
{
    return m_center.x - m_hubRadius * m_metrics.barLength / 2;
}

double DialModel::barRight() const
{
    return m_center.x + m_hubRadius * m_metrics.barLength / 2;
}

double DialModel::barY() const
{
    return m_center.y + m_hubRadius * m_metrics.barDrop;
}

DialPart DialModel::partAt(Point p) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return DialPart::Back;
    }
    if (hasMute() && distance(p, muteCenter()) <= muteRadius()) {
        return DialPart::Mute;
    }
    const double grip = m_metrics.barGrip * m_zoom;
    if (!m_metrics.detent && p.x >= barLeft() - grip && p.x <= barRight() + grip && std::abs(p.y - barY()) <= grip) {
        return DialPart::Bar;
    }
    if (distance(p, m_center) < m_hubRadius) {
        return DialPart::Hub;
    }
    return DialPart::Rim; // Out to the screen edge, like a slice's target (rule 1.12).
}

int DialModel::applyTicks(int ticks)
{
    if (ticks == 0 || !m_binding.available()) {
        return 0;
    }
    const BindingDescription d = m_binding.description();
    const double base = value();
    double next = base;
    if (!d.detents.empty()) {
        // Listed stops: walk the list, stopping at its ends.
        const std::vector<double> stops = d.stops();
        const int at = int(d.nearestStop(base));
        next = stops[std::size_t(std::clamp(at + ticks, 0, int(stops.size()) - 1))];
    } else if (d.step > 0) {
        next = m_binding.clamped(base + double(ticks) * d.step);
    } else {
        return 0;
    }
    const int moved = stepsBetween(base, next);
    if (moved == 0) {
        return 0; // At an end of the range: the dial stops (GUESS: no tick).
    }
    m_target = next;
    m_binding.requestValue(next);
    m_rotation += double(moved) * degreesPerStep();
    if (ticked) {
        for (int i = 0; i < std::abs(moved); ++i) {
            ticked(moved > 0 ? 1 : -1);
        }
    }
    notify();
    return moved;
}

int DialModel::turn(double notches)
{
    m_notches += notches;
    const int ticks = wholeTicks(m_notches);
    m_notches -= ticks;
    return applyTicks(ticks);
}

int DialModel::twist(double degrees)
{
    m_degrees += degrees;
    const int ticks = wholeTicks(m_degrees / degreesPerStep());
    m_degrees -= ticks * degreesPerStep();
    return applyTicks(ticks);
}

int DialModel::step(int ticks)
{
    return applyTicks(ticks);
}

int DialModel::jump(int pages)
{
    const BindingDescription d = m_binding.description();
    // With listed detents a page is one stop (PLACEHOLDER).
    const int perPage = d.detents.empty() && d.step > 0 ? std::max(1, int(std::lround(d.page / d.step))) : 1;
    return applyTicks(pages * perPage);
}

void DialModel::press(Point p)
{
    m_pressed = partAt(p);
    m_lastAngle = angleOf(m_center, p);
    m_swept = 0;
    if (m_pressed == DialPart::Bar) {
        move(p); // The handle jumps to the press.
    }
    notify();
}

int DialModel::move(Point p)
{
    switch (m_pressed) {
    case DialPart::Bar: {
        const BindingDescription d = m_binding.description();
        if ((d.step <= 0 && d.detents.empty()) || barRight() <= barLeft()) {
            return 0;
        }
        const double f = std::clamp((p.x - barLeft()) / (barRight() - barLeft()), 0.0, 1.0);
        const double wanted = m_binding.clamped(d.minimum + f * (d.maximum - d.minimum));
        return applyTicks(stepsBetween(value(), wanted));
    }
    case DialPart::Rim: {
        // The dial turns under the finger; further out, a sweep turns it less,
        // for finer control ("distance from the hub sets precision", plate
        // p. 38; how much less is a GUESS).
        const double a = angleOf(m_center, p);
        m_swept += wrapDelta(a - m_lastAngle);
        m_lastAngle = a;
        // The detent dial's arc follows the finger round its scale (no
        // precision by distance: interpretation).
        const double perTick = m_metrics.detent ? degreesPerStep()
                                                : m_metrics.degreesPerTick * std::max(1.0, distance(p, m_center) / std::max(m_radius, 1.0));
        const int ticks = wholeTicks(m_swept / perTick);
        m_swept -= ticks * perTick;
        return applyTicks(ticks);
    }
    case DialPart::None:
    case DialPart::Hub:
    case DialPart::Mute:
    case DialPart::Back:
        break;
    }
    return 0;
}

DialModel::Outcome DialModel::release(Point p)
{
    const DialPart pressed = m_pressed;
    m_pressed = DialPart::None;
    const DialPart here = partAt(p);
    notify();
    if (pressed == DialPart::Back && here == DialPart::Back) {
        return Outcome::Back;
    }
    if (pressed == DialPart::Mute && here == DialPart::Mute && m_binding.available()) {
        m_binding.requestToggled(!m_binding.toggled());
        return Outcome::ToggledMute;
    }
    return Outcome::None;
}

void DialModel::resync()
{
    m_target.reset();
    m_notches = m_degrees = m_swept = 0;
    m_pressed = DialPart::None;
    notify();
}

void DialModel::notify()
{
    if (changed) {
        changed();
    }
}

} // namespace ticktock::controls
