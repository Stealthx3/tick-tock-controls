// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "reel.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

namespace
{
constexpr std::size_t letterCount = 27; // "#", then A to Z

std::size_t letterOf(const std::string &label)
{
    if (label.empty()) {
        return 0;
    }
    const char c = label.front();
    if (c >= 'a' && c <= 'z') {
        return std::size_t(c - 'a') + 1;
    }
    if (c >= 'A' && c <= 'Z') {
        return std::size_t(c - 'A') + 1;
    }
    return 0;
}

std::string folded(const std::string &s)
{
    std::string out = s;
    for (char &c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = char(c - 'A' + 'a');
        }
    }
    return out;
}
} // namespace

ReelModel::ReelModel(std::vector<ReelItem> items, ReelMetrics metrics)
    : m_items(std::move(items))
    , m_metrics(metrics)
{
    std::stable_sort(m_items.begin(), m_items.end(), [](const ReelItem &a, const ReelItem &b) {
        const std::size_t la = letterOf(a.label), lb = letterOf(b.label);
        return la != lb ? la < lb : folded(a.label) < folded(b.label);
    });
    m_letters.resize(letterCount);
    for (std::size_t k = 0; k < letterCount; ++k) {
        m_letters[k].letter = k == 0 ? std::string("#") : std::string(1, char('A' + k - 1));
        m_letters[k].angle = std::fmod(m_metrics.lettersFrom + m_metrics.lettersSpan * double(k) / double(letterCount - 1), 360.0);
    }
    for (std::size_t i = m_items.size(); i-- > 0;) {
        ReelLetter &l = m_letters[letterOf(m_items[i].label)];
        l.present = true;
        l.first = i;
    }
}

void ReelModel::setGeometry(Point center, double hubRadius, double radius, double zoom)
{
    m_center = center;
    m_hubRadius = hubRadius;
    m_radius = radius;
    m_zoom = zoom;
    notify();
}

std::size_t ReelModel::marker() const
{
    if (m_items.empty()) {
        return 0;
    }
    return std::size_t(std::clamp<long>(std::lround(m_position), 0, long(m_items.size()) - 1));
}

std::optional<std::size_t> ReelModel::pick() const
{
    if (m_items.empty() || !m_items[marker()].enabled) {
        return std::nullopt;
    }
    return m_items[marker()].index;
}

void ReelModel::showMenuIndex(std::size_t index)
{
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        if (m_items[i].index == index) {
            m_motion = Motion::Still;
            m_position = double(i);
            m_shown = long(i);
            notify();
            return;
        }
    }
}

double ReelModel::itemAngle(std::size_t i) const
{
    return m_metrics.markerAngle + (double(i) - m_position) * m_metrics.degreesPerItem;
}

bool ReelModel::itemVisible(std::size_t i) const
{
    return std::abs(double(i) - m_position) * m_metrics.degreesPerItem <= m_metrics.namesSpan / 2;
}

Point ReelModel::letterCenter(std::size_t k) const
{
    return pointAt(m_center, m_letters[k].angle, m_hubRadius + (m_radius - m_hubRadius) * m_metrics.letterRing);
}

std::optional<std::size_t> ReelModel::letterAt(Point p) const
{
    std::optional<std::size_t> best;
    double bestDist = m_metrics.letterGrip * m_zoom;
    for (std::size_t k = 0; k < m_letters.size(); ++k) {
        const double d = distance(p, letterCenter(k));
        if (d <= bestDist) {
            best = k;
            bestDist = d;
        }
    }
    return best;
}

Point ReelModel::backCenter() const
{
    return pointAt(m_center, m_metrics.backAngle, m_radius + m_metrics.backOrbit * m_zoom);
}

double ReelModel::backRadius() const
{
    return m_metrics.backRadius * m_zoom;
}

double ReelModel::clampPos(double p) const
{
    return m_items.empty() ? 0 : std::clamp(p, 0.0, double(m_items.size() - 1));
}

void ReelModel::setPosition(double p)
{
    m_position = clampPos(p);
    const long shown = long(marker());
    // A clockwise spin (toward A) ticks +1.
    while (m_shown != shown) {
        const int dir = shown < m_shown ? 1 : -1;
        m_shown += shown < m_shown ? -1 : 1;
        if (ticked) {
            ticked(dir);
        }
    }
    notify();
}

void ReelModel::glideTo(double target, double ms)
{
    target = clampPos(target);
    if (ms <= 0) {
        m_motion = Motion::Still;
        setPosition(target);
        return;
    }
    m_motion = Motion::Glide;
    m_glideFrom = m_position;
    m_glideTo = target;
    m_glideTime = 0;
    m_glideLength = ms;
    notify();
}

void ReelModel::step(int ticks)
{
    if (ticks == 0 || m_items.empty()) {
        return;
    }
    const double base = m_motion == Motion::Glide ? m_glideTo : double(marker());
    glideTo(std::round(base) - ticks, m_metrics.settle);
}

void ReelModel::turn(double notches)
{
    m_notches += notches;
    const auto ticks = int(std::trunc(m_notches));
    m_notches -= ticks;
    step(ticks);
}

