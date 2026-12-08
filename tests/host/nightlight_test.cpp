// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The night light pair binding against stand-ins for KWin's
// org.kde.KWin.NightLight and PowerDevil's org.kde.ScreenBrightness (their
// interfaces as Plasma 6.8 introspects them), on a private session bus
// (dbus-run-session) and a private config folder. With
// TICKTOCK_REAL_NIGHTLIGHT=1 the last case talks to a real KWin instead
// (tests/host/nightlight-real.sh starts one).

#include "bindings/nightlight.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace
{
bool realKWin()
{
    return qEnvironmentVariableIntValue("TICKTOCK_REAL_NIGHTLIGHT") == 1;
}

KConfigGroup nightColor()
{
    KSharedConfigPtr c = KSharedConfig::openConfig(QStringLiteral("kwinrc"), KConfig::NoGlobals);
    c->reparseConfiguration();
    return c->group(QStringLiteral("NightColor"));
}
} // namespace

class FakeNightLight : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.KWin.NightLight")
    Q_PROPERTY(bool inhibited MEMBER inhibited)
    Q_PROPERTY(bool enabled MEMBER enabled)
    Q_PROPERTY(bool running MEMBER running)
    Q_PROPERTY(bool available MEMBER available)
    Q_PROPERTY(uint currentTemperature MEMBER current)
    Q_PROPERTY(uint targetTemperature MEMBER target)
    Q_PROPERTY(uint mode MEMBER mode)
    Q_PROPERTY(bool daylight MEMBER daylight)

public:
    bool inhibited = false;
    bool enabled = true;
    bool running = true;
    bool available = true;
    uint current = 4500;
    uint target = 4500;
    uint mode = 1;
    bool daylight = false;
    QList<uint> previews;
    int stops = 0;

    void announce(const QVariantMap &changed)
    {
        QDBusMessage m = QDBusMessage::createSignal(QStringLiteral("/org/kde/KWin/NightLight"), QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("PropertiesChanged"));
        m << QStringLiteral("org.kde.KWin.NightLight") << changed << QStringList();
        QDBusConnection::sessionBus().send(m);
    }

public Q_SLOTS:
    void preview(uint t)
    {
        previews << t;
        current = t;
    }
    void stopPreview()
    {
        // As KWin: back to the target, which it reloaded from kwinrc.
        ++stops;
        const KConfigGroup g = nightColor();
        enabled = g.readEntry("Active", enabled);
        mode = g.readEntry("Mode", QString()) == QLatin1String("Constant") ? 0 : mode;
        target = uint(g.readEntry(daylight && mode != 0 ? "DayTemperature" : "NightTemperature", int(target)));
        current = target;
        announce({{QStringLiteral("enabled"), enabled}, {QStringLiteral("mode"), mode}, {QStringLiteral("targetTemperature"), target}});
    }
};

class FakeDisplay : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.ScreenBrightness.Display")
    Q_PROPERTY(QString Label MEMBER label)
    Q_PROPERTY(bool IsInternal MEMBER isInternal)
    Q_PROPERTY(int MaxBrightness MEMBER max)
    Q_PROPERTY(int Brightness MEMBER brightness)

public:
    QString label = QStringLiteral("Built-in display");
    bool isInternal = true;
    int max = 400;
    int brightness = 200;
    QList<int> calls;

public Q_SLOTS:
    void SetBrightness(int b, uint)
    {
        calls << b;
        brightness = b;
        QDBusMessage m = QDBusMessage::createSignal(QStringLiteral("/org/kde/ScreenBrightness"), QStringLiteral("org.kde.ScreenBrightness"),
                                                    QStringLiteral("BrightnessChanged"));
        m << QStringLiteral("display0") << b << QString() << QString();
        QDBusConnection::sessionBus().send(m);
    }
};

class FakeScreenBrightness : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.ScreenBrightness")
    Q_PROPERTY(QStringList DisplaysDBusNames MEMBER names)

public:
    QStringList names{QStringLiteral("display0")};
};

class NightLightTest : public QObject
{
    Q_OBJECT

    QTemporaryDir config;
    FakeNightLight night;
    FakeScreenBrightness root;
    FakeDisplay display;

