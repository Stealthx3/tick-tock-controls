// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "musicpills.h"

#include <QTextBoundaryFinder>

#include <algorithm>

int MusicPills::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant MusicPills::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row &r = m_rows[std::size_t(index.row())];
    switch (role) {
    case IdRole:
        return r.id;
    case NameRole:
        return r.name;
    case ShortNameRole:
        return r.shortName;
    case IconRole:
        return r.icon;
    case FromRole:
        return r.from;
    case ToRole:
        return r.to;
    case GrownRole:
        return r.grown;
    case MoreRole:
        return r.more;
    case AutomaticRole:
        return r.automatic;
    case ChosenRole:
        return r.chosen;
    case PlayingRole:
        return r.playing;
    case LeavingRole:
        return r.leaving;
    case ThroughRole:
        return r.through;
    default:
        return {};
    }
}

QHash<int, QByteArray> MusicPills::roleNames() const
{
    return {{IdRole, "pillId"}, {NameRole, "name"}, {ShortNameRole, "shortName"}, {IconRole, "iconName"}, {FromRole, "from"}, {ToRole, "to"},
            {GrownRole, "grown"}, {MoreRole, "more"}, {AutomaticRole, "automatic"}, {ChosenRole, "chosen"}, {PlayingRole, "playing"}, {LeavingRole, "leaving"}, {ThroughRole, "through"}};
}

void MusicPills::set(std::vector<Row> rows)
{
    const auto same = [](const Row &a, const Row &b) {
        return a.id == b.id && a.leaving == b.leaving;
    };
    for (int i = int(m_rows.size()) - 1; i >= 0; --i) {
        const bool stays = std::any_of(rows.cbegin(), rows.cend(), [&](const Row &r) {
            return r.id == m_rows[std::size_t(i)].id;
        });
        if (!stays) {
            beginRemoveRows({}, i, i);
            m_rows.erase(m_rows.begin() + i);
            endRemoveRows();
        }
    }
    for (int i = 0; i < int(rows.size()); ++i) {
        const Row &want = rows[std::size_t(i)];
        int at = -1;
        for (int j = i; j < int(m_rows.size()) && at < 0; ++j) {
            const Row &have = m_rows[std::size_t(j)];
            at = same(have, want) || have.id == want.id ? j : -1;
        }
        if (at < 0) {
            beginInsertRows({}, i, i);
            m_rows.insert(m_rows.begin() + i, want);
            endInsertRows();
            continue;
        }
        if (at != i) {
            beginMoveRows({}, at, at, {}, i);
            const Row moved = m_rows[std::size_t(at)];
            m_rows.erase(m_rows.begin() + at);
            m_rows.insert(m_rows.begin() + i, moved);
            endMoveRows();
        }
        if (m_rows[std::size_t(i)] != want) {
            m_rows[std::size_t(i)] = want;
            Q_EMIT dataChanged(index(i), index(i));
        }
    }
    if (m_rows.size() > rows.size()) { // an id twice: the player came back while its old pill shrinks
        beginRemoveRows({}, int(rows.size()), int(m_rows.size()) - 1);
        m_rows.resize(rows.size());
        endRemoveRows();
    }
}

QStringList MusicPills::pieces(const QString &text)
{
    const QList<uint> codes = text.toUcs4();
    const bool whole = std::any_of(codes.cbegin(), codes.cend(), [](uint c) {
        switch (QChar::script(c)) {
        case QChar::Script_Common:
        case QChar::Script_Inherited:
        case QChar::Script_Latin:
        case QChar::Script_Greek:
        case QChar::Script_Cyrillic:
        case QChar::Script_Armenian:
        case QChar::Script_Georgian:
        case QChar::Script_Han:
        case QChar::Script_Hiragana:
        case QChar::Script_Katakana:
        case QChar::Script_Hangul:
        case QChar::Script_Bopomofo:
            return false;
        default:
            return true;
        }
    });
    if (whole) {
        return {text};
    }
    QStringList out;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    qsizetype from = 0;
    while (finder.toNextBoundary() > 0) {
        out << text.sliced(from, finder.position() - from);
        from = finder.position();
    }
    return out;
}
