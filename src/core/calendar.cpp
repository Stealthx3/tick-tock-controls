// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "calendar.h"

#include <algorithm>
#include <cmath>

namespace ticktock::controls
{

namespace
{
// Days since 1970-01-01, and back (H. Hinnant's civil calendar algorithms,
// public domain).
long long daysFromCivil(Date d)
{
    const int y = d.year - (d.month <= 2 ? 1 : 0);
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = (153 * unsigned(d.month + (d.month > 2 ? -3 : 9)) + 2) / 5 + unsigned(d.day) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

Date civilFromDays(long long z)
{
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = unsigned(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const int day = int(doy - (153 * mp + 2) / 5 + 1);
    const int month = int(mp < 10 ? mp + 3 : mp - 9);
    return {int(yoe + era * 400) + (month <= 2 ? 1 : 0), month, day};
}

int sign(int v)
{
    return (v > 0) - (v < 0);
}
} // namespace

int daysInMonth(int year, int month)
{
    static constexpr int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : lengths[std::clamp(month, 1, 12) - 1];
}

int weekday(Date date)
{
    // 1970-01-01 was a Thursday (4).
    const long long z = daysFromCivil(date);
    return int(((z % 7) + 7 + 3) % 7) + 1;
}

Date addDays(Date date, int days)
{
    return civilFromDays(daysFromCivil(date) + days);
}

Date addMonths(Date date, int months)
{
    const int index = date.year * 12 + (date.month - 1) + months;
    const int year = index >= 0 ? index / 12 : (index - 11) / 12;
    const int month = index - year * 12 + 1;
    return {year, month, std::min(date.day, daysInMonth(year, month))};
}

CalendarModel::CalendarModel(Date today, int firstWeekday, CalendarMetrics metrics)
    : m_metrics(metrics)
    , m_today(today)
    , m_firstWeekday(std::clamp(firstWeekday, 1, 7))
    , m_shownYear(today.year)
    , m_shownMonth(today.month)
    , m_aimed(today)
{
}

void CalendarModel::setToday(Date today)
{
    if (today == m_today) {
        return;
    }
    m_today = today;
    notify();
}

void CalendarModel::setFirstWeekday(int weekday)
{
    weekday = std::clamp(weekday, 1, 7);
    if (weekday == m_firstWeekday) {
        return;
    }
    m_firstWeekday = weekday;
    notify();
}

void CalendarModel::setGeometry(Point center, double hubRadius, double radius, double zoom)
{
    m_center = center;
    m_hubRadius = hubRadius;
    m_radius = radius;
    m_zoom = zoom;
    notify();
}

Date CalendarModel::cellDate(int i) const
{
    const Date first{m_shownYear, m_shownMonth, 1};
    const int lead = (weekday(first) - m_firstWeekday + 7) % 7;
    return addDays(first, i - lead);
}

bool CalendarModel::inShownMonth(int i) const
{
    const Date d = cellDate(i);
    return d.year == m_shownYear && d.month == m_shownMonth;
}

std::optional<int> CalendarModel::cellOf(Date date) const
{
    const long long from = daysFromCivil(cellDate(0));
    const long long i = daysFromCivil(date) - from;
    if (i < 0 || i >= cells) {
        return std::nullopt;
    }
    return int(i);
}

int CalendarModel::columnWeekday(int c) const
{
    return (m_firstWeekday - 1 + c) % 7 + 1;
}

double CalendarModel::gridRadius() const
{
    return m_radius * m_metrics.gridShare;
}

double CalendarModel::cellWidth() const
{
    // The grid (the weekday names' row, 0.7 of a week's, and six weeks) with
    // its corners on the grid's circle.
    const double w = columns;
    const double h = (rows + 0.7) * m_metrics.rowShare;
    return 2 * gridRadius() / std::hypot(w, h);
}

double CalendarModel::rowHeight() const
{
    return cellWidth() * m_metrics.rowShare;
}

Point CalendarModel::gridTopLeft() const
{
    const double w = columns * cellWidth();
    const double h = (rows + 0.7) * rowHeight();
    return {m_center.x - w / 2, m_center.y - h / 2};
}

Point CalendarModel::cellCenter(int i) const
{
    const Point o = gridTopLeft();
    const int r = i / columns, c = i % columns;
    return {o.x + (c + 0.5) * cellWidth(), o.y + 0.7 * rowHeight() + (r + 0.5) * rowHeight()};
}

Point CalendarModel::headerCenter(int column) const
{
    const Point o = gridTopLeft();
    return {o.x + (column + 0.5) * cellWidth(), o.y + 0.35 * rowHeight()};
}

Point CalendarModel::titleCenter() const
{
    // Half way between the grid's top and the rim.
    const double top = gridTopLeft().y;
    return {m_center.x, (top + (m_center.y - m_radius)) / 2 + 0.12 * (top - (m_center.y - m_radius))};
}

Point CalendarModel::summaryCenter() const
{
    const double bottom = 2 * m_center.y - gridTopLeft().y;
    return {m_center.x, (bottom + (m_center.y + m_radius)) / 2 - 0.12 * ((m_center.y + m_radius) - bottom)};
}

double CalendarModel::buttonRadius() const
{
    // In the room the grid leaves at the disc's sides.
    return std::min(0.4 * cellWidth(), (m_radius - columns * cellWidth() / 2) / 2.5);
}

Point CalendarModel::previousCenter() const
{
    // At 9 o'clock, beside the grid: the title has the row over it to itself.
    return {m_center.x - (m_radius - 1.4 * buttonRadius()), m_center.y};
}

Point CalendarModel::nextCenter() const
{
    const Point p = previousCenter();
    return {2 * m_center.x - p.x, p.y};
}

Point CalendarModel::backCenter() const
{
    // Just outside the disc, as the music control's (its ring is as wide).
    return pointAt(m_center, m_metrics.backAngle, discRadius() + m_metrics.orbitGap * m_zoom + backRadius());
}

double CalendarModel::backRadius() const
{
    return m_metrics.backRadius * m_zoom;
}

double CalendarModel::rimRadius() const
{
    return m_radius * m_metrics.rimShare;
}

double CalendarModel::discRadius() const
{
    return m_radius * m_metrics.discShare;
}

CalendarModel::Part CalendarModel::partAt(Point p, int *cell) const
{
    if (distance(p, backCenter()) <= backRadius()) {
        return Part::Back;
    }
    const double d = distance(p, m_center);
    if (d > discRadius()) {
        return Part::None;
    }
    if (!m_dayOpen) { // the day's events cover the buttons and the grid
        if (distance(p, previousCenter()) <= buttonRadius() * 1.3) {
            return Part::Previous;
        }
        if (distance(p, nextCenter()) <= buttonRadius() * 1.3) {
            return Part::Next;
        }
        const Point o = gridTopLeft();
        const double gx = (p.x - o.x) / cellWidth();
        const double gy = (p.y - o.y - 0.7 * rowHeight()) / rowHeight();
        if (gx >= 0 && gx < columns && gy >= 0 && gy < rows) {
            if (cell) {
                *cell = int(gy) * columns + int(gx);
            }
            return Part::Day;
        }
    }
    return d >= rimRadius() ? Part::Rim : Part::None;
}

void CalendarModel::setAim(Date date, int direction)
{
    if (date == m_aimed) {
        return;
    }
    m_aimed = date;
    const bool newMonth = date.year != m_shownYear || date.month != m_shownMonth;
    m_shownYear = date.year;
    m_shownMonth = date.month;
    if (ticked && direction != 0) {
        ticked(direction);
    }
    if (newMonth && monthChanged) {
        monthChanged();
    }
    notify();
}

int CalendarModel::showMonth(int months)
{
    if (months == 0) {
        return 0;
    }
    // The aim keeps its day, held to a shorter month; one tick per month.
    const Date to = addMonths(Date{m_shownYear, m_shownMonth, m_aimed.day}, months);
    m_aimed = to;
    m_shownYear = to.year;
    m_shownMonth = to.month;
    m_dayOpen = false;
    for (int i = 0; ticked && i < std::abs(months); ++i) {
        ticked(sign(months));
    }
    if (monthChanged) {
        monthChanged();
    }
    notify();
    return months;
}

void CalendarModel::aim(Date date)
{
    const int direction = date < m_aimed ? -1 : 1;
    setAim(date, direction);
}

void CalendarModel::goToday()
{
    m_dayOpen = false;
    aim(m_today);
    notify();
}

void CalendarModel::toggleDay()
{
    m_dayOpen = !m_dayOpen;
    notify();
}

void CalendarModel::closeDay()
{
    if (m_dayOpen) {
        m_dayOpen = false;
        notify();
    }
}

int CalendarModel::turn(double notches)
{
    m_notches += notches;
    const int whole = wholeTicks(m_notches);
    m_notches -= whole;
    return -showMonth(-whole);
}

int CalendarModel::twist(double degrees)
{
    m_degrees += degrees;
    const int whole = wholeTicks(m_degrees / m_metrics.degreesPerMonth);
    m_degrees -= whole * m_metrics.degreesPerMonth;
    return showMonth(whole);
}

int CalendarModel::step(int steps)
{
    if (steps == 0) {
        return 0;
    }
    setAim(addDays(m_aimed, -7 * steps), -sign(steps));
    return steps;
}

int CalendarModel::step2(int steps)
{
    if (steps == 0) {
        return 0;
    }
    setAim(addDays(m_aimed, steps), sign(steps));
    return steps;
}

int CalendarModel::jump(int pages)
{
    return -showMonth(-pages);
}

void CalendarModel::press(Point p)
{
    m_pressed = partAt(p, &m_pressedCell);
    m_pressAt = p;
    m_lastAngle = angleOf(m_center, p);
    m_reelDegrees = 0;
    m_dragging = false;
    m_swiped = false;
    notify();
}

void CalendarModel::move(Point p)
{
    if (m_pressed == Part::Rim) {
        // The reel: round the rim, a month per 30°.
        const double a = angleOf(m_center, p);
        m_reelDegrees += wrapDelta(a - m_lastAngle);
        m_lastAngle = a;
        m_dragging = true;
        const int whole = wholeTicks(m_reelDegrees / m_metrics.degreesPerMonth);
        m_reelDegrees -= whole * m_metrics.degreesPerMonth;
        if (whole != 0) {
            showMonth(whole);
        } else {
            notify();
        }
        return;
    }
    if (m_pressed == Part::Day || m_pressed == Part::None) {
        // A swipe across the grid: to the left or up, the next month; once a press.
        const double dx = p.x - m_pressAt.x, dy = p.y - m_pressAt.y;
        const double far = m_metrics.swipe * m_zoom;
        if (!m_swiped && std::hypot(dx, dy) >= far) {
            m_swiped = true;
            m_dragging = true;
            const bool across = std::abs(dx) >= std::abs(dy);
            showMonth((across ? dx : dy) < 0 ? 1 : -1);
        }
    }
}

CalendarModel::Outcome CalendarModel::release(Point p)
{
    const Part pressed = m_pressed;
    const int pressedCell = m_pressedCell;
    const bool dragged = m_dragging;
    m_pressed = Part::None;
    m_pressedCell = -1;
    m_dragging = false;
    m_reelDegrees = 0;
    if (dragged) {
        notify();
        return Outcome::Month;
    }
    int cell = -1;
    const Part at = partAt(p, &cell);
    Outcome outcome = Outcome::None;
    if (at == pressed) {
        switch (pressed) {
        case Part::Back:
            outcome = Outcome::Back;
            break;
        case Part::Previous:
            showMonth(-1);
            outcome = Outcome::Month;
            break;
        case Part::Next:
            showMonth(1);
            outcome = Outcome::Month;
            break;
        case Part::Day:
            if (cell == pressedCell) {
                // A tap aims a day; on the aimed day, it shows its events.
                const Date d = cellDate(cell);
                if (d == m_aimed) {
                    toggleDay();
                    outcome = Outcome::Pick;
                } else {
                    aim(d);
                }
            }
            break;
        case Part::None:
        case Part::Rim:
            if (m_dayOpen) {
                closeDay(); // a tap on the day's events returns to the month
            }
            break;
        }
    } else if (m_dayOpen && pressed != Part::Back) {
        closeDay();
    }
    notify();
    return outcome;
}

void CalendarModel::cancel()
{
    m_pressed = Part::None;
    m_pressedCell = -1;
    m_dragging = false;
    m_reelDegrees = 0;
    notify();
}

void CalendarModel::notify()
{
    if (changed) {
        changed();
    }
}

} // namespace ticktock::controls
