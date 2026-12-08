// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The binding model (case study p. 40, "The control model"): a control's type
// owns its look, its input mapping and its ticks; a binding is what it turns.
// A binding is a value source with read, write and change notification, plus a
// description of the value (range, step, units, an optional on/off switch).
// Because the input mapping lives in the control, a binding written once works
// with every input (README, "Done when").

#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ticktock::controls
{

/// A color as hue (degrees, 0 to 360, 0 red), saturation and value (0 to 1).
struct Hsv {
    double h = 0;
    double s = 0;
    double v = 1;
    bool operator==(const Hsv &) const = default;
};
/// "#RRGGBB".
std::string colorCode(const Hsv &color);
/// Channels 0 to 1.
void toRgb(const Hsv &color, double &r, double &g, double &b);

/// What kind of value a binding holds: a number (dials, flips), a color (the
/// color wheel, rule 2.13) or a pair of numbers (the hub pad, rule 2.16).
enum class BindingKind {
    Value,
    Color,
    Pair,
};

/// A named pair of values a hub pad offers as a slice ("Reading").
struct BindingPreset {
    std::string label;
    double value = 0;
    double value2 = 0;
    bool operator==(const BindingPreset &) const = default;
};

/// What a bound value is. The built-in bindings (README) fill it in; an app's
/// binding will come through the app-facing API in a later cycle.
struct BindingDescription {
    std::string id; ///< "output-volume", "screen-brightness", ...
    double minimum = 0;
    double maximum = 1;
    double step = 0.01; ///< One tick (rule 2.9: "2% or 10 seconds").
    double page = 0.1; ///< One jump (Page Up and Page Down, plate p. 38).
    /// How the hub writes the value: "%" shows the share of the range as a
    /// percentage; anything else follows the number ("10 s").
    std::string unit = "%";
    /// For "%": the value written as 100%, when that is not the maximum (0:
    /// the maximum). Output volume set above 100% elsewhere raises its
    /// maximum to that volume and keeps 1 here (audit CT-05).
    double fullScale = 0;
    /// For "%": count from 0, not from the minimum, so a floor above zero
    /// reads as itself (screen brightness's 5%, maintainer decision on
    /// CT-16; interface version 6).
    bool percentFromZero = false;
    /// The value has an on/off switch beside it, such as mute for volume. The
    /// dial shows it on the rim at the bottom (plate p. 39), and a flip slice
    /// can be bound to it.
    bool hasToggle = false;
    std::string toggleLabel; ///< "Mute"
    /// A color binding: color() and requestColor() hold its value; the
    /// numeric fields above do not apply.
    BindingKind kind = BindingKind::Value;

    // A pair binding's second value (the hub pad's horizontal axis; the first
    // is its vertical one), described as the first is.
    double minimum2 = 0;
    double maximum2 = 1;
    double step2 = 0.01;
    double page2 = 0.1;
    std::string unit2 = "%";
    /// What the pad's edges say ("brighter" at the top, "cool" and "warm" on
    /// the sides, plate p. 46); empty for none.
    std::string padTop, padBottom, padLeft, padRight;
    /// Presets, shown as slices round the pad in this order from 12 o'clock.
    std::vector<BindingPreset> presets;

    /// Explicit detent stops for a number (interface version 4), such as zoom
    /// levels of 33, 50, 67 and 100%: the value snaps to these, and the
    /// detent dial spaces them evenly round its arc. Empty: the step grid
    /// from the minimum (the default). Minimum and maximum still set the
    /// range a "%" unit is a share of (zoom: 0 to 1, stops 0.33 to 1).
    std::vector<double> detents;
    /// The detents sorted, without repeats.
    std::vector<double> stops() const;
    /// The index of the stop nearest `value` (stops() must not be empty).
    std::size_t nearestStop(double value) const;

    /// The second axis as a description of its own (for clamping and text).
    BindingDescription secondAxis() const;

    bool operator==(const BindingDescription &) const = default;
};

/// A value a control can turn. Sources may be asynchronous: requestValue()
/// asks, and the value changes when the source confirms (notifyChanged()).
class Binding
{
public:
    using Listener = std::function<void()>;

    Binding() = default;
    Binding(const Binding &) = delete;
    Binding &operator=(const Binding &) = delete;
    virtual ~Binding() = default;

    virtual BindingDescription description() const = 0;
    /// False while the source is missing (no audio output, no PowerDevil).
    virtual bool available() const = 0;
    virtual double value() const = 0;
    virtual void requestValue(double value) = 0;
    /// What the value belongs to, shown in the hub: "Speakers", "Built-in display".
    virtual std::string label() const
    {
        return {};
    }
    /// The switch beside the value (BindingDescription::hasToggle).
    virtual bool toggled() const
    {
        return false;
    }
    virtual void requestToggled(bool on)
    {
        (void)on;
    }
    /// A color binding's value (BindingKind::Color).
    virtual Hsv color() const
    {
        return {};
    }
    virtual void requestColor(const Hsv &color)
    {
        (void)color;
    }
    /// A pair binding's second value (BindingKind::Pair).
    virtual double value2() const
    {
        return 0;
    }
    /// Both values of a pair at once (a preset, a puck dragged diagonally).
    virtual void requestPair(double value, double value2)
    {
        (void)value2;
        requestValue(value);
    }

    /// Called after any change: value, label, availability, switch, description.
    std::size_t subscribe(Listener listener);
    /// How many requests the source has refused or failed to apply
    /// (interface version 5). When it grows, a control drops the request it
    /// was showing and shows value() again (audit CT-08).
    std::size_t rejections() const
    {
        return m_rejections;
    }
    void unsubscribe(std::size_t id);

    /// `value` kept in range and on the step grid from the minimum, or on the
    /// nearest detent stop when the description lists them.
    double clamped(double value) const;
    /// The same for a pair's second value.
    double clamped2(double value) const;

protected:
    void notifyChanged();
    /// A request was refused or failed: counts it and tells the listeners.
    void notifyRejected();

private:
    std::map<std::size_t, Listener> m_listeners;
    std::size_t m_next = 1;
    std::size_t m_rejections = 0;
};

/// A binding that keeps its value itself: for tests, demos and values the shell
/// owns. With `deferred`, requests wait until deliver(), like a real source
/// that confirms later.
class MemoryBinding : public Binding
{
public:
    explicit MemoryBinding(BindingDescription description = {}, double value = 0);

    BindingDescription description() const override;
    bool available() const override;
    double value() const override;
    void requestValue(double value) override;
    std::string label() const override;
    bool toggled() const override;
    void requestToggled(bool on) override;
    Hsv color() const override;
    void requestColor(const Hsv &color) override;
    double value2() const override;
    void requestPair(double value, double value2) override;

    void setDescription(BindingDescription description);
    void setAvailable(bool available);
    void setLabel(std::string label);
    /// A change from elsewhere (another app, a volume key).
    void setValue(double value);
    void setToggled(bool on);
    void setColor(const Hsv &color);
    void setValue2(double value);

    void setDeferred(bool deferred);
    /// Applies the requests that waited (deferred mode); returns how many.
    std::size_t deliver();
    /// Refuses the requests that waited (deferred mode), as a source that
    /// fails would: the value stays.
    void reject();
    std::size_t requests() const
    {
        return m_requests;
    }

private:
    BindingDescription m_description;
    double m_value = 0;
    bool m_available = true;
    std::string m_label;
    bool m_toggled = false;
    bool m_deferred = false;
    bool m_hasPending = false;
    double m_pending = 0;
    Hsv m_color;
    double m_value2 = 0;
    bool m_hasPendingPair = false;
    double m_pendingPair[2] = {0, 0};
    bool m_hasPendingColor = false;
    Hsv m_pendingColor;
    std::size_t m_requests = 0;
};

/// The value as the hub writes it: "62%", "10 s". English and
/// locale-independent: a PLACEHOLDER until the shell has translations.
std::string formatValue(const BindingDescription &description, double value);

} // namespace ticktock::controls
