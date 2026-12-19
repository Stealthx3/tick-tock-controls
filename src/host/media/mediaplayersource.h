// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Whatever is playing (artbook rule 1.5, the home pie's Music): the media
// players on the session bus (MPRIS, org.mpris.MediaPlayer2.*), phones
// through KDE Connect among them, the one of them that counts, and what can
// be done with it. Nothing here is drawn; docs/media-player.md says how to
// use it. In QML: MediaPlayerSource, in org.ticktock.controls.desktop.
//
// Which players there are, and which one counts, is as in Plasma's own media
// widget (the maintainer, 2026-12-16): its rules, the same from Plasma 6.6 to
// 6.8 (plasma-workspace's libkmpris: mpris2sourcemodel, mpris2filterproxymodel,
// multiplexer and mpris2model), written again here, because that library has
// no public interface and blocks on and asserts about what players do.
//   - Automatic, the default: stays with a player while it plays; when it
//     does not and another starts, goes to that one; when it stops or pauses
//     while others play, goes to the first of them; else stays.
//   - Or the player chosen with choose(), until it goes away: then
//     automatic again. A choice is not kept.
//
// Titles and names come from apps and web pages: show them as plain text
// (QML's Text.PlainText), never as rich text.

#pragma once

#include <QList>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <qqmlregistration.h>

#include "covercache.h"
#include "mprisplayer.h"

#include <optional>

class MediaPlayerSource : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /// There is a player. Without one, offer the default music app.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    /// What can be chosen, as in Plasma's widget: first the automatic entry
    /// (`automatic` true, `id` empty), then every player in the order they
    /// came; empty without a player. Maps with `id`, `automatic`, `name`,
    /// `icon` (a theme icon's name), `status`, `title`, `current` (it is the
    /// one chosen), `through` ("KDE Connect" for a phone's player, else empty)
    /// and `shortName` (a phone's player: the phone's name, else empty). The
    /// automatic entry's status and title are those of the player
    /// it follows.
    Q_PROPERTY(QVariantList players READ players NOTIFY playersChanged)
    /// Automatic; false while a player is chosen.
    Q_PROPERTY(bool automatic READ automatic NOTIFY changed)
    /// The player automatic follows now, chosen or not.
    Q_PROPERTY(QString followedId READ followedId NOTIFY playersChanged)
    Q_PROPERTY(QString followedName READ followedName NOTIFY playersChanged)

    Q_PROPERTY(QString playerId READ playerId NOTIFY changed)
    Q_PROPERTY(QString playerName READ playerName NOTIFY changed)
    Q_PROPERTY(QString playerIcon READ playerIcon NOTIFY changed)
    /// False while the player leaves calls unanswered: requests are refused
    /// until it answers again.
    Q_PROPERTY(bool responding READ responding NOTIFY changed)

    /// "playing", "paused" or "stopped" (and with no player "stopped").
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)

    /// Tells one track of one player from the next: changes with either.
    /// Not for showing.
    Q_PROPERTY(QString track READ track NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QString album READ album NOTIFY changed)
    /// A local file, or empty: no cover, or one from the web still on its way.
    Q_PROPERTY(QUrl cover READ cover NOTIFY coverChanged)

    /// Milliseconds; 0 when the player does not say (a stream).
    Q_PROPERTY(qint64 length READ length NOTIFY changed)
    /// Milliseconds, kept by a clock: it is right whenever it is read. It
    /// notifies when it jumps, and every positionInterval while playing.
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
    /// False when the player does not know where it is.
    Q_PROPERTY(bool hasPosition READ hasPosition NOTIFY changed)
    /// Milliseconds between positionChanged() while playing; 0 (the default)
    /// for none. Set it while the position is on screen, so nothing wakes up
    /// for it otherwise.
    Q_PROPERTY(int positionInterval READ positionInterval WRITE setPositionInterval NOTIFY positionIntervalChanged)
    Q_PROPERTY(double rate READ rate NOTIFY changed)

    /// 0 to 1, or more where a player allows it; 1 when it has none.
    Q_PROPERTY(double volume READ volume NOTIFY changed)
    Q_PROPERTY(bool hasVolume READ hasVolume NOTIFY changed)
    /// Also false once a player has ignored a volume it was given.
    Q_PROPERTY(bool canSetVolume READ canSetVolume NOTIFY changed)
    Q_PROPERTY(bool shuffle READ shuffle NOTIFY changed)
    Q_PROPERTY(bool hasShuffle READ hasShuffle NOTIFY changed)
    /// "off", "track" or "list".
    Q_PROPERTY(QString loop READ loop NOTIFY changed)
    Q_PROPERTY(bool hasLoop READ hasLoop NOTIFY changed)

    Q_PROPERTY(bool canControl READ canControl NOTIFY changed)
    Q_PROPERTY(bool canPlay READ canPlay NOTIFY changed)
    Q_PROPERTY(bool canPause READ canPause NOTIFY changed)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY changed)
    Q_PROPERTY(bool canGoPrevious READ canGoPrevious NOTIFY changed)
    Q_PROPERTY(bool canSeek READ canSeek NOTIFY changed)
    Q_PROPERTY(bool canRaise READ canRaise NOTIFY changed)
    Q_PROPERTY(bool canQuit READ canQuit NOTIFY changed)
    Q_PROPERTY(bool canSetFullscreen READ canSetFullscreen NOTIFY changed)

    /// The default music app, as System Settings' Default Applications shows
    /// it: the preferred app for audio/mpeg. Empty when no app plays audio.
    /// openPlayer() can do something: the player has a window to show, or an
    /// app that can be started.
    Q_PROPERTY(bool canOpenPlayer READ canOpenPlayer NOTIFY changed)
    /// What openPlayer() opens, by name: the player, or for a phone's KDE
    /// Connect's app.
    Q_PROPERTY(QString openName READ openName NOTIFY changed)
    Q_PROPERTY(QString defaultAppName READ defaultAppName NOTIFY defaultAppChanged)
    Q_PROPERTY(QString defaultAppIcon READ defaultAppIcon NOTIFY defaultAppChanged)
    Q_PROPERTY(bool hasDefaultApp READ hasDefaultApp NOTIFY defaultAppChanged)

