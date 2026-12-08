// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "colorwheel.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

namespace
{
double wrapHue(double h)
{
    h = std::fmod(h, 360);
    return h < 0 ? h + 360 : h;
}

bool near(const Hsv &a, const Hsv &b)
{
    return std::abs(wrapDelta(a.h - b.h)) < 0.5 && std::abs(a.s - b.s) < 0.005 && std::abs(a.v - b.v) < 0.005;
}
} // namespace

ColorWheelModel::ColorWheelModel(Binding &binding, ColorWheelMetrics metrics)
    : m_binding(binding)
    , m_metrics(metrics)
{
    m_rejections = m_binding.rejections();
    m_subscription = m_binding.subscribe([this] {
        if (m_binding.rejections() != m_rejections) {
            m_rejections = m_binding.rejections();
            m_target.reset(); // the source refused it
        } else if (m_target && near(m_binding.color(), *m_target)) {
            m_target.reset(); // the source caught up
        }
        notify();
    });
}

ColorWheelModel::~ColorWheelModel()
{
    m_binding.unsubscribe(m_subscription);
}

void ColorWheelModel::setGeometry(Point center, double hubRadius, double radius, double zoom)
{
    m_center = center;
    m_hubRadius = hubRadius;
    m_radius = radius;
    m_zoom = zoom;
    notify();
}

Hsv ColorWheelModel::color() const
{
    return m_target.value_or(m_binding.color());
}

double ColorWheelModel::discRadius() const
{
    return std::max(m_hubRadius, m_radius * m_metrics.discRatio);
}

Point ColorWheelModel::hueMark() const
{
    return pointAt(m_center, color().h, (discRadius() + m_radius) / 2);
}

Point ColorWheelModel::softMark() const
{
    const Hsv c = color();
    return pointAt(m_center, c.h, m_hubRadius + std::clamp(c.s, 0.0, 1.0) * (discRadius() - m_hubRadius));
}

Point ColorWheelModel::backCenter() const
{
    return pointAt(m_center, m_metrics.backAngle, m_radius + m_metrics.backOrbit * m_zoom);
}

double ColorWheelModel::backRadius() const
{
    return m_metrics.backRadius * m_zoom;
}

ColorWheelModel::Part ColorWheelModel::partAt(Point p) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return Part::Back;
    }
    if (distance(p, m_center) < m_hubRadius) {
        return Part::Hub;
    }
    if (distance(p, m_center) < discRadius()) {
        return Part::Disc;
    }
    return Part::Ring; // out to the screen edge (rule 1.12)
}

int ColorWheelModel::setColor(Hsv next, std::optional<double> hueTurned)
{
    if (!m_binding.available()) {
        return 0;
    }
    const Hsv now = color();
    next.h = wrapHue(next.h);
    next.s = std::clamp(next.s, 0.0, 1.0);
    // Ticks: hue steps crossed along the short way round.
    const double before = m_hueTurned;
    m_hueTurned += hueTurned.value_or(wrapDelta(next.h - now.h));
    const double stepSize = std::max(m_metrics.hueStep, 1e-6);
    const int crossed = int(std::floor(m_hueTurned / stepSize + 1e-9) - std::floor(before / stepSize + 1e-9));
    if (near(next, now)) {
        m_hueTurned = before; // nothing moved: its ticks come with the move that does (audit CT-03)
        return 0;
    }
    m_target = next;
    m_binding.requestColor(next);
    if (ticked) {
        for (int i = 0; i < std::abs(crossed); ++i) {
            ticked(crossed > 0 ? 1 : -1);
        }
    }
    notify();
    return crossed;
}

int ColorWheelModel::turn(double notches)
{
    m_notches += notches;
    const int whole = wholeTicks(m_notches);
    m_notches -= whole;
    return step(whole);
}

