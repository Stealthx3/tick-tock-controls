// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "music.h"

#include <algorithm>
#include <cmath>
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
    m_center = center;
    m_radius = radius;
    m_zoom = zoom > 0 ? zoom : 1;
    notify();
}

void MusicModel::setRingOuter(double radius)
{
    const double r = radius >= 0 ? radius : -1;
    if (std::abs(r - m_ringOuter) > 1e-9) {
        m_ringOuter = r;
        notify();
    }
}

Point MusicModel::backCenter() const
{
    return pointAt(m_center, m_metrics.backAngle, ringOuter() + m_metrics.orbitGap * m_zoom + backRadius());
}

double MusicModel::angleAt(Point p) const
{
    return angleOf(m_center, p);
}

MusicPart MusicModel::partAt(Point p) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return MusicPart::Back;
    }
    const double r = distance(p, m_center);
    if (r <= coverRadius()) {
        return MusicPart::Cover;
    }
    if (r > m_radius) {
        return r <= ringOuter() + m_radius * m_metrics.ringReach ? MusicPart::Ring : MusicPart::None;
    }
    const double a = angleAt(p);
    for (const MusicPart part : {MusicPart::Volume, MusicPart::Next, MusicPart::Shuffle, MusicPart::Players, MusicPart::Repeat, MusicPart::Previous}) {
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
    case MusicPart::Players:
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
    case MusicPart::Players:
        *from = m.shuffleEnd;
        *to = m.playersEnd;
        return;
    case MusicPart::Repeat:
        *from = m.playersEnd;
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
    case MusicPart::Players:
        return s.players > 1;
    case MusicPart::Ring:
        return seekable();
    case MusicPart::Back:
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
    return coasting() || m_due || m_scrolled || m_held || m_volumeAsked;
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
    const MusicPart part = partAt(p);
    m_stick = MusicPart::None;
    if (part != m_hover) {
        m_hover = part;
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
    const MusicPart under = partAt(p);
    m_hover = under;
    m_inside = under == m_pressed;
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
        out = activate(part);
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
    if (part != m_stick) {
        m_stick = part;
        m_hover = MusicPart::None;
        notify();
    }
}

MusicModel::Outcome MusicModel::select()
{
    return activate(m_stick != MusicPart::None ? m_stick : MusicPart::Cover);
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
        break;
    case MusicPart::Repeat: { // off, all, one
        using Loop = MusicPlayer::Loop;
        m_player.setLoop(m_state.loop == Loop::Off ? Loop::List : m_state.loop == Loop::List ? Loop::Track : Loop::Off);
        break;
    }
    case MusicPart::Volume:
        return Outcome::OpenVolume;
    case MusicPart::Players:
        return Outcome::OpenPlayers;
    case MusicPart::Back:
        return Outcome::Back;
    case MusicPart::Ring:
    case MusicPart::None:
        break;
    }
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
    if (ticked) {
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
