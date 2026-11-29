// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Points and angles, as the pie engine uses them (tick-tock-pie-engine's
// geometry.h): logical pixels, y grows downward, angles in degrees clockwise
// from 12 o'clock. Kept here so the core needs no link to the engine.

#pragma once

namespace ticktock::controls
{

struct Point {
    double x = 0;
    double y = 0;
};

/// Direction from `from` to `to`, clockwise from 12 o'clock, in [0, 360).
double angleOf(Point from, Point to);
double distance(Point a, Point b);
/// Point at `dist` from `origin` in direction `angle`.
Point pointAt(Point origin, double angle, double dist);
/// `degrees` brought into (-180, 180].
double wrapDelta(double degrees);

} // namespace ticktock::controls
