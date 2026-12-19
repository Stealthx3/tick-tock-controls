// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control's pills (core music.h) as a list for a Repeater: one row
// for each, the same row for the same player while it moves and changes, so
// its highlight and its easing are its own.

#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>

#include <vector>

class MusicPills : public QAbstractListModel
{
    Q_OBJECT

public:
    struct Row {
        QString id;
        QString name; ///< "Automatic", a player's name, "More".
        QString shortName; ///< "Auto"; a phone's name for its player; else as the name.
        QString icon;
        double from = 0;
        double to = 0;
        double grown = 1;
        bool more = false;
        bool automatic = false;
        bool chosen = false;
        bool playing = false;
        bool leaving = false;
        QString through; ///< "KDE Connect" for a phone's player; else empty.
        bool operator==(const Row &) const = default;
    };
    enum Role { IdRole = Qt::UserRole + 1, NameRole, ShortNameRole, IconRole, FromRole, ToRole, GrownRole, MoreRole, AutomaticRole, ChosenRole, PlayingRole, LeavingRole, ThroughRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const std::vector<Row> &rows() const { return m_rows; }
    /// Becomes `rows`, moving, adding and removing as few as it takes.
    void set(std::vector<Row> rows);

    /// `text` in the pieces that can each stand turned on an arc: its
    /// characters as a reader sees them; or whole, where letters join or
    /// change places (Arabic, the Indic scripts, right to left).
    static QStringList pieces(const QString &text);

private:
    std::vector<Row> m_rows;
};
