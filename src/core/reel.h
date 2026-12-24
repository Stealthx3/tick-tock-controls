// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The A to Z reel (rules 2.15, 2.21, 2.24): a long list spins along the rim,
// with letters on the inner ring to jump ahead. Selecting the hub picks the
// item at the marker; the orbiting Back button closes the reel and restores
// the previous pie. Every level of more than eight items is a reel, so every
// item stays one spin away.
//
// Directions follow the dial: a clockwise turn, step or twist spins the names
// clockwise, toward the earlier letters, so the wheel scrolled up and Up move
// toward A and Down toward Z (matrix data: Up raises a control).
//
// A reel can also keep its items in the order given (ReelOrder::Kept), for a
// list whose order is its meaning, such as the clipboard history (newest
// first): no sort and no letters, and a jump moves by a page of names.

#pragma once

#include "geometry.h"
#include "momentum.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::controls
{

struct ReelItem {
    std::string label;
    bool enabled = true; ///< Dimmed items sit in their place and cannot be picked.
    std::size_t index = 0; ///< Its place in the menu level, which the pick reports.
};

/// A letter of the inner ring.
struct ReelLetter {
    std::string letter; ///< "#" for names that do not start with A to Z, then "A" to "Z".
    bool present = false; ///< Some item starts with it; the others are dimmed.
    std::size_t first = 0; ///< Its first item (sorted order), when present.
    double angle = 0;
};

/// GUESS and PLACEHOLDER values (docs/status.md, Open points). Durations are
/// for the default look, which plays the motion studies at half speed: the
/// authored times doubled.
struct ReelMetrics {
    double degreesPerItem = 18; ///< PLACEHOLDER: spacing of the names along the rim.
    double markerAngle = 90; ///< GUESS (plate p. 38): the marker's amber band at 3 o'clock.
    double namesSpan = 160; ///< PLACEHOLDER: names show within half of this either side of the marker.
    double lettersFrom = 165; ///< GUESS (plate p. 38): A at about half past five ...
    double lettersSpan = 240; ///< ... clockwise round to Z at about 1 o'clock.
    // Two rings (maintainer, 2026-12-04): the letters' band just outside the
    // hub, the names' ring from it to the rim. Shares of the radius.
    double letterGap = 0.03; ///< PLACEHOLDER: between the hub and the letters' band.
    double letterBand = 0.15; ///< PLACEHOLDER: the band's depth.
    double backAngle = 225; ///< As the dial's Back: half past seven (decision log, open).
    double backOrbit = 26; ///< PLACEHOLDER.
    double backRadius = 16; ///< PLACEHOLDER.
    // More (maintainer, 2026-12-13): a second corner orbit that opens the
    // context pie of the item at the marker; shown only when the host has one.
    double moreAngle = 135; ///< PLACEHOLDER: mirrors Back, half past four, until the artbook places it.
    double moreOrbit = 26; ///< PLACEHOLDER: as Back.
    double moreRadius = 16; ///< PLACEHOLDER: as Back.
    /// PLACEHOLDER (maintainer, 2026-12-13: "the orbits need some space
    /// between them and the tick-ring"): with the theme's ring reach known
    /// (setRingOuter), the orbits' edges sit this far outside it (px at zoom 1).
    double orbitGap = 6;
    double letterSpin = 640; ///< GUESS (motion studies "Reel"): a letter spins straight to it in 320 ms, doubled.
    double settle = 240; ///< PLACEHOLDER: a step or a slow release settles on the nearest name.
    double twistRest = 100; ///< PLACEHOLDER: a twist settles on the nearest name once the fingers have rested this many ms.
    // The letters' band (maintainer, 2026-12-10: the approved mock-up).
    /// A press on the band that moves slides at once (maintainer, 2026-12-18:
    /// no hold first). Up to this far (px at zoom 1), still at the same
    /// letter, it is a tap with an unsteady hand. PLACEHOLDER.
    double slideSlop = 4;
    /// Nearer the centre than this share of the hub's radius, a slide keeps
    /// its letter: there a pixel's move turns through several. PLACEHOLDER.
    double slideDeadZone = 0.35;
    double bandSpin = 260; ///< A tap on the band, or a slide's landing, spins to the letter (cubic ease-out).
    double scrubStep = 90; ///< While sliding, each letter change moves the reel this fast.
    MomentumMetrics momentum; ///< A flick's momentum (momentum.h), in items: shared with the dial.
    /// A reel in kept order has no letters: a jump (Page Up and Down) moves
    /// this many names. PLACEHOLDER.
    std::size_t keptJump = 5;
};

/// How a reel orders its items.
enum class ReelOrder {
    AToZ, ///< Sorted A to Z, with letters on the inner ring (rule 2.15).
    Kept, ///< In the order given, with no letters (the clipboard history).
};

class ReelModel
{
public:
    enum class Outcome {
        None,
        Pick, ///< The hub: pick the item at the marker (rule 2.15).
        Back, ///< The orbiting Back button.
        More, ///< The orbiting More button: the marker item's context pie.
        Letter, ///< A letter: the reel spins to it.
    };

    /// Sorts the items A to Z (PLACEHOLDER: by their labels, ignoring case
    /// for A to Z; locale-aware collation is an open point). With
    /// ReelOrder::Kept it keeps them as given and has no letters.
    explicit ReelModel(std::vector<ReelItem> items, ReelMetrics metrics = {}, ReelOrder order = ReelOrder::AToZ);

    ReelOrder order() const
    {
        return m_order;
    }

    std::size_t size() const
    {
        return m_items.size();
    }
    const ReelItem &item(std::size_t sorted) const
    {
        return m_items[sorted];
    }
    const std::vector<ReelLetter> &letters() const
    {
        return m_letters;
    }
    const ReelMetrics &metrics() const
    {
        return m_metrics;
    }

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

    /// Where the reel is, in items: item i is at the marker when it is i.
    double position() const
    {
        return m_position;
    }
    std::size_t marker() const;
    /// The menu index of the item at the marker, if it can be picked.
    std::optional<std::size_t> pick() const;
    /// Start at this menu index (Back from a submenu returns to its item).
    void showMenuIndex(std::size_t index);

    double itemAngle(std::size_t sorted) const;
    bool itemVisible(std::size_t sorted) const;
    Point letterCenter(std::size_t letter) const;
    /// The letters' band, and the names' ring from letterBandOuter() to the radius.
    double letterBandInner() const;
    double letterBandOuter() const;
    /// The showing name under a point of the names' ring.
    std::optional<std::size_t> nameAt(Point p) const;
    std::optional<std::size_t> letterAt(Point p) const;
    Point backCenter() const;
    double backRadius() const;
    double zoom() const
    {
        return m_zoom;
    }
    /// How far the theme's tick ring reaches from the centre (tick-tock-
    /// themes' controlRingOuter), or a negative value when the theme does not
    /// say: the orbits then sit at backOrbit / moreOrbit past the radius.
    void setRingOuter(double ringOuter);
    /// The orbit a pointer aims (hovers) or holds pressed, for their highlight.
    enum class Orbit { None, Back, More };
    Orbit aimedOrbit() const;
    Orbit pressedOrbit() const;
    /// The More orbit, off until the host can open an item's context pie.
    void setMore(bool shown);
    bool hasMore() const { return m_more; }
    Point moreCenter() const;
    double moreRadius() const;

    // Inputs (times in milliseconds, from any clock).
    void step(int ticks); ///< +1 clockwise: one name toward A.
    void turn(double notches); ///< The wheel: one name per notch (as the dial's ticks).
    void twist(double degrees);
    void jump(int direction); ///< +1 to the previous letter, -1 to the next one (kept order: a page of names).
    void spinToLetter(std::size_t letter);
    /// A typed letter (LW-53): spins to the first name filed under the letter
    /// `text` starts with ("#" for anything but A to Z, as the names are
    /// filed). Returns false, and does nothing, when no name has it.
    bool typeLetter(const std::string &text);
    void press(Point p, double time);
    void move(Point p, double time);
    Outcome release(Point p, double time);
    /// The press ended with no release (a touch that became another gesture):
    /// nothing is chosen, a drag settles on the nearest name with no flick, and
    /// a slide round the letters lands on its letter.
    void cancel();

    // The letters' band (maintainer, 2026-12-10, the approved mock-up).
    /// A pointer over the band with no press (a mouse or pen hovering): aims
    /// the letter under it, if it has names; elsewhere, none.
    void hover(Point p);
    /// The letter aimed (hovered, pressed or scrubbed), if any. Only letters
    /// with names are aimed.
    std::optional<std::size_t> aimedLetter() const;
    /// Sliding round the band (maintainer, 2026-12-18: from the press, with no
    /// hold): the reel follows the pointer's direction from the centre, letter
    /// by letter, wherever the pointer goes, skipping letters with no names;
    /// release lands on the letter.
    bool scrubbing() const
    {
        return m_scrubbing;
    }
    /// A press on the band is down, slid or not: until its release it does
    /// nothing but slide, and ControlHost keeps every other input from the reel.
    bool bandHeld() const
    {
        return m_grip == Grip::Letter;
    }

    /// The animation speed setting (1 the default look, 0 off): it scales a
    /// letter's spin and the settling, not a flick's momentum, which follows
    /// the finger.
    void setMotionScale(double scale);
    double motionScale() const
    {
        return m_motionScale;
    }

    /// Runs the spin forward by `ms`. Returns whether it is still moving.
    bool advance(double ms);
    bool moving() const
    {
        return m_motion != Motion::Still && m_motion != Motion::Drag;
    }
    /// Spinning past names: a flick, a twist, or a glide to another name
    /// than the one at the marker (a step's settle onto it is not).
    bool spinning() const;
    /// The hub during a spin (maintainer decision on CT-20, 2026-12-08):
    /// the reel stops on the marked name and nothing is picked; a second
    /// tap picks it. Returns whether it was spinning.
    bool stopSpin();

    /// One call per name crossing the marker: the tick (rule 2.9's ticks, on the reel).
    std::function<void(int direction)> ticked;
    /// The reel landed on a letter: tapped (the view pulses it and sweeps to
    /// the marker) or let go after a slide. For screen readers too.
    std::function<void(std::size_t letter, bool tapped)> letterLanded;
    std::function<void()> changed;

private:
    enum class Motion { Still, Drag, Flick, Glide, Twist };
    enum class Grip { None, Hub, Rim, Letter, Back, More };
    void setPosition(double p);
    void glideTo(double target, double ms);
    double clampPos(double p) const;
    void notify();

    std::vector<ReelItem> m_items;
    std::vector<ReelLetter> m_letters; ///< Empty in kept order.
    ReelMetrics m_metrics;
    ReelOrder m_order = ReelOrder::AToZ;
    Point m_center;
    double m_hubRadius = 48;
    double m_radius = 150;
    double m_zoom = 1;

    double m_position = 0;
    long m_shown = 0; ///< The name last at the marker, for ticks.
    Motion m_motion = Motion::Still;
    double m_glideFrom = 0, m_glideTo = 0, m_glideTime = 0, m_glideLength = 0;
    Momentum m_momentum;
    double m_motionScale = 1;
    double m_notches = 0, m_degrees = 0;
    double m_twistIdle = 0; ///< ms since the last twist, while twisting.

    Grip m_grip = Grip::None;
    bool m_more = false;
    double m_ringOuter = -1;
    Orbit m_hoverOrbit = Orbit::None;
    bool m_pressInside = false; ///< A press on an orbit is still over it.
    Orbit orbitAt(Point p) const;
    bool m_pressStopped = false; ///< The hub press stopped a spin: its release picks nothing.
    std::optional<std::size_t> m_hoverLetter;
    bool m_scrubbing = false;
    std::size_t m_scrubLetter = 0;
    /// The letter with names nearest to direction `angle` (degrees).
    std::optional<std::size_t> nearestPresentLetter(double angle) const;
    void scrubTo(std::size_t letter);
    /// A press on the band moved to `p`: slides, once it is more than a tap.
    void slide(Point p);
    /// Let go of a slide: the reel lands on its letter.
    void landScrub();
    std::optional<std::size_t> m_pressName;
    Point m_pressPoint;
    std::optional<std::size_t> m_pressLetter;
    double m_lastAngle = 0;
};

} // namespace ticktock::controls
