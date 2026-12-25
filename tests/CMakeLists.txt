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
foreach(_test dial reel pull colorwheel hubpad music calendar degenerate)
    ecm_add_test(${_test}_test.cpp
        TEST_NAME tick-tock-controls.core.${_test}
        LINK_LIBRARIES TickTock::ControlsCore Qt6::Test)
endforeach()

# ControlHost with the real pie engine. Needs the engine's QML module in the
# same build (the tick-tock-shell integration build) or at
# TICKTOCK_PIEENGINE_QML_DIR, and the themes' (the views import
# org.ticktock.themes) in the same build, beside the engine's or at
# TICKTOCK_THEMES_QML_DIR.
set(TICKTOCK_PIEENGINE_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.pieengine QML module, for the renderer tests")
set(TICKTOCK_INPUT_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.input QML module, for the renderer tests")
set(TICKTOCK_INPUT_MATRIX "" CACHE FILEPATH "tick-tock-input's data/desktop-release1.json, for the renderer tests")
set(TICKTOCK_THEMES_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.themes QML module, for the renderer tests")
if(TICKTOCK_BUILD_RENDERER AND (TARGET TickTockPieEngineQml OR TICKTOCK_PIEENGINE_QML_DIR))
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Quick)
    ecm_add_test(controlhost_test.cpp
        TEST_NAME tick-tock-controls.renderer.controlhost
        LINK_LIBRARIES Qt6::Quick Qt6::Test)
    target_compile_definitions(tick-tock-controls.renderer.controlhost PRIVATE
        QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin"
        EXTRA_QML_DIRS="${TICKTOCK_PIEENGINE_QML_DIR}:${TICKTOCK_THEMES_QML_DIR}:${TICKTOCK_INPUT_QML_DIR}"
        HARNESS="${CMAKE_CURRENT_SOURCE_DIR}/qml/Harness.qml")
    set_tests_properties(tick-tock-controls.renderer.controlhost PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_dependencies(tick-tock-controls.renderer.controlhost TickTockControlsQml)
    if(TARGET TickTockPieEngineQml)
        add_dependencies(tick-tock-controls.renderer.controlhost TickTockPieEngineQml)
    endif()
    # The integration build adds tick-tock-themes after this project: look
    # for its module once the whole build is configured.
    function(_ticktock_controls_test_needs_themes)
        if(TARGET TickTockThemesQml)
            add_dependencies(tick-tock-controls.renderer.controlhost TickTockThemesQml)
        endif()
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _ticktock_controls_test_needs_themes)
    # With tick-tock-input in the same build (the integration build), its
    # PieInputArea drives the host through the matrix rows (format version 3).
    if(TARGET TickTockInputQml AND TickTockInput_SOURCE_DIR)
        target_compile_definitions(tick-tock-controls.renderer.controlhost PRIVATE TICKTOCK_INPUT_DATA="${TickTockInput_SOURCE_DIR}/data")
        add_dependencies(tick-tock-controls.renderer.controlhost TickTockInputQml)
    elseif(TICKTOCK_INPUT_QML_DIR AND TICKTOCK_INPUT_MATRIX)
        get_filename_component(_ticktock_input_data "${TICKTOCK_INPUT_MATRIX}" DIRECTORY)
        target_compile_definitions(tick-tock-controls.renderer.controlhost PRIVATE TICKTOCK_INPUT_DATA="${_ticktock_input_data}")
    endif()
else()
    message(STATUS "tick-tock-controls: the ControlHost test needs the org.ticktock.pieengine QML module; skipped")
endif()

# The music control's view, drawn by a stand-in player. Needs the themes'
# module and the engine's, which that imports, in the same build or at
# TICKTOCK_THEMES_QML_DIR and TICKTOCK_PIEENGINE_QML_DIR.
if(TICKTOCK_BUILD_RENDERER)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Quick)
    function(_ticktock_controls_musicview_test)
        if(NOT (TARGET TickTockThemesQml OR TICKTOCK_THEMES_QML_DIR) OR NOT (TARGET TickTockPieEngineQml OR TICKTOCK_PIEENGINE_QML_DIR))
            message(STATUS "tick-tock-controls: the music view's test needs the org.ticktock.themes and org.ticktock.pieengine QML modules; skipped")
            return()
        endif()
        # musichost: the same player behind ControlHost, with the pie engine.
        # calendarhost: the calendar behind ControlHost, with a stand-in calendar source.
        foreach(_test musicview musichost calendarhost)
            set(_harness MusicHarness)
            if(_test STREQUAL "calendarhost")
                set(_harness CalendarHarness)
            endif()
            add_executable(controls_${_test}_test "${PROJECT_SOURCE_DIR}/tests/${_test}_test.cpp" "${PROJECT_SOURCE_DIR}/tests/standinplayer.h")
            target_link_libraries(controls_${_test}_test PRIVATE Qt6::Quick Qt6::Test)
            target_compile_definitions(controls_${_test}_test PRIVATE QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin" EXTRA_QML_DIRS="${TICKTOCK_THEMES_QML_DIR}:${TICKTOCK_PIEENGINE_QML_DIR}"
                HARNESS="${PROJECT_SOURCE_DIR}/tests/qml/${_harness}.qml")
            add_dependencies(controls_${_test}_test TickTockControlsQml)
            foreach(_module TickTockThemesQml TickTockPieEngineQml)
                if(TARGET ${_module})
                    add_dependencies(controls_${_test}_test ${_module})
                endif()
            endforeach()
            add_test(NAME tick-tock-controls.renderer.${_test} COMMAND controls_${_test}_test)
            set_tests_properties(tick-tock-controls.renderer.${_test} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        endforeach()
        # The music control's slices as the GPU draws them, in a headless
        # nested KWin (tests/e2e/test-music-slices.sh).
        add_test(NAME tick-tock-controls.e2e.music-slices
            COMMAND sh "${PROJECT_SOURCE_DIR}/tests/e2e/test-music-slices.sh" $<TARGET_FILE:controls_musicview_test>)
        set_tests_properties(tick-tock-controls.e2e.music-slices PROPERTIES LABELS e2e TIMEOUT 200 SKIP_RETURN_CODE 77)
        # A spin moves the reel in every frame: on Qt's null graphics backend
        # with a real render thread, at a pace of its own (no GPU).
        add_executable(controls_spinframes_test "${PROJECT_SOURCE_DIR}/tests/spinframes_test.cpp")
        target_link_libraries(controls_spinframes_test PRIVATE Qt6::Quick Qt6::Test)
        target_compile_definitions(controls_spinframes_test PRIVATE QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin" EXTRA_QML_DIRS="${TICKTOCK_THEMES_QML_DIR}:${TICKTOCK_PIEENGINE_QML_DIR}"
            HARNESS="${PROJECT_SOURCE_DIR}/tests/qml/Harness.qml")
        add_dependencies(controls_spinframes_test TickTockControlsQml)
        foreach(_module TickTockThemesQml TickTockPieEngineQml)
            if(TARGET ${_module})
                add_dependencies(controls_spinframes_test ${_module})
            endif()
        endforeach()
        add_test(NAME tick-tock-controls.renderer.spinframes COMMAND controls_spinframes_test)
        set_tests_properties(tick-tock-controls.renderer.spinframes PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=rhi;QSG_RHI_BACKEND=null;QSG_RENDER_LOOP=threaded")
        # The morph from a pie to each control and back, in the theme's look: with
        # the pie's ring, on Qt's null graphics backend with a real render thread
        # (no GPU), and on the software renderer, where it is a cross-fade.
        add_executable(controls_morph_test "${PROJECT_SOURCE_DIR}/tests/morph_test.cpp" "${PROJECT_SOURCE_DIR}/tests/standinplayer.h" "${PROJECT_SOURCE_DIR}/tests/rebuildwatch.h" "${PROJECT_SOURCE_DIR}/tests/ringwatch.h")
        target_link_libraries(controls_morph_test PRIVATE Qt6::Quick Qt6::Test)
        target_compile_definitions(controls_morph_test PRIVATE QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin" EXTRA_QML_DIRS="${TICKTOCK_THEMES_QML_DIR}:${TICKTOCK_PIEENGINE_QML_DIR}"
            MORPH_HARNESS="${PROJECT_SOURCE_DIR}/tests/qml/MorphHarness.qml")
        add_dependencies(controls_morph_test TickTockControlsQml)
        foreach(_module TickTockThemesQml TickTockPieEngineQml)
            if(TARGET ${_module})
                add_dependencies(controls_morph_test ${_module})
            endif()
        endforeach()
        add_test(NAME tick-tock-controls.renderer.morph COMMAND controls_morph_test)
        set_tests_properties(tick-tock-controls.renderer.morph PROPERTIES TIMEOUT 300
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=rhi;QSG_RHI_BACKEND=null;QSG_RENDER_LOOP=threaded")
        # Films the reel's transitions frame by frame on a GPU (not a test:
        # run by hand in a nested KWin; docs/status/2026-12-22-reel-ring-text.md).
        find_package(Qt6 ${QT_MIN_VERSION} QUIET COMPONENTS GuiPrivate)
        if(TARGET Qt6::GuiPrivate)
            add_executable(controls_reelframes "${PROJECT_SOURCE_DIR}/tests/reelframes.cpp" "${PROJECT_SOURCE_DIR}/tests/standinplayer.h")
            target_link_libraries(controls_reelframes PRIVATE Qt6::Quick Qt6::GuiPrivate)
            target_compile_definitions(controls_reelframes PRIVATE QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin" EXTRA_QML_DIRS="${TICKTOCK_THEMES_QML_DIR}:${TICKTOCK_PIEENGINE_QML_DIR}"
                MORPH_HARNESS="${PROJECT_SOURCE_DIR}/tests/qml/MorphHarness.qml")
            add_dependencies(controls_reelframes TickTockControlsQml)
        endif()
        add_test(NAME tick-tock-controls.renderer.morph_software COMMAND controls_morph_test)
        set_tests_properties(tick-tock-controls.renderer.morph_software PROPERTIES TIMEOUT 300
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
    endfunction()
    # tick-tock-themes may come after this project in the integration build.
    cmake_language(DEFER CALL _ticktock_controls_musicview_test)
endif()

# The desktop's built-in bindings (host layer).
if(TICKTOCK_BUILD_HOST AND TICKTOCK_BUILD_RENDERER)
    find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session)
    if(DBUS_RUN_SESSION_EXECUTABLE)
        add_executable(controls_screenbrightness_test host/screenbrightness_test.cpp
            ${PROJECT_SOURCE_DIR}/src/host/bindings/screenbrightness.cpp)
        target_include_directories(controls_screenbrightness_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host)
        target_link_libraries(controls_screenbrightness_test PRIVATE Qt6::DBus Qt6::Qml Qt6::Test tick_tock_controls_valuebinding)
        add_test(NAME tick-tock-controls.host.screen-brightness
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_screenbrightness_test>)
        add_executable(controls_keyboardbrightness_test host/keyboardbrightness_test.cpp
            ${PROJECT_SOURCE_DIR}/src/host/bindings/keyboardbrightness.cpp)
        target_include_directories(controls_keyboardbrightness_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host)
        target_link_libraries(controls_keyboardbrightness_test PRIVATE Qt6::DBus Qt6::Qml Qt6::Test tick_tock_controls_valuebinding)
        add_test(NAME tick-tock-controls.host.keyboard-brightness
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_keyboardbrightness_test>)

        find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS Config)
        add_executable(controls_accentcolor_test host/accentcolor_test.cpp
            ${PROJECT_SOURCE_DIR}/src/host/bindings/accentcolor.cpp)
        target_include_directories(controls_accentcolor_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host)
        target_link_libraries(controls_accentcolor_test PRIVATE Qt6::DBus Qt6::Qml Qt6::Test KF6::ConfigCore tick_tock_controls_valuebinding)
        add_test(NAME tick-tock-controls.host.accent-color
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_accentcolor_test>)
        # plasma-apply-colorscheme, run by the last case, needs a display.
        set_tests_properties(tick-tock-controls.host.accent-color PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

        add_executable(controls_nightlight_test host/nightlight_test.cpp
            ${PROJECT_SOURCE_DIR}/src/host/bindings/nightlight.cpp ${PROJECT_SOURCE_DIR}/src/host/bindings/screenbrightness.cpp)
        target_include_directories(controls_nightlight_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host ${PROJECT_SOURCE_DIR}/src/host/bindings)
        target_link_libraries(controls_nightlight_test PRIVATE Qt6::DBus Qt6::Qml Qt6::Test KF6::ConfigCore tick_tock_controls_valuebinding)
        add_test(NAME tick-tock-controls.host.night-light
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_nightlight_test>)
        add_executable(controls_animationspeed_test host/animationspeed_test.cpp ${PROJECT_SOURCE_DIR}/src/host/settings/animationspeed.cpp)
        kconfig_add_kcfg_files(controls_animationspeed_test ${PROJECT_SOURCE_DIR}/src/host/settings/controlssettings.kcfgc)
        target_include_directories(controls_animationspeed_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host/settings)
        target_link_libraries(controls_animationspeed_test PRIVATE Qt6::Qml Qt6::Test KF6::ConfigCore KF6::ConfigGui)
        add_test(NAME tick-tock-controls.host.animation-speed
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_animationspeed_test>)

        # The calendar's holidays and events, from Plasma's calendar module.
        add_executable(controls_calendarevents_test host/calendarevents_test.cpp)
        target_compile_definitions(controls_calendarevents_test PRIVATE QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin")
        target_link_libraries(controls_calendarevents_test PRIVATE Qt6::Gui Qt6::Qml Qt6::Test)
        add_dependencies(controls_calendarevents_test TickTockControlsDesktopQml)
        add_test(NAME tick-tock-controls.host.calendar-events COMMAND controls_calendarevents_test)
        set_tests_properties(tick-tock-controls.host.calendar-events PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

        # Whatever is playing, against fake MPRIS players.
        find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS DBus Gui Network Qml)
        find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS KIO Service WindowSystem)
        add_executable(controls_mediaplayer_test host/mediaplayer_test.cpp)
        foreach(_source mediaplayersource mprisplayer mprisvalues covercache)
            target_sources(controls_mediaplayer_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host/media/${_source}.cpp)
        endforeach()
        target_include_directories(controls_mediaplayer_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host)
        target_compile_definitions(controls_mediaplayer_test PRIVATE QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/bin")
        target_link_libraries(controls_mediaplayer_test PRIVATE Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Test KF6::Service KF6::KIOGui KF6::WindowSystem)
        add_dependencies(controls_mediaplayer_test TickTockControlsDesktopQml)
        # The music control and its volume binding against the same players.
        add_executable(controls_musiccontrol_test host/musiccontrol_test.cpp
            ${PROJECT_SOURCE_DIR}/src/renderer/musiccontroller.cpp ${PROJECT_SOURCE_DIR}/src/renderer/musicpills.cpp ${PROJECT_SOURCE_DIR}/src/host/bindings/mediavolume.cpp)
        foreach(_source mediaplayersource mprisplayer mprisvalues covercache)
            target_sources(controls_musiccontrol_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host/media/${_source}.cpp)
        endforeach()
        target_include_directories(controls_musiccontrol_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host ${PROJECT_SOURCE_DIR}/src/host/media ${PROJECT_SOURCE_DIR}/src/renderer)
        target_link_libraries(controls_musiccontrol_test PRIVATE Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Test KF6::Service KF6::KIOGui KF6::WindowSystem tick_tock_controls_valuebinding)
        add_test(NAME tick-tock-controls.host.music-control
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_musiccontrol_test>)
        set_tests_properties(tick-tock-controls.host.music-control PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)

        add_test(NAME tick-tock-controls.host.media-player
            COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:controls_mediaplayer_test>)
        set_tests_properties(tick-tock-controls.host.media-player PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)

        # The output volume binding against a real PipeWire and WirePlumber.
        if(TICKTOCK_CONTROLS_HAVE_VOLUME)
            add_executable(controls_outputvolume_test host/outputvolume_test.cpp
                ${PROJECT_SOURCE_DIR}/src/host/bindings/outputvolume.cpp)
            target_include_directories(controls_outputvolume_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host)
            target_link_libraries(controls_outputvolume_test PRIVATE Qt6::Qml Qt6::Test KF6::ConfigCore PkgConfig::WIREPLUMBER tick_tock_controls_valuebinding)
            # Its faults: reads the mixer misses, and connections where it never reads.
            target_compile_definitions(controls_outputvolume_test PRIVATE TICKTOCK_CONTROLS_VOLUME_FAULTS)
            add_test(NAME tick-tock-controls.host.output-volume
                COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- sh ${CMAKE_CURRENT_SOURCE_DIR}/host/outputvolume-real.sh $<TARGET_FILE:controls_outputvolume_test>)
            set_tests_properties(tick-tock-controls.host.output-volume PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)

            # The media volume by a player's PipeWire streams, with fake
            # players and stand-in streams, in the same private PipeWire.
            # pkg-config's variables are set in the scope that found it
            # (src/host): find it here too, or pkg_check_modules fails in the
            # shell's build, where another project found it first.
            find_package(PkgConfig QUIET)
            if(PkgConfig_FOUND)
                pkg_check_modules(PIPEWIRE_FOR_TESTS IMPORTED_TARGET libpipewire-0.3)
            endif()
            if(PIPEWIRE_FOR_TESTS_FOUND)
                add_executable(controls_streamvolume_test host/streamvolume_test.cpp
                    ${PROJECT_SOURCE_DIR}/src/host/bindings/streamvolume.cpp ${PROJECT_SOURCE_DIR}/src/host/bindings/mediavolume.cpp)
                foreach(_source mediaplayersource mprisplayer mprisvalues covercache)
                    target_sources(controls_streamvolume_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host/media/${_source}.cpp)
                endforeach()
                target_include_directories(controls_streamvolume_test PRIVATE ${PROJECT_SOURCE_DIR}/src/host ${PROJECT_SOURCE_DIR}/src/host/media ${PROJECT_SOURCE_DIR}/src/host/bindings)
                target_compile_definitions(controls_streamvolume_test PRIVATE TICKTOCK_CONTROLS_STREAM_VOLUME=1)
                target_link_libraries(controls_streamvolume_test PRIVATE Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Test
                    KF6::Service KF6::KIOGui KF6::WindowSystem PkgConfig::WIREPLUMBER PkgConfig::PIPEWIRE_FOR_TESTS tick_tock_controls_valuebinding)
                add_test(NAME tick-tock-controls.host.media-volume-streams
                    COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- sh ${CMAKE_CURRENT_SOURCE_DIR}/host/outputvolume-real.sh $<TARGET_FILE:controls_streamvolume_test>)
                set_tests_properties(tick-tock-controls.host.media-volume-streams PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90 SKIP_RETURN_CODE 77)
            endif()
        endif()

        # The same binding against a real KWin's night light, where kwin_wayland is installed.
        find_program(KWIN_WAYLAND_FOR_NIGHTLIGHT kwin_wayland)
        if(KWIN_WAYLAND_FOR_NIGHTLIGHT)
            add_test(NAME tick-tock-controls.host.night-light-kwin
                COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/host/nightlight-real.sh $<TARGET_FILE:controls_nightlight_test>)
            set_tests_properties(tick-tock-controls.host.night-light-kwin PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
        endif()
    endif()
endif()

# Milestone M3's exit check, end to end (tests/e2e/test-dial-volume.sh): the
# demo in a nested KWin with PipeWire. Needs the host layer with the output
# volume binding, KWin, PipeWire and WirePlumber, and the engine's and input layer's QML modules and fake-input
# driver in the same build (the tick-tock-shell integration build).
find_program(KWIN_WAYLAND_EXECUTABLE kwin_wayland)
if(TICKTOCK_BUILD_HOST AND TARGET tick-tock-controls-demo AND TICKTOCK_CONTROLS_HAVE_VOLUME AND KWIN_WAYLAND_EXECUTABLE AND TARGET TickTockPieEngineQml
   AND TARGET TickTockInputQml AND TARGET ticktock-fake-input AND TickTockInput_SOURCE_DIR)
    add_test(NAME tick-tock-controls.e2e.dial-volume
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/e2e/test-dial-volume.sh"
            $<TARGET_FILE:tick-tock-controls-demo> "${CMAKE_BINARY_DIR}/bin"
            "${TickTockInput_SOURCE_DIR}/data/desktop-release1.json" $<TARGET_FILE:ticktock-fake-input>)
    set_tests_properties(tick-tock-controls.e2e.dial-volume PROPERTIES LABELS e2e TIMEOUT 200 SKIP_RETURN_CODE 77)
    # The same demo, walked through AT-SPI (plan task 7.1): the dial and the reel.
    add_test(NAME tick-tock-controls.e2e.atspi
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/e2e/test-atspi.sh"
            $<TARGET_FILE:tick-tock-controls-demo> "${CMAKE_BINARY_DIR}/bin"
            "${TickTockInput_SOURCE_DIR}/data/desktop-release1.json" $<TARGET_FILE:ticktock-fake-input>
            "${CMAKE_CURRENT_SOURCE_DIR}/e2e/atspi-controls.py")
    set_tests_properties(tick-tock-controls.e2e.atspi PROPERTIES LABELS e2e TIMEOUT 150 SKIP_RETURN_CODE 77)
    # The A to Z reel's letters' band with the mouse and a finger: press,
    # slide at once, land (maintainer, 2026-12-18).
    add_test(NAME tick-tock-controls.e2e.reel-scrub
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/e2e/test-reel-scrub.sh"
            $<TARGET_FILE:tick-tock-controls-demo> "${CMAKE_BINARY_DIR}/bin"
            "${TickTockInput_SOURCE_DIR}/data/desktop-release1.json" $<TARGET_FILE:ticktock-fake-input>)
    set_tests_properties(tick-tock-controls.e2e.reel-scrub PROPERTIES LABELS e2e TIMEOUT 150 SKIP_RETURN_CODE 77)
    # The destructive pull's feel under the active look: resistance, shake,
    # snap and unsnap (maintainer, 2026-12-10 and 2026-12-13).
    add_test(NAME tick-tock-controls.e2e.pull-feel
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/e2e/test-pull-feel.sh"
            $<TARGET_FILE:tick-tock-controls-demo> "${CMAKE_BINARY_DIR}/bin"
            "${TickTockInput_SOURCE_DIR}/data/desktop-release1.json" $<TARGET_FILE:ticktock-fake-input>
            "${CMAKE_CURRENT_SOURCE_DIR}/e2e/pull-menu.json")
    set_tests_properties(tick-tock-controls.e2e.pull-feel PROPERTIES LABELS e2e TIMEOUT 200 SKIP_RETURN_CODE 77)
else()
    message(STATUS "tick-tock-controls: the end-to-end test needs the host layer, kwin_wayland and the pie engine's and input layer's modules in one build; skipped")
endif()
