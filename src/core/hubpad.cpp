// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "hubpad.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

namespace
{
double share(double v, double lo, double hi)
{
    return hi != lo ? std::clamp((v - lo) / (hi - lo), 0.0, 1.0) : 0;
}

int stepsBetween(double from, double to, double step)
{
    return step > 0 ? int(std::lround((to - from) / step)) : 0;
}

// The elliptical grid mapping between the square [-1, 1]² of the two ranges
// and the unit disc of the round pad (rule 2.16): edges' middles to the rim
// at 12, 3, 6 and 9 o'clock, corners to the rim on the diagonals.
Point squareToDisc(double x, double y)
{
    return {x * std::sqrt(1 - y * y / 2), y * std::sqrt(1 - x * x / 2)};
}

Point discToSquare(double u, double v)
{
    const double r = std::hypot(u, v);
    if (r > 1) { // held to the rim
        u /= r;
        v /= r;
    }
    const double s2 = 2 * std::sqrt(2.0);
    const auto root = [](double a) {
        return std::sqrt(std::max(0.0, a));
    };
    const double uu = u * u - v * v;
    const double x = root(2 + uu + s2 * u) / 2 - root(2 + uu - s2 * u) / 2;
    const double y = root(2 - uu + s2 * v) / 2 - root(2 - uu - s2 * v) / 2;
    return {std::clamp(x, -1.0, 1.0), std::clamp(y, -1.0, 1.0)};
}
} // namespace

HubPadModel::HubPadModel(Binding &binding, HubPadMetrics metrics)
    : m_binding(binding)
    , m_metrics(metrics)
{
    m_rejections = m_binding.rejections();
    m_subscription = m_binding.subscribe([this] {
        if (m_binding.rejections() != m_rejections) {
            m_rejections = m_binding.rejections();
            m_target.reset(); // the source refused it
        } else if (m_target) {
            const BindingDescription d = m_binding.description();
            if (std::abs(m_binding.value() - m_target->first) < std::max(d.step, 1e-9) / 2
                && std::abs(m_binding.value2() - m_target->second) < std::max(d.step2, 1e-9) / 2) {
                m_target.reset(); // the source caught up
            }
        }
        notify();
    });
}

HubPadModel::~HubPadModel()
{
    m_binding.unsubscribe(m_subscription);
}

void HubPadModel::setGeometry(Point center, double hubRadius, double radius, double zoom)
{
    m_center = center;
    m_hubRadius = hubRadius;
    m_radius = radius;
    m_zoom = zoom;
    notify();
}

double HubPadModel::padRadius() const
{
    return std::max(m_hubRadius, m_radius * m_metrics.padShare);
}

double HubPadModel::value() const
{
    return m_target ? m_target->first : m_binding.value();
}

double HubPadModel::value2() const
{
    return m_target ? m_target->second : m_binding.value2();
}

double HubPadModel::fraction() const
{
    const BindingDescription d = m_binding.description();
    return share(value(), d.minimum, d.maximum);
}

double HubPadModel::fraction2() const
{
    const BindingDescription d = m_binding.description();
    return share(value2(), d.minimum2, d.maximum2);
}

Point HubPadModel::puck() const
{
    const double r = padRadius();
    const Point d = squareToDisc(2 * fraction2() - 1, 2 * fraction() - 1);
    return {m_center.x + r * d.x, m_center.y - r * d.y};
}

std::size_t HubPadModel::presetCount() const
{
    return m_binding.description().presets.size();
}

double HubPadModel::presetFrom(std::size_t i) const
{
    const std::size_t n = std::max<std::size_t>(1, presetCount());
    return 360.0 / double(n) * (double(i) - 0.5);
}

double HubPadModel::presetTo(std::size_t i) const
{
    const std::size_t n = std::max<std::size_t>(1, presetCount());
    return 360.0 / double(n) * (double(i) + 0.5);
}

std::optional<std::size_t> HubPadModel::currentPreset() const
{
    const BindingDescription d = m_binding.description();
    for (std::size_t i = 0; i < d.presets.size(); ++i) {
        if (std::abs(d.presets[i].value - value()) < std::max(d.step, 1e-9) / 2
            && std::abs(d.presets[i].value2 - value2()) < std::max(d.step2, 1e-9) / 2) {
            return i;
        }
    }
    return std::nullopt;
}

Point HubPadModel::backCenter() const
{
    return pointAt(m_center, m_metrics.backAngle, m_radius + m_metrics.backOrbit * m_zoom);
}

double HubPadModel::backRadius() const
{
    return m_metrics.backRadius * m_zoom;
}

