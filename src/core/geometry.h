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

/// Whole steps in `amount`, forgiving float rounding: ten 0.1 notches are one.
int wholeTicks(double amount);

/// `ticks` steps of `step` from `from`, on the grid of `step` from `lo`, held
/// to [lo, hi]. A start off the grid first goes to the grid point next in the
/// direction of travel, and that counts as a step; so does the last part step
/// onto an end that is off the grid. A start outside [lo, hi] steps toward
/// the range and never away from it. `*moved` (if given) gets the steps
/// taken, signed; 0 means nothing moved (at an end).
double gridStep(double from, int ticks, double lo, double hi, double step, int *moved = nullptr);
/// The steps gridStep() could take from `from` in `direction` (+1 or -1)
/// before it reaches the end of [lo, hi].
int gridStepsToEnd(double from, int direction, double lo, double hi, double step);

} // namespace ticktock::controls
