// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "geometry.h"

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

} // namespace ticktock::controls
