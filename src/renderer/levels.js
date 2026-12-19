// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

.pragma library

/// Ember's picture of a volume (0 to 1), at Plasma's steps, as the clock and
/// the icon theme draw it (tick-tock-themes' docs/icons.md, "Levels").
function volumeGlyph(value, muted) {
    return muted || value <= 0 ? "tt-mute" : value <= 0.25 ? "tt-volume-low" : value <= 0.75 ? "tt-volume" : "tt-volume-high"
}
