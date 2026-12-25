// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The calendar (the Timepiece's Calendar slice; the maintainer, 2026-12-22:
// "a month view in the pie's place, as the dial does, with events from KDE's
// calendar where one is set up"). It opens in the pie's place (rule 2.7).
//
// A month is a grid of six weeks of seven days inside the disc, the week
// starting on the locale's first day; days of the months before and after
// fill the first and last weeks, dimmed. Over the grid the month's name,
// under it what the aimed day has.
// The previous and next month's buttons sit beside the grid, at 9 and 3
// o'clock. One day is aimed: today when it opens. Keys move the aim (Left and Right a
// day, Up and Down a week), and the shown month follows it. The wheel,
// Page Up and Page Down, a twist, a swipe across the grid and a drag round the
// rim (the reel) turn the months. Choosing the aimed day (Enter, or a tap on
// it) shows its events; Back or Enter again returns to the month.
//
// Sizes are PLACEHOLDERS, for a radius of 150 at zoom 1.

#pragma once

#include "geometry.h"

#include <compare>
#include <functional>
#include <optional>

namespace ticktock::controls
{

/// A day of the proleptic Gregorian calendar.
struct Date {
    int year = 1970;
    int month = 1; ///< 1 to 12
    int day = 1; ///< 1 to 31
    auto operator<=>(const Date &) const = default;
};

/// Days in `month` of `year`.
int daysInMonth(int year, int month);
/// The weekday of `date`, 1 (Monday) to 7 (Sunday), as ISO 8601 and QLocale count.
int weekday(Date date);
/// `date` moved by `days` (either way).
Date addDays(Date date, int days);
/// The same day `months` later (or earlier), held to the end of a shorter month.
Date addMonths(Date date, int months);

struct CalendarMetrics {
    /// PLACEHOLDER: the grid's corners lie on a circle of this share of the radius.
    double gridShare = 0.98;
    /// PLACEHOLDER: a week's row is this share of a day's width (the round
    /// disc has more room across than up and down).
    double rowShare = 0.8;
    /// GUESS: a twist or a drag round the rim turns a month per 30°, as a clock's hours.
    double degreesPerMonth = 30;
    /// GUESS: a press that moves this far across the grid (at zoom 1) is a swipe.
    double swipe = 36;
    /// The rim's band, where a press turns the reel: from this share of the
    /// radius out to the disc's edge (1.129 of it, the theme's discOuter).
    double rimShare = 0.86;
    double discShare = 1.129;
    double backAngle = 225; ///< As on the dial (decision log, open).
    double orbitGap = 6; ///< PLACEHOLDER: px at zoom 1 between the disc and Back's edge, as the music control's.
    double backRadius = 16; ///< PLACEHOLDER.
};

class CalendarModel
{
public:
    static constexpr int columns = 7;
    static constexpr int rows = 6;
    static constexpr int cells = columns * rows;

    enum class Part { None, Day, Previous, Next, Rim, Back };
    enum class Outcome { None, Back, Pick, Month };

    /// `firstWeekday`: 1 (Monday) to 7 (Sunday).
    explicit CalendarModel(Date today, int firstWeekday = 1, CalendarMetrics metrics = {});

    Date today() const
    {
        return m_today;
    }
    /// A new day (midnight passed): the aim stays where it is.
    void setToday(Date today);
    int firstWeekday() const
    {
        return m_firstWeekday;
    }
    void setFirstWeekday(int weekday);

    void setGeometry(Point center, double hubRadius, double radius, double zoom);
    Point center() const
    {
        return m_center;
    }
    double radius() const
    {
        return m_radius;
    }
    double zoom() const
    {
        return m_zoom;
    }

    int shownYear() const
    {
        return m_shownYear;
    }
    int shownMonth() const
    {
        return m_shownMonth;
    }
    Date aimed() const
    {
        return m_aimed;
    }
    /// The aimed day's events are shown in place of the month.
    bool dayOpen() const
    {
        return m_dayOpen;
    }

    /// The day in grid cell `i` (0 to cells - 1, row by row from the top left).
    Date cellDate(int i) const;
    bool inShownMonth(int i) const;
    /// The cell showing `date`, if it is in the grid.
    std::optional<int> cellOf(Date date) const;
    /// The weekday of grid column `c`, 1 (Monday) to 7 (Sunday).
    int columnWeekday(int c) const;

    // Layout, in the same coordinates as setGeometry().
    double cellWidth() const;
    double rowHeight() const;
    Point cellCenter(int i) const;
    /// The weekday names' row, over the first week.
    Point headerCenter(int column) const;
    /// The month's name, over the weekday names.
    Point titleCenter() const;
    /// What the aimed day has, under the last week.
    Point summaryCenter() const;
    Point previousCenter() const;
    Point nextCenter() const;
    double buttonRadius() const;
    Point backCenter() const;
    double backRadius() const;
    /// Where the rim's band (the reel) begins, and the disc's edge.
    double rimRadius() const;
    double discRadius() const;
    /// How far the reel has been turned since its press: degrees short of the
    /// next month, for its drawing (0 with no drag).
    double reelTurn() const
    {
        return m_reelDegrees;
    }
    Part partAt(Point p, int *cell = nullptr) const;

    // Inputs. Each returns the months (or, for the aim, days) moved.
    int turn(double notches); ///< The wheel: away from you, the month before.
    int twist(double degrees); ///< Clockwise, the months after.
    int step(int steps); ///< Up and Down: a week before or after.
    int step2(int steps); ///< Right and Left: the next or the previous day.
    int jump(int pages); ///< Page Up and Page Down: the month before or after.
    /// Shows the month `months` away; the aim goes to the same day there.
    int showMonth(int months);
    /// Aims `date`, showing its month.
    void aim(Date date);
    /// Back to today, its month shown.
    void goToday();
    /// Enter: the aimed day's events, or back to the month.
    void toggleDay();
    void closeDay();

    void press(Point p);
    void move(Point p);
    Outcome release(Point p);
    /// The press ended with no release (a touch that became another gesture).
    void cancel();
    Part pressedPart() const
    {
        return m_pressed;
    }
    /// A press is turning the reel or swiping: no day will be picked.
    bool dragging() const
    {
        return m_dragging;
    }

    /// One call per day the aim moves or per month shown (+1 later, -1 earlier).
    std::function<void(int direction)> ticked;
    std::function<void()> changed;
    /// The shown month changed (to fetch its events).
    std::function<void()> monthChanged;

private:
    void setAim(Date date, int direction);
    void notify();
    /// The circle the grid's corners lie on.
    double gridRadius() const;
    Point gridTopLeft() const;

    CalendarMetrics m_metrics;
    Date m_today;
    int m_firstWeekday = 1;
    int m_shownYear = 1970;
    int m_shownMonth = 1;
    Date m_aimed;
    bool m_dayOpen = false;
    Point m_center;
    double m_hubRadius = 48;
    double m_radius = 150;
    double m_zoom = 1;
    double m_notches = 0;
    double m_degrees = 0;
    // A press.
    Part m_pressed = Part::None;
    int m_pressedCell = -1;
    Point m_pressAt;
    double m_lastAngle = 0;
    double m_reelDegrees = 0;
    bool m_dragging = false;
    bool m_swiped = false;
};

} // namespace ticktock::controls
