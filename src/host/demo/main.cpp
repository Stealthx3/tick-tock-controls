// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The controls demo: a pie with the dial bound to output volume, the dial
// bound to screen brightness, flip slices and a long menu as the A to Z reel,
// driven by the input layer's PieInputArea in a full-screen window. It prints
// what happens as "TT ..." lines for the end-to-end test.
//
// Usage: tick-tock-controls-demo [menu.json]: another menu in place of the
// built-in one (profiling a pull slice, for example). TICKTOCK_FRAME_LOG=1
// prints "TT frame <ms>" for every frame shown, the time since the last one;
// TICKTOCK_PULL_LOG=1 prints each frame of a held pull (Demo.qml).

#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QUrl>

#include <cstdio>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tick-tock-controls-demo"));
    QQmlApplicationEngine engine;
    const QStringList args = app.arguments();
    QFile menu(args.size() > 1 ? args.at(1) : QStringLiteral(":/demo/demo-menu.json"));
    if (!menu.open(QIODevice::ReadOnly)) {
        return 1;
    }
    engine.setInitialProperties({{QStringLiteral("menu"), QString::fromUtf8(menu.readAll())},
                                 {QStringLiteral("pullLog"), qEnvironmentVariableIntValue("TICKTOCK_PULL_LOG") == 1}});
    engine.load(QUrl(QStringLiteral("qrc:/demo/Demo.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    QElapsedTimer sinceFrame;
    if (qEnvironmentVariableIntValue("TICKTOCK_FRAME_LOG") == 1) {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
            QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&sinceFrame] {
                if (sinceFrame.isValid()) {
                    std::fprintf(stderr, "TT frame %.2f\n", sinceFrame.nsecsElapsed() / 1e6);
                }
                sinceFrame.start();
            }, Qt::DirectConnection); // on the render thread, as each frame is shown
        }
    }
    return app.exec();
}