    void reset(bool enabled, bool daylight, uint mode, uint target)
    {
        QFile::remove(config.filePath(QStringLiteral("kwinrc")));
        night.enabled = enabled;
        night.daylight = daylight;
        night.mode = mode;
        night.target = night.current = target;
        night.previews.clear();
        night.stops = 0;
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (realKWin()) {
            return; // the KWin's own config folder (nightlight-real.sh)
        }
        qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(QStringLiteral("/org/kde/KWin/NightLight"), &night, QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.KWin.NightLight")));
        QVERIFY(bus.registerObject(QStringLiteral("/org/kde/ScreenBrightness"), &root, QDBusConnection::ExportAllProperties));
        QVERIFY(bus.registerObject(QStringLiteral("/org/kde/ScreenBrightness/display0"), &display,
                                   QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(QStringLiteral("org.kde.ScreenBrightness")));
    }

    void describesThePad()
    {
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, false, 1, 4500);
        NightLightBinding b;
        QTRY_VERIFY(b.nightLightPresent());
        QTRY_COMPARE(b.value(), 0.5);
        QVERIFY(b.available());
        QCOMPARE(b.kindName(), QStringLiteral("pair"));
        QCOMPARE(b.bindingId(), QStringLiteral("night-light"));
        QCOMPARE(b.temperature(), 4500);
        QVERIFY(std::abs(b.value2() - 2000.0 / 5500) < 1e-9);
        QCOMPARE(b.padTop(), QStringLiteral("brighter"));
        QCOMPARE(b.padLeft(), QStringLiteral("cool"));
        QCOMPARE(b.padRight(), QStringLiteral("warm"));
        const QVariantList presets = b.presets();
        QCOMPARE(presets.size(), 4);
        QCOMPARE(presets.at(1).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("Reading"));
        // Rule 2.16 (edition 5.13): a step is 5% of brightness or 100 K of warmth.
        QCOMPARE(b.step(), 0.05);
        QCOMPARE(NightLightBinding::temperatureFor(b.value2() + b.step2()), 4400);
        // Every preset lies on the 100 K grid.
        for (const QVariant &p : presets) {
            QCOMPARE(NightLightBinding::temperatureFor(p.toMap().value(QStringLiteral("value2")).toDouble()) % 100, 0);
        }
    }

    void warmthPreviewsAtOnceThenSaves()
    {
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, false, 1, 4500);
        NightLightBinding b;
        QTRY_VERIFY(b.nightLightPresent());
        QTRY_VERIFY(b.available());
        b.requestPair(b.value(), 0.6); // 3200 K
        QTRY_COMPARE(night.previews, QList<uint>{3200});
        QCOMPARE(b.temperature(), 3200);
        QVERIFY(std::abs(b.value2() - 0.6) < 1e-9);
        QCOMPARE(display.calls.size(), 0); // brightness untouched
        // Saved once the turning pauses, then the preview stops on KWin's reloaded value.
        QTRY_COMPARE(nightColor().readEntry("NightTemperature", 0), 3200);
        QTRY_COMPARE(night.stops, 1);
        QTRY_COMPARE(night.target, 3200u);
        QTRY_COMPARE(b.temperature(), 3200);
        QVERIFY(!nightColor().hasKey("DayTemperature"));
    }

