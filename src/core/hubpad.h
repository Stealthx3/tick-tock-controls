// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The hub pad (rule 2.16; plate p. 46): two linked values, such as brightness
// and warmth, share the hub as a pad, with presets as slices around it. Up
// raises the first value (brighter), right the second (warmer); the puck sets
// both at once. It opens in the pie's place (rule 2.7) and is bound to a pair
// binding (BindingKind::Pair), whose description carries the presets.
//
// The pad is round, the hub grown (artbook edition 5.13, rule 2.16; its size
// is a PLACEHOLDER). Its two ranges are spread over the disc so that every
// pair can be reached: the middle of each edge of the ranges is the rim
// straight up, down, left or right, and the corners (brightest and warmest)
// lie on the diagonals at the rim (the elliptical grid mapping of a square
// onto a disc; interpretation). A pointer pressed on the pad sets both values
// absolutely and drags the puck; pressed on a preset
// slice (each an equal sector from 12 o'clock, out to the screen edge) and
// released there, it applies the preset. The wheel and keys step the first
// value, a twist the second. Back orbits as on the dial.

#pragma once

#include "binding.h"
#include "geometry.h"

#include <functional>
#include <optional>
#include <utility>

namespace ticktock::controls
{

struct HubPadMetrics {
    double padShare = 0.5; ///< PLACEHOLDER: the pad's radius, as a share of the rim radius.
    double degreesPerStep = 6; ///< GUESS: a twist turns the second value a step per 6°, as the dial.
    double backAngle = 225; ///< As on the dial (decision log, open).
    double backOrbit = 26; ///< PLACEHOLDER.
    double backRadius = 16; ///< PLACEHOLDER.
};

class HubPadModel
{
public:
    enum class Part { None, Pad, Preset, Back };
    enum class Outcome { None, Back, Preset };

    explicit HubPadModel(Binding &binding, HubPadMetrics metrics = {});
    ~HubPadModel();
    HubPadModel(const HubPadModel &) = delete;
    HubPadModel &operator=(const HubPadModel &) = delete;

    void setGeometry(Point center, double hubRadius, double radius, double zoom);
    Point center() const
    {
        return m_center;
    }
    double radius() const
    {
        return m_radius;
    }
    /// The round pad's radius, about center().
    double padRadius() const;

    /// The values being set: the last request until the source confirms.
    double value() const;
    double value2() const;
    /// Their shares of their ranges, 0 to 1.
    double fraction() const;
    double fraction2() const;
    /// Where the puck sits: right for the second value, up for the first,
    /// within the round pad.
    Point puck() const;

    std::size_t presetCount() const;
    /// The preset sector `i`: from, to (clockwise from 12) and its middle.
    double presetFrom(std::size_t i) const;
    double presetTo(std::size_t i) const;
    /// The preset matching the values now, if any.
    std::optional<std::size_t> currentPreset() const;
    Point backCenter() const;
    double backRadius() const;
    Part partAt(Point p, std::size_t *preset = nullptr) const;

    // Inputs. Each returns the steps taken, both values together.
    int turn(double notches); ///< The scroll wheel: the first value.
    int twist(double degrees); ///< A twist: the second value.
    int step(int steps); ///< Keys, D-pad: the first value.
    int jump(int pages); ///< Page Up and Page Down: the first value.
    int step2(int steps); ///< Left and Right, the D-pad's left and right: the second value.
    int applyPreset(std::size_t i);
    void press(Point p);
    int move(Point p);
    Outcome release(Point p);
    /// The press ended with no release (a touch that became another gesture):
    /// nothing is chosen.
    void cancel();
    Part pressedPart() const
    {
        return m_pressed;
    }
    /// The preset a press is held on, or the last applied by release().
    std::optional<std::size_t> pressedPreset() const
    {
        return m_pressedPreset;
    }

    /// One call per step of either value (+1 up or right, -1 down or left).
    std::function<void(int direction)> ticked;
    std::function<void()> changed;

private:
    int setPair(double v, double v2);
    int stepPair(int steps, int steps2);
    int commitPair(double v, double v2, int s1, int s2);
    void notify();

    Binding &m_binding;
    HubPadMetrics m_metrics;
    std::size_t m_subscription = 0;
    std::size_t m_rejections = 0; ///< The binding's count last seen (CT-08).
    Point m_center;
    double m_hubRadius = 48;
    double m_radius = 150;
    double m_zoom = 1;
    std::optional<std::pair<double, double>> m_target;
    double m_notches = 0;
    double m_degrees = 0;
    Part m_pressed = Part::None;
    std::optional<std::size_t> m_pressedPreset;
};

} // namespace ticktock::controls
