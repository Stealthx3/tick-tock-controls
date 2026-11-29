// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ticktock_controls.h"
#include "ticktock_controls_version.h"

namespace ticktock::controls
{
std::string_view version() noexcept
{
    return TICKTOCK_CONTROLS_VERSION_STRING;
}
}
