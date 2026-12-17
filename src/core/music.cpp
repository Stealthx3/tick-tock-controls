// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "music.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace ticktock::controls
{
namespace
{
/// The shared numbers, for a ring whose unit is a second of coasting.
MomentumMetrics coastMetrics(const MusicMetrics &m)
{
    MomentumMetrics out = m.momentum;
    out.minFling *= m.coastPerTick;
    out.minFlingPointer *= m.coastPerTick;
    out.still *= m.coastPerTick;
    return out;
}
} // namespace

MusicModel::MusicModel(MusicPlayer &player, MusicMetrics metrics)
    : m_player(player)
    , m_metrics(metrics)
    , m_state(player.state())
    , m_momentum(coastMetrics(metrics))
{
    layPills(0, false);
}

void MusicModel::notify() const
{
    if (changed) {
        changed();
    }
}

// ---- Where it is ----

void MusicModel::setGeometry(Point center, double radius, double zoom)
{
    if (m_ringOuter > 0 && m_radius > 0 && radius > 0) {
        m_ringOuter *= radius / m_radius; // the theme's ring grows with the control, before the view says so
    }
    m_center = center;
    m_radius = radius;
    m_zoom = zoom > 0 ? zoom : 1;
    layPills(m_time, false); // as many as fit now
    notify();
}

void MusicModel::setRingOuter(double radius)
{
    const double r = radius >= 0 ? radius : -1;
    if (std::abs(r - m_ringOuter) > 1e-9) {
        m_ringOuter = r;
        layPills(m_time, false);
        notify();
    }
}

Point MusicModel::backCenter() const
{
    return pointAt(m_center, m_metrics.backAngle, ringOuter() + m_metrics.orbitGap * m_zoom + backRadius());
}

Point MusicModel::openCenter() const
{
    return pointAt(m_center, m_metrics.openAngle, orbitRadius());
}

double MusicModel::angleAt(Point p) const
{
    return angleOf(m_center, p);
}

MusicPart MusicModel::partAt(Point p) const
{
    return partAt(p, nullptr);
}

MusicPart MusicModel::partAt(Point p, std::string *pill) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return MusicPart::Back;
    }
    if (distance(p, openCenter()) <= backRadius()) {
        return MusicPart::Open;
    }
    const double r = distance(p, m_center);
    if (std::abs(r - orbitRadius()) <= backRadius()) {
        const double a = wrapDelta(angleAt(p));
        for (const MusicPill &k : m_pills) {
            if (!k.leaving && a >= k.from && a <= k.to) {
                if (pill) {
                    *pill = k.id;
                }
                return MusicPart::Pill;
            }
        }
    }
    if (r <= coverRadius()) {
        return MusicPart::Cover;
    }
    if (r > m_radius) {
        return r <= ringOuter() + m_radius * m_metrics.ringReach ? MusicPart::Ring : MusicPart::None;
    }
    const double a = angleAt(p);
    for (const MusicPart part : {MusicPart::Volume, MusicPart::Next, MusicPart::Shuffle, MusicPart::Repeat, MusicPart::Previous}) {
        double from = 0, to = 0;
        sliceAngles(part, &from, &to);
        if ((a >= from && a < to) || a + 360 < to) {
            return part;
        }
    }
    return MusicPart::None;
}

bool MusicModel::isSlice(MusicPart part)
{
    switch (part) {
    case MusicPart::Volume:
    case MusicPart::Next:
    case MusicPart::Shuffle:
    case MusicPart::Repeat:
    case MusicPart::Previous:
        return true;
    default:
        return false;
    }
}

void MusicModel::sliceAngles(MusicPart part, double *from, double *to) const
{
    const MusicMetrics &m = m_metrics;
    switch (part) {
    case MusicPart::Volume:
        *from = m.previousEnd;
        *to = m.volumeEnd + 360;
        return;
    case MusicPart::Next:
        *from = m.volumeEnd;
        *to = m.nextEnd;
        return;
    case MusicPart::Shuffle:
        *from = m.nextEnd;
        *to = m.shuffleEnd;
        return;
    case MusicPart::Repeat:
        *from = m.shuffleEnd;
        *to = m.repeatEnd;
        return;
    case MusicPart::Previous:
        *from = m.repeatEnd;
        *to = m.previousEnd;
        return;
    default:
        *from = *to = 0;
    }
}

// ---- What it shows ----

bool MusicModel::seekable() const
{
    return m_state.available && m_state.canSeek && m_state.hasPosition && m_state.length > 0;
}

