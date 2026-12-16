// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mprisplayer.h"

#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;
using namespace ticktock::media;

Q_LOGGING_CATEGORY(lcPlayer, "org.ticktock.controls.media", QtWarningMsg)

namespace
{
const QString path = u"/org/mpris/MediaPlayer2"_s;
const QString rootInterface = u"org.mpris.MediaPlayer2"_s;
const QString playerInterface = u"org.mpris.MediaPlayer2.Player"_s;
const QString propertiesInterface = u"org.freedesktop.DBus.Properties"_s;
constexpr int readTries = 3; // PLACEHOLDER: a player may answer only once it has started up
constexpr int readAgainMs = 1500; // PLACEHOLDER

QString loopName(MprisPlayer::Loop loop)
{
    return loop == MprisPlayer::Loop::Track ? u"Track"_s : loop == MprisPlayer::Loop::List ? u"Playlist"_s : u"None"_s;
}
} // namespace

MprisPlayer::MprisPlayer(const QString &busName, const QString &ownerName, QObject *parent)
    : QObject(parent)
    , busNames{busName}
    , owner(ownerName)
{
    m_clock.since.start();
    m_recheck.setSingleShot(true);
    m_recheck.setInterval(recheckMs);
    connect(&m_recheck, &QTimer::timeout, this, [this] {
        readPosition(true);
    });
    // From the unique name: no look-up of the owner, so nothing blocks.
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(owner, path, propertiesInterface, u"PropertiesChanged"_s, this, SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    bus.connect(owner, path, playerInterface, u"Seeked"_s, this, SLOT(onSeeked(QDBusMessage)));
    read(rootInterface, readTries);
    read(playerInterface, readTries);
}

void MprisPlayer::setPid(uint pid)
{
    m_pid = pid;
    m_flatpakApp = flatpakAppOf(pid);
    m_pidRead = true;
    becomeReady();
}

void MprisPlayer::becomeReady()
{
    if (!m_ready && m_rootRead && m_playerRead && m_pidRead && !m_identity.isEmpty()) {
        m_ready = true;
        Q_EMIT becameReady();
    }
}

// ---- Calls ----

QDBusMessage MprisPlayer::method(const QString &interface, const QString &name) const
{
    QDBusMessage m = QDBusMessage::createMethodCall(owner, path, interface, name);
    m.setAutoStartService(false);
    return m;
}

QDBusMessage MprisPlayer::setter(const QString &property, const QVariant &value) const
{
    QDBusMessage m = method(propertiesInterface, u"Set"_s);
    m << playerInterface << property << QVariant::fromValue(QDBusVariant(value));
    return m;
}

bool MprisPlayer::usable()
{
    return m_ready && m_responding && !m_gone;
}

bool MprisPlayer::send(const QString &action, const QDBusMessage &message)
{
    if (!usable()) {
        return false;
    }
    ++m_pending[action];
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, callTimeoutMs), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, action] {
        w->deleteLater();
        if (m_gone) {
            return; // abandon() has told
        }
        if (--m_pending[action] <= 0) {
            m_pending.remove(action);
        }
        if (w->isError()) {
            qCDebug(lcPlayer) << busNames.value(0) << action << "failed:" << w->error().name();
            if (w->error().type() == QDBusError::NoReply || w->error().type() == QDBusError::Timeout) {
                stopResponding();
            }
        } else {
            answered();
        }
        finished(action, w->isError());
    });
    return true;
}

bool MprisPlayer::sendNewest(const QString &action, const QDBusMessage &message)
{
    if (!usable()) {
        return false;
    }
    Waiting &w = m_newest[action];
    if (w.inFlight) {
        w.next = message;
        return true;
    }
    w.inFlight = true;
    return send(action, message);
}

void MprisPlayer::finished(const QString &action, bool failed)
{
    if (const auto it = m_newest.find(action); it != m_newest.end()) {
        const std::optional<QDBusMessage> next = std::exchange(it->next, std::nullopt);
        it->inFlight = false;
        if (next && sendNewest(action, *next)) {
            return; // the newer request's answer is the one that counts
        }
    }
    if (action == "seek"_L1) {
        if (failed && m_beforeSeek) {
            m_clock = *m_beforeSeek; // the place it never left
            Q_EMIT positionMoved();
        }
        m_beforeSeek.reset();
        if (m_responding) {
            m_recheck.start();
        }
    }
    if (failed) {
        Q_EMIT requestFailed(action);
    } else {
        Q_EMIT requestDone(action);
    }
}

