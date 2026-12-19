// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A media player source for the renderer's tests: MediaPlayerSource's
// properties by name, with songs that are made up.

#pragma once

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

using namespace Qt::StringLiterals;

class StandIn : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available MEMBER available NOTIFY changed)
    Q_PROPERTY(bool playing MEMBER playing NOTIFY changed)
    Q_PROPERTY(bool responding MEMBER yes NOTIFY changed)
    Q_PROPERTY(QString track MEMBER title NOTIFY changed)
    Q_PROPERTY(QString title MEMBER title NOTIFY changed)
    Q_PROPERTY(QString artist MEMBER artist NOTIFY changed)
    Q_PROPERTY(QUrl cover MEMBER cover NOTIFY coverChanged)
    Q_PROPERTY(QString playerName MEMBER playerName NOTIFY changed)
    Q_PROPERTY(QString playerIcon MEMBER playerIcon NOTIFY changed)
    Q_PROPERTY(qint64 length MEMBER length NOTIFY changed)
    Q_PROPERTY(qint64 position MEMBER position NOTIFY positionChanged)
    Q_PROPERTY(bool hasPosition MEMBER yes NOTIFY changed)
    Q_PROPERTY(int positionInterval MEMBER interval NOTIFY changed)
    Q_PROPERTY(double rate MEMBER rate NOTIFY changed)
    Q_PROPERTY(double volume MEMBER volume NOTIFY changed)
    Q_PROPERTY(bool canSetVolume MEMBER canSetVolume NOTIFY changed)
    Q_PROPERTY(bool shuffle MEMBER shuffle NOTIFY changed)
    Q_PROPERTY(bool hasShuffle MEMBER yes NOTIFY changed)
    Q_PROPERTY(QString loop MEMBER loop NOTIFY changed)
    Q_PROPERTY(bool hasLoop MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canControl MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canPlay MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canPause MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canGoNext MEMBER canGoNext NOTIFY changed)
    Q_PROPERTY(bool canGoPrevious MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canSeek MEMBER canSeek NOTIFY changed)
    Q_PROPERTY(QVariantList players MEMBER players NOTIFY playersChanged)
    Q_PROPERTY(bool canOpenPlayer MEMBER canOpenPlayer NOTIFY changed)
    Q_PROPERTY(QString openName MEMBER openName NOTIFY changed)
    Q_PROPERTY(QString followedName MEMBER followedName NOTIFY playersChanged)

public:
    bool available = true, playing = true, yes = true, canSetVolume = true, shuffle = true, canGoNext = true, canSeek = true;
    QString title = u"Paper Lanterns"_s, artist = u"The Quiet Hours"_s, playerName = u"Elisa"_s, playerIcon = u"none"_s, loop = u"off"_s;
    QUrl cover;
    qint64 length = 227000, position = 71000;
    int interval = 0;
    double rate = 1, volume = 0.64;
    QVariantList players;
    QString followedName = u"Elisa"_s;
    bool canOpenPlayer = true;
    QString openName; ///< Empty: the player's name counts.
    StandIn() { open(1); }
    /// Automatic and `n` players, the first of them playing; `chosen` is one of them, or 0 for automatic.
    void open(int n, int chosen = 0)
    {
        static const struct { const char *name, *icon, *title; } all[] = {
            {"Elisa", "tt-music", "Paper Lanterns"}, {"Firefox", "tt-browser", "Northbound"}, {"Phone", "tt-phone", "Two Rivers"},
            {"Videos", "tt-tv", "Harbor Nights"}, {"Podcasts", "tt-headphones", "Episode 4"}, {"Radio", "tt-cast", "Evening"}, {"Cloud", "tt-cloud", "Drift"},
            {"Extra 1", "tt-music", ""}, {"Extra 2", "tt-music", ""}};
        players = {QVariantMap{{u"id"_s, QString()}, {u"automatic"_s, true}, {u"name"_s, u"Choose player automatically"_s}, {u"status"_s, u"playing"_s}, {u"current"_s, chosen == 0}}};
        for (int i = 1; i <= n; ++i) {
            const auto &p = all[i - 1];
            players << QVariantMap{{u"id"_s, u"p%1"_s.arg(i)}, {u"automatic"_s, false}, {u"name"_s, QString::fromLatin1(p.name)}, {u"icon"_s, QString::fromLatin1(p.icon)},
                                   {u"title"_s, QString::fromLatin1(p.title)}, {u"status"_s, i == 1 ? u"playing"_s : u"paused"_s}, {u"current"_s, chosen == i}};
        }
    }
    QStringList calls;

    Q_INVOKABLE bool playPause() { calls << u"playPause"_s; return true; }
    Q_INVOKABLE bool next() { calls << u"next"_s; return true; }
    Q_INVOKABLE bool previous() { calls << u"previous"_s; return true; }
    Q_INVOKABLE bool seekTo(qint64 ms) { calls << u"seekTo %1"_s.arg(ms); return true; }
    Q_INVOKABLE bool setVolume(double v) { calls << u"setVolume %1"_s.arg(v); return true; }
    Q_INVOKABLE bool setShuffle(bool on) { calls << u"setShuffle %1"_s.arg(on); return true; }
    Q_INVOKABLE bool setLoop(const QString &l) { calls << u"setLoop "_s + l; return true; }
    Q_INVOKABLE bool openPlayer() { calls << u"openPlayer"_s; return true; }
    Q_INVOKABLE bool choose(const QString &id) { calls << u"choose "_s + id; return true; }
    Q_INVOKABLE void refresh() { }

Q_SIGNALS:
    void changed();
    void coverChanged();
    void positionChanged();
    void playersChanged();
    void playerOpened();
    void requestFailed(const QString &action);
};
