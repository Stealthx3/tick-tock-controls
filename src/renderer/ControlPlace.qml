// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// An open control as drawn while it zooms: its view keeps the geometry it was
// laid out at, and this one transform takes it to ControlHost's eased size
// and place (shownScale, shownOffset). Last in the view's transforms.

import QtQuick

Matrix4x4 {
    property real scale: 1
    property point offset: Qt.point(0, 0)
    matrix: Qt.matrix4x4(scale, 0, 0, offset.x,
                         0, scale, 0, offset.y,
                         0, 0, 1, 0,
                         0, 0, 0, 1)
}
