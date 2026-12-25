// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The calendar (the Timepiece's Calendar slice; the maintainer, 2026-12-22):
// six weeks of a month from the locale's first weekday, today aimed when it
// opens; keys move the aim by a day or a week and the month follows; the
// wheel, Page Up and Down, a twist, a swipe and the rim's reel turn months;
// a tap aims a day, a tap on the aimed day shows its events; Back.

#include "calendar.h"

#include <QTest>

#include <vector>

using namespace ticktock::controls;

namespace
{
const Point centre{600, 500};
const Date christmasEve{2026, 12, 24};

struct Cal {
    CalendarModel model;
    std::vector<int> ticks;
    int months = 0;
    explicit Cal(Date today = christmasEve, int first = 1)
        : model(today, first)
    {
        model.setGeometry(centre, 48, 150, 1);
        model.ticked = [this](int d) {
            ticks.push_back(d);
        };
        model.monthChanged = [this] {
            ++months;
        };
    }
    void tap(Point p)
    {
        model.press(p);
        model.release(p);
    }
};
} // namespace

class CalendarTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void dates()
    {
        QCOMPARE(weekday({1970, 1, 1}), 4); // a Thursday
        QCOMPARE(weekday(christmasEve), 4);
        QCOMPARE(weekday({2000, 2, 29}), 2);
        QCOMPARE(daysInMonth(2028, 2), 29);
        QCOMPARE(daysInMonth(2100, 2), 28);
        QCOMPARE(daysInMonth(2000, 2), 29);
        QVERIFY((addDays({2026, 12, 31}, 1) == Date{2027, 1, 1}));
        QVERIFY((addDays({2027, 3, 1}, -1) == Date{2027, 2, 28}));
        // A month later keeps the day, held to a shorter month.
        QVERIFY((addMonths({2027, 1, 31}, 1) == Date{2027, 2, 28}));
        QVERIFY((addMonths({2027, 1, 15}, -1) == Date{2026, 12, 15}));
        QVERIFY((addMonths({2027, 1, 15}, -13) == Date{2025, 12, 15}));
    }

    void opensOnTodaysMonth()
    {
        Cal c;
        QCOMPARE(c.model.shownYear(), 2026);
        QCOMPARE(c.model.shownMonth(), 12);
        QVERIFY(c.model.aimed() == christmasEve);
        QVERIFY(!c.model.dayOpen());
    }

    void theWeekStartsOnTheLocalesDay()
    {
        // December 2026 begins on a Tuesday.
        Cal monday(christmasEve, 1);
        QCOMPARE(monday.model.columnWeekday(0), 1);
        QVERIFY((monday.model.cellDate(0) == Date{2026, 11, 30}));
        QVERIFY((monday.model.cellDate(1) == Date{2026, 12, 1}));
        QVERIFY(!monday.model.inShownMonth(0));
        QVERIFY(monday.model.inShownMonth(1));
        Cal sunday(christmasEve, 7);
        QCOMPARE(sunday.model.columnWeekday(0), 7);
        QCOMPARE(sunday.model.columnWeekday(6), 6);
        QVERIFY((sunday.model.cellDate(0) == Date{2026, 11, 29}));
        QVERIFY((sunday.model.cellDate(2) == Date{2026, 12, 1}));
        QCOMPARE(*sunday.model.cellOf(christmasEve), 2 + 23);
        // Six weeks always: the last cell is in January.
        QVERIFY((sunday.model.cellDate(CalendarModel::cells - 1) == Date{2027, 1, 9}));
        QVERIFY(!sunday.model.cellOf({2027, 1, 10}));
    }

    void theGridFitsTheDisc()
    {
        Cal c;
        auto &m = c.model;
        for (const int i : {0, 6, 35, 41}) {
            const Point p = m.cellCenter(i);
            QVERIFY2(distance(p, centre) < 150, qPrintable(QString::number(i)));
        }
        // The title over the weekday names, the summary under the last week,
        // both inside the disc.
        QVERIFY(m.titleCenter().y < m.headerCenter(0).y);
        QVERIFY(m.titleCenter().y > centre.y - 150);
        QVERIFY(m.summaryCenter().y > m.cellCenter(41).y);
        QVERIFY(m.summaryCenter().y < centre.y + 150);
        QVERIFY(m.previousCenter().x < centre.x && m.nextCenter().x > centre.x);
        QVERIFY(distance(m.previousCenter(), centre) + m.buttonRadius() < 150);
        // Beside the grid, not over it.
        QVERIFY(m.previousCenter().x + m.buttonRadius() < m.cellCenter(0).x - m.cellWidth() / 2);
        QVERIFY(m.buttonRadius() >= 12);
        // A day is a comfortable target at zoom 1 (rule 2.4's 32 px, about).
        QVERIFY(m.cellWidth() >= 30);
        // Zoom grows it all.
        m.setGeometry(centre, 72, 225, 1.5);
        QVERIFY(m.cellWidth() >= 45);
    }

    void partsUnderThePointer()
    {
        Cal c;
        auto &m = c.model;
        int cell = -1;
        QCOMPARE(m.partAt(m.cellCenter(10), &cell), CalendarModel::Part::Day);
        QCOMPARE(cell, 10);
        QCOMPARE(m.partAt(m.previousCenter()), CalendarModel::Part::Previous);
        QCOMPARE(m.partAt(m.nextCenter()), CalendarModel::Part::Next);
        QCOMPARE(m.partAt(m.backCenter()), CalendarModel::Part::Back);
        QCOMPARE(m.partAt(pointAt(centre, 90, 160)), CalendarModel::Part::Rim);
        QCOMPARE(m.partAt(pointAt(centre, 90, 200)), CalendarModel::Part::None);
    }

    void keysMoveTheAimAndTheMonthFollows()
    {
        Cal c;
        c.model.step2(1); // Right: the next day
        QVERIFY((c.model.aimed() == Date{2026, 12, 25}));
        c.model.step(1); // Up: a week before
        QVERIFY((c.model.aimed() == Date{2026, 12, 18}));
        c.model.step(-2); // Down twice: into January
        QVERIFY((c.model.aimed() == Date{2027, 1, 1}));
        QCOMPARE(c.model.shownMonth(), 1);
        QCOMPARE(c.model.shownYear(), 2027);
        QCOMPARE(c.months, 1);
        QCOMPARE(c.ticks, (std::vector<int>{1, -1, 1}));
        c.model.step2(-1);
        QCOMPARE(c.model.shownMonth(), 12);
    }

    void theWheelAndPagesTurnMonths()
    {
        Cal c;
        c.model.turn(1); // away: the month before
        QCOMPARE(c.model.shownMonth(), 11);
        QVERIFY((c.model.aimed() == Date{2026, 11, 24}));
        c.model.turn(-0.5);
        QCOMPARE(c.model.shownMonth(), 11); // half a notch waits
        c.model.turn(-0.5);
        QCOMPARE(c.model.shownMonth(), 12);
        c.model.jump(-1); // Page Down: the month after
        QCOMPARE(c.model.shownMonth(), 1);
        QCOMPARE(c.model.shownYear(), 2027);
        c.model.jump(2);
        QCOMPARE(c.model.shownMonth(), 11);
        QCOMPARE(c.model.shownYear(), 2026);
        QCOMPARE(c.ticks, (std::vector<int>{-1, 1, 1, -1, -1}));
        QCOMPARE(c.months, 4);
    }

    void aTwistTurnsAMonthPer30Degrees()
    {
        Cal c;
        c.model.twist(20);
        QCOMPARE(c.model.shownMonth(), 12);
        c.model.twist(15);
        QCOMPARE(c.model.shownMonth(), 1);
        c.model.twist(-65);
        QCOMPARE(c.model.shownMonth(), 11);
    }

    void aTapAimsADayAndASecondShowsIt()
    {
        Cal c;
        auto &m = c.model;
        const int christmas = *m.cellOf({2026, 12, 25});
        c.tap(m.cellCenter(christmas));
        QVERIFY((m.aimed() == Date{2026, 12, 25}));
        QVERIFY(!m.dayOpen());
        m.press(m.cellCenter(christmas));
        QCOMPARE(m.release(m.cellCenter(christmas)), CalendarModel::Outcome::Pick);
        QVERIFY(m.dayOpen());
        // A tap on its events returns to the month.
        c.tap(centre);
        QVERIFY(!m.dayOpen());
        // Enter does the same as the second tap.
        m.toggleDay();
        QVERIFY(m.dayOpen());
        m.toggleDay();
        QVERIFY(!m.dayOpen());
        // A day of the month after: aimed, and its month shown.
        c.tap(m.cellCenter(CalendarModel::cells - 1));
        QCOMPARE(m.shownMonth(), 1);
    }

    void aPressThatMovesOffItsDayPicksNothing()
    {
        Cal c;
        auto &m = c.model;
        m.press(m.cellCenter(10));
        QCOMPARE(m.release(m.cellCenter(11)), CalendarModel::Outcome::None);
        QVERIFY(m.aimed() == christmasEve);
    }

    void theButtonsTurnMonths()
    {
        Cal c;
        auto &m = c.model;
        m.press(m.nextCenter());
        QCOMPARE(m.release(m.nextCenter()), CalendarModel::Outcome::Month);
        QCOMPARE(m.shownMonth(), 1);
        c.tap(m.previousCenter());
        c.tap(m.previousCenter());
        QCOMPARE(m.shownMonth(), 11);
        m.press(m.backCenter());
        QCOMPARE(m.release(m.backCenter()), CalendarModel::Outcome::Back);
    }

    void aSwipeTurnsOneMonth()
    {
        Cal c;
        auto &m = c.model;
        const Point from = m.cellCenter(17);
        m.press(from);
        m.move({from.x - 20, from.y});
        QCOMPARE(m.shownMonth(), 12); // not far enough yet
        m.move({from.x - 40, from.y});
        QCOMPARE(m.shownMonth(), 1); // to the left: the next month
        m.move({from.x - 120, from.y});
        QCOMPARE(m.shownMonth(), 1); // once a press
        QCOMPARE(m.release({from.x - 120, from.y}), CalendarModel::Outcome::Month);
        QVERIFY((m.aimed() == Date{2027, 1, 24})); // no day was picked
        m.press(from);
        m.move({from.x, from.y + 50}); // down: the month before
        m.release({from.x, from.y + 50});
        QCOMPARE(m.shownMonth(), 12);
    }

    void theRimIsAReel()
    {
        Cal c;
        auto &m = c.model;
        m.press(pointAt(centre, 0, 160));
        QCOMPARE(m.pressedPart(), CalendarModel::Part::Rim);
        m.move(pointAt(centre, 20, 160));
        QCOMPARE(m.shownMonth(), 12);
        QVERIFY(m.reelTurn() > 19);
        m.move(pointAt(centre, 40, 160)); // past 30°: the next month
        QCOMPARE(m.shownMonth(), 1);
        m.move(pointAt(centre, 100, 160));
        QCOMPARE(m.shownMonth(), 3);
        m.move(pointAt(centre, 330, 160)); // back round, past 12 o'clock: 30° short of the start
        QCOMPARE(m.shownMonth(), 11);
        QCOMPARE(m.shownYear(), 2026);
        QCOMPARE(m.release(pointAt(centre, 330, 160)), CalendarModel::Outcome::Month);
        QCOMPARE(m.reelTurn(), 0.0);
    }

    void aNewDayKeepsTheAim()
    {
        Cal c;
        c.model.step2(3);
        c.model.setToday({2026, 12, 25});
        QVERIFY((c.model.today() == Date{2026, 12, 25}));
        QVERIFY((c.model.aimed() == Date{2026, 12, 27}));
        c.model.goToday();
        QVERIFY((c.model.aimed() == Date{2026, 12, 25}));
    }

    void cancelPicksNothing()
    {
        Cal c;
        auto &m = c.model;
        m.press(m.cellCenter(3));
        m.cancel();
        QCOMPARE(m.release(m.cellCenter(3)), CalendarModel::Outcome::None);
        QVERIFY(m.aimed() == christmasEve);
    }
};

QTEST_GUILESS_MAIN(CalendarTest)
#include "calendar_test.moc"
