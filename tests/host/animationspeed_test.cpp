// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The animation speed setting (src/host/settings/animationspeed.h): read from
// ~/.config/ticktockrc and Plasma's kdeglobals in a scratch config folder,
// never written.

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
    QTemporaryDir noDirs; ///< An empty XDG_CONFIG_DIRS: no /etc/xdg kdeglobals in the cascade.

    /// Plasma's key, written as another process would (no Notify unless asked).
    static void plasma(const QString &factor, bool notify = false)
    {
        KConfig other(QStringLiteral("kdeglobals"), KConfig::SimpleConfig);
        KConfigGroup g = other.group(QStringLiteral("KDE"));
        if (factor.isNull()) {
            g.deleteEntry("AnimationDurationFactor", notify ? KConfig::Notify : KConfig::Normal);
        } else {
            g.writeEntry("AnimationDurationFactor", factor, notify ? KConfig::Notify : KConfig::Normal);
        }
        other.sync();
    }

    static void moved(bool value)
    {
        KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
        other.group(QStringLiteral("Animation")).writeEntry("MovedToPlasma", value);
        other.sync();
    }

    void clean()
    {
        plasma(QString());
        moved(false);
        write("Animation", "AllEffects", QString());
        write("Controls", "ControlsSpeed", QString());
    }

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
        QVERIFY(noDirs.isValid());
        qputenv("XDG_CONFIG_HOME", home.path().toLocal8Bit());
        qputenv("XDG_CONFIG_DIRS", noDirs.path().toLocal8Bit());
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

    void plasmaKeyWinsWhenSet()
    {
        clean();
        write("Animation", "AllEffects", QStringLiteral("slower"));
        plasma(QStringLiteral("0.5"));
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 0.5); // Plasma's key beats AllEffects (not moved)
        QCOMPARE(speed.speed(), QStringLiteral("faster"));
        plasma(QStringLiteral("3")); // more than any step: the exact factor
        speed.reload();
        QCOMPARE(speed.motionScale(), 3.0);
        QCOMPARE(speed.speed(), QStringLiteral("slower"));
        plasma(QStringLiteral("0")); // instant
        speed.reload();
        QCOMPARE(speed.motionScale(), 0.0);
        QCOMPARE(speed.speed(), QStringLiteral("off"));
        plasma(QStringLiteral("-1")); // negative reads as 0
        speed.reload();
        QCOMPARE(speed.motionScale(), 0.0);
        plasma(QStringLiteral("1")); // set to standard: still Plasma's, not AllEffects
        speed.reload();
        QCOMPARE(speed.motionScale(), 1.0);
        clean();
    }

    void allEffectsHonouredOnlyBeforeMovedToPlasma()
    {
        clean();
        write("Animation", "AllEffects", QStringLiteral("slower"));
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 2.0); // Plasma's key absent, not moved
        moved(true);
        speed.reload();
        QCOMPARE(speed.motionScale(), 1.0); // ignored after MovedToPlasma
        QCOMPARE(speed.speed(), QStringLiteral("standard"));
        plasma(QStringLiteral("0.5"));
        speed.reload();
        QCOMPARE(speed.motionScale(), 0.5); // Plasma's key still read
        plasma(QString());
        speed.reload();
        QCOMPARE(speed.motionScale(), 1.0); // the KCM deletes its key at 1x: AllEffects stays ignored
        moved(false);
        speed.reload();
        QCOMPARE(speed.motionScale(), 2.0);
        clean();
    }

    void controlsSpeedStillWinsOverPlasma()
    {
        clean();
        plasma(QStringLiteral("2"));
        write("Controls", "ControlsSpeed", QStringLiteral("faster"));
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 0.5);
        write("Controls", "ControlsSpeed", QStringLiteral("medium")); // unknown: follows Plasma's
        speed.reload();
        QCOMPARE(speed.motionScale(), 2.0);
        clean();
    }

    void neverWritesKdeglobals()
    {
        clean();
        plasma(QStringLiteral("2"));
        write("Animation", "AllEffects", QStringLiteral("fast"));
        const auto read = [this](const char *name) {
            QFile f(home.path() + QLatin1Char('/') + QLatin1String(name));
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        const QByteArray globals = read("kdeglobals");
        const QByteArray rc = read("ticktockrc");
        QVERIFY(!globals.isEmpty());
        {
            AnimationSpeed speed;
            QCOMPARE(speed.motionScale(), 2.0);
        }
        QCOMPARE(read("kdeglobals"), globals);
        QCOMPARE(read("ticktockrc"), rc);
        clean();
    }

    void followsPlasmaLive_data()
    {
        QTest::addColumn<bool>("notify");
        QTest::addRow("with Notify") << true;
        QTest::addRow("without Notify") << false;
    }

    void followsPlasmaLive()
    {
        QFETCH(bool, notify);
        clean();
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 1.0);
        QTest::qWait(100); // the watcher's match rule
        QSignalSpy changed(&speed, &AnimationSpeed::changed);
        plasma(QStringLiteral("2"), notify);
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 2.0, 3000);
        plasma(QStringLiteral("0.5"), notify);
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 0.5, 3000);
        plasma(QString(), notify); // the KCM's 1x: the key goes away
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 1.0, 3000);
        QVERIFY(changed.size() >= 3);
        clean();
    }

    void followsMovedToPlasmaLive()
    {
        clean();
        write("Animation", "AllEffects", QStringLiteral("slower"));
        AnimationSpeed speed;
        QCOMPARE(speed.motionScale(), 2.0);
        QTest::qWait(100);
        {
            KConfig other(QStringLiteral("ticktockrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("Animation")).writeEntry("MovedToPlasma", true, KConfig::Notify);
            other.sync();
        }
        QTRY_COMPARE_WITH_TIMEOUT(speed.motionScale(), 1.0, 3000);
        clean();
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
