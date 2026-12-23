# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# The binding model and the controls' state, on the C++ standard library only.
add_library(tick_tock_controls_core STATIC
    version.cpp
    binding.cpp binding.h
    geometry.cpp geometry.h
    dial.cpp dial.h
    reel.cpp reel.h
    momentum.cpp momentum.h
    pull.cpp pull.h haptics.h
    colorwheel.cpp colorwheel.h
    hubpad.cpp hubpad.h
    music.cpp music.h
    calendar.cpp calendar.h
)
add_library(TickTock::ControlsCore ALIAS tick_tock_controls_core)
set_target_properties(tick_tock_controls_core PROPERTIES
    EXPORT_NAME ControlsCore
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(tick_tock_controls_core PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>"
    "$<INSTALL_INTERFACE:${KDE_INSTALL_INCLUDEDIR}/TickTock/Controls>"
)
target_compile_features(tick_tock_controls_core PUBLIC cxx_std_20)

install(TARGETS tick_tock_controls_core EXPORT TickTockControlsTargets ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES
    ticktock_controls.h
    binding.h
    geometry.h
    dial.h
    reel.h
    momentum.h
    pull.h
    haptics.h
    colorwheel.h
    hubpad.h
    music.h
    calendar.h
    "${CMAKE_CURRENT_BINARY_DIR}/ticktock_controls_version.h"
    DESTINATION "${KDE_INSTALL_INCLUDEDIR}/TickTock/Controls"
)