public:
    explicit MediaPlayerSource(QObject *parent = nullptr);
    ~MediaPlayerSource() override;

    bool available() const { return m_current; }
    QVariantList players() const;
    QString playerId() const;
    QString playerName() const;
    QString playerIcon() const;
    bool automatic() const { return !m_chosen; }
    QString followedId() const;
    QString followedName() const;
    bool responding() const;
    QString status() const;
    bool playing() const;
    QString track() const;
    QString title() const;
    QString artist() const;
    QString album() const;
    QUrl cover() const { return m_cover; }
    qint64 length() const;
    qint64 position() const;
    bool hasPosition() const;
    int positionInterval() const { return m_tick.interval(); }
    void setPositionInterval(int ms);
    double rate() const;
    double volume() const;
    bool hasVolume() const;
    bool canSetVolume() const;
    /// The current player's process (the owner of its bus name; a Flatpak
    /// app's is its D-Bus proxy), 0 without one; and the Flatpak app it runs
    /// in, or empty. C++ only: MediaVolume finds its sound streams by them.
    uint playerPid() const;
    QString playerFlatpakApp() const;
    bool shuffle() const;
    bool hasShuffle() const;
    QString loop() const;
    bool hasLoop() const;
    bool canControl() const;
    bool canPlay() const;
    bool canPause() const;
    bool canGoNext() const;
    bool canGoPrevious() const;
    bool canSeek() const;
    bool canRaise() const;
    bool canOpenPlayer() const;
    QString openName() const;
    bool canQuit() const;
    bool canSetFullscreen() const;
    QString defaultAppName() const;
    QString defaultAppIcon() const;
    bool hasDefaultApp() const;

    // The calls. Each returns at once: false when it was not sent (no
    // player, the player cannot, or it is not responding), true when it was.
    // The properties change when the player says so; a request that was sent
    // and then refused, ignored, left unanswered or cut off by the player
    // going away gives requestFailed() with the name given here.
    Q_INVOKABLE bool playPause(); ///< "playPause"
    Q_INVOKABLE bool next(); ///< "next"
    Q_INVOKABLE bool previous(); ///< "previous"
    Q_INVOKABLE bool seekBy(qint64 ms); ///< "seek"; back with a negative one.
    Q_INVOKABLE bool seekTo(qint64 ms); ///< "seek"; while one is on its way, only the newest follows.
    Q_INVOKABLE bool setVolume(double volume); ///< "volume"; likewise.
    Q_INVOKABLE bool setShuffle(bool on); ///< "shuffle"
    Q_INVOKABLE bool setLoop(const QString &loop); ///< "loop": "off", "track" or "list".
    Q_INVOKABLE bool raise(); ///< "raise": the player's window.
    /// Brings the player forward: Raise() once KWin has a token for its app,
    /// which lets that app's window come to the front; a player without
    /// CanRaise: its app is started, which brings a running one forward where
    /// the app does that. A phone's player: KDE Connect's app. Then
    /// playerOpened(), or requestFailed("openPlayer").
    /// False: nothing to open, or the last one is still under way.
    Q_INVOKABLE bool openPlayer();

    /// Stays with this player until it goes away; an empty id is automatic
    /// again. False when there is no such player.
    Q_INVOKABLE bool choose(const QString &id);
    /// Asks every player for its state again, for those that change without
    /// saying so. For when the control opens.
    Q_INVOKABLE void refresh();
    /// Starts the default music app. False when no app plays audio; a start
    /// that fails gives requestFailed("openDefaultApp").
    Q_INVOKABLE bool openDefaultApp();

