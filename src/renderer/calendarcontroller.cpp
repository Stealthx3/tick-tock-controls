// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "calendarcontroller.h"

#include <QDateTime>

#include <algorithm>
#include <QJSValue>
#include <QLocale>
#include <QMetaMethod>
#include <QTime>

using ticktock::controls::CalendarModel;
using ticktock::controls::Date;
using ticktock::controls::Point;

namespace
{
Date toDate(const QDate &d)
{
    return {d.year(), d.month(), d.day()};
}

QDate toQDate(Date d)
{
    return {d.year, d.month, d.day};
}

QPointF qpt(Point p)
{
    return {p.x, p.y};
}

/// A JavaScript array, or a list, from a QML function's answer.
QVariantList listOf(const QVariant &v)
{
    if (v.canConvert<QJSValue>()) {
        return v.value<QJSValue>().toVariant().toList();
    }
    return v.toList();
}

QString timeText(const QVariantMap &e)
{
    if (e.value(QStringLiteral("allDay")).toBool()) {
        return QObject::tr("All day");
    }
    const QDateTime start = e.value(QStringLiteral("start")).toDateTime();
    const QDateTime end = e.value(QStringLiteral("end")).toDateTime();
    const QLocale l;
    if (!start.isValid()) {
        return {};
    }
    const QString from = l.toString(start.time(), QLocale::ShortFormat);
    if (!end.isValid() || end == start) {
        return from;
    }
    return from + QStringLiteral("–") + l.toString(end.time(), QLocale::ShortFormat);
}
} // namespace

CalendarController::CalendarController(QObject *source, const QStringList &plugins, const QString &title, QObject *parent)
    : QObject(parent)
    , m_model(std::make_unique<CalendarModel>(toDate(currentDay()), int(QLocale().firstDayOfWeek())))
    , m_source(source)
    , m_title(title)
{
    m_model->changed = [this] {
        Q_EMIT changed();
    };
    m_model->ticked = [this](int d) {
        Q_EMIT ticked(d);
    };
    m_model->monthChanged = [this] {
        askSource();
    };
    if (m_source) {
        const QMetaObject *mo = m_source->metaObject();
        if (mo->indexOfSignal("updated()") >= 0) {
            connect(m_source, SIGNAL(updated()), this, SLOT(readEvents()));
        }
        if (!plugins.isEmpty() && mo->indexOfMethod("usePlugins(QVariant)") >= 0) {
            QMetaObject::invokeMethod(m_source, "usePlugins", Q_ARG(QVariant, QVariant(plugins)));
        }
        connect(m_source, &QObject::destroyed, this, [this] {
            m_events = {};
            Q_EMIT changed();
        });
    }
    m_midnight.setSingleShot(true);
    connect(&m_midnight, &QTimer::timeout, this, [this] {
        m_model->setToday(toDate(currentDay()));
        scheduleMidnight();
    });
    scheduleMidnight();
    askSource();
}

CalendarController::~CalendarController() = default;

QDate CalendarController::currentDay()
{
    const QDate forced = QDate::fromString(qEnvironmentVariable("TICKTOCK_CALENDAR_TODAY"), Qt::ISODate);
    return forced.isValid() ? forced : QDate::currentDate();
}

void CalendarController::scheduleMidnight()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime next(now.date().addDays(1), QTime(0, 0, 1));
    m_midnight.start(int(std::clamp<qint64>(now.msecsTo(next), 1000, 24 * 3600 * 1000)));
}

void CalendarController::askSource()
{
    if (m_source && m_source->metaObject()->indexOfMethod("show(QVariant,QVariant)") >= 0) {
        QMetaObject::invokeMethod(m_source, "show", Q_ARG(QVariant, m_model->shownYear()), Q_ARG(QVariant, m_model->shownMonth()));
    }
    readEvents();
}

QVariantList CalendarController::eventsOn(const QDate &date) const
{
    if (!m_source || m_source->metaObject()->indexOfMethod("eventsOn(QVariant,QVariant,QVariant)") < 0) {
        return {};
    }
    QVariant answer;
    QMetaObject::invokeMethod(m_source, "eventsOn", Q_RETURN_ARG(QVariant, answer), Q_ARG(QVariant, date.year()), Q_ARG(QVariant, date.month()),
                              Q_ARG(QVariant, date.day()));
    return listOf(answer);
}

void CalendarController::readEvents()
{
    for (int i = 0; i < CalendarModel::cells; ++i) {
        m_events[std::size_t(i)] = eventsOn(toQDate(m_model->cellDate(i)));
    }
    Q_EMIT changed();
}

void CalendarController::goToday()
{
    m_model->goToday();
}

QString CalendarController::monthTitle() const
{
    const QLocale l;
    return l.standaloneMonthName(m_model->shownMonth(), QLocale::LongFormat) + QLatin1Char(' ') + l.toString(QDate(m_model->shownYear(), 1, 1), QStringLiteral("yyyy"));
}

QStringList CalendarController::weekdays() const
{
    const QLocale l;
    QStringList out;
    for (int c = 0; c < CalendarModel::columns; ++c) {
        out << l.standaloneDayName(m_model->columnWeekday(c), QLocale::ShortFormat);
    }
    return out;
}

QVariantList CalendarController::weekendColumns() const
{
    const QList<Qt::DayOfWeek> weekend = QLocale().weekdays();
    QVariantList out;
    for (int c = 0; c < CalendarModel::columns; ++c) {
        if (!weekend.contains(Qt::DayOfWeek(m_model->columnWeekday(c)))) {
            out << c;
        }
    }
    return out;
}

