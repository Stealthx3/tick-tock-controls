# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Host layer: the desktop's built-in bindings, as the QML module
# org.ticktock.controls.desktop, and a demo app for the end-to-end test.
#   OutputVolume      PipeWire through WirePlumber (libwireplumber-0.5)
#   ScreenBrightness  PowerDevil's org.kde.ScreenBrightness over D-Bus
#   AccentColor       Plasma's accent color (kdeglobals, plasma-apply-colorscheme)
#   NightLight        brightness (PowerDevil) with KWin's night light, a pair
#   AnimationSpeed    the animation speed setting in ~/.config/ticktockrc
#   MediaVolume       the current media player's volume: its own, else its
#                     PipeWire streams' (StreamVolume, with WirePlumber)
#   MediaPlayerSource whatever is playing, over MPRIS (docs/media-player.md)
#   PlasmaCalendarEvents the calendar's holidays and events (docs/calendar.md)
find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core DBus Gui Network Qml Quick)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS Config KIO Service WindowSystem)
find_package(PkgConfig)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(WIREPLUMBER IMPORTED_TARGET GLOBAL wireplumber-0.5) # GLOBAL: the host test links it too
endif()
add_feature_info(WirePlumber WIREPLUMBER_FOUND "the output volume binding (libwireplumber-0.5 development files)")

ecm_add_qml_module(TickTockControlsDesktopQml URI "org.ticktock.controls.desktop" VERSION 0.1 GENERATE_PLUGIN_SOURCE)
target_sources(TickTockControlsDesktopQml PRIVATE bindings/screenbrightness.cpp bindings/screenbrightness.h
    bindings/keyboardbrightness.cpp bindings/keyboardbrightness.h
    bindings/accentcolor.cpp bindings/accentcolor.h bindings/nightlight.cpp bindings/nightlight.h
    settings/animationspeed.cpp settings/animationspeed.h
    media/mediaplayersource.cpp media/mediaplayersource.h media/mprisplayer.cpp media/mprisplayer.h
    media/mprisvalues.cpp media/mprisvalues.h media/covercache.cpp media/covercache.h
    bindings/mediavolume.cpp bindings/mediavolume.h)
target_include_directories(TickTockControlsDesktopQml PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/media)
target_link_libraries(TickTockControlsDesktopQml PRIVATE Qt6::Network KF6::Service KF6::KIOGui KF6::WindowSystem)
# This component's settings in ~/.config/ticktockrc (KConfigXT, decision 18).
kconfig_add_kcfg_files(TickTockControlsDesktopQml settings/controlssettings.kcfgc)
if(WIREPLUMBER_FOUND)
    target_sources(TickTockControlsDesktopQml PRIVATE bindings/outputvolume.cpp bindings/outputvolume.h
        bindings/streamvolume.cpp bindings/streamvolume.h)
    target_link_libraries(TickTockControlsDesktopQml PRIVATE PkgConfig::WIREPLUMBER)
    # MediaVolume falls back to a player's sound streams (StreamVolume).
    target_compile_definitions(TickTockControlsDesktopQml PRIVATE TICKTOCK_CONTROLS_STREAM_VOLUME=1)
else()
    message(STATUS "tick-tock-controls: libwireplumber-0.5 not found; the output volume binding is not built")
endif()
set(TICKTOCK_CONTROLS_HAVE_VOLUME ${WIREPLUMBER_FOUND} PARENT_SCOPE) # the end-to-end test needs it
target_include_directories(TickTockControlsDesktopQml PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/bindings ${CMAKE_CURRENT_SOURCE_DIR}/settings ${CMAKE_CURRENT_BINARY_DIR}) # for the generated type registration
target_link_libraries(TickTockControlsDesktopQml PRIVATE Qt6::Qml Qt6::DBus KF6::ConfigCore KF6::ConfigGui tick_tock_controls_valuebinding)
# The desktop's calendar events (holidays, KDE PIM) for the calendar control:
# Plasma's calendar module, loaded at run time, not linked.
ecm_target_qml_sources(TickTockControlsDesktopQml SOURCES calendar/PlasmaCalendarEvents.qml)
ecm_finalize_qml_module(TickTockControlsDesktopQml DESTINATION ${KDE_INSTALL_QMLDIR})
# The [Controls] schema, for the Tick-Tock modules in System Settings, which
# write it (tick-tock-themes docs/settings-conventions.md).
install(FILES settings/controlssettings.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR})

add_subdirectory(demo)