bool MusicModel::enabled(MusicPart part) const
{
    const MusicPlayer::State &s = m_state;
    switch (part) {
    case MusicPart::Cover:
        return s.available && s.canPlay;
    case MusicPart::Volume:
        return s.available && s.canSetVolume;
    case MusicPart::Next:
        return s.available && s.canNext;
    case MusicPart::Previous:
        return s.available && s.canPrevious;
    case MusicPart::Shuffle:
        return s.available && s.canShuffle;
    case MusicPart::Repeat:
        return s.available && s.canLoop;
    case MusicPart::Open:
        return s.available && s.canOpen;
    case MusicPart::Ring:
        return seekable();
    case MusicPart::Back:
    case MusicPart::Pill:
        return true;
    case MusicPart::None:
        break;
    }
    return false;
}

bool MusicModel::on(MusicPart part) const
{
    return (part == MusicPart::Shuffle && m_state.shuffle) || (part == MusicPart::Repeat && m_state.loop != MusicPlayer::Loop::Off);
}

MusicPart MusicModel::aimed() const
{
    const MusicPart part = m_pressed != MusicPart::None ? (m_inside || m_grabbed ? m_pressed : MusicPart::None)
        : m_stick != MusicPart::None                   ? m_stick
                                                       : m_hover;
    return enabled(part) ? part : MusicPart::None;
}

MusicPart MusicModel::pressed() const
{
    return m_inside && enabled(m_pressed) ? m_pressed : MusicPart::None;
}

const std::string &MusicModel::aimedPill() const
{
    return m_pressed == MusicPart::Pill ? m_pressedPill : m_stick == MusicPart::Pill ? m_stickPill : m_hoverPill;
}

const std::string &MusicModel::pressedPill() const
{
    return m_pressedPill;
}

// ---- The pills ----

std::size_t MusicModel::pillsThatFit() const
{
    const double r = orbitRadius();
    const double least = r > 0 ? 2 * backRadius() / r * 180 / std::numbers::pi : 360; // as long as it is thick
    const double all = 2 * m_metrics.pillsHalfSpan + m_metrics.pillGap;
    return std::clamp<std::size_t>(std::size_t(all / (least + m_metrics.pillGap)), 2, m_metrics.maxPills);
}

std::vector<std::string> MusicModel::moreSources() const
{
    std::vector<std::string> out;
    const std::size_t fit = pillsThatFit();
    if (m_state.sources.size() > fit) {
        for (std::size_t i = fit - 1; i < m_state.sources.size(); ++i) {
            out.push_back(m_state.sources[i].id);
        }
    }
    return out;
}

void MusicModel::layPills(double time, bool ease)
{
    // Automatic and one player: nothing to choose.
    std::vector<MusicPill> next;
    const auto &sources = m_state.sources;
    if (sources.size() > 2) {
        const std::size_t fit = pillsThatFit();
        for (std::size_t i = 0; i < sources.size(); ++i) {
            const auto &s = sources[i];
            if (sources.size() > fit && i >= fit - 1) {
                if (next.empty() || !next.back().more) {
                    MusicPill more;
                    more.id = moreId;
                    more.more = true;
                    next.push_back(more);
                }
                next.back().chosen = next.back().chosen || s.chosen;
                next.back().playing = next.back().playing || s.playing;
                continue;
            }
            MusicPill k;
            k.id = s.id;
            k.automatic = i == 0;
            k.chosen = s.chosen;
            k.playing = s.playing;
            next.push_back(k);
        }
    }
    const double n = double(next.size());
    const double width = n > 0 ? (2 * m_metrics.pillsHalfSpan - m_metrics.pillGap * (n - 1)) / n : 0;

    // Where each is now is where it starts from; a new one grows from the
    // middle of its place, and one that goes shrinks into its own.
    std::vector<Ease> eases;
    const auto now = [this](const std::string &id) -> const MusicPill * {
        for (const MusicPill &k : m_pills) {
            if (k.id == id && !k.leaving) {
                return &k;
            }
        }
        return nullptr;
    };
    bool moves = false;
    for (std::size_t i = 0; i < next.size(); ++i) {
        MusicPill &k = next[i];
        Ease e;
        e.from1 = -m_metrics.pillsHalfSpan + double(i) * (width + m_metrics.pillGap);
        e.to1 = e.from1 + width;
        if (const MusicPill *was = now(k.id)) {
            e.from0 = was->from;
            e.to0 = was->to;
            e.grown0 = was->grown;
        } else {
            e.from0 = e.to0 = (e.from1 + e.to1) / 2;
            e.grown0 = 0;
        }
        moves = moves || std::abs(e.from0 - e.from1) > 1e-6 || std::abs(e.to0 - e.to1) > 1e-6;
        k.from = e.from0;
        k.to = e.to0;
        k.grown = e.grown0;
        eases.push_back(e);
    }
    for (const MusicPill &k : m_pills) {
        const bool stays = std::any_of(next.cbegin(), next.cend(), [&k](const MusicPill &other) {
            return other.id == k.id;
        });
        if (!stays) {
            MusicPill gone = k;
            gone.leaving = true;
            next.push_back(gone);
            const double mid = (k.from + k.to) / 2;
            eases.push_back({k.from, k.to, mid, mid, k.grown, 0});
            moves = true;
        }
    }
    m_pills = std::move(next);
    m_eases = std::move(eases);
    if (!moves) {
        m_easing.reset();
        return;
    }
    const double ms = m_pillsEase >= 0 ? m_pillsEase : m_metrics.pillsEase;
    m_easing = ease && ms > 0 ? time : time - std::max(1.0, ms);
    easePills(time);
}

