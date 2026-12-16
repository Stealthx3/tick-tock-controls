// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One MPRIS player (org.mpris.MediaPlayer2.*), as MediaPlayerSource reads
// it: its state, a clock for its position, and its calls.
//
// Every D-Bus call is asynchronous and goes to the player's unique name, so
// nothing here waits for a player, and none is started by asking. A player
// that does not answer within callTimeoutMs is not `responding`: its calls
// failed (requestFailed), and no more are sent until it answers again, so a
// hung player does not run a queue of old presses when it wakes.
//
// The position is read over D-Bus when something happens (the player
// appears, its status, rate or track changes, or a seek), and once more a
// second later, since many players report the old place at first; between
// those a clock keeps it. Seeked corrects it.

#pragma once

#include <QDBusMessage>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <functional>
#include <optional>

#include "mprisvalues.h"

class MprisPlayer : public QObject
{
    Q_OBJECT

public:
    enum class Status { Stopped, Paused, Playing };
    enum class Loop { Off, Track, List };

    MprisPlayer(const QString &busName, const QString &owner, QObject *parent = nullptr);

    static constexpr int callTimeoutMs = 3000; ///< PLACEHOLDER
    static constexpr int recheckMs = 1000; ///< The second reading of the position. PLACEHOLDER
    static constexpr int verifyMs = 1500; ///< When a set value is read back: a phone's takes a round trip. PLACEHOLDER

    /// The bus names it holds (VLC holds two); the first is its id.
    QStringList busNames;
    const QString owner; ///< Its unique bus name.
    /// The owner's process, 0 until known: for a Flatpak app, its D-Bus proxy.
    uint pid() const { return m_pid; }
    QString flatpakApp() const { return m_flatpakApp; }
    void setPid(uint pid);
    /// The browser it plays for (kde:pid, plasma-browser-integration): once
    /// told, for good.
    uint browserPid() const { return m_browserPid; }

    /// It has answered for both its interfaces and has a name; without one
    /// Plasma's media widget leaves a player out, and so do we.
    bool ready() const { return m_ready; }
    bool responding() const { return m_responding; }

    QString identity() const { return m_identity; }
    QString desktopEntry() const { return m_desktopEntry; }

    Status status() const { return m_status; }
    const ticktock::media::Track &track() const { return m_track; }
    bool hasPosition() const { return m_hasPosition; }
    qint64 position() const; ///< Milliseconds, from the clock.
    double rate() const { return m_rate; }
    std::optional<double> volume() const { return m_volume; }
    bool canSetVolume() const { return m_volume && m_canControl && !m_volumeIgnored; }
    std::optional<bool> shuffle() const { return m_shuffle; }
    std::optional<Loop> loop() const { return m_loop; }

    // Each also needs CanControl, as the specification says, but the last three.
    bool canControl() const { return m_canControl; }
    bool canPlay() const { return m_canControl && m_canPlay; }
    bool canPause() const { return m_canControl && m_canPause; }
    bool canGoNext() const { return m_canControl && m_canGoNext; }
    bool canGoPrevious() const { return m_canControl && m_canGoPrevious; }
    bool canSeek() const { return m_canControl && m_canSeek; }
    bool canRaise() const { return m_canRaise; }
    bool canQuit() const { return m_canQuit; }
    bool canSetFullscreen() const { return m_canSetFullscreen; }

    // False: not sent, the player cannot do it or is not responding. A
    // request that was sent and then failed gives requestFailed, once.
    bool playPause(); ///< Pause or Play, by what it shows, as Plasma's media widget.
    bool next();
    bool previous();
    bool seekBy(qint64 ms);
    bool seekTo(qint64 ms);
    bool setVolume(double volume);
    bool setShuffle(bool on);
    bool setLoop(Loop loop);
    /// `action`: the name its answer comes under (requestDone, requestFailed).
    bool raise(const QString &action = QStringLiteral("raise"));

    /// Reads everything again.
    void refresh();
    /// It went away: what was waiting has failed, and nothing more comes.
    void abandon();

Q_SIGNALS:
    void becameReady();
    void changed(); ///< Anything but the clock going on.
    void positionMoved(); ///< The position is another than the clock had said.
    void statusChanged(MprisPlayer::Status before);
    void requestFailed(const QString &action);
    void requestDone(const QString &action); ///< The player answered it.

private Q_SLOTS:
    void onPropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &invalidated);
    void onSeeked(const QDBusMessage &message);

private:
    struct Clock {
        qint64 base = 0;
        QElapsedTimer since;
    };
    /// An action's call in flight, and the newest one waiting behind it.
    struct Waiting {
        bool inFlight = false;
        std::optional<QDBusMessage> next;
    };

    QDBusMessage method(const QString &interface, const QString &name) const;
    QDBusMessage setter(const QString &property, const QVariant &value) const;
    bool usable();
    bool send(const QString &action, const QDBusMessage &message);
    /// As send(), but while one is in flight only the newest waits: a turned
    /// volume or a scrubbed position does not pile up.
    bool sendNewest(const QString &action, const QDBusMessage &message);
    void finished(const QString &action, bool failed);
    void ask(const QDBusMessage &message, const std::function<void(const QDBusMessage &reply)> &use);
    void stopResponding();
    void answered();

    void read(const QString &interface, int triesLeft);
    void becomeReady();
    void update(const QVariantMap &values);
    /// `second`: the reading a second after something happened.
    void readPosition(bool second = false);
    void setClock(qint64 ms);
    /// Reads `property` back verifyMs after it was set; `kept` says whether
    /// the value is still the one from before.
    void verify(const QString &action, const QString &property, const std::function<bool()> &kept);

    uint m_pid = 0;
    bool m_pidRead = false;
    uint m_browserPid = 0;
    QString m_flatpakApp;
    bool m_ready = false;
    bool m_responding = true;
    bool m_gone = false;
    bool m_rootRead = false; ///< Its root interface has answered, or will not.
    bool m_playerRead = false;
    bool m_readingPlayer = false;
    QHash<QString, int> m_pending; ///< Sent and not answered, by action.
    QHash<QString, Waiting> m_newest;
    QHash<QString, int> m_verifying; ///< By action: only the last check counts.

    QString m_identity;
    QString m_desktopEntry;
    Status m_status = Status::Stopped;
    ticktock::media::Track m_track;
    double m_rate = 1;
    std::optional<double> m_volume;
    bool m_volumeIgnored = false; ///< It takes a volume and keeps its own (Chromium).
    std::optional<bool> m_shuffle;
    std::optional<Loop> m_loop;
    bool m_canControl = true; ///< Until it says otherwise: some leave it out.
    bool m_canPlay = false;
    bool m_canPause = false;
    bool m_canGoNext = false;
    bool m_canGoPrevious = false;
    bool m_canSeek = false;
    bool m_canRaise = false;
    bool m_canQuit = false;
    bool m_canSetFullscreen = false;

    bool m_hasPosition = false;
    bool m_positionProven = false; ///< It has reported a place other than 0.
    Clock m_clock;
    std::optional<Clock> m_beforeSeek; ///< To go back to when a seek fails.
    QTimer m_recheck;
};