int ColorWheelModel::twist(double degrees)
{
    // Small twists add up: a slow twist sends many under the half degree
    // setColor() lets through (audit CT-03).
    m_twistHue += degrees;
    if (std::abs(m_twistHue) < 0.5) {
        return 0;
    }
    const double turned = m_twistHue;
    m_twistHue = 0;
    Hsv c = color();
    c.h += turned;
    return setColor(c, turned);
}

int ColorWheelModel::step(int steps)
{
    if (steps == 0) {
        return 0;
    }
    Hsv c = color();
    // Onto the step grid, then the steps (so keys land on round hues).
    const double grid = std::round(c.h / m_metrics.hueStep) * m_metrics.hueStep;
    const double from = c.h;
    c.h = grid + steps * m_metrics.hueStep;
    if (c.s <= 0) {
        c.s = 1; // a grey has no hue to turn: start from the full color (PLACEHOLDER)
    }
    return setColor(c, c.h - from);
}

int ColorWheelModel::jump(int pages)
{
    const int perPage = std::max(1, int(std::lround(m_metrics.huePage / m_metrics.hueStep)));
    return step(pages * perPage);
}

int ColorWheelModel::aim(double angle)
{
    Hsv c = color();
    const double from = c.h;
    c.h = wrapHue(std::round(angle / m_metrics.hueStep) * m_metrics.hueStep);
    if (c.s <= 0) {
        c.s = 1; // a grey has no hue to show: start from the full color (PLACEHOLDER, as step)
    }
    if (c.v <= 0) {
        c.v = 1; // black: at full brightness (PLACEHOLDER, as a pointer)
    }
    return setColor(c, wrapDelta(c.h - from));
}

int ColorWheelModel::step2(int steps)
{
    if (steps == 0 || !m_binding.available()) {
        return 0;
    }
    Hsv c = color();
    const double step = std::max(m_metrics.saturationStep, 1e-6);
    // Onto the step grid, then the steps, held at none and full.
    const double grid = std::round(c.s / step) * step;
    const double next = std::clamp(grid + steps * step, 0.0, 1.0);
    const int moved = int(std::lround((next - grid) / step));
    if (std::abs(next - c.s) < 1e-9) {
        return 0; // at an end: no tick
    }
    c.s = next;
    setColor(c, 0.0);
    if (ticked) {
        for (int i = 0; i < std::abs(moved); ++i) {
            ticked(moved > 0 ? 1 : -1);
        }
    }
    return moved;
}

int ColorWheelModel::setFromPoint(Point p)
{
    Hsv c = color();
    if (c.v <= 0) {
        c.v = 1; // black has no color to show: pick at full brightness (PLACEHOLDER)
    }
    if (m_pressed == Part::Disc) {
        const double span = discRadius() - m_hubRadius;
        c.s = span > 0 ? std::clamp((distance(p, m_center) - m_hubRadius) / span, 0.0, 1.0) : 1;
        return setColor(c, 0.0);
    }
    const double from = c.h;
    c.h = angleOf(m_center, p);
    if (c.s <= 0) {
        c.s = 1; // a grey has no hue to show: start from the full color (PLACEHOLDER, as step)
    }
    return setColor(c, wrapDelta(c.h - from));
}

void ColorWheelModel::cancel()
{
    m_pressed = Part::None;
    notify();
}
void ColorWheelModel::press(Point p)
{
    m_pressed = partAt(p);
    if (m_pressed == Part::Ring || m_pressed == Part::Disc) {
        setFromPoint(p); // the mark jumps to the press
    }
    notify();
}

int ColorWheelModel::move(Point p)
{
    return m_pressed == Part::Ring || m_pressed == Part::Disc ? setFromPoint(p) : 0;
}

ColorWheelModel::Outcome ColorWheelModel::release(Point p)
{
    const Part pressed = m_pressed;
    m_pressed = Part::None;
    notify();
    return pressed == Part::Back && partAt(p) == Part::Back ? Outcome::Back : Outcome::None;
}

void ColorWheelModel::notify()
{
    if (changed) {
        changed();
    }
}

} // namespace ticktock::controls
