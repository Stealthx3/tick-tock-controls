// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The endless dial (rule 2.9): one control for volume and seeking alike; only
// the binding changes. The hub shows the value above a short amber bar that a
// pointer drags; the scroll wheel, a finger circling the rim and a two-finger
// twist turn the whole dial, one tick per step (plates pp. 38 to 40). Mute
// sits on the rim at the bottom, and the Back button orbits just outside it
// (rule 2.7).
//
// The detent dial (rule 2.11) is the same model in detent mode: stepped
// values such as a timer, a brush size or a zoom level. Its stops sit evenly
// over five sixths of the dial (300°), and the gap at the bottom marks both
// ends (artbook edition 5.13, plate p. 42): the first stop at 7 o'clock, the
// last at 5 o'clock. An amber arc fills from the first stop to the value; it
// clicks at each stop and stops at both ends. It has no bar in the hub and no
// Mute; Back orbits as on the dial. A binding may list its stops (uneven ones
// such as zoom levels of 33, 50, 67 and 100%, maintainer decision 2026-11-30):
// the dial then steps through them instead of the even step grid. With twelve
// stops or fewer every stop is labeled; with more, labels fall on round
// values about a sixth of a turn apart, plus the current one.
//
// The model holds no look: it says where its parts are and what each input
// does to the bound value. The renderer draws it (a placeholder until
// tick-tock-themes).

#pragma once

