// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The animation speed setting (src/host/settings/animationspeed.h): read from
// ~/.config/ticktockrc in a scratch config folder, never written.

#include "animationspeed.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QProcess>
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
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("fast")), 2.0 / 3);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("standard")), 1.0); // the half-speed look
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("slow")), 2.0); // an old stored slow: half speed
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("slower")), 2.0);
        QCOMPARE(AnimationSpeed::scaleFor(QStringLiteral("Slow ")), 2.0);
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

        write("Controls", "ControlsSpeed", QStringLiteral("medium")); // unknown: follows it too (CT-25)
        speed.reload();
        QCOMPARE(speed.speed(), QStringLiteral("slower"));
        QCOMPARE(speed.motionScale(), 2.0);

        speed.reload(); // unchanged: no signal
        QCOMPARE(changed.size(), 3);
    }

    void followsNotifiedWritesToTwoGroups_data()
    {
        QTest::addColumn<int>("gap");
        QTest::addColumn<bool>("tool");
        for (int gap : {0, 20, 300, 1000}) {
            QTest::addRow("KConfig, %d ms apart", gap) << gap << false;
            QTest::addRow("kwriteconfig6, %d ms apart", gap) << gap << true;
        }
    }

    void followsNotifiedWritesToTwoGroups()
    {
        // As another process sets them (kwriteconfig6, then its signal): AllEffects,
        // then the controls' own key, in quick succession (context pies' e2e
        // "motion-scale-faster" saw the second one missed).
        QFETCH(int, gap);
        QFETCH(bool, tool);
        const QString kwriteconfig = QStandardPaths::findExecutable(QStringLiteral("kwriteconfig6"));
        const QString gdbus = QStandardPaths::findExecutable(QStringLiteral("gdbus"));
        if (tool && (kwriteconfig.isEmpty() || gdbus.isEmpty())) {
            QSKIP("kwriteconfig6 or gdbus is not installed");
        }
        const auto notify = [&](const char *group, const char *key, const QString &value) {
            if (tool) {
                QCOMPARE(QProcess::execute(kwriteconfig,
                                           {QStringLiteral("--file"),
                                            QStringLiteral("ticktockrc"),
                                            QStringLiteral("--group"),
                                            QString::fromLatin1(group),
                                            QStringLiteral("--key"),
                                            QString::fromLatin1(key),
                                            value}),
                         0);
                // Not `kwriteconfig6 --notify`: it can exit before its signal
                // leaves (about 12 in 100 lost; tick-tock-timepiece, PR 76).
                QCOMPARE(QProcess::execute(gdbus,
                                           {QStringLiteral("emit"),
                                            QStringLiteral("--session"),
                                            QStringLiteral("--object-path"),
                                            QStringLiteral("/ticktockrc"),
                                            QStringLiteral("--signal"),
                                            QStringLiteral("org.kde.kconfig.notify.ConfigChanged"),
                                            QStringLiteral("{'%1': [b'%2']}").arg(QLatin1String(group), QLatin1String(key))}),
                         0);
                return;
            }
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig); // not this process's shared one
            KConfigGroup g(&other, QString::fromLatin1(group));
            g.writeEntry(key, value, KConfig::Notify);
            other.sync();
        };
        notify("Animation", "AllEffects", QStringLiteral("standard"));
        notify("Controls", "ControlsSpeed", QString());
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Controls")).deleteEntry("ControlsSpeed");
            other.sync();
        }
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 1.0);
        QTest::qWait(100); // the watcher's match rule
        notify("Animation", "AllEffects", QStringLiteral("slower"));
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 2.0, 3000);
        QTest::qWait(gap);
        notify("Controls", "ControlsSpeed", QStringLiteral("faster"));
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 0.5, 3000);
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Controls")).deleteEntry("ControlsSpeed");
            other.sync();
        }
    }

    void followsAWriteWithoutNotify()
    {
        // A missed notification (or one sent before this object listened):
        // the file itself still brings the change.
        AnimationSpeed speed;
        const double before = speed.motionScale();
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Controls")).writeEntry("ControlsSpeed", QStringLiteral("fast")); // no Notify
            other.sync();
        }
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 2.0 / 3, 3000);
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Controls")).deleteEntry("ControlsSpeed");
            other.sync();
        }
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), before, 3000);
    }

    void followsAllEffectsWithoutNotify()
    {
        // The shared key, as the Table's reduced-motion step writes it: a lost
        // `kwriteconfig6 --notify` (tick-tock-table PR 119) must still turn
        // the motion off, and back on.
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Controls")).deleteEntry("ControlsSpeed");
            other.group(QStringLiteral("Animation")).writeEntry("AllEffects", QStringLiteral("standard"));
            other.sync();
        }
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 1.0);
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Animation")).writeEntry("AllEffects", QStringLiteral("off")); // no Notify
            other.sync();
        }
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 0.0, 3000);
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Animation")).writeEntry("AllEffects", QStringLiteral("standard"));
            other.sync();
        }
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 1.0, 3000);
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
            QCOMPARE(speed.motionScale(), 2.0 / 3);
        }
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), before);
    }
};

QTEST_GUILESS_MAIN(AnimationSpeedTest)
#include "animationspeed_test.moc"