void MusicModel::easePills(double time)
{
    if (!m_easing) {
        return;
    }
    const double ms = m_pillsEase >= 0 ? m_pillsEase : m_metrics.pillsEase;
    const double t = ms > 0 ? std::clamp((time - *m_easing) / ms, 0.0, 1.0) : 1;
    const double f = 1 - std::pow(1 - t, 3);
    for (std::size_t i = 0; i < m_pills.size(); ++i) {
        const Ease &e = m_eases[i];
        m_pills[i].from = e.from0 + (e.from1 - e.from0) * f;
        m_pills[i].to = e.to0 + (e.to1 - e.to0) * f;
        m_pills[i].grown = e.grown0 + (e.grown1 - e.grown0) * f;
    }
    if (t >= 1) {
        m_easing.reset();
        std::erase_if(m_pills, [](const MusicPill &k) {
            return k.leaving;
        });
        m_eases.resize(m_pills.size());
    }
}

MusicModel::Room MusicModel::room() const
{
    const double ring = ringOuter();
    const double orbit = orbitRadius();
    Room out{ring, ring, ring, ring};
    const Point back = backCenter();
    out.left = std::max(out.left, m_center.x - back.x + backRadius());
    const Point open = openCenter();
    out.right = std::max(out.right, open.x - m_center.x + backRadius());
    out.bottom = std::max({out.bottom, back.y - m_center.y + backRadius(), open.y - m_center.y + backRadius()});
    if (!m_pills.empty()) {
        const double side = orbit * std::sin(m_metrics.pillsHalfSpan * std::numbers::pi / 180) + backRadius();
        out.top = std::max(out.top, orbit + backRadius());
        out.left = std::max(out.left, side);
        out.right = std::max(out.right, side);
    }
    return out;
}

double MusicModel::position() const
{
    if (m_grabbed || coasting() || m_scrolled) {
        return m_place;
    }
    const double length = m_state.length;
    if (m_held) {
        const double ms = m_state.playing ? (m_time - m_held->since) * m_state.rate : 0;
        const double p = m_held->place + ms / 1000;
        return length > 0 ? std::min(p, length) : p;
    }
    return m_state.hasPosition ? m_player.position() : 0;
}

double MusicModel::fraction() const
{
    return m_state.length > 0 ? std::clamp(position() / m_state.length, 0.0, 1.0) : 0;
}

double MusicModel::volume() const
{
    return m_volumeAsked.value_or(m_state.volume);
}

bool MusicModel::busy() const
{
    return coasting() || m_due || m_scrolled || m_held || m_volumeAsked || m_easing;
}

// ---- The ring ----

double MusicModel::limit() const
{
    return std::max(0.0, std::floor(m_state.length - m_metrics.endGap));
}

void MusicModel::moveTo(double seconds, double time)
{
    const double to = std::clamp(seconds, 0.0, limit());
    const double perMark = m_state.length / m_metrics.ticks;
    const auto mark = [perMark](double s) {
        return perMark > 0 ? int(std::floor(s / perMark + 1e-6)) : 0;
    };
    const int passed = mark(to) - mark(m_place);
    if (to != m_place) {
        m_place = to;
        m_due = !m_sent || std::abs(to - *m_sent) >= m_metrics.seekLeast;
    }
    m_held.reset();
    if (passed != 0 && ticked) {
        ticked(passed > 0 ? 1 : -1);
    }
    if (m_due && time - m_lastSeek >= m_metrics.seekEvery) {
        seekNow(time);
    }
}

