// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "reel.h"

#include <algorithm>
#include <cmath>
#include <utility>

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

ReelModel::ReelModel(std::vector<ReelItem> items, ReelMetrics metrics, ReelOrder order)
    : m_items(std::move(items))
    , m_metrics(metrics)
    , m_order(order)
    , m_momentum(metrics.momentum)
{
    if (m_order == ReelOrder::Kept) {
        return; // as given, and no letters
    }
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
    if (m_ringOuter >= 0 && m_zoom > 0 && zoom > 0) {
        // The theme's ring grows with the reel; the view says the same a
        // moment later, and Back and More must not jump in between.
        m_ringOuter *= zoom / m_zoom;
    }
    m_zoom = zoom;
    notify();
}

bool ReelModel::spinning() const
{
    switch (m_motion) {
    case Motion::Flick:
    case Motion::Twist:
        return true;
    case Motion::Glide:
        return std::lround(m_glideTo) != long(marker());
    case Motion::Still:
    case Motion::Drag:
        return false;
    }
    return false;
}

bool ReelModel::stopSpin()
{
    if (!spinning()) {
        return false;
    }
    m_motion = Motion::Still;
    setPosition(double(marker()));
    return true;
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

double ReelModel::letterBandInner() const
{
    return m_hubRadius + m_radius * m_metrics.letterGap;
}

double ReelModel::letterBandOuter() const
{
    return letterBandInner() + m_radius * m_metrics.letterBand;
}

Point ReelModel::letterCenter(std::size_t k) const
{
    return pointAt(m_center, m_letters[k].angle, (letterBandInner() + letterBandOuter()) / 2);
}

std::optional<std::size_t> ReelModel::letterAt(Point p) const
{
    const double d = distance(p, m_center);
    if (d < std::max(m_hubRadius, letterBandInner()) || d > letterBandOuter()) {
        return std::nullopt;
    }
    std::optional<std::size_t> best;
    double bestTurn = m_metrics.lettersSpan / double(letterCount - 1) / 2 + 1e-9;
    for (std::size_t k = 0; k < m_letters.size(); ++k) {
        const double turn = std::abs(wrapDelta(angleOf(m_center, p) - m_letters[k].angle));
        if (turn <= bestTurn) {
            best = k;
            bestTurn = turn;
        }
    }
    return best;
}

std::optional<std::size_t> ReelModel::nameAt(Point p) const
{
    const double d = distance(p, m_center);
    if (d <= letterBandOuter() || d > m_radius) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        if (itemVisible(i) && std::abs(wrapDelta(angleOf(m_center, p) - itemAngle(i))) <= m_metrics.degreesPerItem / 2) {
            return i;
        }
    }
    return std::nullopt;
}

Point ReelModel::backCenter() const
{
    if (m_ringOuter >= 0) {
        return pointAt(m_center, m_metrics.backAngle, m_ringOuter + m_metrics.orbitGap * m_zoom + backRadius());
    }
    return pointAt(m_center, m_metrics.backAngle, m_radius + m_metrics.backOrbit * m_zoom);
}

double ReelModel::backRadius() const
{
    return m_metrics.backRadius * m_zoom;
}

void ReelModel::setMore(bool shown)
{
    if (m_more != shown) {
        m_more = shown;
        notify();
    }
}

Point ReelModel::moreCenter() const
{
    if (m_ringOuter >= 0) {
        return pointAt(m_center, m_metrics.moreAngle, m_ringOuter + m_metrics.orbitGap * m_zoom + moreRadius());
    }
    return pointAt(m_center, m_metrics.moreAngle, m_radius + m_metrics.moreOrbit * m_zoom);
}

void ReelModel::setRingOuter(double ringOuter)
{
    const double r = ringOuter >= 0 ? ringOuter : -1;
    if (std::abs(r - m_ringOuter) > 1e-4) {
        m_ringOuter = r;
        notify();
    }
}

ReelModel::Orbit ReelModel::orbitAt(Point p) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return Orbit::Back;
    }
    if (m_more && distance(p, moreCenter()) <= moreRadius()) {
        return Orbit::More;
    }
    return Orbit::None;
}

ReelModel::Orbit ReelModel::pressedOrbit() const
{
    if (!m_pressInside) {
        return Orbit::None;
    }
    return m_grip == Grip::Back ? Orbit::Back : m_grip == Grip::More ? Orbit::More : Orbit::None;
}

ReelModel::Orbit ReelModel::aimedOrbit() const
{
    if (m_grip == Grip::Back || m_grip == Grip::More) {
        return pressedOrbit();
    }
    return m_hoverOrbit;
}

