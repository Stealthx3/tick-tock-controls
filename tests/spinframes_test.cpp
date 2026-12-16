// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A spinning reel moves in every frame Qt Quick's animations see
// (frameclock.h), once. On a timer of its own it missed some of them: at 120 Hz
// two of three.

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
#include <QTest>

#include <cstdlib>
#include <memory>

using namespace Qt::StringLiterals;

class SpinFramesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aSpinningReelMovesInEveryFrame()
    {
        QQuickView view;
        for (const QString &p : QStringLiteral(EXTRA_QML_DIRS).split(u':', Qt::SkipEmptyParts)) {
            view.engine()->addImportPath(p);
        }
        view.engine()->addImportPath(QStringLiteral(QML_IMPORT_DIR));
        view.setSource(QUrl::fromLocalFile(QStringLiteral(HARNESS)));
        QVERIFY(view.rootObject());
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));

        QString items;
        for (int i = 0; i < 60; ++i) {
            items += u"%1{\"id\":\"n%2\",\"label\":\"%3 %2\",\"action\":{\"type\":\"none\"}}"_s.arg(i ? u","_s : QString()).arg(i).arg(QChar(u'A' + i % 26));
        }
        const QString json = u"{\"format\":\"org.ticktock.menu\",\"version\":2,\"menu\":{\"id\":\"m\",\"label\":\"M\",\"items\":["
                             "{\"id\":\"all\",\"label\":\"All\",\"items\":["_s
            + items + u"]},{\"id\":\"x\",\"label\":\"X\",\"action\":{\"type\":\"none\"}}]}}"_s;
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(view.rootObject(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, json)));
        QVERIFY(ok.toBool());
        auto *pie = view.rootObject()->property("pie").value<QObject *>();
        auto *host = view.rootObject()->property("host").value<QObject *>();
        view.rootObject()->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        QVERIFY(QMetaObject::invokeMethod(pie, "chooseItem", Q_ARG(int, 0)));
        auto *reel = host->property("reel").value<QObject *>();
        QVERIFY(reel);
        QTest::qWait(700); // it is there, and at rest

        // Qt Quick's own frames, as any animation on screen sees them.
        QQmlComponent c(view.engine());
        c.setData("import QtQuick\nFrameAnimation { running: true }", QUrl());
        const std::unique_ptr<QObject> frames(c.create());
        QVERIFY2(frames, qPrintable(c.errorString()));
        // To a letter half way round: a spin of 640 ms.
        QVERIFY(QMetaObject::invokeMethod(host, "typeLetter", Q_ARG(QString, u"N"_s)));
        QTest::qWait(50);
        QSignalSpy drawn(frames.get(), SIGNAL(triggered()));
        QSignalSpy moves(reel, SIGNAL(changed()));
        QTest::qWait(500);
        qInfo("%lld frames, the reel moved %lld times", qlonglong(drawn.size()), qlonglong(moves.size()));
        QVERIFY(drawn.size() > 5);
        QVERIFY(std::abs(drawn.size() - moves.size()) <= 1);
    }
};

QTEST_MAIN(SpinFramesTest)
#include "spinframes_test.moc"