void MusicModel::seekNow(double time)
{
    m_due = false;
    m_lastSeek = time;
    m_sent = m_place;
    m_player.seekTo(m_place);
}

void MusicModel::finalSeek(double time)
{
    m_momentum.stop();
    m_grabbed = false;
    m_turned = false;
    m_scrolled.reset();
    seekNow(time);
    m_sent.reset();
    m_held = Held{m_place, time};
}

void MusicModel::letGo()
{
    // Without a seek: the place is of no use any more.
    m_momentum.stop();
    m_grabbed = false;
    m_turned = false;
    m_due = false;
    m_sent.reset();
    m_scrolled.reset();
    m_held.reset();
    if (m_pressed == MusicPart::Ring) {
        m_pressed = MusicPart::None;
    }
}

// ---- The pointer ----

void MusicModel::hover(Point p)
{
    std::string pill;
    const MusicPart part = partAt(p, &pill);
    const bool other = part != m_hover || pill != m_hoverPill || m_stick != MusicPart::None;
    m_stick = MusicPart::None;
    m_hover = part;
    m_hoverPill = std::move(pill);
    if (other) {
        notify();
    }
}

void MusicModel::leave()
{
    if (m_hover != MusicPart::None) {
        m_hover = MusicPart::None;
        notify();
    }
}

void MusicModel::press(Point p, double time)
{
    m_time = std::max(m_time, time);
    hover(p);
    m_pressed = m_hover;
    m_pressedPill = m_hoverPill;
    m_pressedAt = p;
    m_inside = m_pressed != MusicPart::None;
    if (m_pressed == MusicPart::Ring && seekable()) {
        const bool stopped = coasting();
        if (!stopped) {
            m_place = position();
        }
        m_momentum.press(time, 0);
        m_grabbed = true;
        m_scrolled.reset();
        m_lastAngle = angleAt(p);
        m_marks = 0;
        m_lastSeek = time; // the first one not before seekEvery
        if (stopped) {
            m_raw = m_place; // it stops where it is; a drag takes it on from there
            m_turned = true;
        } else {
            m_raw = m_lastAngle / 360 * m_state.length;
            m_turned = false;
            moveTo(m_raw, time);
        }
    } else if (coasting()) {
        // A press elsewhere is for that part; the ring stops where it is.
        finalSeek(time);
    }
    notify();
}

void MusicModel::move(Point p, double time)
{
    m_time = std::max(m_time, time);
    if (m_pressed == MusicPart::None) {
        hover(p);
        return;
    }
    std::string pill;
    const MusicPart under = partAt(p, &pill);
    m_hover = under;
    m_hoverPill = pill;
    m_inside = under == m_pressed && (under != MusicPart::Pill || pill == m_pressedPill);
    if (m_pressed == MusicPart::Pill && distance(p, m_pressedAt) <= m_metrics.pillSlop * m_zoom) {
        m_inside = true; // it may have moved from under a pointer that has not
    }
    if (m_grabbed) {
        const double a = angleAt(p);
        const double d = wrapDelta(a - m_lastAngle);
        m_lastAngle = a;
        m_marks += d / 360 * m_metrics.ticks;
        m_raw += d / 360 * m_state.length;
        m_momentum.move(time, m_marks * m_metrics.coastPerTick);
        m_turned = m_turned || d != 0;
        moveTo(m_raw, time);
    }
    notify();
}

MusicModel::Outcome MusicModel::release(Point p, double time)
{
    const MusicPart part = m_pressed;
    if (part == MusicPart::None) {
        hover(p);
        return Outcome::None;
    }
    move(p, time);
    const bool inside = m_inside;
    m_pressed = MusicPart::None;
    m_inside = false;
    Outcome out = Outcome::None;
    if (m_grabbed) {
        m_grabbed = false;
        if (m_coasts && m_momentum.release(m_place, 0, limit())) {
            notify();
            return out; // the exact seek comes when it rests
        }
        finalSeek(time);
    } else if (inside) {
        out = part == MusicPart::Pill ? activatePill(m_pressedPill) : activate(part);
    }
    notify();
    return out;
}

void MusicModel::cancel(double time)
{
    const bool grabbed = m_grabbed;
    m_pressed = MusicPart::None;
    m_inside = false;
    if (grabbed) {
        finalSeek(time);
    }
    notify();
}

