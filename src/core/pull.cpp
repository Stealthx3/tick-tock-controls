// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "pull.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

PullModel::PullModel(Point center, double angle, double rim, double zoom, Point grabbedAt, double reach, PullSettings settings)
    : m_center(center)
    , m_angle(angle)
    , m_rim(rim)
    , m_zoom(zoom > 0 ? zoom : 1)
    , m_grab(std::max(rim, distance(center, grabbedAt)))
    , m_notch(settings.notchDistance * m_zoom)
    , m_settings(settings)
    , m_direction(angle)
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
    const double before = m_stretch;
    m_stretch = std::max(0.0, distance(m_center, p) - m_grab);
    if (m_stretch <= 0) {
        m_caughtUp = 0; // back at the grab: a fresh pull
    } else if (!m_locked && m_caughtUp > 0 && m_stretch > before) {
        // Out again after a snap: what the slice is drawn past the curve stays
        // the same length, so it gains only what the curve gains. Inward the
        // share stays, which brings it in with the pointer to the rim.
        const double lead = m_stretch - resisted(m_stretch);
        m_caughtUp = lead > 0 ? std::clamp(m_caughtUp * (before - resisted(before)) / lead, 0.0, 1.0) : 0;
    }
    if (m_stretch > 0) {
        m_direction = angleOf(m_center, p); // inside the grab it keeps the last
    }
    // A point placed exactly on the notch (a full trigger) comes back a hair
    // short of it, by float error (audit CT-35).
    if (!m_locked && m_stretch >= m_notch - 1e-6 * m_zoom) {
        m_locked = true;
        m_caughtUp = 1;
        m_sincePulse = 0;
        if (lockChanged) {
            lockChanged(true);
        }
        if (m_haptics) {
            m_haptics->pullSnapped();
        }
    } else if (m_locked && m_stretch < m_notch - m_settings.give * m_zoom) {
        m_locked = false;
        m_sincePulse = 0;
        if (lockChanged) {
            lockChanged(false);
        }
    }
    if (m_haptics) {
        m_haptics->pullTension(tension());
    }
}

PullModel::Outcome PullModel::release()
{
    const Outcome o = m_locked ? Outcome::Confirm : Outcome::Cancel;
    m_locked = false;
    m_stretch = 0;
    m_caughtUp = 0;
    return o;
}

double PullModel::progress() const
{
    if (m_locked) {
        return 1;
    }
    return m_notch > 0 ? std::clamp(m_stretch / m_notch, 0.0, 1.0) : 0;
}

double PullModel::resisted(double stretch) const
{
    if (m_notch <= 0) {
        return 0;
    }
    const double s = stretch / m_notch;
    return stretch / (1 + std::max(0.0, m_settings.resistance) * s);
}

double PullModel::drawn() const
{
    if (m_notch <= 0) {
        return 0;
    }
    if (m_locked) {
        // At the notch, and no further; within the hysteresis just inside it,
        // already in with the pointer.
        return std::min(m_notch, m_stretch);
    }
    const double curve = resisted(m_stretch);
    return curve + m_caughtUp * (m_stretch - curve);
}

double PullModel::tension() const
{
    if (m_locked) {
        return 1;
    }
    return m_notch > 0 ? std::min(1.0, drawn() / m_notch) : 0;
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
