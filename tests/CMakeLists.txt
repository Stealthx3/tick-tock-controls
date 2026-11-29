# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Milestone M0 placeholder test: the core reports the project version.
add_executable(controls_core_version_test core_version_test.cpp)
target_link_libraries(controls_core_version_test PRIVATE TickTock::ControlsCore)
target_compile_definitions(controls_core_version_test PRIVATE EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tick-tock-controls.core.version COMMAND controls_core_version_test)