void MusicModel::scroll(double notches, double time)
{
    m_time = std::max(m_time, time);
    if (m_ignoreScroll && time - *m_ignoreScroll < m_metrics.scrollRest) {
        m_ignoreScroll = time; // still the one that stopped it
        return;
    }
    m_ignoreScroll.reset();
    if (m_hover == MusicPart::Volume) {
        m_notches += notches;
        const int steps = wholeTicks(m_notches);
        m_notches -= steps;
        stepVolume(steps, time);
        return;
    }
    if (m_hover != MusicPart::Ring || !seekable() || m_grabbed) {
        return;
    }
    if (coasting()) {
        finalSeek(time);
        m_ignoreScroll = time;
        notify();
        return;
    }
    if (!m_scrolled) {
        m_place = position();
    }
    m_scrolled = time;
    moveTo(m_place + notches * m_metrics.scrollSeek, time);
    notify();
}

void MusicModel::twist(double degrees, double time)
{
    m_time = std::max(m_time, time);
    if (!seekable() || m_grabbed) {
        return;
    }
    if (!m_scrolled) {
        m_place = position();
        m_momentum.stop();
    }
    m_scrolled = time;
    moveTo(m_place + degrees / 360 * m_state.length, time);
    notify();
}

// ---- Keys and the stick ----

void MusicModel::aim(double angle, double tilt)
{
    MusicPart part = MusicPart::None;
    if (tilt >= 0.5) { // PLACEHOLDER: as ControlHost's other controls
        part = partAt(pointAt(m_center, angle, m_radius * (m_metrics.sliceInner + 1) / 2));
    }
    if (part == MusicPart::None && atStop()) {
        return; // a stick at rest leaves what was stepped to
    }
    if (part != m_stick) {
        m_stick = part;
        m_hover = MusicPart::None;
        notify();
    }
}

MusicModel::Outcome MusicModel::select()
{
    MusicPart part = aimed();
    const std::string pill = aimedPill();
    if (atStop()) {
        m_stick = MusicPart::None; // chosen: the hub has the song again
        notify();
    }
    if (part == MusicPart::Pill) {
        return activatePill(pill);
    }
    return activate(part == MusicPart::None || part == MusicPart::Ring ? MusicPart::Cover : part);
}

void MusicModel::stepStop(int direction)
{
    if (direction == 0) {
        return;
    }
    struct Stop {
        MusicPart part;
        std::string pill;
    };
    std::vector<Stop> stops;
    std::optional<std::size_t> at;
    for (const MusicPill &k : m_pills) {
        if (!k.leaving) {
            if (atStop() ? m_stick == MusicPart::Pill && k.id == m_stickPill : k.chosen) {
                at = stops.size();
            }
            stops.push_back({MusicPart::Pill, k.id});
        }
    }
    for (const MusicPart part : {MusicPart::Open, MusicPart::Back}) { // clockwise
        if (enabled(part)) {
            if (m_stick == part) {
                at = stops.size();
            }
            stops.push_back({part, {}});
        }
    }
    const std::size_t n = stops.size(); // Back is always one
    const std::size_t to = direction > 0 ? (at ? (*at + 1) % n : 0) : (at ? (*at + n - 1) % n : n - 1);
    m_stick = stops[to].part;
    m_stickPill = stops[to].pill;
    m_hover = MusicPart::None; // the pointer takes over again as it moves
    notify();
}

MusicModel::Outcome MusicModel::activate(MusicPart part)
{
    if (!enabled(part)) {
        return Outcome::None;
    }
    switch (part) {
    case MusicPart::Cover:
        m_player.playPause();
        break;
    case MusicPart::Next:
        m_player.next();
        break;
    case MusicPart::Previous:
        m_player.previous();
        break;
    case MusicPart::Shuffle:
        m_player.setShuffle(!m_state.shuffle);
        if (flipped) {
            flipped(!m_state.shuffle);
        }
        break;
    case MusicPart::Repeat: { // off, all, one
        using Loop = MusicPlayer::Loop;
        m_player.setLoop(m_state.loop == Loop::Off ? Loop::List : m_state.loop == Loop::List ? Loop::Track : Loop::Off);
        if (flipped) {
            flipped(m_state.loop != Loop::Track); // off when it was "one"
        }
        break;
    }
    case MusicPart::Volume:
        return Outcome::OpenVolume;
    case MusicPart::Back:
        return Outcome::Back;
    case MusicPart::Open:
        return Outcome::OpenPlayer;
    case MusicPart::Ring:
    case MusicPart::Pill: // activatePill()
    case MusicPart::None:
        break;
    }
    return Outcome::None;
}

