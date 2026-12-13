// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "momentum.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

Momentum::Momentum(MomentumMetrics metrics)
    : m_metrics(metrics)
{
}

void Momentum::press(double time, double position)
{
    m_active = false;
    m_samples = {{time, position}};
}

void Momentum::move(double time, double position)
{
    m_samples.push_back({time, position});
    // Keep what the pause and the window look at, and one sample before them.
    const double keep = std::max(m_metrics.window, m_metrics.pause);
    while (m_samples.size() > 2 && m_samples[1].time <= time - keep) {
        m_samples.erase(m_samples.begin());
    }
}

double Momentum::velocity() const
{
    if (m_samples.size() < 2) {
        return 0;
    }
    const Sample &end = m_samples.back();
    // Held still before the release (a jitter within `still` counts as still):
    // no speed, however fast the drag was before.
    double lastMoved = -std::numeric_limits<double>::infinity();
    for (auto it = m_samples.rbegin(); it != m_samples.rend(); ++it) {
        if (std::abs(it->position - end.position) > m_metrics.still) {
            lastMoved = it->time;
            break;
        }
    }
    if (end.time - lastMoved >= m_metrics.pause) {
        return 0;
    }
    // The speed over the window up to the release, the position at its start
    // interpolated between samples: the same for any event rate.
    double from = std::max(end.time - m_metrics.window, m_samples.front().time);
    double at = m_samples.front().position;
    for (std::size_t i = 1; i < m_samples.size(); ++i) {
        const Sample &a = m_samples[i - 1];
        const Sample &b = m_samples[i];
        if (b.time >= from) {
            at = b.time > a.time ? a.position + (b.position - a.position) * (from - a.time) / (b.time - a.time) : b.position;
            break;
        }
    }
    if (end.time <= from) {
        return 0;
    }
    return (end.position - at) / (end.time - from);
}

bool Momentum::release(double position, double lo, double hi)
{
    const double v = velocity();
    m_samples.clear();
    if (!(std::abs(v) * 1000 >= flingThreshold()) || !std::isfinite(v)) {
        m_active = false;
        return false;
    }
    m_start = position;
    const double low = std::ceil(lo);
    const double natural = std::round(position + v * m_metrics.timeConstant);
    m_target = std::clamp(natural, low, std::max(low, std::floor(hi)));
    m_time = 0;
    m_active = std::abs(m_target - position) >= 0.02; // already there (an end): no motion
    // Flung past an end: the decay's long tail would creep into it for
    // seconds (audit CT-34). Ease out into the end instead, leaving at the
    // fling's speed, within a second.
    m_ease = 0;
    if (m_active && natural != m_target && (m_target - position) * v > 0) {
        m_ease = std::clamp(3 * std::abs(m_target - position) / std::abs(v), m_metrics.endSettle, 1000.0);
    }
    return m_active;
}

double Momentum::advance(double ms)
{
    if (!m_active) {
        return m_target;
    }
    m_time += ms;
    if (m_ease > 0) {
        const double f = std::min(1.0, m_time / m_ease);
        if (f >= 1) {
            m_active = false;
            return m_target;
        }
        return m_start + (m_target - m_start) * (1 - std::pow(1 - f, 3));
    }
    double p = m_start + (m_target - m_start) * (1 - std::exp(-m_time / m_metrics.timeConstant));
    if (std::abs(m_target - p) < 0.02) {
        p = m_target;
        m_active = false;
    }
    return p;
}

void Momentum::stop()
{
    m_active = false;
    m_samples.clear();
}

} // namespace ticktock::controls
