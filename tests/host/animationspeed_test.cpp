// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The animation speed setting (src/host/settings/animationspeed.h): read from
// ~/.config/ticktockrc in a scratch config folder, never written.

#include "animationspeed.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class AnimationSpeedTest : public QObject
{
    Q_OBJECT

    QTemporaryDir home;

    void write(const char *group, const char *key, const QString &value)
    {
        KConfigGroup g(KSharedConfig::openConfig(QStringLiteral("ticktockrc")), QString::fromLatin1(group));
        if (value.isNull()) {
            g.deleteEntry(key);
        } else {
            g.writeEntry(key, value);
        }
        g.sync();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(home.isValid());
        qputenv("XDG_CONFIG_HOME", home.path().toLocal8Bit());
        QStandardPaths::setTestModeEnabled(false);
    }

    void scales()
    {
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("off")), 0.0);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("faster")), 0.5);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("fast")), 0.75);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("standard")), 1.0); // the half-speed look
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("slow")), 1.5);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("slower")), 2.0);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("Slow ")), 1.5);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("warp")), 1.0); // unknown: standard
    }

    void readsAllEffectsAndItsOwnOverride()
    {
        AnimationSpeed speed;
        QCOMPARE(speed.speed(), QStringLiteral("standard")); // no file: the default
        QCOMPARE(speed.motionScale(), 1.0);
        QSignalSpy changed(&speed, &AnimationSpeed::changed);

        write("Animation", "AllEffects", QStringLiteral("slower"));
        speed.reload();
        QCOMPARE(speed.motionScale(), 2.0);
        QCOMPARE(changed.size(), 1);

        write("Controls", "ControlsSpeed", QStringLiteral("off")); // its own key wins
        speed.reload();
        QCOMPARE(speed.speed(), QStringLiteral("off"));
        QCOMPARE(speed.motionScale(), 0.0);

        write("Controls", "ControlsSpeed", QString()); // absent: follows AllEffects
        speed.reload();
        QCOMPARE(speed.speed(), QStringLiteral("slower"));

        speed.reload(); // unchanged: no signal
        QCOMPARE(changed.size(), 3);
    }

    void neverWritesAnimation()
    {
        write("Animation", "AllEffects", QStringLiteral("fast"));
        const QString file = home.path() + QStringLiteral("/ticktockrc");
        QFile f(file);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray before = f.readAll();
        f.close();
        {
            AnimationSpeed speed;
            QCOMPARE(speed.motionScale(), 0.75);
        }
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), before);
    }
};

QTEST_GUILESS_MAIN(AnimationSpeedTest)
#include "animationspeed_test.moc"