MusicModel::Outcome MusicModel::activatePill(const std::string &id)
{
    const auto pill = std::find_if(m_pills.cbegin(), m_pills.cend(), [&id](const MusicPill &k) {
        return k.id == id && !k.leaving;
    });
    if (pill == m_pills.cend()) {
        return Outcome::None;
    }
    if (pill->more) {
        return Outcome::MorePlayers;
    }
    m_player.choose(id);
    return Outcome::None;
}

void MusicModel::stepVolume(int steps, double time)
{
    if (steps == 0 || !enabled(MusicPart::Volume)) {
        return;
    }
    m_time = std::max(m_time, time);
    int moved = 0;
    const double now = volume();
    const double to = gridStep(now, steps, 0, std::max(1.0, now), m_metrics.volumeStep, &moved);
    if (moved == 0) {
        return;
    }
    m_volumeAsked = to;
    m_volumeSince = time;
    m_player.setVolume(to);
    if (volumeTicked) {
        volumeTicked(moved > 0 ? 1 : -1);
    } else if (ticked) {
        ticked(moved > 0 ? 1 : -1);
    }
    notify();
}

void MusicModel::stepSong(int direction)
{
    activate(direction > 0 ? MusicPart::Next : MusicPart::Previous);
}

void MusicModel::stepSeek(int steps, double time)
{
    m_time = std::max(m_time, time);
    if (!seekable() || m_grabbed) {
        return;
    }
    if (!m_scrolled) {
        m_place = position();
        m_momentum.stop();
    }
    m_scrolled = time;
    moveTo(m_place + steps * m_metrics.keySeek, time);
    notify();
}

void MusicModel::finish(double time)
{
    if (m_grabbed || coasting() || m_scrolled) {
        finalSeek(time);
    }
    m_pressed = MusicPart::None;
    m_inside = false;
}

// ---- Time and the player ----

bool MusicModel::advance(double time)
{
    const double ms = std::max(0.0, time - m_time);
    m_time = std::max(m_time, time);
    bool moved = false;
    if (coasting()) {
        double to = m_momentum.advance(ms);
        const bool rests = !m_momentum.active() || std::abs(m_momentum.target() - to) <= m_metrics.coastRest;
        if (rests) {
            to = m_momentum.target();
        }
        moveTo(to, time);
        if (rests) {
            finalSeek(time);
        }
        moved = true;
    } else if (m_due && time - m_lastSeek >= m_metrics.seekEvery) {
        seekNow(time); // held still with a place not sent yet
    }
    if (m_scrolled && time - *m_scrolled >= m_metrics.scrollRest) {
        finalSeek(time);
        moved = true;
    }
    if (m_held && time - m_held->since >= m_metrics.hold) {
        m_held.reset();
        moved = true;
    }
    if (m_volumeAsked && time - m_volumeSince >= m_metrics.volumeHold) {
        m_volumeAsked.reset();
        moved = true;
    }
    if (m_easing) {
        easePills(time);
        moved = true;
    }
    if (moved) {
        notify();
    }
    return busy();
}

void MusicModel::playerChanged(double time)
{
    m_time = std::max(m_time, time);
    const MusicPlayer::State before = std::exchange(m_state, m_player.state());
    if (before.track != m_state.track || !seekable()) {
        letGo();
    }
    if (before.sources != m_state.sources) {
        layPills(m_time, true);
        if (m_stick == MusicPart::Pill && std::none_of(m_pills.cbegin(), m_pills.cend(), [this](const MusicPill &k) {
                return k.id == m_stickPill && !k.leaving;
            })) {
            m_stick = MusicPart::None;
        }
    }
    if (m_grabbed || coasting() || m_scrolled) {
        m_place = std::min(m_place, limit()); // its length may have come late
    }
    if (m_volumeAsked && (before.track != m_state.track ? !m_state.canSetVolume : std::abs(m_state.volume - *m_volumeAsked) < 0.005)) {
        m_volumeAsked.reset();
    }
    notify();
}

void MusicModel::refused(MusicPart part)
{
    if (part == MusicPart::Ring) {
        m_held.reset();
    } else if (part == MusicPart::Volume) {
        m_volumeAsked.reset();
    }
    notify();
}

} // namespace ticktock::controls