QVariantList CalendarController::cells() const
{
    QVariantList out;
    out.reserve(CalendarModel::cells);
    const QLocale l;
    for (int i = 0; i < CalendarModel::cells; ++i) {
        const Date d = m_model->cellDate(i);
        const Point p = m_model->cellCenter(i);
        const QVariantList &events = m_events[std::size_t(i)];
        bool holiday = false;
        for (const QVariant &e : events) {
            const QVariantMap m = e.toMap();
            holiday = holiday || (m.value(QStringLiteral("holiday")).toBool() && !m.value(QStringLiteral("minor")).toBool());
        }
        out << QVariantMap{{QStringLiteral("label"), l.toString(d.day)},
                           {QStringLiteral("x"), p.x},
                           {QStringLiteral("y"), p.y},
                           {QStringLiteral("inMonth"), m_model->inShownMonth(i)},
                           {QStringLiteral("today"), d == m_model->today()},
                           {QStringLiteral("aimed"), d == m_model->aimed()},
                           {QStringLiteral("events"), events.size()},
                           {QStringLiteral("holiday"), holiday},
                           {QStringLiteral("date"), toQDate(d).toString(Qt::ISODate)}};
    }
    return out;
}

double CalendarController::cellWidth() const
{
    return m_model->cellWidth();
}

double CalendarController::rowHeight() const
{
    return m_model->rowHeight();
}

QVariantList CalendarController::headerCenters() const
{
    QVariantList out;
    for (int c = 0; c < CalendarModel::columns; ++c) {
        out << qpt(m_model->headerCenter(c));
    }
    return out;
}

QPointF CalendarController::center() const
{
    return qpt(m_model->center());
}

double CalendarController::radius() const
{
    return m_model->radius();
}

double CalendarController::zoom() const
{
    return m_model->zoom();
}

double CalendarController::discRadius() const
{
    return m_model->discRadius();
}

double CalendarController::rimRadius() const
{
    return m_model->rimRadius();
}

QPointF CalendarController::titleCenter() const
{
    return qpt(m_model->titleCenter());
}

QPointF CalendarController::summaryCenter() const
{
    return qpt(m_model->summaryCenter());
}

QPointF CalendarController::previousCenter() const
{
    return qpt(m_model->previousCenter());
}

QPointF CalendarController::nextCenter() const
{
    return qpt(m_model->nextCenter());
}

double CalendarController::buttonRadius() const
{
    return m_model->buttonRadius();
}

QPointF CalendarController::backCenter() const
{
    return qpt(m_model->backCenter());
}

double CalendarController::backRadius() const
{
    return m_model->backRadius();
}

double CalendarController::reelTurn() const
{
    return m_model->reelTurn();
}

QString CalendarController::pressed() const
{
    switch (m_model->pressedPart()) {
    case CalendarModel::Part::Day:
        return QStringLiteral("day");
    case CalendarModel::Part::Previous:
        return QStringLiteral("previous");
    case CalendarModel::Part::Next:
        return QStringLiteral("next");
    case CalendarModel::Part::Rim:
        return QStringLiteral("rim");
    case CalendarModel::Part::Back:
        return QStringLiteral("back");
    case CalendarModel::Part::None:
        break;
    }
    return {};
}

bool CalendarController::dragging() const
{
    return m_model->dragging();
}

QVariantList CalendarController::dayEvents() const
{
    const auto cell = m_model->cellOf(m_model->aimed());
    const QVariantList events = cell ? m_events[std::size_t(*cell)] : eventsOn(toQDate(m_model->aimed()));
    QVariantList out;
    for (const QVariant &v : events) {
        const QVariantMap e = v.toMap();
        out << QVariantMap{{QStringLiteral("title"), e.value(QStringLiteral("title")).toString()},
                           {QStringLiteral("time"), timeText(e)},
                           {QStringLiteral("description"), e.value(QStringLiteral("description")).toString()},
                           {QStringLiteral("holiday"), e.value(QStringLiteral("holiday")).toBool()},
                           {QStringLiteral("color"), e.value(QStringLiteral("color")).toString()}};
    }
    return out;
}

QString CalendarController::dayTitle() const
{
    return QLocale().toString(toQDate(m_model->aimed()), QLocale::LongFormat);
}

QString CalendarController::summary() const
{
    const QVariantList events = dayEvents();
    if (events.isEmpty()) {
        // Its weekday and date, short: the month's name is over the grid.
        const QDate d = toQDate(m_model->aimed());
        return QLocale().standaloneDayName(d.dayOfWeek(), QLocale::LongFormat) + QLatin1Char(' ') + QLocale().toString(d.day());
    }
    QString first = events.first().toMap().value(QStringLiteral("title")).toString();
    if (events.size() > 1) {
        first += QStringLiteral(" +%1").arg(events.size() - 1);
    }
    return first;
}

bool CalendarController::summaryHoliday() const
{
    const QVariantList events = dayEvents();
    // As the day's number: a minor holiday (an eve) is no red-letter day.
    const auto cell = m_model->cellOf(m_model->aimed());
    return cell && cells().at(*cell).toMap().value(QStringLiteral("holiday")).toBool() && !events.isEmpty()
        && events.first().toMap().value(QStringLiteral("holiday")).toBool();
}

QString CalendarController::aimedText() const
{
    QStringList parts{dayTitle()};
    if (m_model->aimed() == m_model->today()) {
        parts << tr("today");
    }
    for (const QVariant &e : dayEvents()) {
        parts << e.toMap().value(QStringLiteral("title")).toString();
    }
    return parts.join(QStringLiteral(", "));
}

bool CalendarController::dayOpen() const
{
    return m_model->dayOpen();
}
