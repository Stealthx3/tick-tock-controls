# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Milestone M0 placeholder test: the core reports the project version.
add_executable(controls_core_version_test core_version_test.cpp)
target_link_libraries(controls_core_version_test PRIVATE TickTock::ControlsCore)
target_compile_definitions(controls_core_version_test PRIVATE EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tick-tock-controls.core.version COMMAND controls_core_version_test)

# The binding model and each control's state (milestone M3's exit check).
find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test)
include(ECMAddTests)
foreach(_test dial reel)
    ecm_add_test(${_test}_test.cpp
        TEST_NAME tick-tock-controls.core.${_test}
        LINK_LIBRARIES TickTock::ControlsCore Qt6::Test)
endforeach()

# ControlHost with the real pie engine. Needs the engine's QML module in the
# same build (the tick-tock-shell integration build) or at
# TICKTOCK_PIEENGINE_QML_DIR.
set(TICKTOCK_PIEENGINE_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.pieengine QML module, for the renderer tests")
if(TICKTOCK_BUILD_RENDERER AND (TARGET TickTockPieEngineQml OR TICKTOCK_PIEENGINE_QML_DIR))
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Quick)
    ecm_add_test(controlhost_test.cpp
        TEST_NAME tick-tock-controls.renderer.controlhost
        LINK_LIBRARIES Qt6::Quick Qt6::Test)
    target_compile_definitions(tick-tock-controls.renderer.controlhost PRIVATE
        QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin"
        EXTRA_QML_DIRS="${TICKTOCK_PIEENGINE_QML_DIR}"
        HARNESS="${CMAKE_CURRENT_SOURCE_DIR}/qml/Harness.qml")
    set_tests_properties(tick-tock-controls.renderer.controlhost PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_dependencies(tick-tock-controls.renderer.controlhost TickTockControlsQml)
    if(TARGET TickTockPieEngineQml)
        add_dependencies(tick-tock-controls.renderer.controlhost TickTockPieEngineQml)
    endif()
else()
    message(STATUS "tick-tock-controls: the ControlHost test needs the org.ticktock.pieengine QML module; skipped")
endif()
