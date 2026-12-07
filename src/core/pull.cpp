// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "pull.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ticktock::controls
{

namespace
{
/// How far `p` lies from `c` along `angle` (negative behind it).
double along(Point c, double angle, Point p)
{
    const double r = angle * std::numbers::pi / 180;
    return (p.x - c.x) * std::sin(r) - (p.y - c.y) * std::cos(r);
}
}

PullModel::PullModel(Point center, double angle, double rim, double zoom, Point grabbedAt, double reach, PullSettings settings)
    : m_center(center)
    , m_angle(angle)
    , m_rim(rim)
    , m_zoom(zoom > 0 ? zoom : 1)
    , m_grab(std::max(rim, along(center, angle, grabbedAt)))
    , m_notch(settings.notchDistance * m_zoom)
    , m_settings(settings)
{
    if (reach > 0) {
        // PLACEHOLDER (open point): near a screen edge the notch moves inward
        // so a pointer stopped by the edge can still reach it.
        const double room = reach - m_grab - 2;
        m_notch = std::max(std::min(m_notch, room), m_settings.minNotchDistance * m_zoom);
    }
}

void PullModel::move(Point p)
{
    m_stretch = std::max(0.0, along(m_center, m_angle, p) - m_grab);
    // A point placed exactly on the notch (a full trigger) comes back from
    // the projection a hair short of it, by float error (audit CT-35).
    if (!m_locked && m_stretch >= m_notch - 1e-6 * m_zoom) {
        m_locked = true;
        m_sincePulse = 0;
        if (lockChanged) {
            lockChanged(true);
        }
    } else if (m_locked && m_stretch < m_notch - m_settings.give * m_zoom) {
        m_locked = false;
        m_sincePulse = 0;
        if (lockChanged) {
            lockChanged(false);
        }
    }
}

PullModel::Outcome PullModel::release()
{
    const Outcome o = m_locked ? Outcome::Confirm : Outcome::Cancel;
    m_locked = false;
    m_stretch = 0;
    return o;
}

double PullModel::progress() const
{
    if (m_locked) {
        return 1;
    }
    return m_notch > 0 ? std::clamp(m_stretch / m_notch, 0.0, 1.0) : 0;
}

double PullModel::pulseInterval() const
{
    if (m_locked || m_stretch <= 0) {
        return 0;
    }
    return m_settings.slowPulseMs + (m_settings.fastPulseMs - m_settings.slowPulseMs) * progress();
}

int PullModel::advance(double ms)
{
    int fired = 0;
    // A long frame gap owes one pulse, not a burst of them (audit CT-24).
    const double owed = pulseInterval();
    m_sincePulse = owed > 0 ? std::min(m_sincePulse + ms, owed) : m_sincePulse + ms;
    for (double interval = pulseInterval(); interval > 0 && m_sincePulse >= interval; interval = pulseInterval()) {
        m_sincePulse -= interval;
        ++fired;
        if (pulsed) {
            pulsed(progress());
        }
    }
    if (pulseInterval() <= 0) {
        m_sincePulse = 0;
    }
    return fired;
}

} // namespace ticktock::controls
