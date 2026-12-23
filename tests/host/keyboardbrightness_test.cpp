// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The keyboard backlight binding against a stand-in for PowerDevil's
// KeyboardBrightnessControl action, on a private session bus
// (dbus-run-session).

#include "bindings/keyboardbrightness.h"

#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusError>
#include <QTest>

namespace
{
const QString service = QStringLiteral("org.kde.Solid.PowerManagement");
const QString path = QStringLiteral("/org/kde/Solid/PowerManagement/Actions/KeyboardBrightnessControl");
}

class FakeKeyboard : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.Solid.PowerManagement.Actions.KeyboardBrightnessControl")

public:
    int max = 3;
    int level = 1;
    bool refuse = false;
    QList<int> calls;

public Q_SLOTS:
    int keyboardBrightness()
    {
        return level;
    }
    int keyboardBrightnessMax()
    {
        return max;
    }
    void setKeyboardBrightnessSilent(int value)
    {
        if (refuse) {
            sendErrorReply(QDBusError::Failed, QStringLiteral("refused"));
            return;
        }
        calls << value;
        level = value;
        Q_EMIT keyboardBrightnessChanged(value);
    }

Q_SIGNALS:
    void keyboardBrightnessChanged(int value);
    void keyboardBrightnessMaxChanged(int value);
};

class KeyboardBrightnessTest : public QObject
{
    Q_OBJECT

    FakeKeyboard keyboard;

private Q_SLOTS:
    void initTestCase()
    {
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVERIFY2(bus.isConnected(), "no session bus: run under dbus-run-session");
        QVERIFY(bus.registerObject(path, &keyboard, QDBusConnection::ExportAllContents));
    }

    void unavailableWithoutPowerDevil()
    {
        KeyboardBrightnessBinding b;
        QTest::qWait(200);
        QVERIFY(!b.available());
        QCOMPARE(b.bindingId(), QStringLiteral("keyboard-brightness"));
    }

    void turnsTheBacklightByItsLevels()
    {
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        KeyboardBrightnessBinding b;
        QTRY_VERIFY(b.available());
        QCOMPARE(b.value(), 1.0 / 3);
        QCOMPARE(b.description().step, 1.0 / 3); // one tick, one level
        // One tick up (the dial asks for one step more) is the next level.
        b.request(b.value() + b.description().step);
        QTRY_COMPARE(keyboard.calls, QList<int>{2});
        QTRY_COMPARE(b.value(), 2.0 / 3);
        // Off is allowed: the keyboard may go dark.
        b.request(0);
        QTRY_COMPARE(keyboard.calls.last(), 0);
        QTRY_COMPARE(b.value(), 0.0);
        // A change from elsewhere (the backlight key).
        Q_EMIT keyboard.keyboardBrightnessChanged(3);
        QTRY_COMPARE(b.value(), 1.0);
        // A keyboard with more levels.
        keyboard.max = 10;
        Q_EMIT keyboard.keyboardBrightnessMaxChanged(10);
        QTRY_COMPARE(b.description().step, 0.1);
        QVERIFY(QDBusConnection::sessionBus().unregisterService(service));
        QTRY_VERIFY(!b.available());
        keyboard.max = 3;
        keyboard.level = 1;
        keyboard.calls.clear();
    }

    void aRefusedRequestIsRejected()
    {
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        keyboard.refuse = true;
        {
            KeyboardBrightnessBinding b;
            QTRY_VERIFY(b.available());
            const double before = b.value();
            b.request(1.0);
            QTest::qWait(300);
            QCOMPARE(b.value(), before); // shows the keyboard's level again
        }
        keyboard.refuse = false;
        QVERIFY(QDBusConnection::sessionBus().unregisterService(service));
    }
};

QTEST_GUILESS_MAIN(KeyboardBrightnessTest)
#include "keyboardbrightness_test.moc"
