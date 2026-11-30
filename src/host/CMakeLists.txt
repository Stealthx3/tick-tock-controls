# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Host layer: the desktop's built-in bindings, as the QML module
# org.ticktock.controls.desktop, and a demo app for the end-to-end test.
#   OutputVolume      PipeWire through WirePlumber (libwireplumber-0.5)
#   ScreenBrightness  PowerDevil's org.kde.ScreenBrightness over D-Bus
find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core DBus Gui Qml Quick)
find_package(PkgConfig)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(WIREPLUMBER IMPORTED_TARGET wireplumber-0.5)
endif()
add_feature_info(WirePlumber WIREPLUMBER_FOUND "the output volume binding (libwireplumber-0.5 development files)")

ecm_add_qml_module(TickTockControlsDesktopQml URI "org.ticktock.controls.desktop" VERSION 0.1 GENERATE_PLUGIN_SOURCE)
target_sources(TickTockControlsDesktopQml PRIVATE bindings/screenbrightness.cpp bindings/screenbrightness.h)
if(WIREPLUMBER_FOUND)
    target_sources(TickTockControlsDesktopQml PRIVATE bindings/outputvolume.cpp bindings/outputvolume.h)
    target_link_libraries(TickTockControlsDesktopQml PRIVATE PkgConfig::WIREPLUMBER)
else()
    message(STATUS "tick-tock-controls: libwireplumber-0.5 not found; the output volume binding is not built")
endif()
set(TICKTOCK_CONTROLS_HAVE_VOLUME ${WIREPLUMBER_FOUND} PARENT_SCOPE) # the end-to-end test needs it
target_include_directories(TickTockControlsDesktopQml PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/bindings) # for the generated type registration
target_link_libraries(TickTockControlsDesktopQml PRIVATE Qt6::Qml Qt6::DBus tick_tock_controls_valuebinding)
ecm_finalize_qml_module(TickTockControlsDesktopQml DESTINATION ${KDE_INSTALL_QMLDIR})

add_subdirectory(demo)