double ReelModel::moreRadius() const
{
    return m_metrics.moreRadius * m_zoom;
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

void ReelModel::setMotionScale(double scale)
{
    m_motionScale = std::isfinite(scale) ? std::max(0.0, scale) : 1.0;
}

void ReelModel::glideTo(double target, double ms)
{
    target = clampPos(target);
    ms *= m_motionScale; // the animation speed setting; momentum has none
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
    const int ticks = wholeTicks(m_notches); // ten 0.1 notches are one (audit CT-23)
    m_notches -= ticks;
    step(ticks);
}

void ReelModel::twist(double degrees)
{
    // The names follow the fingers, and settle on the nearest one once the
    // fingers rest (advance()). Settling after every event undid a slow
    // twist: each frame's glide took back more than the fingers turned
    // (audit CT-02).
    if (m_items.empty()) {
        return;
    }
    m_motion = Motion::Twist;
    m_twistIdle = 0;
    setPosition(m_position - degrees / m_metrics.degreesPerItem);
}

void ReelModel::jump(int direction)
{
    if (m_items.empty() || direction == 0) {
        return;
    }
    const std::size_t current = m_motion == Motion::Glide ? std::size_t(clampPos(std::round(m_glideTo))) : marker();
    if (m_letters.empty()) {
        // Kept order: a page of names, toward the first (+1) or the last.
        const double page = double(std::max<std::size_t>(1, m_metrics.keptJump));
        glideTo(clampPos(double(current) - double(direction > 0 ? 1 : -1) * page), m_metrics.letterSpin);
        return;
    }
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

void ReelModel::hover(Point p)
{
    if (const Orbit o = orbitAt(p); o != m_hoverOrbit) {
        m_hoverOrbit = o;
        notify();
    }
    std::optional<std::size_t> k = letterAt(p);
    if (k && !m_letters[*k].present) {
        k.reset();
    }
    if (k != m_hoverLetter) {
        m_hoverLetter = k;
        notify();
    }
}

std::optional<std::size_t> ReelModel::aimedLetter() const
{
    if (m_scrubbing) {
        return m_scrubLetter;
    }
    if (m_grip == Grip::Letter && m_pressLetter && m_letters[*m_pressLetter].present) {
        return m_pressLetter;
    }
    return m_hoverLetter;
}

std::optional<std::size_t> ReelModel::nearestPresentLetter(double angle) const
{
    std::optional<std::size_t> best;
    double bestTurn = 1e9;
    for (std::size_t k = 0; k < m_letters.size(); ++k) {
        if (!m_letters[k].present) {
            continue; // dimmed letters are skipped
        }
        const double turn = std::abs(wrapDelta(angle - m_letters[k].angle));
        if (turn < bestTurn) {
            best = k;
            bestTurn = turn;
        }
    }
    return best;
}

void ReelModel::scrubTo(std::size_t letter)
{
    m_scrubLetter = letter;
    // The reel follows live: a short glide to the letter's first name.
    glideTo(double(m_letters[letter].first), m_metrics.scrubStep);
    notify();
}

void ReelModel::slide(Point p)
{
    if (!std::isfinite(p.x) || !std::isfinite(p.y)) {
        return;
    }
    const bool central = distance(p, m_center) < m_hubRadius * m_metrics.slideDeadZone;
    const std::optional<std::size_t> at = central ? std::nullopt : nearestPresentLetter(angleOf(m_center, p));
    if (m_scrubbing) {
        if (at && *at != m_scrubLetter) {
            scrubTo(*at);
        }
        return;
    }
    // From the pressed letter, or the nearest one with names.
    const std::optional<std::size_t> from = nearestPresentLetter(angleOf(m_center, m_pressPoint));
    if (!from) {
        return; // no letter has names
    }
    const std::size_t to = at.value_or(*from);
    if (to != *from || distance(p, m_pressPoint) > m_metrics.slideSlop * m_zoom) {
        m_scrubbing = true;
        scrubTo(to);
    }
}

void ReelModel::landScrub()
{
    m_scrubbing = false;
    glideTo(double(m_letters[m_scrubLetter].first), m_metrics.bandSpin);
    m_hoverLetter = m_scrubLetter; // stays aimed until the next input
    notify();
    if (letterLanded) {
        letterLanded(m_scrubLetter, false);
    }
}

bool ReelModel::typeLetter(const std::string &text)
{
    if (text.empty()) {
        return false;
    }
    const std::size_t k = letterOf(text);
    if (k >= m_letters.size() || !m_letters[k].present) {
        return false;
    }
    spinToLetter(k);
    return true;
}
void ReelModel::spinToLetter(std::size_t k)
{
    if (k < m_letters.size() && m_letters[k].present) {
        glideTo(double(m_letters[k].first), m_metrics.letterSpin);
    }
}

void ReelModel::cancel()
{
    const Grip grip = m_grip;
    m_grip = Grip::None;
    m_pressLetter.reset();
    m_pressName.reset();
    if (grip == Grip::Rim) {
        glideTo(std::round(m_position), m_metrics.settle);
    } else if (m_scrubbing) {
        landScrub();
    } else if (grip == Grip::Letter) {
        notify(); // the pressed letter is no longer aimed
    }
}
void ReelModel::press(Point p, double time)
{
    m_hoverLetter.reset(); // a new press aims afresh
    m_pressLetter.reset();
    m_pressName.reset();
    m_pressPoint = p;
    if (distance(p, backCenter()) <= backRadius()) {
        m_grip = Grip::Back;
        m_pressInside = true;
        m_hoverOrbit = Orbit::Back;
        notify();
    } else if (m_more && distance(p, moreCenter()) <= moreRadius()) {
        m_grip = Grip::More;
        m_pressInside = true;
        m_hoverOrbit = Orbit::More;
        notify();
    } else if (const auto k = letterAt(p)) {
        m_grip = Grip::Letter;
        m_pressLetter = k;
        m_scrubbing = false;
        notify();
    } else if (distance(p, m_center) < m_hubRadius) {
        m_grip = Grip::Hub;
        m_pressStopped = stopSpin();
    } else {
        m_grip = Grip::Rim;
        m_pressName = nameAt(p);
        m_motion = Motion::Drag; // a press stops a spin
        m_lastAngle = angleOf(m_center, p);
        m_momentum.press(time, m_position);
    }
}

void ReelModel::move(Point p, double time)
{
    if (m_grip == Grip::Letter) {
        slide(p);
        return;
    }
    if (m_grip == Grip::Back || m_grip == Grip::More) {
        // Held on an orbit: it shows pressed while the pointer stays on it.
        const bool inside = orbitAt(p) == (m_grip == Grip::Back ? Orbit::Back : Orbit::More);
        if (inside != m_pressInside) {
            m_pressInside = inside;
            notify();
        }
        return;
    }
    if (m_grip != Grip::Rim) {
        return;
    }
    const double a = angleOf(m_center, p);
    const double d = wrapDelta(a - m_lastAngle);
    m_lastAngle = a;
    setPosition(m_position - d / m_metrics.degreesPerItem);
    m_momentum.move(time, m_position);
}

ReelModel::Outcome ReelModel::release(Point p, double time)
{
    const Grip grip = m_grip;
    m_grip = Grip::None;
    if (std::exchange(m_pressInside, false)) {
        m_hoverOrbit = orbitAt(p);
        notify(); // the press highlight lets go
    }
    switch (grip) {
    case Grip::None:
        return Outcome::None;
    case Grip::Back:
        return distance(p, backCenter()) <= backRadius() ? Outcome::Back : Outcome::None;
    case Grip::More:
        return m_more && distance(p, moreCenter()) <= moreRadius() ? Outcome::More : Outcome::None;
    case Grip::Hub:
        if (std::exchange(m_pressStopped, false)) {
            return Outcome::None; // the press stopped a spin: a second tap picks
        }
        return distance(p, m_center) < m_hubRadius ? Outcome::Pick : Outcome::None;
    case Grip::Letter: {
        slide(p); // the release may be the first word of a move
        if (m_scrubbing) {
            landScrub();
            return Outcome::Letter;
        }
        notify();
        // A tap, however long it was held.
        if (std::isfinite(p.x) && std::isfinite(p.y) && m_pressLetter && m_letters[*m_pressLetter].present) {
            glideTo(double(m_letters[*m_pressLetter].first), m_metrics.bandSpin);
            m_hoverLetter = m_pressLetter; // the pulse settles on the aimed size
            notify();
            if (letterLanded) {
                letterLanded(*m_pressLetter, true);
            }
            return Outcome::Letter;
        }
        return Outcome::None;
    }
    case Grip::Rim:
        break;
    }
    // A tap on a name brings it to the marker. PLACEHOLDER: 6 px of slack.
    if (m_pressName && distance(p, m_pressPoint) <= 6 * m_zoom) {
        glideTo(double(*m_pressName), m_metrics.letterSpin);
        return Outcome::None;
    }
    move(p, time);
    // A flick: momentum that decays (motion studies "Reel"), aimed so it
    // comes to rest exactly on a name.
    if (m_momentum.release(m_position, 0, m_items.empty() ? 0 : double(m_items.size() - 1))) {
        m_motion = Motion::Flick;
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
    case Motion::Twist:
        m_twistIdle += ms;
        if (m_twistIdle >= m_metrics.twistRest) {
            glideTo(std::round(m_position), m_metrics.settle);
        }
        break;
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
        const double p = m_momentum.advance(ms);
        if (!m_momentum.active()) {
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
