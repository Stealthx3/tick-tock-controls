# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Renderer layer: QML module org.ticktock.controls. Depends on Qt and the core,
# never on Plasma. The pie engine and the input layer are used through their
# QObject interfaces, so there is no link to them.
ecm_add_qml_module(TickTockControlsQml URI "org.ticktock.controls" VERSION 0.1 GENERATE_PLUGIN_SOURCE)
target_sources(TickTockControlsQml PRIVATE
    moduleinfo.cpp moduleinfo.h
    valuebinding.cpp valuebinding.h
    dialcontroller.cpp dialcontroller.h
    reelcontroller.cpp reelcontroller.h
    controlhost.cpp controlhost.h
)
ecm_target_qml_sources(TickTockControlsQml SOURCES ControlLayer.qml DialView.qml ReelView.qml)
target_link_libraries(TickTockControlsQml PRIVATE Qt6::Qml Qt6::Quick TickTock::ControlsCore)
target_include_directories(TickTockControlsQml PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>" "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>")
# The host layer's built-in bindings derive from ValueBinding.
include(GenerateExportHeader)
generate_export_header(TickTockControlsQml BASE_NAME ticktock_controls_qml)
ecm_finalize_qml_module(TickTockControlsQml DESTINATION ${KDE_INSTALL_QMLDIR})
