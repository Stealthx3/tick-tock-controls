// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <ticktock_controls.h>

#include <cstdio>

int main()
{
    const auto v = ticktock::controls::version();
    std::printf("found tick-tock-controls %.*s\n", int(v.size()), v.data());
    return v.empty() ? 1 : 0;
}
