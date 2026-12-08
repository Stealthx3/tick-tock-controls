// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The screen brightness binding against a stand-in for PowerDevil's
// org.kde.ScreenBrightness service (its interface as Plasma 6.8 introspects
// it), on a private session bus (dbus-run-session).

#include "bindings/screenbrightness.h"

#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusError>
#include <QSignalSpy>
#include <QTest>

namespace
{
const QString service = QStringLiteral("org.kde.ScreenBrightness");
}

class FakeDisplay : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.ScreenBrightness.Display")
    Q_PROPERTY(QString Label MEMBER label)
    Q_PROPERTY(bool IsInternal MEMBER isInternal)
    Q_PROPERTY(int MaxBrightness MEMBER max)
    Q_PROPERTY(int Brightness MEMBER brightness)

public:
    QString name;
    QString label;
    bool isInternal = false;
    int max = 100;
    int brightness = 50;
    bool refuse = false; ///< SetBrightness answers with a D-Bus error.
    QList<std::pair<int, uint>> calls;
    std::function<void(const QString &, int)> changed;

public Q_SLOTS:
    void SetBrightness(int b, uint flags)
    {
        if (refuse) {
            sendErrorReply(QDBusError::Failed, QStringLiteral("refused"));
            return;
        }
        calls.push_back({b, flags});
        brightness = b;
        changed(name, b);
    }
};

class FakeScreenBrightness : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.ScreenBrightness")
    Q_PROPERTY(QStringList DisplaysDBusNames MEMBER names)

public:
    QStringList names;

Q_SIGNALS:
    void BrightnessChanged(const QString &display_dbus_name, int brightness, const QString &source_client_name, const QString &source_client_context);
    void BrightnessRangeChanged(const QString &display_dbus_name, int max_brightness, int brightness);
    void DisplayAdded(const QString &display_dbus_name);
    void DisplayRemoved(const QString &display_dbus_name);
};

class ScreenBrightnessTest : public QObject
{
    Q_OBJECT

    FakeScreenBrightness root;
    FakeDisplay external;
    FakeDisplay builtIn;

private Q_SLOTS:
    void initTestCase()
    {
        external.name = QStringLiteral("display0");
        external.label = QStringLiteral("Monitor");
        builtIn.name = QStringLiteral("display1");
        builtIn.label = QStringLiteral("Built-in display");
        builtIn.isInternal = true;
        builtIn.max = 400;
        builtIn.brightness = 200;
        root.names = {external.name, builtIn.name};
        for (FakeDisplay *d : {&external, &builtIn}) {
            d->changed = [this](const QString &n, int b) {
                Q_EMIT root.BrightnessChanged(n, b, QStringLiteral("test"), QString());
            };
        }
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVERIFY2(bus.isConnected(), "no session bus: run under dbus-run-session");
        QVERIFY(bus.registerObject(QStringLiteral("/org/kde/ScreenBrightness"), &root, QDBusConnection::ExportAllContents));
        QVERIFY(bus.registerObject(QStringLiteral("/org/kde/ScreenBrightness/display0"), &external, QDBusConnection::ExportAllContents));
        QVERIFY(bus.registerObject(QStringLiteral("/org/kde/ScreenBrightness/display1"), &builtIn, QDBusConnection::ExportAllContents));
    }

    void unavailableWithoutPowerDevil()
    {
        ScreenBrightnessBinding b;
        QTest::qWait(200);
        QVERIFY(!b.available());
        QCOMPARE(b.bindingId(), QStringLiteral("screen-brightness"));
    }

