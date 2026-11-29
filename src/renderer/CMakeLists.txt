# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Renderer layer: QML module org.ticktock.controls. Depends on Qt and the core, never on Plasma.
ecm_add_qml_module(TickTockControlsQml URI "org.ticktock.controls" VERSION 0.1 GENERATE_PLUGIN_SOURCE)
target_sources(TickTockControlsQml PRIVATE moduleinfo.cpp moduleinfo.h)
target_link_libraries(TickTockControlsQml PRIVATE Qt6::Qml Qt6::Quick TickTock::ControlsCore)
ecm_finalize_qml_module(TickTockControlsQml DESTINATION ${KDE_INSTALL_QMLDIR})
