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
// The model holds no look: it says where its parts are and what each input
// does to the bound value. The renderer draws it (a placeholder until
// tick-tock-themes).

#pragma once

#include "binding.h"
#include "geometry.h"

#include <functional>
#include <optional>
#include <string>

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
    void press(Point p);
    int move(Point p);
    Outcome release(Point p);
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
    void notify();

    Binding &m_binding;
    DialMetrics m_metrics;
    std::size_t m_subscription = 0;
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
};

} // namespace ticktock::controls