Q_SIGNALS:
    void changed();
    void playersChanged();
    void coverChanged();
    void positionChanged();
    void positionIntervalChanged();
    void defaultAppChanged();
    void playerOpened(); ///< What openPlayer() asked for was answered.
    void requestFailed(const QString &action);

private Q_SLOTS:
    void onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);

private:
    struct Entry {
        MprisPlayer *player = nullptr;
        QString name;
        QString icon;
        QString iconFor; ///< The desktop entry and Flatpak app `icon` was looked up for.
        QString app; ///< Its installed app's desktop name, if it has one; a phone's is KDE Connect's.
        QString through; ///< A phone's player: KDE Connect's name.
        QString shortName; ///< A phone's player: the phone's name.
    };

    void add(const QString &name, const QString &owner);
    /// The name's owner is known already: one more name for it.
    bool known(const QString &name, const QString &owner);
    void remove(const QString &name, const QString &owner);
    void onReady(MprisPlayer *player);
    void onStatusChanged(MprisPlayer *player);
    void onPlayerChanged(MprisPlayer *player);
    static void describe(Entry &entry);
    Entry *entryOf(const MprisPlayer *player);
    const Entry *entryOf(const MprisPlayer *player) const;
    /// The players shown now, in order.
    QList<MprisPlayer *> shown() const;
    /// Automatic: looks at them all (the multiplexer's evaluatePlayers()).
    void evaluate();
    /// Takes note of who came and went, settles the current player and tells
    /// what changed.
    void update();
    void updateCover();
    void updateTick();
    void lookUpDefaultApp() const;
    QString appOf(const MprisPlayer *player) const;

    QList<Entry> m_players; ///< Those that are ready in the order they became so.
    QList<MprisPlayer *> m_shown; ///< As update() last saw them.
    MprisPlayer *m_followed = nullptr; ///< By automatic.
    MprisPlayer *m_chosen = nullptr;
    MprisPlayer *m_current = nullptr;
    QVariantList m_list; ///< As last told with playersChanged().
    QTimer m_tick;

    CoverCache m_covers;
    QString m_coverFor; ///< The artUrl and album m_cover stands for.
    QUrl m_cover;

    struct App {
        QString id;
        QString name;
        QString icon;
        bool operator==(const App &) const = default;
    };
    bool m_opening = false; ///< openPlayer() is under way.
    mutable std::optional<App> m_defaultApp; ///< Looked up when first asked for.
};
