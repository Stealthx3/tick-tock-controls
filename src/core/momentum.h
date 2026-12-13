// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Momentum after a fling (motion studies "Reel"): a drag's last moments set
// the speed at release; above the fling threshold the motion
// carries on and decays exponentially, aimed so it comes to rest on a whole
// unit (a name on the reel, a step or a stop on the dial). One model and one
// set of numbers for every control that spins, so they all feel alike
// (maintainer decision 2026-11-30: the dial spun by its grip as the reel).
//
// Positions are in the control's units (items, steps), times in milliseconds
// from any clock: a speed in units per second, whatever the frame rate, the
// event rate or the screen's scale.
//
// The speed deadzone (maintainer, 2026-12-13: "a drag and release turns into
// unwanted momentum"): the speed is taken over the last `window` ms up to the
// release, not from the last event; a pointer held still for `pause` ms
// before it lets go (within `still` of where it lets go, so a jitter does not
// count) has no speed; and a mouse or touchpad drag needs a higher speed to
// fling than a finger or pen.

#pragma once

#include <limits>
#include <vector>

namespace ticktock::controls
{

/// GUESS and PLACEHOLDER values (docs/status.md, Open points), for the
/// default look, which plays the motion studies at half speed.
struct MomentumMetrics {
    double timeConstant = 760; ///< GUESS (motion studies "Reel"): momentum decays with 380 ms, doubled.
    double minFling = 8; ///< PLACEHOLDER: units per second below which a touch or pen release just settles.
    double minFlingPointer = 14; ///< PLACEHOLDER: the same for a mouse or touchpad drag, a higher bar.
    double window = 80; ///< PLACEHOLDER: the speed at release is taken over this many ms up to it.
    double pause = 60; ///< PLACEHOLDER: held still this long before the release, it has no speed.
    double still = 0.05; ///< PLACEHOLDER: units: movement within this of the release point is a jitter.
    double endSettle = 240; ///< PLACEHOLDER: a fling past an end eases into it in at least this many ms (and at most 1 s).
};

class Momentum
{
public:
    explicit Momentum(MomentumMetrics metrics = {});

    const MomentumMetrics &metrics() const
    {
        return m_metrics;
    }

    /// The drag's input: a mouse or touchpad (true) needs minFlingPointer to
    /// fling, a finger or pen minFling. Unknown input counts as a pointer.
    void setPointer(bool pointer)
    {
        m_pointer = pointer;
    }
    bool pointer() const
    {
        return m_pointer;
    }
    /// The speed a release needs to fling, units per second.
    double flingThreshold() const
    {
        return m_pointer ? m_metrics.minFlingPointer : m_metrics.minFling;
    }

    /// A drag starts here: stops any motion.
    void press(double time, double position);
    /// The drag moved.
    void move(double time, double position);
    /// The drag let go (its speed is the last moves'). Returns whether it was
    /// a fling; the motion then runs from `position` to a whole unit within
    /// [lo, hi].
    bool release(double position,
                 double lo = -std::numeric_limits<double>::infinity(),
                 double hi = std::numeric_limits<double>::infinity());
    /// Units per millisecond over the drag's last `window` ms up to its last
    /// sample (the release); 0 after a pause.
    double velocity() const;

    /// Runs the motion forward by `ms` and returns the position now.
    double advance(double ms);
    bool active() const
    {
        return m_active;
    }
    void stop();
    /// Where the motion comes to rest.
    double target() const
    {
        return m_target;
    }

private:
    struct Sample {
        double time;
        double position;
    };
    MomentumMetrics m_metrics;
    std::vector<Sample> m_samples;
    bool m_active = false;
    bool m_pointer = true;
    double m_start = 0, m_target = 0, m_time = 0;
    double m_ease = 0; ///< > 0: easing into an end over this many ms.
};

} // namespace ticktock::controls
