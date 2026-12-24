# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# A helper base for bindings written in C++, on Qt Core, Qt Gui (QColor, for
# color bindings) and the core. Static,
# so the renderer and the host layer each link their own copy: ControlHost
# reads bindings by name (docs/bindings.md), never by type.
add_library(tick_tock_controls_valuebinding STATIC valuebinding.cpp valuebinding.h)
set_target_properties(tick_tock_controls_valuebinding PROPERTIES POSITION_INDEPENDENT_CODE ON AUTOMOC ON)
target_include_directories(tick_tock_controls_valuebinding PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>")
target_link_libraries(tick_tock_controls_valuebinding PUBLIC Qt6::Core Qt6::Gui TickTock::ControlsCore)

# Renderer layer: QML module org.ticktock.controls. Depends on Qt and the core,
# never on Plasma. The pie engine and the input layer are used through their
# QObject interfaces, so there is no link to them.
# The views draw in the active theme's colors (ThemePalette, tick-tock-themes).
ecm_add_qml_module(TickTockControlsQml URI "org.ticktock.controls" VERSION 0.1 GENERATE_PLUGIN_SOURCE
    DEPENDENCIES "QtQuick" "org.ticktock.themes")
target_sources(TickTockControlsQml PRIVATE
    moduleinfo.cpp moduleinfo.h
    memorybinding.cpp memorybinding.h
    objectbinding.cpp objectbinding.h
    dialcontroller.cpp dialcontroller.h
    reelcontroller.cpp reelcontroller.h
    pullcontroller.cpp pullcontroller.h
    colorwheelcontroller.cpp colorwheelcontroller.h
    hubpadcontroller.cpp hubpadcontroller.h
    musiccontroller.cpp musiccontroller.h
    calendarcontroller.cpp calendarcontroller.h
    coverimage.cpp coverimage.h
    musicpills.cpp musicpills.h
    controlhost.cpp controlhost.h
    frameclock.h
    framegate.cpp framegate.h
)
ecm_target_qml_sources(TickTockControlsQml SOURCES ControlLayer.qml ControlBack.qml ControlOrbit.qml ControlGlyph.qml ControlStage.qml ControlMorph.qml ControlPiece.qml ControlSweep.qml MorphPart.qml MorphSwing.qml ControlPlace.qml ControlAccess.qml DialView.qml ReelView.qml PullView.qml DetentDialView.qml ColorWheelView.qml HubPadView.qml CalendarView.qml MusicView.qml MusicSlice.qml MusicPill.qml levels.js)
target_link_libraries(TickTockControlsQml PRIVATE Qt6::Qml Qt6::Quick TickTock::ControlsCore tick_tock_controls_valuebinding)
ecm_finalize_qml_module(TickTockControlsQml DESTINATION ${KDE_INSTALL_QMLDIR})
