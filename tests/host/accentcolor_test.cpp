// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The accent color binding, on a private session bus (dbus-run-session) and a
// private config folder. A stand-in for plasma-apply-colorscheme (this test
// program run with --fake-apply) writes kdeglobals as the tool would; the
// last case runs the real tool where it is installed.

#include "bindings/accentcolor.h"

#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <binding.h>

using ticktock::controls::Hsv;

namespace
{
QString configDir()
{
    return qEnvironmentVariable("XDG_CONFIG_HOME");
}

QString kdeglobals()
{
    return configDir() + QStringLiteral("/kdeglobals");
}

QStringList fakeCalls()
{
    QFile f(configDir() + QStringLiteral("/fake-calls"));
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

/// The stand-in tool: `--fake-apply [--slow] [--fail] --accent-color #rrggbb`.
int fakeApply(const QStringList &args)
{
    const QString color = args.value(args.indexOf(QStringLiteral("--accent-color")) + 1);
    if (args.contains(QStringLiteral("--fail"))) {
        return 1;
    }
    if (args.contains(QStringLiteral("--slow"))) {
        QThread::msleep(300);
    }
    QFile log(configDir() + QStringLiteral("/fake-calls"));
    if (log.open(QIODevice::Append)) {
        log.write(color.toUtf8() + '\n');
    }
    KSharedConfigPtr c = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::SimpleConfig);
    // Like plasma-apply-colorscheme: the scheme's colors, not the AccentColor setting.
    c->group(QStringLiteral("Colors:Selection")).writeEntry("BackgroundNormal", AccentColorBinding::colorEntry(QColor(color)), KConfig::Notify);
    c->sync();
    return 0;
}

void writeGlobals(const QString &text)
{
    QFile f(kdeglobals());
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(text.toUtf8());
}
} // namespace

class AccentColorTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<AccentColorBinding> make(bool slow = false)
    {
        auto b = std::make_unique<AccentColorBinding>();
        b->setApplyProgram(QCoreApplication::applicationFilePath());
        b->setApplyArguments(slow ? QStringList{QStringLiteral("--fake-apply"), QStringLiteral("--slow")} : QStringList{QStringLiteral("--fake-apply")});
        return b;
    }