void MprisPlayer::stopResponding()
{
    if (!m_responding) {
        return;
    }
    m_responding = false;
    for (Waiting &w : m_newest) {
        w.next.reset();
    }
    // One question with no time limit: its answer says the player is back.
    QDBusMessage m = method(propertiesInterface, u"GetAll"_s);
    m << playerInterface;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, std::numeric_limits<int>::max()), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        if (m_gone) {
            return;
        }
        const QDBusPendingReply<QVariantMap> reply = *w;
        answered();
        if (reply.isValid()) {
            update(reply.value());
        }
    });
    Q_EMIT changed();
}

void MprisPlayer::answered()
{
    if (!m_responding) {
        m_responding = true;
        Q_EMIT changed();
    }
}

void MprisPlayer::ask(const QDBusMessage &message, const std::function<void(const QDBusMessage &)> &use)
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, callTimeoutMs), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, use] {
        w->deleteLater();
        if (!m_gone) {
            use(w->reply());
        }
    });
}

void MprisPlayer::abandon()
{
    if (m_gone) {
        return;
    }
    m_gone = true;
    m_recheck.stop();
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.disconnect(owner, path, propertiesInterface, u"PropertiesChanged"_s, this, SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    bus.disconnect(owner, path, playerInterface, u"Seeked"_s, this, SLOT(onSeeked(QDBusMessage)));
    const QStringList waiting = m_pending.keys();
    m_pending.clear();
    m_newest.clear();
    for (const QString &action : waiting) {
        Q_EMIT requestFailed(action);
    }
}

// ---- Reading ----

void MprisPlayer::refresh()
{
    if (m_gone || !m_responding) {
        return;
    }
    read(rootInterface, 1);
    read(playerInterface, 1);
}

void MprisPlayer::read(const QString &interface, int triesLeft)
{
    QDBusMessage m = method(propertiesInterface, u"GetAll"_s);
    m << interface;
    if (interface == playerInterface) {
        m_readingPlayer = true;
    }
    ask(m, [this, interface, triesLeft](const QDBusMessage &reply) {
        const bool ok = reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty();
        if (!ok && triesLeft > 1) {
            QTimer::singleShot(readAgainMs, this, [this, interface, triesLeft] {
                if (!m_gone) {
                    read(interface, triesLeft - 1);
                }
            });
            return;
        }
        const bool player = interface == playerInterface;
        if (player) {
            m_readingPlayer = false;
            m_playerRead = m_playerRead || ok;
        } else {
            m_rootRead = true;
        }
        if (ok) {
            const QVariantMap values = toMap(reply.arguments().constFirst());
            update(values);
            if (player && !values.contains(u"Position"_s)) {
                readPosition(); // some leave it out of GetAll
            }
        } else {
            qCDebug(lcPlayer) << busNames.value(0) << "does not answer for" << interface;
        }
        becomeReady();
    });
}

void MprisPlayer::onPropertiesChanged(const QString &interface, const QVariantMap &changedValues, const QStringList &invalidated)
{
    if (interface != playerInterface && interface != rootInterface) {
        return;
    }
    answered();
    update(changedValues);
    if (!invalidated.isEmpty()) {
        read(interface, 1); // named without their values
    } else if (!m_playerRead && !m_readingPlayer) {
        read(playerInterface, 1); // it did not answer when it appeared, and is up now
    }
}

void MprisPlayer::update(const QVariantMap &values)
{
    bool any = false;
    const auto set = [&any](auto &member, const auto &value) {
        if (member != value) {
            member = value;
            any = true;
        }
    };
    const auto flag = [&](const QString &name, bool &member) {
        if (const auto it = values.constFind(name); it != values.cend()) {
            set(member, it->toBool());
        }
    };
    const auto has = [&values](const QString &name) {
        return values.contains(name);
    };

    if (has(u"Identity"_s)) {
        set(m_identity, toText(values.value(u"Identity"_s)));
    }
    if (has(u"DesktopEntry"_s)) {
        set(m_desktopEntry, toText(values.value(u"DesktopEntry"_s)));
    }
    flag(u"CanRaise"_s, m_canRaise);
    flag(u"CanQuit"_s, m_canQuit);
    flag(u"CanSetFullscreen"_s, m_canSetFullscreen);
    flag(u"CanControl"_s, m_canControl);
    flag(u"CanPlay"_s, m_canPlay);
    flag(u"CanPause"_s, m_canPause);
    flag(u"CanGoNext"_s, m_canGoNext);
    flag(u"CanGoPrevious"_s, m_canGoPrevious);
    flag(u"CanSeek"_s, m_canSeek);

    if (has(u"Volume"_s)) {
        if (const auto v = toNumber(values.value(u"Volume"_s))) {
            const std::optional<double> now = std::max(0.0, *v);
            if (m_volume != now) {
                m_volumeIgnored = false; // it does change
            }
            set(m_volume, now);
        }
    }
    if (has(u"Shuffle"_s)) {
        set(m_shuffle, std::optional<bool>(values.value(u"Shuffle"_s).toBool()));
    }
    if (has(u"LoopStatus"_s)) {
        const QString l = toText(values.value(u"LoopStatus"_s));
        set(m_loop, std::optional<Loop>(l == "Track"_L1 ? Loop::Track : l == "Playlist"_L1 ? Loop::List : Loop::Off));
    }

    // What moves the clock. The place under the old state first, so the new
    // one goes on from it until the player says where it is.
    bool readAgain = false;
    const Status before = m_status;
    const qint64 at = position();
    if (has(u"PlaybackStatus"_s)) {
        const QString s = toText(values.value(u"PlaybackStatus"_s));
        const Status now = s == "Playing"_L1 ? Status::Playing : s == "Paused"_L1 ? Status::Paused : Status::Stopped;
        if (now != m_status) {
            m_status = now;
            any = readAgain = true;
        }
    }
    if (has(u"Rate"_s)) {
        // 0 or less is no rate for something that plays: 1 then.
        const double r = toNumber(values.value(u"Rate"_s)).value_or(1);
        const double now = r > 0 ? r : 1;
        if (now != m_rate) {
            m_rate = now;
            any = readAgain = true;
        }
    }
    if (readAgain) {
        setClock(before != m_status && m_status == Status::Stopped ? 0 : at);
    }
    if (has(u"Metadata"_s)) {
        const Track t = toTrack(toMap(values.value(u"Metadata"_s)));
        if (t != m_track) {
            if (t.key != m_track.key) {
                readAgain = true;
                if (!t.id.isEmpty() && !m_track.id.isEmpty() && t.id != m_track.id) {
                    setClock(0); // surely another track; else it may be a stream's new title
                }
            }
            m_track = t;
            m_browserPid = t.browserPid != 0 ? t.browserPid : m_browserPid;
            any = true;
        }
    }
    if (has(u"Position"_s)) { // GetAll's, and some players announce it (KDE Connect)
        if (const auto ms = toMilliseconds(values.value(u"Position"_s))) {
            m_hasPosition = true;
            m_positionProven = m_positionProven || *ms > 0;
            setClock(*ms);
            any = true;
        }
        if (readAgain) {
            m_recheck.start();
        }
    } else if (readAgain) {
        readPosition();
        m_recheck.start();
    }

    if (before != m_status) {
        Q_EMIT statusChanged(before);
    }
    if (any) {
        Q_EMIT changed();
    }
}

// ---- The clock ----

qint64 MprisPlayer::position() const
{
    if (!m_hasPosition) {
        return 0;
    }
    qint64 ms = m_clock.base;
    if (m_status == Status::Playing) {
        ms += qint64(double(m_clock.since.elapsed()) * m_rate);
    }
    ms = std::max<qint64>(0, ms);
    return m_track.length > 0 ? std::min(ms, m_track.length) : ms;
}

void MprisPlayer::setClock(qint64 ms)
{
    const qint64 was = position();
    m_clock.base = ms;
    m_clock.since.restart();
    if (std::abs(position() - was) > 50) { // PLACEHOLDER: closer is the calls' own delay
        Q_EMIT positionMoved();
    }
}

void MprisPlayer::readPosition(bool second)
{
    if (!m_responding || m_gone) {
        return;
    }
    QDBusMessage m = method(propertiesInterface, u"Get"_s);
    m << playerInterface << u"Position"_s;
    ask(m, [this, second](const QDBusMessage &reply) {
        if (m_beforeSeek) {
            return; // a seek is on its way: this is the place from before it
        }
        const bool had = m_hasPosition;
        const auto ms = reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() ? toMilliseconds(reply.arguments().constFirst()) : std::nullopt;
        if (!ms) {
            m_hasPosition = false;
        } else if (*ms == 0 && second && m_status == Status::Playing && !m_positionProven) {
            // A second into playing and still at 0: it does not know.
            m_hasPosition = false;
        } else {
            m_hasPosition = true;
            m_positionProven = m_positionProven || *ms > 0;
            setClock(*ms);
        }
        if (had != m_hasPosition) {
            Q_EMIT changed();
            Q_EMIT positionMoved();
        }
    });
}

void MprisPlayer::onSeeked(const QDBusMessage &message)
{
    answered();
    const auto ms = message.arguments().isEmpty() ? std::nullopt : toMilliseconds(message.arguments().constFirst());
    if (!ms) {
        readPosition();
        return;
    }
    const bool had = std::exchange(m_hasPosition, true);
    m_positionProven = true;
    m_beforeSeek.reset(); // it went there
    m_clock.base = *ms;
    m_clock.since.restart();
    if (!had) {
        Q_EMIT changed();
    }
    Q_EMIT positionMoved();
}

// ---- Requests ----

bool MprisPlayer::playPause()
{
    const bool pause = m_status == Status::Playing;
    return (pause ? canPause() : canPlay()) && send(u"playPause"_s, method(playerInterface, pause ? u"Pause"_s : u"Play"_s));
}

bool MprisPlayer::next()
{
    return canGoNext() && send(u"next"_s, method(playerInterface, u"Next"_s));
}

bool MprisPlayer::previous()
{
    return canGoPrevious() && send(u"previous"_s, method(playerInterface, u"Previous"_s));
}

bool MprisPlayer::raise(const QString &action)
{
    return m_canRaise && send(action, method(rootInterface, u"Raise"_s));
}

bool MprisPlayer::seekBy(qint64 ms)
{
    if (!canSeek() || !usable()) {
        return false;
    }
    QDBusMessage m = method(playerInterface, u"Seek"_s);
    m << qlonglong(ms) * 1000;
    if (!m_beforeSeek) {
        m_beforeSeek = m_clock;
    }
    // Seeks add up, so none may be left out: sent one by one.
    if (!send(u"seek"_s, m)) {
        return false;
    }
    if (m_hasPosition) {
        const qint64 to = position() + ms;
        m_clock.base = std::max<qint64>(0, m_track.length > 0 ? std::min(to, m_track.length) : to);
        m_clock.since.restart();
        Q_EMIT positionMoved();
    }
    return true;
}

bool MprisPlayer::seekTo(qint64 ms)
{
    if (!canSeek() || !usable()) {
        return false;
    }
    const qint64 to = std::max<qint64>(0, m_track.length > 0 ? std::min(ms, m_track.length) : ms);
    if (m_track.id.isEmpty()) {
        // SetPosition has to name the track; without its id, from where it is.
        return m_hasPosition && seekBy(to - position());
    }
    QDBusMessage m = method(playerInterface, u"SetPosition"_s);
    m << QVariant::fromValue(QDBusObjectPath(m_track.id)) << qlonglong(to) * 1000;
    if (!m_beforeSeek) {
        m_beforeSeek = m_clock;
    }
    if (!sendNewest(u"seek"_s, m)) {
        return false;
    }
    m_clock.base = to;
    m_clock.since.restart();
    Q_EMIT positionMoved();
    return true;
}

bool MprisPlayer::setVolume(double volume)
{
    if (!canSetVolume() || !std::isfinite(volume)) {
        return false;
    }
    // At most 100%, or what it is at already when that is more.
    const double to = std::clamp(volume, 0.0, std::max(1.0, *m_volume));
    const double before = *m_volume;
    if (!sendNewest(u"volume"_s, setter(u"Volume"_s, to))) {
        return false;
    }
    verify(u"volume"_s, u"Volume"_s, [this, before, to] {
        // A small step may round to the same level (a phone has 15): no proof.
        const bool kept = m_volume && std::abs(*m_volume - before) < 0.005 && std::abs(to - before) > 0.1;
        if (kept) {
            m_volumeIgnored = true;
            Q_EMIT changed();
        }
        return kept;
    });
    return true;
}

bool MprisPlayer::setShuffle(bool on)
{
    if (!m_shuffle || !m_canControl || !send(u"shuffle"_s, setter(u"Shuffle"_s, on))) {
        return false;
    }
    verify(u"shuffle"_s, u"Shuffle"_s, [this, on] {
        return m_shuffle != on;
    });
    return true;
}

bool MprisPlayer::setLoop(Loop loop)
{
    if (!m_loop || !m_canControl || !send(u"loop"_s, setter(u"LoopStatus"_s, loopName(loop)))) {
        return false;
    }
    verify(u"loop"_s, u"LoopStatus"_s, [this, loop] {
        return m_loop != loop;
    });
    return true;
}

void MprisPlayer::verify(const QString &action, const QString &property, const std::function<bool()> &kept)
{
    const int serial = ++m_verifying[action];
    QTimer::singleShot(verifyMs, this, [this, action, property, kept, serial] {
        if (m_gone || !m_responding || m_verifying.value(action) != serial) {
            return;
        }
        QDBusMessage m = method(propertiesInterface, u"Get"_s);
        m << playerInterface << property;
        ask(m, [this, action, property, kept, serial](const QDBusMessage &reply) {
            if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty() || m_verifying.value(action) != serial) {
                return;
            }
            // Players that change without saying so: this is how it is known.
            update({{property, reply.arguments().constFirst().value<QDBusVariant>().variant()}});
            if (kept()) {
                Q_EMIT requestFailed(action);
            }
        });
    });
}
