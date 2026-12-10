// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Haptic feedback, a hook for now (maintainer, 2026-12-10, "Pull feel":
// haptic feedback is planned to follow the pull's resistance curve to the
// snap). No device is driven yet: the default does nothing, and a backend
// for a device overrides it later.

#pragma once

namespace ticktock::controls
{

class Haptics
{
public:
    virtual ~Haptics() = default;
    /// A pull's tension changed: 0 at the grab, rising along the resistance
    /// curve toward 1 at the snap.
    virtual void pullTension(double tension)
    {
        (void)tension;
    }
    /// The pull snapped into its notch.
    virtual void pullSnapped()
    {
    }
};

} // namespace ticktock::controls
