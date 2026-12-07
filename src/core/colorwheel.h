// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The color wheel (rule 2.13; plate p. 42): hue around the ring, softer tints
// toward the hub, the chosen color and its code in the hub. It opens in the
// pie's place (rule 2.7) and is bound to a color binding (BindingKind::Color).
//
// As the plate draws it (maintainer, 4 December 2026): a hue ring around a
// softness disc, each with its own mark. A pointer, pen or finger pressed on
// the ring, or past it out to the screen edge (rule 1.12), sets the hue by
// direction (red at 12 o'clock, clockwise: PLACEHOLDER) and keeps the
// softness. Pressed in the disc it sets the softness by its distance from the
// hub (full color at the disc's edge, none at the hub) and keeps the hue. A
// drag keeps the part it started on. The wheel, keys and a twist turn the
// hue; Left and Right step the softness. Brightness (HSV value) stays with the
// theme (artbook edition 5.13, rule 2.13). Back orbits as on the dial.

#pragma once

#include "binding.h"
#include "geometry.h"

#include <functional>
#include <optional>
#include <string>

namespace ticktock::controls
{

struct ColorWheelMetrics {
    double discRatio = 0.67; ///< The softness disc's edge as a share of the radius (read off the plate).
    double hueStep = 5; ///< Rule 2.13 (edition 5.13): one wheel notch, key or tick turns the hue this far.
    double huePage = 30; ///< Rule 2.13 (edition 5.13): Page Up and Page Down.
    double saturationStep = 0.1; ///< GUESS: Left and Right (the second axis) step the softness this far.
    double backAngle = 225; ///< As on the dial (decision log, open).
    double backOrbit = 26; ///< PLACEHOLDER.
    double backRadius = 16; ///< PLACEHOLDER.
};

class ColorWheelModel
{
public:
    enum class Part { None, Hub, Disc, Ring, Back };
    enum class Outcome { None, Back };

    explicit ColorWheelModel(Binding &binding, ColorWheelMetrics metrics = {});
    ~ColorWheelModel();
    ColorWheelModel(const ColorWheelModel &) = delete;
    ColorWheelModel &operator=(const ColorWheelModel &) = delete;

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

    /// Where the softness disc ends and the hue ring starts.
    double discRadius() const;

    /// The color being set: the last request until the source confirms it.
    Hsv color() const;
    std::string code() const
    {
        return colorCode(color());
    }
    /// The ring's mark: the hue's direction, on the middle of the ring.
    Point hueMark() const;
    /// The disc's mark: the same direction, the saturation's way from the hub
    /// to the disc's edge.
    Point softMark() const;
    Point backCenter() const;
    double backRadius() const;
    Part partAt(Point p) const;

    // Inputs. Each returns the hue steps crossed.
    int turn(double notches); ///< The scroll wheel: one hue step per notch.
    int twist(double degrees); ///< The hue turns with the fingers.
    int step(int steps); ///< Keys, D-pad.
    int jump(int pages); ///< Page Up and Page Down.
    /// A stick's direction (degrees clockwise from 12): the hue, onto the
    /// step grid; the softness is kept (motion studies, gamepad row).
    int aim(double angle);
    /// The second axis (Left and Right, the D-pad's left and right): the
    /// softness, a saturationStep each. Returns the steps taken.
    int step2(int steps);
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

    /// One call per hue step crossed (+1 clockwise, -1 back): the tick.
    std::function<void(int direction)> ticked;
    std::function<void()> changed;

private:
    /// `hueTurned`: how far the hue turned, in its direction, for the ticks
    /// (the short way round when not given, as a pointer jumps).
    int setColor(Hsv next, std::optional<double> hueTurned = std::nullopt);
    int setFromPoint(Point p); ///< By the pressed part: ring or disc.
    void notify();

    Binding &m_binding;
    ColorWheelMetrics m_metrics;
    std::size_t m_subscription = 0;
    std::size_t m_rejections = 0; ///< The binding's count last seen (CT-08).
    Point m_center;
    double m_hubRadius = 48;
    double m_radius = 150;
    double m_zoom = 1;
    std::optional<Hsv> m_target;
    double m_hueTurned = 0; ///< Hue turned in total, unwrapped, for ticks.
    double m_notches = 0;
    double m_twistHue = 0; ///< Twisted hue not yet applied (under half a degree).
    Part m_pressed = Part::None;
};

} // namespace ticktock::controls
