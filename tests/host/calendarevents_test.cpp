// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PlasmaCalendarEvents (src/host/calendar): the calendar control's holidays
// and events from Plasma's own calendar module and plugins, as the Digital
// Clock shows them. With a holiday region set, Christmas Day is a holiday;
// plugins that are not installed are left out; without Plasma's calendar
// module (a Plasma-free desktop) it says so and gives no events. Skipped
// where plasma-workspace's calendar module is not installed.

#include <QFile>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

class CalendarEventsTest : public QObject
{
    Q_OBJECT

    QQmlEngine m_engine;
    std::unique_ptr<QObject> m_source;

    QVariantList eventsOn(int y, int m, int d)
    {
        QVariant answer;
        QMetaObject::invokeMethod(m_source.get(), "eventsOn", Q_RETURN_ARG(QVariant, answer), Q_ARG(QVariant, y), Q_ARG(QVariant, m), Q_ARG(QVariant, d));
        return answer.value<QJSValue>().toVariant().toList();
    }

private Q_SLOTS:
    void initTestCase()
    {
        m_engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
    }
    void init()
    {
        // As the Timepiece's e2e run does: no QML warning at all (a binding
        // loop in making and wiring Plasma's objects was one).
        QTest::failOnWarning(QRegularExpression(u"PlasmaCalendarEvents|Binding loop"_s));
        QQmlComponent c(&m_engine);
        c.setData("import org.ticktock.controls.desktop\nPlasmaCalendarEvents { plugins: [\"/somewhere/holidaysevents.so\", \"no-such-plugin\"] }\n", QUrl());
        m_source.reset(c.create());
        QVERIFY2(m_source, qPrintable(c.errorString()));
        if (!m_source->property("available").toBool()) {
            QSKIP("Plasma's calendar module (org.kde.plasma.workspace.calendar) is not installed");
        }
    }

    void christmasIsAHoliday()
    {
        QVERIFY(QMetaObject::invokeMethod(m_source.get(), "show", Q_ARG(QVariant, 2026), Q_ARG(QVariant, 12)));
        QTRY_VERIFY_WITH_TIMEOUT(!eventsOn(2026, 12, 25).isEmpty(), 5000);
        const QVariantList events = eventsOn(2026, 12, 25);
        bool christmas = false;
        for (const QVariant &v : events) {
            const QVariantMap e = v.toMap();
            christmas = christmas || (e.value(u"holiday"_s).toBool() && e.value(u"title"_s).toString().contains(u"Christmas"_s) && e.value(u"allDay"_s).toBool());
        }
        QVERIFY2(christmas, qPrintable(QVariant(events).toString()));
        QVERIFY(eventsOn(2026, 12, 9).isEmpty());
    }

    void onlyInstalledPluginsAreLoaded()
    {
        const QObject *plasma = m_source->property("plasma").value<QObject *>();
        QVERIFY(plasma);
        const QObject *manager = plasma->property("manager").value<QObject *>();
        QCOMPARE(manager->property("enabledPlugins").toStringList(), QStringList{u"holidaysevents"_s});
        // The host sets them after making it, as the Timepiece does.
        m_source->setProperty("plugins", QStringList{u"holidaysevents"_s, u"pimevents"_s});
        QCOMPARE(manager->property("enabledPlugins").toStringList(), QStringList{u"holidaysevents"_s});
        // The slice's plugins do not override the host's.
        QMetaObject::invokeMethod(m_source.get(), "usePlugins", Q_ARG(QVariant, QStringList{u"pimevents"_s}));
        QCOMPARE(manager->property("enabledPlugins").toStringList(), QStringList{u"holidaysevents"_s});
    }
};

int main(int argc, char **argv)
{
    // A holiday region of its own, before anything reads the configuration.
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME", config.path().toLocal8Bit());
    QFile regions(config.filePath(u"plasma_calendar_holiday_regions"_s));
    if (!regions.open(QIODevice::WriteOnly) || regions.write("[General]\nselectedRegions=us_en-us\n") < 0) {
        return 1;
    }
    regions.close();
    QGuiApplication app(argc, argv);
    CalendarEventsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "calendarevents_test.moc"
