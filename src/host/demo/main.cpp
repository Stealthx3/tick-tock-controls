// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The controls demo: a pie with the dial bound to output volume, the dial
// bound to screen brightness, flip slices and a long menu as the A to Z reel,
// driven by the input layer's PieInputArea in a full-screen window. It prints
// what happens as "TT ..." lines for the end-to-end test.

#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tick-tock-controls-demo"));
    QQmlApplicationEngine engine;
    QFile menu(QStringLiteral(":/demo/demo-menu.json"));
    if (!menu.open(QIODevice::ReadOnly)) {
        return 1;
    }
    engine.setInitialProperties({{QStringLiteral("menu"), QString::fromUtf8(menu.readAll())}});
    engine.load(QUrl(QStringLiteral("qrc:/demo/Demo.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}
