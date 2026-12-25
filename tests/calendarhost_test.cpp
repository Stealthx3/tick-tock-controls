// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The calendar in ControlHost and ControlLayer, with the real pie engine
// (control type `calendar`, tick-tock-pie-engine#135) and a stand-in calendar
// source: opened from its slice on today's month, the week from the locale's
// first day, driven by the calls PieInputArea makes, the source's holidays and
// events on its days, the aimed day's events in its place, Back.
//
// TICKTOCK_RENDERER_SNAPSHOT=<folder> keeps pictures of it.

#include <QLocale>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

class CalendarHostTest : public QObject
{
    Q_OBJECT

    QQmlEngine m_engine;
    std::unique_ptr<QObject> m_window;
    QObject *m_pie = nullptr;
    QObject *m_host = nullptr;
    QObject *m_source = nullptr;

    QObject *calendar() const
    {
        return m_host->property("calendar").value<QObject *>();
    }
    void call(const char *method)
    {
        QVERIFY(QMetaObject::invokeMethod(m_host, method));
    }
    void call(const char *method, int n)
    {
        QVERIFY(QMetaObject::invokeMethod(m_host, method, Q_ARG(int, n)));
    }
    void callReal(const char *method, qreal v)
    {
        QVERIFY(QMetaObject::invokeMethod(m_host, method, Q_ARG(qreal, v)));
    }
    void at(const char *method, QPointF p)
    {
        QVERIFY(QMetaObject::invokeMethod(m_host, method, Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y())));
    }
    void click(QPointF p)
    {
        at("pointerMoved", p);
        at("pointerPressed", p);
        at("pointerReleased", p);
    }
    /// A point of the calendar's geometry, as drawn.
    QPointF drawn(const char *name) const
    {
        return calendar()->property(name).toPointF() * m_host->property("shownScale").toDouble() + m_host->property("shownOffset").toPointF();
    }
    QVariantMap cell(const QString &iso) const
    {
        for (const QVariant &v : calendar()->property("cells").toList()) {
            if (v.toMap().value(u"date"_s).toString() == iso) {
                return v.toMap();
            }
        }
        return {};
    }
    QPointF cellAt(const QString &iso) const
    {
        const QVariantMap c = cell(iso);
        return QPointF(c.value(u"x"_s).toDouble(), c.value(u"y"_s).toDouble()) * m_host->property("shownScale").toDouble()
            + m_host->property("shownOffset").toPointF();
    }
    void open()
    {
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(m_window.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, 640), Q_ARG(QVariant, 400)));
        QVERIFY2(ok.toBool(), qPrintable(m_pie->property("lastError").toString()));
        QVERIFY(QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, 0)));
        QVERIFY(calendar());
        QCoreApplication::processEvents(); // the view
    }
    void shoot(const QString &name)
    {
        const QString dir = qEnvironmentVariable("TICKTOCK_RENDERER_SNAPSHOT");
        if (!dir.isEmpty()) {
            auto *w = qobject_cast<QQuickWindow *>(m_window.get());
            QMetaObject::invokeMethod(m_pie, "settleControl"); // the morph is over
            QTest::qWait(300);
            QVERIFY(w->grabWindow().save(u"%1/%2.png"_s.arg(dir, name)));
        }
    }
    /// Every edge anti-aliased (audit CT-01), as controlhost_test checks.
    static void checkEdges(QQuickItem *item, QStringList &faults)
    {
        const QByteArray cls = item->metaObject()->className();
        if (cls.startsWith("QQuickRectangle") && item->isVisible() && !item->antialiasing() && item->property("radius").toDouble() > 0) {
            faults << u"Rectangle in %1"_s.arg(QString::fromUtf8(item->parentItem()->metaObject()->className()));
        }
        if (cls.startsWith("QQuickShape")) {
            const QMetaObject *mo = item->metaObject();
            const QMetaEnum e = mo->enumerator(mo->indexOfEnumerator("RendererType"));
            if (item->property("preferredRendererType").toInt() != e.keyToValue("CurveRenderer")) {
                faults << u"Shape without the curve renderer in %1"_s.arg(QString::fromUtf8(item->parentItem()->metaObject()->className()));
            }
        }
        for (QQuickItem *child : item->childItems()) {
            checkEdges(child, faults);
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        // A fixed day, and a locale whose week starts on Sunday.
        qputenv("TICKTOCK_CALENDAR_TODAY", "2026-12-24");
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        for (const QString &p : QStringLiteral(EXTRA_QML_DIRS).split(u':', Qt::SkipEmptyParts)) {
            m_engine.addImportPath(p);
        }
        m_engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"org/ticktock/controls/"_s));
        QQmlComponent c(&m_engine, QUrl::fromLocalFile(QStringLiteral(HARNESS)));
        m_window.reset(c.create());
        QVERIFY2(m_window, qPrintable(c.errorString()));
        m_pie = m_window->property("pie").value<QObject *>();
        m_host = m_window->property("host").value<QObject *>();
        m_source = m_window->property("source").value<QObject *>();
        QVERIFY(QTest::qWaitForWindowExposed(qobject_cast<QQuickWindow *>(m_window.get())));
        // An engine before tick-tock-pie-engine#135 does not know the type: dimmed.
        QVariant ok;
        QMetaObject::invokeMethod(m_window.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, 640), Q_ARG(QVariant, 400));
        QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, 0));
        const bool known = m_host->property("controlActive").toBool();
        QMetaObject::invokeMethod(m_pie, "dismiss");
        if (!known) {
            QSKIP("the pie engine does not know the calendar control");
        }
    }
    void cleanup()
    {
        m_window.reset();
    }

    void opensOnTodaysMonth()
    {
        open();
        QCOMPARE(m_host->property("activeType").toString(), u"calendar"_s);
        QCOMPARE(calendar()->property("title").toString(), u"Calendar"_s);
        QCOMPARE(calendar()->property("monthTitle").toString(), u"December 2026"_s);
        // The week starts on the locale's day: Sunday here.
        QCOMPARE(calendar()->property("weekdays").toStringList().constFirst(), u"Sun"_s);
        QCOMPARE(calendar()->property("cells").toList().constFirst().toMap().value(u"date"_s).toString(), u"2026-11-29"_s);
        QVERIFY(cell(u"2026-12-24"_s).value(u"today"_s).toBool());
        QVERIFY(cell(u"2026-12-24"_s).value(u"aimed"_s).toBool());
        // The source was asked for the month, and given the slice's plugins.
        QCOMPARE(m_source->property("shown").toStringList().constLast(), u"2026-12-01"_s);
        QCOMPARE(m_source->property("plugins").toStringList(), (QStringList{u"holidaysevents"_s, u"pimevents"_s}));
        shoot(u"calendar-today"_s);
    }

    void holidaysAndEventsShowOnTheirDays()
    {
        open();
        const QVariantMap christmas = cell(u"2026-12-25"_s);
        QVERIFY(christmas.value(u"holiday"_s).toBool());
        QCOMPARE(christmas.value(u"events"_s).toInt(), 2);
        // A minor holiday (an eve) is no red-letter day, but has its dot.
        QVERIFY(!cell(u"2026-12-24"_s).value(u"holiday"_s).toBool());
        QCOMPARE(cell(u"2026-12-24"_s).value(u"events"_s).toInt(), 1);
        QCOMPARE(calendar()->property("summary").toString(), u"Christmas Eve"_s);
        // Right: the next day; its events under the grid.
        call("step2", 1);
        QCOMPARE(calendar()->property("summary").toString(), u"Christmas Day +1"_s);
        QVERIFY(calendar()->property("summaryHoliday").toBool());
        shoot(u"calendar-holiday"_s);
        // Enter: the day's events in place of the month.
        call("select");
        QVERIFY(calendar()->property("dayOpen").toBool());
        const QVariantList events = calendar()->property("dayEvents").toList();
        QCOMPARE(events.size(), 2);
        QCOMPARE(events.at(0).toMap().value(u"time"_s).toString(), u"All day"_s);
        QCOMPARE(events.at(1).toMap().value(u"title"_s).toString(), u"Dinner at home"_s);
        QVERIFY(events.at(1).toMap().value(u"time"_s).toString().startsWith(u"6:00"_s));
        QVERIFY(calendar()->property("aimedText").toString().contains(u"Christmas Day"_s));
        QTest::qWait(250);
        shoot(u"calendar-day"_s);
        // Back: to the month, then to the pie.
        call("back");
        QVERIFY(calendar() && !calendar()->property("dayOpen").toBool());
        call("back");
        QVERIFY(!calendar());
        QVERIFY(m_pie->property("open").toBool());
        QCOMPARE(m_pie->property("aimedIndex").toInt(), 0);
    }

    void everyInputTurnsMonths()
    {
        open();
        callReal("turn", 1); // the wheel, away: the month before
        QCOMPARE(calendar()->property("monthTitle").toString(), u"November 2026"_s);
        call("jump", -1); // Page Down: the month after
        QCOMPARE(calendar()->property("shownMonth").toInt(), 12);
        callReal("twist", 30); // clockwise
        QCOMPARE(calendar()->property("monthTitle").toString(), u"January 2027"_s);
        QVERIFY(cell(u"2027-01-01"_s).value(u"holiday"_s).toBool());
        call("step", 4); // Up four times: four weeks before, from 24 January
        QCOMPARE(calendar()->property("shownMonth").toInt(), 12);
        call("primaryAction"); // Space: today
        QVERIFY(cell(u"2026-12-24"_s).value(u"aimed"_s).toBool());
        // The buttons beside the month's name.
        click(drawn("nextCenter"));
        QCOMPARE(calendar()->property("shownMonth").toInt(), 1);
        click(drawn("previousCenter"));
        click(drawn("previousCenter"));
        QCOMPARE(calendar()->property("shownMonth").toInt(), 11);
        // A swipe to the left: the next month.
        const QPointF from = cellAt(u"2026-11-18"_s);
        at("pointerMoved", from);
        at("pointerPressed", from);
        at("pointerMoved", from - QPointF(60, 0));
        at("pointerReleased", from - QPointF(60, 0));
        QCOMPARE(calendar()->property("shownMonth").toInt(), 12);
        // A tap aims a day, a second shows it.
        click(cellAt(u"2026-12-31"_s));
        QVERIFY(cell(u"2026-12-31"_s).value(u"aimed"_s).toBool());
        QVERIFY(!calendar()->property("dayOpen").toBool());
        click(cellAt(u"2026-12-31"_s));
        QVERIFY(calendar()->property("dayOpen").toBool());
        // Back on its orbit closes it, from the day too.
        click(drawn("backCenter"));
        QVERIFY(!calendar()->property("dayOpen").toBool());
        click(drawn("backCenter"));
        QVERIFY(!calendar());
        QVERIFY(m_pie->property("open").toBool());
    }

    void withoutASourceTheMonthStays()
    {
        m_host->setProperty("calendarSource", QVariant::fromValue<QObject *>(nullptr));
        open();
        QVERIFY(!calendar()->property("hasEvents").toBool());
        QCOMPARE(cell(u"2026-12-25"_s).value(u"events"_s).toInt(), 0);
        QCOMPARE(calendar()->property("summary").toString(), u"Thursday 24"_s);
    }

    void everyEdgeIsAntiAliased()
    {
        open();
        call("select"); // the day's events too
        QTest::qWait(250);
        QStringList faults;
        checkEdges(m_window->property("layer").value<QQuickItem *>(), faults);
        QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u"; "_s)));
    }
};

QTEST_MAIN(CalendarHostTest)
#include "calendarhost_test.moc"