#include "binding.h"
#include "geometry.h"
#include "momentum.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::controls
{

/// Sizes and ratios at zoom 1. GUESS and PLACEHOLDER values, each listed in
/// docs/status.md, Open points.
struct DialMetrics {
    double degreesPerTick = 6; ///< GUESS (motion studies, "Dial: volume"): one tick mark (6°) per step.
    double backAngle = 225; ///< Back's place on its orbit: drawn at half past seven (decision log, open).
    double backOrbit = 26; ///< PLACEHOLDER: Back's centre, this far outside the rim.
    double backRadius = 16; ///< PLACEHOLDER.
    double muteAngle = 180; ///< Mute on the rim at the bottom (plate p. 39).
    double muteRadius = 18; ///< PLACEHOLDER.
    double barLength = 1.3; ///< PLACEHOLDER: the hub's bar is this many hub radii long ("a short amber bar", rule 2.9).
    double barDrop = 0.4; ///< PLACEHOLDER: the bar sits this share of the hub radius below the hub's centre.
    double barGrip = 12; ///< PLACEHOLDER: how far above and below the bar a press still grabs it.
    /// The detent dial (rule 2.11): the range spread over `detentSweep`, one
    /// detent per step (degreesPerTick is ignored), no bar, no Mute.
    bool detent = false;
    double detentSweep = 300; ///< Artbook ed. 5.13, rule 2.11: five sixths of the dial; the gap is at the bottom.
    int labelEveryStopUpTo = 12; ///< Rule 2.11: with this many stops or fewer, every stop is labeled.
    double labelSpacing = 60; ///< Rule 2.11: otherwise, round values about a sixth of a turn apart.
    /// A spin by the grip carries on after a fling, as the reel does
    /// (maintainer decision 2026-11-30), in steps: the reel's numbers.
    MomentumMetrics momentum;
};

/// A label on a detent dial's ring.
struct DialLabel {
    double angle = 0; ///< Clockwise from 12 o'clock.
    double value = 0;
    std::string text; ///< The number alone; the hub shows it with its unit.
    bool current = false; ///< The stop the dial is at (rule 2.11: always labeled).
};

enum class DialPart {
    None,
    Hub, ///< The hub outside its bar: owned by the dial, does nothing.
    Bar, ///< The amber bar: a pointer drags it (absolute).
    Rim, ///< Anywhere outside the hub: a press turns the dial by the angle swept.
    Mute, ///< On the rim at the bottom, when the binding has a switch.
    Back, ///< The orbiting Back button (rule 2.7).
};

class DialModel
{
public:
    enum class Outcome { None, Back, ToggledMute };

    explicit DialModel(Binding &binding, DialMetrics metrics = {});
    ~DialModel();
    DialModel(const DialModel &) = delete;
    DialModel &operator=(const DialModel &) = delete;

    Binding &binding() const
    {
        return m_binding;
    }
    const DialMetrics &metrics() const
    {
        return m_metrics;
    }

    /// Where the dial is drawn: the pie's place (rule 2.7), scaled by zoom.
    void setGeometry(Point center, double hubRadius, double radius, double zoom);
    /// The input dragging it: a mouse or touchpad needs a faster release to
    /// fling than a finger or pen (Momentum::setPointer).
    void setPointerInput(bool pointer)
    {
        m_momentum.setPointer(pointer);
    }
    Point center() const
    {
        return m_center;
    }
    double hubRadius() const
    {
        return m_hubRadius;
    }
    double radius() const
    {
        return m_radius;
    }

    // What the hub shows.
    /// The value being turned to: the last request until the source confirms
    /// it, so fast turning never loses a step to a slow source.
    double value() const;
    double fraction() const; ///< value() as a share of the range, 0 to 1.
    std::string valueText() const;
    /// The whole dial's turn, in degrees: one tick mark per step. Endless; it
    /// stops at the ends of the range (GUESS: an end stop, no tick).
    double rotation() const
    {
        return m_rotation;
    }

    /// Degrees the dial turns for one step: the metrics' tick mark on the
    /// endless dial, the range spread over the sweep on the detent dial.
    double degreesPerStep() const;
    bool detent() const
    {
        return m_metrics.detent;
    }
    /// Detent dial: where the first stop sits, clockwise from 12 o'clock
    /// (210°, 7 o'clock: the sweep centred on 12 with its gap at the bottom).
    double arcStart() const;
    /// Detent dial: how far the amber arc reaches from arcStart(), 0 to the
    /// sweep. With listed detents, by the stop's place in the list, not its value.
    double arcAngle() const;
    /// Detent dial: where stop `index` sits, clockwise from 12 o'clock, 0 to 360.
    double stopAngle(int index) const;
    /// Detent dial: the labeled stops round the ring (empty on the dial),
    /// in the order of the stops; the current stop is always among them.
    std::vector<DialLabel> labels() const;
    /// Detent dial: the number of steps across the range (with listed
    /// detents, one fewer than the stops).
    int detentCount() const;

    // Where the parts are.
    Point backCenter() const;
    double backRadius() const;
    bool hasMute() const;
    Point muteCenter() const;
    double muteRadius() const;
    double barLeft() const;
    double barRight() const;
    double barY() const;
    DialPart partAt(Point p) const;

    // Inputs. Each returns the steps actually taken.
    int turn(double notches); ///< The scroll wheel or a two-finger scroll: one tick per notch (plate p. 38).
    int twist(double degrees); ///< A two-finger twist: the dial turns with the fingers.
    int step(int ticks); ///< Keys, D-pad: one tick each.
    int jump(int pages); ///< Page Up and Page Down.
    // The pointer (times in milliseconds, from any clock). A fling of the
    // grip (the rim) carries the dial on, slowing as the reel does; it stops
    // at the ends of the range and on whole steps (or stops). Any other
    // input stops it.
    void press(Point p, double time = 0);
    int move(Point p, double time = 0);
    Outcome release(Point p, double time = 0);
    /// The press ended with no release (a touch that became another gesture):
    /// nothing is chosen, and a drag stops where it is, with no fling.
    void cancel();
    /// Runs the fling forward by `ms`. Returns whether it is still moving.
    bool advance(double ms);
    bool moving() const
    {
        return m_momentum.active();
    }
    /// Stops a fling where it is (the dial closed).
    void stop()
    {
        m_momentum.stop();
    }
    DialPart pressedPart() const
    {
        return m_pressed;
    }
    /// Forget a pending request and show the source's value again.
    void resync();

    /// One call per step, with its direction (+1 up, -1 down): the tick to
    /// feel and hear (rule 2.9). See docs/status.md, "Check first".
    std::function<void(int direction)> ticked;
    /// Anything shown changed.
    std::function<void()> changed;

private:
    int applyTicks(int ticks);
    std::vector<double> stopValues() const; ///< The detent dial's stops: listed, or the step's up to the maximum.
    int nearestStopIndex(const std::vector<double> &stops) const;
    int commitTicks(double next, int moved);
    /// Steps left from the value to the bottom and the top of the range.
    int stepsToEnd(int direction) const;
    /// Steps from one value to another: on the step grid, or listed stops.
    int stepsBetween(double from, double to) const;
    void notify();

    Binding &m_binding;
    DialMetrics m_metrics;
    std::size_t m_subscription = 0;
    std::size_t m_rejections = 0; ///< The binding's count last seen (CT-08).
    Point m_center;
    double m_hubRadius = 48;
    double m_radius = 150;
    double m_zoom = 1;
    std::optional<double> m_target;
    double m_rotation = 0;
    double m_notches = 0; ///< Scroll not yet turned into a tick.
    double m_degrees = 0; ///< Twist not yet turned into a tick.
    double m_swept = 0; ///< Rim sweep not yet turned into a tick.
    DialPart m_pressed = DialPart::None;
    double m_lastAngle = 0;
    Momentum m_momentum;
    int m_spun = 0; ///< Whole steps the grip has turned since the press, ends or not.
    double m_perTick = 1; ///< Degrees per step at the last grip move.
};

} // namespace ticktock::controls
