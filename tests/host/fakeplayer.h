// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A media player for the tests: on a D-Bus connection of its own, answering
// raw messages, so it can leave things out, send the wrong types, ignore what
// it is told, or hang.

#pragma once

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QElapsedTimer>
#include <QStringList>
#include <QVariantMap>

using namespace Qt::StringLiterals;

inline const QString mpris = u"org.mpris.MediaPlayer2."_s;
inline const QString playerInterface = u"org.mpris.MediaPlayer2.Player"_s;

inline QVariantMap metadata(const QString &title, const QString &id = u"/track/1"_s, qint64 lengthMs = 200000)
{
    return {{u"mpris:trackid"_s, QVariant::fromValue(QDBusObjectPath(id))},
            {u"mpris:length"_s, qlonglong(lengthMs * 1000)},
            {u"xesam:title"_s, title},
            {u"xesam:artist"_s, QStringList{u"Ann"_s, u"Bob"_s}},
            {u"xesam:album"_s, u"First"_s}};
}

class FakePlayer : public QDBusVirtualObject
{
public:
    explicit FakePlayer(const QString &stem, const QString &status = u"Playing"_s)
        : name(mpris + stem)
        , m_connection(u"fake-%1"_s.arg(++s_count))
        , bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_connection))
    {
        root = {{u"Identity"_s, stem.toUpper()}, {u"CanRaise"_s, true}, {u"CanQuit"_s, false}};
        for (const char *can : {"CanControl", "CanPlay", "CanPause", "CanGoNext", "CanGoPrevious", "CanSeek"}) {
            player.insert(QString::fromLatin1(can), true);
        }
        player.insert(u"PlaybackStatus"_s, status);
        player.insert(u"Rate"_s, 1.0);
        player.insert(u"Volume"_s, 0.5);
        player.insert(u"Shuffle"_s, false);
        player.insert(u"LoopStatus"_s, u"None"_s);
        player.insert(u"Position"_s, qlonglong(10'000'000));
        player.insert(u"Metadata"_s, metadata(u"Song of "_s + stem));
    }
    ~FakePlayer() override
    {
        leave();
    }

    /// On the bus, under its name.
    void appear()
    {
        m_since.start();
        bus.registerVirtualObject(u"/org/mpris/MediaPlayer2"_s, this);
        bus.registerService(name);
    }
    void leave()
    {
        if (!m_connection.isEmpty()) {
            bus = QDBusConnection(QString());
            QDBusConnection::disconnectFromBus(m_connection);
            m_connection.clear();
        }
    }
    void announce(const QVariantMap &changed, const QStringList &invalidated = {})
    {
        for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
            player.insert(it.key(), it.value());
        }
        signal(changed, invalidated);
    }
    void signal(const QVariantMap &changed, const QStringList &invalidated = {})
    {
        QDBusMessage m = QDBusMessage::createSignal(u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
        m << playerInterface << changed << invalidated;
        bus.send(m);
    }
    void setStatus(const QString &status)
    {
        announce({{u"PlaybackStatus"_s, status}});
    }
    void seeked(const QVariant &us)
    {
        player.insert(u"Position"_s, us);
        QDBusMessage m = QDBusMessage::createSignal(u"/org/mpris/MediaPlayer2"_s, playerInterface, u"Seeked"_s);
        m << us;
        bus.send(m);
    }
    void wake()
    {
        hangs = false;
        for (const QDBusMessage &m : std::exchange(m_held, {})) {
            answer(m);
        }
    }

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &m, const QDBusConnection &) override
    {
        if (hangs) {
            m_held << m;
            return true;
        }
        answer(m);
        return true;
    }

    const QString name;
    QVariantMap root;
    QVariantMap player;
    bool hangs = false;
    bool refuses = false; ///< Answers calls with an error.
    bool ignores = false; ///< Says yes and does nothing.
    bool silent = false; ///< Does it and does not say so.
    QStringList calls; ///< Methods and sets: "Next", "Volume=0.7".
    int positionReads = 0;
    bool runs = false; ///< Its song goes on by itself.

private:
    void answer(const QDBusMessage &m)
    {
        const QVariantList args = m.arguments();
        const QString member = m.member();
        if (member == "GetAll"_L1) {
            const bool isPlayer = args.value(0).toString() == playerInterface;
            bus.send(m.createReply(QVariant(isPlayer ? player : root)));
            return;
        }
        if (member == "Get"_L1) {
            const QString property = args.value(1).toString();
            positionReads += property == "Position"_L1;
            if (runs && property == "Position"_L1) {
                player.insert(property, player.value(property).toLongLong() + m_since.nsecsElapsed() / 1000);
                m_since.restart();
            }
            if (player.contains(property)) {
                bus.send(m.createReply(QVariant::fromValue(QDBusVariant(player.value(property)))));
            } else {
                bus.send(m.createErrorReply(QDBusError::UnknownProperty, u"no "_s + property));
            }
            return;
        }
        QVariantMap changed;
        if (member == "Set"_L1) {
            const QVariant value = args.value(2).value<QDBusVariant>().variant();
            calls << args.value(1).toString() + u'=' + value.toString();
            changed.insert(args.value(1).toString(), value);
        } else {
            QString call = member;
            for (const QVariant &a : args) {
                call += u' ' + (a.metaType() == QMetaType::fromType<QDBusObjectPath>() ? a.value<QDBusObjectPath>().path() : a.toString());
            }
            calls << call;
            if (member == "Play"_L1 || member == "Pause"_L1) {
                changed.insert(u"PlaybackStatus"_s, member == "Play"_L1 ? u"Playing"_s : u"Paused"_s);
            }
        }
        if (refuses) {
            bus.send(m.createErrorReply(QDBusError::Failed, u"no"_s));
            return;
        }
        bus.send(m.createReply());
        if (ignores) {
            return;
        }
        if (member == "SetPosition"_L1) {
            m_since.restart();
            player.insert(u"Position"_s, args.value(1));
            if (!silent) {
                seeked(args.value(1));
            }
        }
        for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
            player.insert(it.key(), it.value());
        }
        if (!silent && !changed.isEmpty()) {
            signal(changed);
        }
    }

    static inline int s_count = 0;
    QString m_connection;
    QDBusConnection bus;
    QList<QDBusMessage> m_held;
    QElapsedTimer m_since;

public:
    bool alsoNamed(const QString &other)
    {
        return bus.registerService(other);
    }
    bool dropName(const QString &other)
    {
        return bus.unregisterService(other);
    }
};
