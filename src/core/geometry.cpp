// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "geometry.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ticktock::controls
{

double angleOf(Point from, Point to)
{
    double a = std::atan2(to.x - from.x, from.y - to.y) * 180 / std::numbers::pi;
    if (a < 0) {
        a += 360;
    }
    return a >= 360 ? a - 360 : a;
}

double distance(Point a, Point b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

Point pointAt(Point origin, double angle, double dist)
{
    const double r = angle * std::numbers::pi / 180;
    return {origin.x + dist * std::sin(r), origin.y - dist * std::cos(r)};
}

double wrapDelta(double d)
{
    d = std::fmod(d, 360);
    if (d > 180) {
        d -= 360;
    } else if (d <= -180) {
        d += 360;
    }
    return d;
}

int wholeTicks(double amount)
{
    return int(std::trunc(amount + (amount > 0 ? 1e-6 : -1e-6)));
}

namespace
{
constexpr double gridEps = 1e-6; // in steps
}

double gridStep(double from, int ticks, double lo, double hi, double step, int *moved)
{
    if (moved) {
        *moved = 0;
    }
    if (ticks == 0 || step <= 0 || hi < lo) {
        return from;
    }
    const double k = (from - lo) / step; // where it starts, in steps from lo
    const double top = (hi - lo) / step;
    double to = (ticks > 0 ? std::floor(k + gridEps) : std::ceil(k - gridEps)) + ticks;
    // Held to the range, or to the start when it is outside it.
    to = std::clamp(to, std::min(0.0, k), std::max(top, k));
    const int taken = ticks > 0 ? int(std::ceil(to - k - gridEps)) : -int(std::ceil(k - to - gridEps));
    if (taken == 0 || (taken > 0) != (ticks > 0)) {
        return from;
    }
    if (moved) {
        *moved = taken;
    }
    // Exactly on an end, whatever the float sum gives.
    if (std::abs(to - top) < gridEps) {
        return hi;
    }
    if (std::abs(to) < gridEps) {
        return lo;
    }
    return lo + to * step;
}

int gridStepsToEnd(double from, int direction, double lo, double hi, double step)
{
    if (step <= 0 || hi < lo || direction == 0) {
        return 0;
    }
    const double k = (from - lo) / step;
    const double top = (hi - lo) / step;
    return std::max(0, direction > 0 ? int(std::ceil(top - k - gridEps)) : int(std::ceil(k - gridEps)));
}

} // namespace ticktock::controls