HubPadModel::Part HubPadModel::partAt(Point p, std::size_t *preset) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return Part::Back;
    }
    if (distance(p, m_center) <= padRadius()) {
        return Part::Pad;
    }
    const std::size_t n = presetCount();
    if (n == 0) {
        return Part::None;
    }
    // Equal sectors from 12 o'clock, out to the screen edge (rule 1.12).
    const double a = std::fmod(angleOf(m_center, p) + 180.0 / double(n), 360);
    const std::size_t i = std::min(n - 1, std::size_t(a / (360.0 / double(n))));
    if (preset) {
        *preset = i;
    }
    return Part::Preset;
}

int HubPadModel::setPair(double v, double v2)
{
    if (!m_binding.available()) {
        return 0;
    }
    const BindingDescription d = m_binding.description();
    v = m_binding.clamped(v);
    v2 = m_binding.clamped2(v2);
    return commitPair(v, v2, stepsBetween(value(), v, d.step), stepsBetween(value2(), v2, d.step2));
}

int HubPadModel::stepPair(int steps, int steps2)
{
    if (!m_binding.available() || (steps == 0 && steps2 == 0)) {
        return 0;
    }
    // On each axis' step grid, as the dial steps (audit CT-04): from a value
    // off the grid an end within half a step is still reached.
    const BindingDescription d = m_binding.description();
    int s1 = 0;
    int s2 = 0;
    const double v = gridStep(value(), steps, d.minimum, d.maximum, d.step, &s1);
    const double v2 = gridStep(value2(), steps2, d.minimum2, d.maximum2, d.step2, &s2);
    return commitPair(v, v2, s1, s2);
}

int HubPadModel::commitPair(double v, double v2, int s1, int s2)
{
    if (s1 == 0 && s2 == 0) {
        return 0;
    }
    m_target = std::make_pair(v, v2);
    m_binding.requestPair(v, v2);
    if (ticked) {
        for (int i = 0; i < std::abs(s1); ++i) {
            ticked(s1 > 0 ? 1 : -1);
        }
        for (int i = 0; i < std::abs(s2); ++i) {
            ticked(s2 > 0 ? 1 : -1);
        }
    }
    notify();
    return std::abs(s1) + std::abs(s2);
}

int HubPadModel::turn(double notches)
{
    m_notches += notches;
    const int whole = wholeTicks(m_notches);
    m_notches -= whole;
    return step(whole);
}

int HubPadModel::twist(double degrees)
{
    m_degrees += degrees;
    const int whole = wholeTicks(m_degrees / m_metrics.degreesPerStep);
    m_degrees -= whole * m_metrics.degreesPerStep;
    return stepPair(0, whole);
}

int HubPadModel::step(int steps)
{
    return stepPair(steps, 0);
}

int HubPadModel::step2(int steps)
{
    return stepPair(0, steps);
}

int HubPadModel::jump(int pages)
{
    const BindingDescription d = m_binding.description();
    const int perPage = d.step > 0 ? std::max(1, int(std::lround(d.page / d.step))) : 1;
    return step(pages * perPage);
}

int HubPadModel::applyPreset(std::size_t i)
{
    const BindingDescription d = m_binding.description();
    if (i >= d.presets.size()) {
        return 0;
    }
    return setPair(d.presets[i].value, d.presets[i].value2);
}

void HubPadModel::cancel()
{
    m_pressed = Part::None;
    m_pressedPreset.reset();
    notify();
}
void HubPadModel::press(Point p)
{
    std::size_t preset = 0;
    m_pressed = partAt(p, &preset);
    m_pressedPreset.reset();
    if (m_pressed == Part::Preset) {
        m_pressedPreset = preset;
    } else if (m_pressed == Part::Pad) {
        move(p); // the puck jumps to the press
    }
    notify();
}

int HubPadModel::move(Point p)
{
    if (m_pressed != Part::Pad) {
        return 0;
    }
    // The puck follows, held to the pad's rim past it.
    const BindingDescription d = m_binding.description();
    const double r = std::max(padRadius(), 1e-9);
    const Point sq = discToSquare((p.x - m_center.x) / r, (m_center.y - p.y) / r);
    const double fx = (sq.x + 1) / 2;
    const double fy = (sq.y + 1) / 2;
    return setPair(d.minimum + fy * (d.maximum - d.minimum), d.minimum2 + fx * (d.maximum2 - d.minimum2));
}

HubPadModel::Outcome HubPadModel::release(Point p)
{
    const Part pressed = m_pressed;
    const std::optional<std::size_t> pressedPreset = m_pressedPreset;
    m_pressed = Part::None;
    std::size_t preset = 0;
    const Part here = partAt(p, &preset);
    notify();
    if (pressed == Part::Back && here == Part::Back) {
        return Outcome::Back;
    }
    if (pressed == Part::Preset && here == Part::Preset && pressedPreset == preset) {
        applyPreset(preset);
        return Outcome::Preset;
    }
    m_pressedPreset.reset();
    return Outcome::None;
}

void HubPadModel::notify()
{
    if (changed) {
        changed();
    }
}

} // namespace ticktock::controls