private Q_SLOTS:
    void init()
    {
        QFile::remove(kdeglobals());
        QFile::remove(configDir() + QStringLiteral("/fake-calls"));
    }

    void readsTheAccentFromKdeglobals()
    {
        writeGlobals(QStringLiteral("[General]\nAccentColor=233,61,79\n[Colors:Selection]\nBackgroundNormal=61,174,233\n"));
        auto b = make();
        QVERIFY(b->available());
        QCOMPARE(b->kindName(), QStringLiteral("color"));
        QCOMPARE(b->bindingId(), QStringLiteral("accent-color"));
        QCOMPARE(b->qcolor().rgb(), QColor(233, 61, 79).rgb());
        QCOMPARE(QString::fromStdString(ticktock::controls::colorCode(b->color())), QStringLiteral("#E93D4F"));
        QVERIFY(!b->applying());
    }

    void withoutAnAccentTheSchemesSelectionStandsIn()
    {
        writeGlobals(QStringLiteral("[Colors:Selection]\nBackgroundNormal=61,174,233\n"));
        QCOMPARE(make()->qcolor().rgb(), QColor(61, 174, 233).rgb());
        // The Colors page's "default" accent is a transparent one.
        writeGlobals(QStringLiteral("[General]\nAccentColor=0,0,0,0\n[Colors:Selection]\nBackgroundNormal=1,2,3\n"));
        QCOMPARE(make()->qcolor().rgb(), QColor(1, 2, 3).rgb());
    }

    void aRequestRunsTheToolAndIsConfirmed()
    {
        writeGlobals(QStringLiteral("[General]\naccentColorFromWallpaper=true\n"));
        auto b = make();
        QSignalSpy changed(b.get(), &ValueBinding::changed);
        const Hsv wanted{120.4, 0.55, 0.7};
        b->requestColor(wanted);
        QVERIFY(b->applying());
        QTRY_VERIFY(!b->applying());
        QCOMPARE(fakeCalls(), QStringList{ValueBinding::toQColor(wanted).name()});
        // Confirmed as asked for, not rounded to 8 bits a channel.
        QCOMPARE(b->color(), wanted);
        // The wallpaper's accent is turned off, as a custom color on the Colors page does.
        KSharedConfigPtr c = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::SimpleConfig);
        c->reparseConfiguration();
        QCOMPARE(c->group(QStringLiteral("General")).readEntry("accentColorFromWallpaper", true), false);
        // The setting is stored, as the Colors page stores it.
        QCOMPARE(AccentColorBinding::readColor(c->group(QStringLiteral("General")), "AccentColor").rgb(), ValueBinding::toQColor(wanted).rgb());
    }

    void aFailedToolLeavesTheWallpapersAccentOn()
    {
        // Audit CT-19: the wallpaper's accent goes off only with a custom
        // color that was applied.
        writeGlobals(QStringLiteral("[General]\naccentColorFromWallpaper=true\n"));
        auto b = make();
        b->setApplyArguments({QStringLiteral("--fake-apply"), QStringLiteral("--fail")});
        QSignalSpy rejected(b.get(), &ValueBinding::rejected);
        b->requestColor(Hsv{120, 0.5, 0.7});
        QTRY_VERIFY(!b->applying());
        QCOMPARE(rejected.count(), 1); // audit CT-08: the wheel shows the color in use again
        KSharedConfigPtr c = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::SimpleConfig);
        c->reparseConfiguration();
        QCOMPARE(c->group(QStringLiteral("General")).readEntry("accentColorFromWallpaper", false), true);
    }

    void fastRequestsAreCoalesced()
    {
        auto b = make(true);
        b->requestColor(QColor(10, 0, 0));
        b->requestColor(QColor(20, 0, 0));
        b->requestColor(QColor(30, 0, 0));
        b->requestColor(QColor(40, 0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(!b->applying() && fakeCalls().size() == 2, 5000);
        QCOMPARE(fakeCalls(), (QStringList{QStringLiteral("#0a0000"), QStringLiteral("#280000")}));
        QCOMPARE(b->qcolor().rgb(), QColor(40, 0, 0).rgb());
    }

    void changesFromElsewhereShowLive()
    {
        writeGlobals(QStringLiteral("[General]\nAccentColor=1,1,1\n"));
        auto b = make();
        QSignalSpy changed(b.get(), &ValueBinding::changed);
        // System Settings writes with Notify.
        {
            KSharedConfigPtr c = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::SimpleConfig);
            c->reparseConfiguration();
            c->group(QStringLiteral("General")).writeEntry("AccentColor", AccentColorBinding::colorEntry(QColor(200, 100, 50)), KConfig::Notify);
            c->sync();
        }
        QTRY_COMPARE(b->qcolor().rgb(), QColor(200, 100, 50).rgb());
        // Another tool writes the file and announces PaletteChanged.
        writeGlobals(QStringLiteral("[General]\nAccentColor=9,8,7\n"));
        QDBusMessage m = QDBusMessage::createSignal(QStringLiteral("/KGlobalSettings"), QStringLiteral("org.kde.KGlobalSettings"), QStringLiteral("notifyChange"));
        m.setArguments({0, 0});
        QDBusConnection::sessionBus().send(m);
        QTRY_COMPARE(b->qcolor().rgb(), QColor(9, 8, 7).rgb());
    }

    void aChangeWithoutANotificationShowsToo()
    {
        // `kwriteconfig6 --notify` can exit before its signal leaves, and a
        // plain write sends none: the file itself still brings the change.
        writeGlobals(QStringLiteral("[General]\nAccentColor=1,1,1\n"));
        auto b = make();
        QCOMPARE(b->qcolor().rgb(), QColor(1, 1, 1).rgb());
        {
            KConfig other(QStringLiteral("kdeglobals"), KConfig::SimpleConfig); // no Notify
            other.group(QStringLiteral("General")).writeEntry("AccentColor", AccentColorBinding::colorEntry(QColor(12, 34, 56)));
            other.sync();
        }
        QTRY_COMPARE_WITH_TIMEOUT(b->qcolor().rgb(), QColor(12, 34, 56).rgb(), 3000);
        writeGlobals(QStringLiteral("[General]\nAccentColor=7,8,9\n"));
        QTRY_COMPARE_WITH_TIMEOUT(b->qcolor().rgb(), QColor(7, 8, 9).rgb(), 3000);
    }

    void withoutTheToolItIsUnavailable()
    {
        AccentColorBinding b;
        b.setApplyProgram(QStringLiteral("/nonexistent/plasma-apply-colorscheme"));
        QVERIFY(!b.available());
        b.requestColor(QColor(1, 2, 3)); // ignored
        QVERIFY(!b.applying());
    }

    void theRealToolWhereInstalled()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("plasma-apply-colorscheme")).isEmpty()) {
            QSKIP("plasma-apply-colorscheme is not installed");
        }
        AccentColorBinding b;
        QVERIFY(b.available());
        b.requestColor(QColor(233, 61, 79));
        QTRY_VERIFY_WITH_TIMEOUT(!b.applying(), 20000);
        QCOMPARE(b.qcolor().rgb(), QColor(233, 61, 79).rgb());
        KSharedConfigPtr c = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::SimpleConfig);
        c->reparseConfiguration();
        QCOMPARE(AccentColorBinding::readColor(c->group(QStringLiteral("General")), "AccentColor"), QColor(233, 61, 79));
        // The scheme was applied with it: the selection is accent-colored.
        const QColor selection = AccentColorBinding::readColor(c->group(QStringLiteral("Colors:Selection")), "BackgroundNormal");
        QVERIFY(selection.isValid());
        QVERIFY2(selection.red() > selection.blue(), qPrintable(selection.name()));
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir dir;
    if (qEnvironmentVariableIsEmpty("TICKTOCK_ACCENT_TEST_CHILD")) {
        // A private config folder for the test and the tools it runs.
        qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
        qputenv("TICKTOCK_ACCENT_TEST_CHILD", "1");
    }
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.value(1) == QLatin1String("--fake-apply")) {
        return fakeApply(args);
    }
    AccentColorTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "accentcolor_test.moc"
