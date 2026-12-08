// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "dial.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

DialModel::DialModel(Binding &binding, DialMetrics metrics)
    : m_binding(binding)
    , m_metrics(metrics)
    , m_momentum(metrics.momentum)
{
    m_rejections = m_binding.rejections();
    m_subscription = m_binding.subscribe([this] {
        // The source caught up with the last request, or refused it: show
        // its value again.
        if (m_binding.rejections() != m_rejections) {
            m_rejections = m_binding.rejections();
            m_target.reset();
        } else if (m_target && stepsBetween(m_binding.value(), *m_target) == 0) {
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
    // A last, shorter step to the maximum when the step does not divide the
    // range (audit CT-09).
    return std::max(1, int(std::ceil((d.maximum - d.minimum) / d.step - 1e-6)));
}

std::vector<double> DialModel::stopValues() const
{
    const BindingDescription d = m_binding.description();
    std::vector<double> stops = d.stops();
    if (stops.empty()) {
        const int count = detentCount();
        for (int i = 0; i <= count; ++i) {
            stops.push_back(i == count ? d.maximum : std::min(d.maximum, d.minimum + i * d.step));
        }
    }
    return stops;
}

int DialModel::nearestStopIndex(const std::vector<double> &stops) const
{
    const double v = value();
    int best = 0;
    for (int i = 1; i < int(stops.size()); ++i) {
        if (std::abs(stops[std::size_t(i)] - v) < std::abs(stops[std::size_t(best)] - v)) {
            best = i;
        }
    }
    return best;
}

double DialModel::arcStart() const
{
    // Centred on 12 o'clock, the gap at the bottom.
    return 180 + (360 - m_metrics.detentSweep) / 2;
}

double DialModel::arcAngle() const
{
    const BindingDescription d = m_binding.description();
    if (!d.detents.empty()) {
        return m_metrics.detentSweep * double(d.nearestStop(value())) / detentCount();
    }
    if (d.step > 0 && d.maximum > d.minimum) {
        // To the stop's own angle, which a shorter last step puts off the
        // value's share of the range (audit CT-09).
        return m_metrics.detentSweep * double(nearestStopIndex(stopValues())) / detentCount();
    }
    return fraction() * m_metrics.detentSweep;
}

double DialModel::stopAngle(int index) const
{
    return std::fmod(arcStart() + index * degreesPerStep(), 360.0);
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
    return m_metrics.detent ? m_metrics.detentSweep / detentCount() : m_metrics.degreesPerTick;
}

std::vector<DialLabel> DialModel::labels() const
{
    std::vector<DialLabel> out;
    if (!m_metrics.detent) {
        return out;
    }
    const BindingDescription d = m_binding.description();
    const std::vector<double> stops = stopValues();
    // The number a label shows: the share of the range for "%", else the
    // value; bare, as the plate draws them (the hub shows the unit).
    const auto shown = [&](double v) {
        if (d.unit == "%") {
            const double range = d.maximum - d.minimum;
            return range != 0 ? double(std::lround((v - d.minimum) / range * 100)) : 0.0;
        }
        return v;
    };
    const int current = nearestStopIndex(stops);
    const int n = int(stops.size());

    std::vector<bool> labeled(std::size_t(n), n <= m_metrics.labelEveryStopUpTo);
    if (n > m_metrics.labelEveryStopUpTo) {
        // Rule 2.11: round values about a sixth of a turn apart. From the
        // first stop, each next label is the roundest value between half and
        // one and a half sixths of a turn further on (the nearest to a sixth
        // when equally round), so uneven stops are labeled as evenly as they
        // allow. Rounder: a multiple of a larger 1, 2 or 5 times a power of ten.
        const double wanted = m_metrics.labelSpacing / degreesPerStep(); // in stops
        const auto roundness = [](double v) {
            if (std::abs(v) < 1e-9) {
                return 1e300;
            }
            for (int e = 12; e >= -9; --e) {
                for (double m : {5.0, 2.0, 1.0}) {
                    const double of = m * std::pow(10.0, e);
                    const double q = v / of;
                    if (std::abs(q) >= 1 - 1e-9 && std::abs(q - std::round(q)) < 1e-6 * std::abs(q)) {
                        return of;
                    }
                }
            }
            return 0.0;
        };
        int last = 0;
        labeled[0] = true;
        for (;;) {
            const int lo = last + std::max(1, int(std::ceil(wanted * 0.5)));
            const int hi = std::min(n - 1, std::max(lo, last + int(std::floor(wanted * 1.5))));
            if (lo > n - 1) {
                break;
            }
            int pick = lo;
            for (int i = lo + 1; i <= hi; ++i) {
                const double r = roundness(shown(stops[std::size_t(i)]));
                const double rp = roundness(shown(stops[std::size_t(pick)]));
                if (r > rp || (r == rp && std::abs(i - last - wanted) < std::abs(pick - last - wanted))) {
                    pick = i;
                }
            }
            labeled[std::size_t(pick)] = true;
            last = pick;
        }
    }
    if (current >= 0 && current < n) {
        labeled[std::size_t(current)] = true; // plus the current one
    }

    BindingDescription plain = d;
    plain.unit.clear();
    for (int i = 0; i < n; ++i) {
        if (!labeled[std::size_t(i)]) {
            continue;
        }
        DialLabel l;
        l.value = stops[std::size_t(i)];
        l.angle = stopAngle(i);
        l.text = formatValue(plain, shown(l.value));
        l.current = i == current;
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
        // On the step grid: from a value off it (set elsewhere), the first
        // tick goes to the grid point next in that direction, so an end
        // within half a step is still reached (audit CT-04) and a tick up
        // and a tick down from 25% give 26% and 24% (live walk LW-44).
        int taken = 0;
        next = gridStep(base, ticks, d.minimum, d.maximum, d.step, &taken);
        if (taken == 0) {
            return 0; // At an end of the range: the dial stops (GUESS: no tick).
        }
        return commitTicks(next, taken);
    } else {
        return 0;
    }
    const int moved = stepsBetween(base, next);
    if (moved == 0) {
        return 0; // At an end of the range: the dial stops (GUESS: no tick).
    }
    return commitTicks(next, moved);
}

int DialModel::commitTicks(double next, int moved)
{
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

int DialModel::stepsToEnd(int direction) const
{
    const BindingDescription d = m_binding.description();
    if (!d.detents.empty()) {
        const int at = int(d.nearestStop(value()));
        return direction > 0 ? int(d.stops().size()) - 1 - at : at;
    }
    return gridStepsToEnd(value(), direction, d.minimum, d.maximum, d.step);
}

int DialModel::turn(double notches)
{
    m_momentum.stop();
    m_notches += notches;
    const int ticks = wholeTicks(m_notches);
    m_notches -= ticks;
    return applyTicks(ticks);
}

int DialModel::twist(double degrees)
{
    m_momentum.stop();
    m_degrees += degrees;
    const int ticks = wholeTicks(m_degrees / degreesPerStep());
    m_degrees -= ticks * degreesPerStep();
    return applyTicks(ticks);
}

int DialModel::step(int ticks)
{
    m_momentum.stop();
    return applyTicks(ticks);
}

int DialModel::jump(int pages)
{
    m_momentum.stop();
    const BindingDescription d = m_binding.description();
    // With listed detents a page is one stop (PLACEHOLDER).
    const int perPage = d.detents.empty() && d.step > 0 ? std::max(1, int(std::lround(d.page / d.step))) : 1;
    return applyTicks(pages * perPage);
}

void DialModel::cancel()
{
    m_pressed = DialPart::None;
    notify();
}
void DialModel::press(Point p, double time)
{
    m_pressed = partAt(p);
    m_lastAngle = angleOf(m_center, p);
    m_swept = 0;
    m_spun = 0;
    m_momentum.press(time, 0); // a press stops a spin
    if (m_pressed == DialPart::Bar) {
        move(p, time); // The handle jumps to the press.
    }
    notify();
}

int DialModel::move(Point p, double time)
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
        m_spun += ticks;
        m_perTick = perTick;
        m_momentum.move(time, m_spun + m_swept / perTick);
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

DialModel::Outcome DialModel::release(Point p, double time)
{
    const DialPart pressed = m_pressed;
    if (pressed == DialPart::Rim) {
        move(p, time);
        // A fling: the dial carries on and slows as the reel does, coming to
        // rest on a whole step, or at the end of the range (no wrap-around).
        if (m_binding.available()) {
            const double at = m_spun + m_swept / m_perTick;
            m_momentum.release(at, m_spun - stepsToEnd(-1), m_spun + stepsToEnd(1));
        }
    }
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

bool DialModel::advance(double ms)
{
    if (!m_momentum.active()) {
        return false;
    }
    double p = m_momentum.advance(ms);
    // The dial shows whole ticks only: within half a tick of where the
    // motion comes to rest, take the last one and stop (audit CT-34).
    if (m_momentum.active() && std::abs(m_momentum.target() - p) < 0.5) {
        p = m_momentum.target();
        m_momentum.stop();
    }
    const int ticks = wholeTicks(p - m_spun);
    if (ticks != 0) {
        m_spun += ticks;
        if (applyTicks(ticks) != ticks) {
            m_momentum.stop(); // an end, or the binding went: it settles there
        }
    }
    if (!m_momentum.active()) {
        m_swept = 0;
        notify();
    }
    return m_momentum.active();
}

void DialModel::resync()
{
    m_momentum.stop();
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
