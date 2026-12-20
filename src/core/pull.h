// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Pull past the rim (rule 2.14): a destructive slice is grabbed and pulled
// outward past the rim to a notch. Let go at the notch and its action runs;
// let go early and it springs back and nothing happens, so no confirmation
// dialog is needed. Unlike the other controls it does not open in the pie's
// place: the slice is pulled where it is.
//
// Motion studies, "Pull past the rim" (decided 29 Nov, rates and distances
// guessed): pulses come faster and stronger as the slice nears the notch,
// from one every 120 ms at the rim to one every 24 ms near it; past the notch
// it locks with one strong click.
//
// The snap (maintainer, 2026-12-13): once snapped, the resistance and the
// vibration stop, armed. Only a release while snapped runs the action.
// Brought back out of the snap range while held, it unsnaps and the resistance
// and vibration resume; let go there, nothing happens.
//
// The stretch ends at the snap (the maintainer, 2026-12-16): snapped, the
// slice is drawn at the notch however far out the pointer goes. Brought back
// inside the notch it comes in with the pointer, all the way to the rim; pulled
// out again from part way, it goes on from where it is, against the resistance.
//
// Later and harder (the maintainer, 2026-12-20: "the snap needs to happen
// later and be more abrupt"): the notch is further out, and before it the
// slice gives way only a little, so nearly all of the way is the snap's.
//
// The rotating pull (maintainer, 2026-12-10, refining decision 17): the pull
// is measured radially from the pie's center, in any direction, and the pie
// engine turns the pie so the slice points where the pointer is
// (`direction`). The drawn pull lags the pointer more and more toward the
// notch (rubber-band resistance, `drawn`), and snaps to it only when the
// pointer reaches it.

#pragma once

#include "geometry.h"
#include "haptics.h"

#include <functional>

namespace ticktock::controls
{

struct PullSettings {
    /// PLACEHOLDER (open point, decision log "Controls": how far a slice must
    /// be pulled past the rim). Logical pixels at zoom 1; scaled with the pie
    /// (case study p. 28: "scale the notch distance with pie zoom").
    /// 72, then 110 (2026-12-16), then later still (the maintainer, 2026-12-20).
    double notchDistance = 150;
    /// PLACEHOLDER: back out of the snap range by this much inside the notch,
    /// it unsnaps (a hysteresis, so a pointer resting on the notch does not
    /// flicker). Was 25 px of give (motion studies GUESS), which let a release
    /// short of the notch still run the action (maintainer, 2026-12-13).
    double give = 4;
    /// GUESS (motion studies): pulse interval at the rim and at the notch, ms.
    /// Haptic rates, not animation: not doubled for the half-speed look
    /// (interpretation).
    double slowPulseMs = 120;
    double fastPulseMs = 24;
    /// PLACEHOLDER: a notch that would lie past the screen edge moves inward
    /// so it stays reachable, but never closer than this to the grab (px at zoom 1).
    double minNotchDistance = 48;
    /// PLACEHOLDER (motion studies, the pull's resistance): with s the
    /// pointer's share of the way to the notch, drawn = notch * s / (1 +
    /// resistance * s). It keeps up with the pointer at first and lags it
    /// more and more after; at 5 it is a sixth of the way at the notch (25 of
    /// 150 px), and snaps the rest: it gives a little at once, so it is felt
    /// to be held, then all but stands still until it goes (the maintainer,
    /// 2026-12-20; it was 1, half way). 0 is no resistance.
    double resistance = 5;
};

class PullModel
{
public:
    enum class Outcome {
        Confirm, ///< Let go at the notch: run the action.
        Cancel, ///< Let go early: spring back, nothing happens.
    };

    /// The slice points in `angle` (degrees clockwise from 12) from `center`;
    /// `rim` is the pie's drawn rim. The pull is measured from the center, in
    /// any direction, past where it was grabbed: `grabbedAt`, or the rim if
    /// that lies inside it. `reach` is how far from the center the pointer
    /// can go (the screen edge), which brings the notch in; 0 for no limit.
    /// The pull turns toward the pointer, so ControlHost passes the distance
    /// to the screen corner farthest from the center. The pie engine keeps
    /// room for the whole notch in at least one direction round pies, fans
    /// and hollow rings (tick-tock-pie-engine#104, #123), where it changes
    /// nothing; a child ring at a high zoom can be too large for that.
    PullModel(Point center, double angle, double rim, double zoom, Point grabbedAt, double reach = 0, PullSettings settings = {});

    /// The pointer moved, with the slice held.
    void move(Point p);
    /// Let go.
    Outcome release();
    /// Time passes: fires the pulses due (`pulsed`). Returns how many fired.
    int advance(double ms);

    Point center() const
    {
        return m_center;
    }
    double angle() const
    {
        return m_angle;
    }
    double rim() const
    {
        return m_rim;
    }
    /// Distance from the center where the slice was grabbed (at least the rim).
    double grab() const
    {
        return m_grab;
    }
    /// How far past the grab the pointer is (px, never negative).
    double stretch() const
    {
        return m_stretch;
    }
    /// How far the slice is drawn pulled: the stretch through the resistance
    /// curve; once snapped, the notch, and no further. Back inside the notch
    /// it is the pointer's own stretch, and from there out again it gains what
    /// the curve gains. Never ahead of the pointer, and never moving further
    /// than the pointer moves, but for the snap itself.
    double drawn() const;
    /// `drawn` as a share of the notch, at most 1: 0 at the grab, 1 once
    /// snapped. The haptic hook follows it.
    double tension() const;
    /// Where the slice points: the pointer's direction from the center once
    /// pulled, and the slice's own angle until then.
    double direction() const
    {
        return m_direction;
    }
    /// The notch, measured from the grab.
    double notch() const
    {
        return m_notch;
    }
    /// The pointer's way to the notch: 0 at the grab, 1 at the notch (and
    /// while locked). The pulses quicken with it.
    double progress() const;
    bool locked() const
    {
        return m_locked;
    }
    /// The pull is under way: pulled out at all, or locked.
    bool active() const
    {
        return m_locked || m_stretch > 0;
    }
    /// The interval between pulses now, in ms; 0 when none are due (not
    /// pulled, or locked: it holds still).
    double pulseInterval() const;

    /// A pulse of the building vibration, strength 0 to 1 (no haptic route
    /// exists yet; docs/status.md, "Check first").
    std::function<void(double strength)> pulsed;
    /// Locked into the notch (true: the one strong click) or unlocked (false).
    std::function<void(bool locked)> lockChanged;
    /// Told the tension on every move and the snap; none by default.
    void setHaptics(Haptics *haptics)
    {
        m_haptics = haptics;
    }

private:
    Point m_center;
    double m_angle;
    double m_rim;
    double m_zoom;
    double m_grab;
    double m_notch;
    PullSettings m_settings;
    double resisted(double stretch) const; ///< The resistance curve.
    double m_stretch = 0;
    /// How much of the pointer's lead over the curve the slice has made up:
    /// 0 on the curve, 1 at the pointer (from the snap on the way back).
    double m_caughtUp = 0;
    bool m_locked = false;
    double m_sincePulse = 0;
    double m_direction;
    Haptics *m_haptics = nullptr;
};

} // namespace ticktock::controls
