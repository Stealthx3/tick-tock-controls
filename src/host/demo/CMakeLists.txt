# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# tick-tock-controls-demo: the controls on a pie in a plain full-screen window,
# with the built-in bindings: the prototype of the case study ("the dial bound
# to output volume") and the end-to-end test's app. Needs the pie engine's and
# the input layer's QML modules at run time (QML_IMPORT_PATH). Not installed.
add_executable(tick-tock-controls-demo main.cpp)
# The versioned command: some distributions (Ubuntu with Plasma 6.6) do not
# define the versionless qt_add_resources.
qt6_add_resources(tick-tock-controls-demo demo PREFIX "/demo" FILES Demo.qml demo-menu.json)
target_link_libraries(tick-tock-controls-demo PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick)
