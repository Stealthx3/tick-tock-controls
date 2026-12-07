// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Momentum after a fling (motion studies "Reel"): a drag's last tenth of a
// second sets the speed at release; above the fling threshold the motion
// carries on and decays exponentially, aimed so it comes to rest on a whole
// unit (a name on the reel, a step or a stop on the dial). One model and one
// set of numbers for every control that spins, so they all feel alike
// (maintainer decision 2026-11-30: the dial spun by its grip as the reel).
//
// Positions are in the control's units (items, steps), times in milliseconds
// from any clock.

#pragma once

#include <limits>
#include <vector>

namespace ticktock::controls
{

/// GUESS and PLACEHOLDER values (docs/status.md, Open points), for the
/// default look, which plays the motion studies at half speed.
struct MomentumMetrics {
    double timeConstant = 760; ///< GUESS (motion studies "Reel"): momentum decays with 380 ms, doubled.
    double minFling = 3; ///< PLACEHOLDER: units per second below which a release just settles.
    double window = 100; ///< PLACEHOLDER: the speed at release is taken over this many ms of the drag.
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
    /// Units per millisecond over the drag's last moments.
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
    double m_start = 0, m_target = 0, m_time = 0;
    double m_ease = 0; ///< > 0: easing into an end over this many ms.
};

} // namespace ticktock::controls