void ReelModel::twist(double degrees)
{
    // The names follow the fingers, then settle on the nearest one.
    m_motion = Motion::Still;
    setPosition(m_position - degrees / m_metrics.degreesPerItem);
    glideTo(std::round(m_position), m_metrics.settle);
}

void ReelModel::jump(int direction)
{
    if (m_items.empty() || direction == 0) {
        return;
    }
    const std::size_t current = m_motion == Motion::Glide ? std::size_t(clampPos(std::round(m_glideTo))) : marker();
    const std::size_t here = letterOf(m_items[current].label);
    if (direction > 0) {
        // Toward A: the start of this letter, or of the one before it.
        std::size_t target = m_letters[here].first;
        if (target == current) {
            for (std::size_t k = here; k-- > 0;) {
                if (m_letters[k].present) {
                    target = m_letters[k].first;
                    break;
                }
            }
        }
        glideTo(double(target), m_metrics.letterSpin);
        return;
    }
    for (std::size_t k = here + 1; k < m_letters.size(); ++k) {
        if (m_letters[k].present) {
            glideTo(double(m_letters[k].first), m_metrics.letterSpin);
            return;
        }
    }
}

void ReelModel::spinToLetter(std::size_t k)
{
    if (k < m_letters.size() && m_letters[k].present) {
        glideTo(double(m_letters[k].first), m_metrics.letterSpin);
    }
}

void ReelModel::press(Point p, double time)
{
    m_pressLetter.reset();
    if (distance(p, backCenter()) <= backRadius()) {
        m_grip = Grip::Back;
    } else if (const auto k = letterAt(p)) {
        m_grip = Grip::Letter;
        m_pressLetter = k;
    } else if (distance(p, m_center) < m_hubRadius) {
        m_grip = Grip::Hub;
    } else {
        m_grip = Grip::Rim;
        m_motion = Motion::Drag; // a press stops a spin
        m_lastAngle = angleOf(m_center, p);
        m_samples = {{time, m_position}};
    }
}

void ReelModel::move(Point p, double time)
{
    if (m_grip != Grip::Rim) {
        return;
    }
    const double a = angleOf(m_center, p);
    const double d = wrapDelta(a - m_lastAngle);
    m_lastAngle = a;
    setPosition(m_position - d / m_metrics.degreesPerItem);
    m_samples.push_back({time, m_position});
    while (m_samples.size() > 2 && time - m_samples.front().time > 100) {
        m_samples.erase(m_samples.begin());
    }
}

ReelModel::Outcome ReelModel::release(Point p, double time)
{
    const Grip grip = m_grip;
    m_grip = Grip::None;
    switch (grip) {
    case Grip::None:
        return Outcome::None;
    case Grip::Back:
        return distance(p, backCenter()) <= backRadius() ? Outcome::Back : Outcome::None;
    case Grip::Hub:
        return distance(p, m_center) < m_hubRadius ? Outcome::Pick : Outcome::None;
    case Grip::Letter:
        if (m_pressLetter && letterAt(p) == m_pressLetter) {
            spinToLetter(*m_pressLetter);
            return Outcome::Letter;
        }
        return Outcome::None;
    case Grip::Rim:
        break;
    }
    move(p, time);
    double velocity = 0; // items per millisecond
    if (m_samples.size() >= 2 && m_samples.back().time > m_samples.front().time) {
        velocity = (m_samples.back().position - m_samples.front().position) / (m_samples.back().time - m_samples.front().time);
    }
    if (std::abs(velocity) * 1000 >= m_metrics.minFlick) {
        // A flick: momentum that decays (motion studies "Reel"), aimed so it
        // comes to rest exactly on a name.
        m_motion = Motion::Flick;
        m_flickStart = m_position;
        m_flickTarget = clampPos(std::round(m_position + velocity * m_metrics.flickTimeConstant));
        m_flickTime = 0;
        notify();
    } else {
        glideTo(std::round(m_position), m_metrics.settle);
    }
    return Outcome::None;
}

bool ReelModel::advance(double ms)
{
    switch (m_motion) {
    case Motion::Still:
    case Motion::Drag:
        return false;
    case Motion::Glide: {
        m_glideTime += ms;
        const double f = std::min(1.0, m_glideTime / m_glideLength);
        const double eased = 1 - std::pow(1 - f, 3);
        if (f >= 1) {
            m_motion = Motion::Still;
        }
        setPosition(m_glideFrom + (m_glideTo - m_glideFrom) * eased);
        break;
    }
    case Motion::Flick: {
        m_flickTime += ms;
        double p = m_flickStart + (m_flickTarget - m_flickStart) * (1 - std::exp(-m_flickTime / m_metrics.flickTimeConstant));
        if (std::abs(m_flickTarget - p) < 0.02) {
            p = m_flickTarget;
            m_motion = Motion::Still;
        }
        setPosition(p);
        break;
    }
    }
    return moving();
}

void ReelModel::notify()
{
    if (changed) {
        changed();
    }
}

} // namespace ticktock::controls