    void fastTurningSavesOnce()
    {
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, false, 1, 4500);
        NightLightBinding b;
        QTRY_VERIFY(b.available());
        for (int t : {4300, 4000, 3700, 3400}) {
            b.requestPair(b.value(), NightLightBinding::warmthFor(t));
        }
        QTRY_COMPARE(night.previews.size(), 4);
        QTRY_COMPARE(night.stops, 1);
        QCOMPARE(nightColor().readEntry("NightTemperature", 0), 3400);
    }

    void byDayTheDayTemperatureIsSaved()
    {
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, true, 1, 6500);
        NightLightBinding b;
        QTRY_VERIFY(b.nightLightPresent());
        QTRY_VERIFY(b.available());
        b.requestPair(b.value(), 0.2);
        QTRY_COMPARE(nightColor().readEntry("DayTemperature", 0), 5400);
        QVERIFY(!nightColor().hasKey("NightTemperature"));
    }

    void whenOffWarmthTurnsItOnAlways()
    {
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(false, true, 1, 6500);
        NightLightBinding b;
        QTRY_VERIFY(b.nightLightPresent());
        QTRY_VERIFY(b.available());
        b.requestPair(b.value(), NightLightBinding::warmthFor(3700));
        QTRY_COMPARE(nightColor().readEntry("NightTemperature", 0), 3700);
        QCOMPARE(nightColor().readEntry("Active", false), true);
        QCOMPARE(nightColor().readEntry("Mode", QString()), QStringLiteral("Constant"));
        QTRY_COMPARE(b.temperature(), 3700);
    }

    void brightnessAndPresets()
    {
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, false, 1, 4500);
        display.calls.clear();
        NightLightBinding b;
        QTRY_VERIFY(b.nightLightPresent());
        QTRY_COMPARE(b.value(), 0.5);
        // "Evening" (0.6, 0.6): both at once.
        b.requestPair(0.6, 0.6);
        QTRY_COMPARE(display.calls, QList<int>{240});
        QTRY_COMPARE(night.previews, QList<uint>{3200});
        QTRY_COMPARE(b.value(), 0.6);
    }

    void brightnessNeverBelowTheFloor()
    {
        // Maintainer decision on CT-16: the pad's brightness axis stops at 5%.
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, false, 1, 4500);
        display.calls.clear();
        display.brightness = 200;
        NightLightBinding b;
        QTRY_VERIFY(b.nightLightPresent());
        QTRY_COMPARE(b.value(), 0.5);
        QCOMPARE(b.minimum(), 0.05);
        b.requestPair(0, b.value2());
        QTRY_COMPARE(display.calls, QList<int>{20});
        QTRY_COMPARE(b.value(), 0.05);
        QCOMPARE(b.valueText(), QStringLiteral("5%"));
        display.brightness = 200;
    }

    void warmthWithoutKWinIsRejected()
    {
        // Audits CT-08 and CT-18: with no KWin night light, warmth is refused
        // and the pad shows the value in use again; brightness still goes.
        if (realKWin()) {
            QSKIP("stand-ins only");
        }
        reset(true, false, 1, 4500);
        display.calls.clear();
        display.brightness = 200; // an earlier case leaves it elsewhere
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVERIFY(bus.unregisterService(QStringLiteral("org.kde.KWin.NightLight")));
        {
            NightLightBinding b;
            QTRY_VERIFY(b.available());
            QTRY_COMPARE(b.value(), 0.5);
            QVERIFY(!b.nightLightPresent());
            const double warmth = b.value2();
            QSignalSpy rejected(&b, &ValueBinding::rejected);
            b.requestPair(0.6, 0.6);
            QCOMPARE(rejected.count(), 1);
            QTRY_COMPARE(display.calls, QList<int>{240});
            QCOMPARE(b.value2(), warmth);
            QVERIFY(night.previews.isEmpty());
        }
        QVERIFY(bus.registerService(QStringLiteral("org.kde.KWin.NightLight")));
    }

    void againstARealKWin()
    {
        if (!realKWin()) {
            QSKIP("set TICKTOCK_REAL_NIGHTLIGHT=1 with a KWin on the session bus (tests/host/nightlight-real.sh)");
        }
        NightLightBinding b;
        QTRY_VERIFY_WITH_TIMEOUT(b.nightLightPresent(), 10000);
        QVERIFY(b.available()); // night light alone, without PowerDevil
        qInfo() << "KWin night light: temperature" << b.temperature();
        b.requestPair(b.value(), NightLightBinding::warmthFor(3700));
        QCOMPARE(b.temperature(), 3700);
        // Saved to kwinrc as the settings page saves; KWin reloads it.
        QTRY_COMPARE_WITH_TIMEOUT(nightColor().readEntry("NightTemperature", 0), 3700, 5000);
        QCOMPARE(nightColor().readEntry("Active", false), true);
        // KWin itself reports the new target (its property, not the binding's preview).
        const auto kwinTarget = [] {
            QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin.NightLight"), QStringLiteral("/org/kde/KWin/NightLight"),
                                                            QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
            m << QStringLiteral("org.kde.KWin.NightLight") << QStringLiteral("targetTemperature");
            const QDBusMessage r = QDBusConnection::sessionBus().call(m);
            return r.arguments().isEmpty() ? 0u : r.arguments().constFirst().value<QDBusVariant>().variant().toUInt();
        };
        QTRY_COMPARE_WITH_TIMEOUT(kwinTarget(), 3700u, 10000);
        qInfo() << "KWin's targetTemperature after reloading kwinrc:" << kwinTarget();
        QTRY_COMPARE_WITH_TIMEOUT(b.temperature(), 3700, 5000);
    }
};

QTEST_GUILESS_MAIN(NightLightTest)
#include "nightlight_test.moc"
