// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The calendar (core calendar.h) for QML: what CalendarView draws. ControlHost
// makes one when a calendar slice opens and feeds it the input.
//
// Days, weekday and month names come from the locale (QLocale), and so does
// the first day of the week. Events come from the host's calendar source
// (ControlHost.calendarSource), any object with this interface, so that this
// module needs no link to Plasma (docs/calendar.md):
//
//     function show(year, month)        // load the events of that month
//     function eventsOn(year, month, day) // [{ title, description, holiday,
//                                         //    minor, allDay, start, end, color }]
//     signal updated()                  // what eventsOn() gives has changed
//     function usePlugins(ids)          // optional: the slice's args.plugins
//
// tick-tock-controls' PlasmaCalendarEvents (org.ticktock.controls.desktop) is
// one, on the plugins Plasma's Digital Clock uses. Without a source the month
// is there with no events.

#pragma once

#include <QDate>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <qqmlregistration.h>

#include <calendar.h>

#include <array>
#include <memory>

class CalendarController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the calendar")

    Q_PROPERTY(QString title READ title CONSTANT)
    /// The shown month and its year, as the locale writes them ("December 2026").
    Q_PROPERTY(QString monthTitle READ monthTitle NOTIFY changed)
    Q_PROPERTY(int shownYear READ shownYear NOTIFY changed)
    /// 1 to 12.
    Q_PROPERTY(int shownMonth READ shownMonth NOTIFY changed)
    /// The weekdays' short names, in the grid's columns.
    Q_PROPERTY(QStringList weekdays READ weekdays NOTIFY changed)
    /// The columns that are the weekend, by the locale.
    Q_PROPERTY(QVariantList weekendColumns READ weekendColumns NOTIFY changed)
    /// The 42 days: label, x, y (centre), inMonth, today, aimed, events (how
    /// many), holiday (one of them is a holiday), date (ISO).
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(double cellWidth READ cellWidth NOTIFY changed)
    Q_PROPERTY(double rowHeight READ rowHeight NOTIFY changed)
    Q_PROPERTY(QVariantList headerCenters READ headerCenters NOTIFY changed)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(double zoom READ zoom NOTIFY changed)
    Q_PROPERTY(double discRadius READ discRadius NOTIFY changed)
    Q_PROPERTY(double rimRadius READ rimRadius NOTIFY changed)
    Q_PROPERTY(QPointF titleCenter READ titleCenter NOTIFY changed)
    Q_PROPERTY(QPointF summaryCenter READ summaryCenter NOTIFY changed)
    Q_PROPERTY(QPointF previousCenter READ previousCenter NOTIFY changed)
    Q_PROPERTY(QPointF nextCenter READ nextCenter NOTIFY changed)
    Q_PROPERTY(double buttonRadius READ buttonRadius NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    /// Degrees the rim's reel is turned short of the next month, while dragged.
    Q_PROPERTY(double reelTurn READ reelTurn NOTIFY changed)
    /// What is pressed: "day", "previous", "next", "rim", "back" or empty.
    Q_PROPERTY(QString pressed READ pressed NOTIFY changed)
    Q_PROPERTY(bool dragging READ dragging NOTIFY changed)
    /// The aimed day, as the locale writes it in full, with its events (for
    /// screen readers).
    Q_PROPERTY(QString aimedText READ aimedText NOTIFY changed)
    /// Under the grid: the aimed day's events, else its weekday and date.
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(bool summaryHoliday READ summaryHoliday NOTIFY changed)
    /// The aimed day's events are shown in place of the month (Enter).
    Q_PROPERTY(bool dayOpen READ dayOpen NOTIFY changed)
    Q_PROPERTY(QString dayTitle READ dayTitle NOTIFY changed)
    /// The aimed day's events: title, time ("All day" or "10:00–11:30"),
    /// description, holiday, color.
    Q_PROPERTY(QVariantList dayEvents READ dayEvents NOTIFY changed)
    /// A calendar source is there: events can show.
    Q_PROPERTY(bool hasEvents READ hasEvents NOTIFY changed)

public:
    /// `source` may be null (no events). `plugins`: the slice's args.plugins.
    CalendarController(QObject *source, const QStringList &plugins, const QString &title, QObject *parent = nullptr);
    ~CalendarController() override;

    ticktock::controls::CalendarModel &model()
    {
        return *m_model;
    }

    QString title() const
    {
        return m_title;
    }
    QString monthTitle() const;
    int shownYear() const
    {
        return m_model->shownYear();
    }
    int shownMonth() const
    {
        return m_model->shownMonth();
    }
    QStringList weekdays() const;
    QVariantList weekendColumns() const;
    QVariantList cells() const;
    double cellWidth() const;
    double rowHeight() const;
    QVariantList headerCenters() const;
    QPointF center() const;
    double radius() const;
    double zoom() const;
    double discRadius() const;
    double rimRadius() const;
    QPointF titleCenter() const;
    QPointF summaryCenter() const;
    QPointF previousCenter() const;
    QPointF nextCenter() const;
    double buttonRadius() const;
    QPointF backCenter() const;
    double backRadius() const;
    double reelTurn() const;
    QString pressed() const;
    bool dragging() const;
    QString aimedText() const;
    QString summary() const;
    bool summaryHoliday() const;
    bool dayOpen() const;
    QString dayTitle() const;
    QVariantList dayEvents() const;
    bool hasEvents() const
    {
        return !m_source.isNull();
    }

    /// Today, from the clock, or TICKTOCK_CALENDAR_TODAY (yyyy-mm-dd) for
    /// tests and pictures.
    static QDate currentDay();

    /// Back to today's month (a screen reader's or the host's).
    Q_INVOKABLE void goToday();

Q_SIGNALS:
    void changed();
    void ticked(int direction);

private Q_SLOTS:
    /// The source has new events: read those of the 42 days again.
    void readEvents();

private:
    void askSource();
    void scheduleMidnight();
    QVariantList eventsOn(const QDate &date) const;

    std::unique_ptr<ticktock::controls::CalendarModel> m_model;
    QPointer<QObject> m_source;
    QString m_title;
    /// The events of the grid's days, cell by cell.
    std::array<QVariantList, ticktock::controls::CalendarModel::cells> m_events;
    QTimer m_midnight;
};