    void turnsTheInternalDisplay()
    {
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        ScreenBrightnessBinding b;
        QTRY_VERIFY(b.available());
        QCOMPARE(b.display(), QStringLiteral("display1")); // the internal one, not the first
        QCOMPARE(b.labelText(), QStringLiteral("Built-in display"));
        QCOMPARE(b.value(), 0.5);
        QCOMPARE(b.valueText(), QStringLiteral("50%"));
        b.request(0.65);
        QTRY_COMPARE(b.value(), 0.65);
        QCOMPARE(builtIn.calls.size(), 1);
        QCOMPARE(builtIn.calls.first().first, 260);
        QCOMPARE(builtIn.calls.first().second, 1u); // PowerDevil's indicator suppressed
        // A change from elsewhere (a brightness key).
        Q_EMIT root.BrightnessChanged(QStringLiteral("display1"), 100, QStringLiteral("powerdevil"), QString());
        QTRY_COMPARE(b.value(), 0.25);
        // Another display's change is not ours.
        Q_EMIT root.BrightnessChanged(QStringLiteral("display0"), 10, QStringLiteral("powerdevil"), QString());
        QTest::qWait(100);
        QCOMPARE(b.value(), 0.25);
        // PowerDevil goes away.
        QVERIFY(QDBusConnection::sessionBus().unregisterService(service));
        QTRY_VERIFY(!b.available());
    }

    void aRefusedRequestIsRejected()
    {
        // Audit CT-08: a call PowerDevil refuses is reported, so the control
        // shows the panel's level again.
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        {
            ScreenBrightnessBinding b;
            QTRY_VERIFY(b.available());
            const double before = b.value();
            QSignalSpy rejected(&b, &ValueBinding::rejected);
            builtIn.refuse = true;
            b.request(before + 0.2);
            QTRY_COMPARE(rejected.count(), 1);
            QCOMPARE(b.rejections(), std::size_t(1));
            QCOMPARE(b.value(), before);
            builtIn.refuse = false;
        }
        QVERIFY(QDBusConnection::sessionBus().unregisterService(service));
    }

    void neverBelowTheFloor()
    {
        // Maintainer decision on CT-16 (2026-12-08): 5% at least, read as 5%.
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        {
            ScreenBrightnessBinding b;
            QTRY_VERIFY(b.available());
            QCOMPARE(b.minimum(), 0.05);
            builtIn.calls.clear();
            b.request(0);
            QTRY_COMPARE(builtIn.calls.size(), 1);
            QCOMPARE(builtIn.calls.last().first, 20); // 5% of 400
            QTRY_COMPARE(b.value(), 0.05);
            QCOMPARE(b.valueText(), QStringLiteral("5%"));
        }
        QVERIFY(QDBusConnection::sessionBus().unregisterService(service));
        builtIn.brightness = 200;
    }

    void aCoarseBacklightStepsByItsOwnLevels()
    {
        // Audit CT-17. With ten levels a step is one level (10%).
        builtIn.max = 10;
        builtIn.brightness = 5;
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        {
            ScreenBrightnessBinding b;
            QTRY_VERIFY(b.available());
            QCOMPARE(b.description().step, 0.1);
            QCOMPARE(b.minimum(), 0.1); // the floor is its first level
        }
        // With thirty, 5% lies between levels: a request rounds toward where
        // it goes, so a step down from 14 is 13, not back to 14.
        builtIn.max = 30;
        builtIn.brightness = 14;
        builtIn.calls.clear();
        ScreenBrightnessBinding b;
        QTRY_VERIFY(b.available());
        QCOMPARE(b.description().step, 0.05);
        b.request(0.45);
        QTRY_COMPARE(builtIn.calls.size(), 1);
        QCOMPARE(builtIn.calls.last().first, 13);
        QTRY_COMPARE(b.value(), 13.0 / 30);
        b.request(0.45); // and up from 13: 14
        QTRY_COMPARE(builtIn.calls.size(), 2);
        QCOMPARE(builtIn.calls.last().first, 14);
        QVERIFY(QDBusConnection::sessionBus().unregisterService(service));
        builtIn.max = 400;
        builtIn.brightness = 200;
    }
};

QTEST_GUILESS_MAIN(ScreenBrightnessTest)
#include "screenbrightness_test.moc"
