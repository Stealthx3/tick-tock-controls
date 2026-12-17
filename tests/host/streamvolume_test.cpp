// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The media volume by a player's PipeWire streams (StreamVolume, through
// MediaVolume): fake MPRIS players on a private session bus, and stand-in
// streams playing silence into the null sink of a private PipeWire and
// WirePlumber (outputvolume-real.sh). The stand-ins are what the browsers
// do: Firefox plays from its own process (a stream of this process), Chromium
// from a helper (a child process), and another app's stream is from a
// process that is no child of the player's.
//
// Started as `<test> --stand-in-stream <name>`, it is a stand-in stream alone.

#include <QDir>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <csignal>
#include <cstring>
#include <unistd.h>

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>

#include "bindings/mediavolume.h"
#include "bindings/streamvolume.h"
#include "fakeplayer.h"
#include "media/mediaplayersource.h"

namespace
{
/// A stream playing silence, on a thread of its own.
class StandInStream
{
public:
    ~StandInStream()
    {
        stop();
    }
    bool start(const char *name)
    {
        pw_init(nullptr, nullptr);
        m_loop = pw_thread_loop_new("tt-stand-in", nullptr);
        // No media.role: WirePlumber 0.5.8 remembers a volume by role, so
        // every stand-in would take the last one set.
        pw_properties *props = pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Playback",
                                                 PW_KEY_APP_NAME, name, PW_KEY_NODE_NAME, name, nullptr);
        m_events.version = PW_VERSION_STREAM_EVENTS;
        m_events.process = &StandInStream::process;
        m_stream = pw_stream_new_simple(pw_thread_loop_get_loop(m_loop), name, props, &m_events, this);
        uint8_t buffer[1024];
        spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
        spa_audio_info_raw info{};
        info.format = SPA_AUDIO_FORMAT_S16;
        info.rate = 48000;
        info.channels = 2;
        info.position[0] = SPA_AUDIO_CHANNEL_FL;
        info.position[1] = SPA_AUDIO_CHANNEL_FR;
        const spa_pod *params[1] = {spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info)};
        if (pw_stream_connect(m_stream, PW_DIRECTION_OUTPUT, PW_ID_ANY,
                              pw_stream_flags(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS), params, 1)
            < 0) {
            return false;
        }
        return pw_thread_loop_start(m_loop) == 0;
    }
    void stop()
    {
        if (!m_loop) {
            return;
        }
        pw_thread_loop_stop(m_loop);
        pw_stream_destroy(m_stream);
        pw_thread_loop_destroy(m_loop);
        m_loop = nullptr;
        m_stream = nullptr;
    }

private:
    static void process(void *data)
    {
        auto *self = static_cast<StandInStream *>(data);
        pw_buffer *b = pw_stream_dequeue_buffer(self->m_stream);
        if (!b) {
            return;
        }
        spa_data &d = b->buffer->datas[0];
        if (d.data) {
            const uint32_t size = std::min<uint32_t>(d.maxsize, 4 * 1024);
            std::memset(d.data, 0, size);
            d.chunk->offset = 0;
            d.chunk->stride = 4;
            d.chunk->size = size;
        }
        pw_stream_queue_buffer(self->m_stream, b);
    }

    pw_thread_loop *m_loop = nullptr;
    pw_stream *m_stream = nullptr;
    pw_stream_events m_events{};
};

/// A stream's channel volumes as PipeWire holds them (linear), by a property
/// of its node (node.name unless said); empty while there is no such node.
QList<double> channelsOf(const QString &name, const QString &key = u"node.name"_s)
{
    QProcess dump;
    dump.start(u"pw-dump"_s, {});
    if (!dump.waitForFinished(5000)) {
        return {};
    }
    const QJsonArray objects = QJsonDocument::fromJson(dump.readAllStandardOutput()).array();
    for (const QJsonValue &o : objects) {
        const QJsonObject info = o.toObject().value("info"_L1).toObject();
        if (info.value("props"_L1).toObject().value(key).toVariant().toString() != name) {
            continue;
        }
        for (const QJsonValue &p : info.value("params"_L1).toObject().value("Props"_L1).toArray()) {
            const QJsonArray volumes = p.toObject().value("channelVolumes"_L1).toArray();
            if (!volumes.isEmpty()) {
                QList<double> out;
                for (const QJsonValue &v : volumes) {
                    out.append(v.toDouble());
                }
                return out;
            }
        }
    }
    return {};
}
/// The id of the node of that name, or -1.
int nodeIdOf(const QString &name)
{
    QProcess dump;
    dump.start(u"pw-dump"_s, {});
    if (!dump.waitForFinished(5000)) {
        return -1;
    }
    for (const QJsonValue &o : QJsonDocument::fromJson(dump.readAllStandardOutput()).array()) {
        const QJsonObject object = o.toObject();
        if (object.value("type"_L1).toString() == "PipeWire:Interface:Node"_L1
            && object.value("info"_L1).toObject().value("props"_L1).toObject().value("node.name"_L1).toString() == name) {
            return object.value("id"_L1).toInt();
        }
    }
    return -1;
}
/// The same on the cubic scale the binding speaks (the first channel).
double cubicOf(const QString &name, const QString &key = u"node.name"_s)
{
    const QList<double> c = channelsOf(name, key);
    return c.isEmpty() ? -1 : std::cbrt(c.constFirst());
}

/// A stand-in stream in another process: a child of this one, or, detached,
/// a process that is no child of it.
struct StreamProcess {
    qint64 pid = 0;
    QProcess child;
    void startChild(const QString &name)
    {
        child.start(QCoreApplication::applicationFilePath(), {u"--stand-in-stream"_s, name});
        child.waitForStarted();
        pid = child.processId();
    }
    void startDetached(const QString &name)
    {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {u"--stand-in-stream"_s, name}, {}, &pid);
    }
    ~StreamProcess()
    {
        if (child.state() != QProcess::NotRunning) {
            child.kill();
            child.waitForFinished(2000);
        } else if (pid > 0) {
            ::kill(pid_t(pid), SIGTERM);
        }
    }
};
} // namespace

class StreamVolumeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void whichStreamsArePlayers()
    {
        using ticktock::media::StreamOwner;
        // 10 is the browser; 11 its helper, 12 that helper's child; 20 another app.
        const QHash<uint, uint> parents{{11, 10}, {12, 11}, {10, 1}, {20, 1}, {30, 1}};
        const auto parent = [&parents](uint pid) {
            return parents.value(pid);
        };
        const QHash<uint, QString> apps{{30, u"org.example.Player"_s}};
        const auto app = [&apps](uint pid) {
            return apps.value(pid);
        };
        const auto ours = [&](const StreamOwner &s, uint player, const QString &flatpak = {}) {
            return ticktock::media::streamOfPlayer(s, player, flatpak, parent, app);
        };
        QVERIFY(ours({{10}, {}}, 10)); // its own process (Firefox)
        QVERIFY(ours({{12}, {}}, 10)); // a helper's (Chromium), at any depth
        QVERIFY(ours({{999, 11}, {}}, 10)); // either of the stream's processes
        QVERIFY(!ours({{20}, {}}, 10)); // another app
        QVERIFY(!ours({{10}, {}}, 11)); // the parent is not the child's
        QVERIFY(!ours({{10}, {}}, 0)); // no player
        QVERIFY(!ours({{1}, {}}, 1));
        // A Flatpak player: its bus name's owner is the proxy (40), no kin of
        // the app; its streams by the app's id, from the portal or its process.
        QVERIFY(ours({{}, u"org.example.Player"_s}, 40, u"org.example.Player"_s));
        QVERIFY(ours({{30}, {}}, 40, u"org.example.Player"_s));
        QVERIFY(!ours({{30}, {}}, 40));
        QVERIFY(!ours({{20}, u"org.example.Other"_s}, 40, u"org.example.Player"_s));
    }

    void theParentOfAProcess()
    {
        QTemporaryDir proc;
        QVERIFY(QDir(proc.path()).mkpath(u"123"_s));
        QFile stat(proc.path() + "/123/stat"_L1);
        QVERIFY(stat.open(QIODevice::WriteOnly));
        stat.write("123 (a) b (c) S 77 123 123 0 -1 4194560\n"); // a name with spaces and parentheses
        stat.close();
        QCOMPARE(ticktock::media::parentOf(123, proc.path()), 77u);
        QCOMPARE(ticktock::media::parentOf(124, proc.path()), 0u);
        QCOMPARE(ticktock::media::parentOf(uint(getpid())), uint(getppid()));
    }

    void aPlayerWithoutVolumeUsesItsStream()
    {
        // Firefox: no MPRIS volume, and it plays from its own process.
        FakePlayer a(u"firefox"_s);
        a.player.remove(u"Volume"_s);
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        QCOMPARE(s.playerPid(), uint(getpid()));
        QVERIFY(!s.canSetVolume());
        MediaVolumeBinding v;
        v.setSource(&s);
        QTest::qWait(500);
        QVERIFY(!v.available()); // nothing playing yet
        StreamProcess other;
        other.startDetached(u"tt-other-app"_s);
        QTRY_VERIFY(cubicOf(u"tt-other-app"_s) > 0.99);
        QTest::qWait(300);
        QVERIFY(!v.available()); // not its stream
        StandInStream own;
        QVERIFY(own.start("tt-firefox"));
        QTRY_VERIFY_WITH_TIMEOUT(v.available(), 5000);
        QCOMPARE(v.route(), u"stream"_s);
        QCOMPARE(v.labelText(), u"FIREFOX"_s);
        QVERIFY(std::abs(v.value() - 1) < 0.01);
        v.requestValue(0.3);
        QTRY_VERIFY(std::abs(cubicOf(u"tt-firefox"_s) - 0.3) < 0.01);
        QTRY_VERIFY(std::abs(v.value() - 0.3) < 0.01);
        QVERIFY(cubicOf(u"tt-other-app"_s) > 0.99); // the other app is as it was
        QVERIFY(a.calls.isEmpty()); // nothing went to the player
        // Set elsewhere (Plasma's applications slider): it follows.
        const int node = nodeIdOf(u"tt-firefox"_s);
        QVERIFY(node > 0);
        QVERIFY(QProcess::execute(u"pw-cli"_s, {u"set-param"_s, QString::number(node), u"Props"_s, u"{ channelVolumes: [ 0.125, 0.125 ] }"_s}) == 0);
        QTRY_VERIFY(std::abs(v.value() - 0.5) < 0.01);
        // The stream ends: nothing to set.
        own.stop();
        QTRY_VERIFY(!v.available());
        QCOMPARE(v.route(), QString());
    }

    void aPlayerThatIgnoresItsVolumeUsesItsHelpersStream()
    {
        // Chromium: an MPRIS volume it ignores, and its sound from a helper.
        FakePlayer a(u"chromium"_s);
        a.player.insert(u"Volume"_s, 1.0);
        a.ignores = true;
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        MediaVolumeBinding v;
        v.setSource(&s);
        StreamProcess helper, other;
        helper.startChild(u"tt-chromium"_s);
        other.startDetached(u"tt-other-app"_s);
        QTRY_VERIFY(cubicOf(u"tt-chromium"_s) > 0.99);
        QTRY_VERIFY(cubicOf(u"tt-other-app"_s) > 0.99);
        // At first it looks like a working volume.
        QCOMPARE(v.route(), u"player"_s);
        QVERIFY(v.available());
        QSignalSpy rejected(&v, SIGNAL(rejected()));
        v.requestValue(0.4);
        QTRY_COMPARE(a.calls, QStringList{u"Volume=0.4"_s});
        // Once it is seen to keep its own, its streams take the value.
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(cubicOf(u"tt-chromium"_s) - 0.4) < 0.01, 5000);
        QCOMPARE(v.route(), u"stream"_s);
        QTRY_VERIFY(std::abs(v.value() - 0.4) < 0.01);
        QCOMPARE(rejected.count(), 0);
        v.requestValue(0.2);
        QTRY_VERIFY(std::abs(cubicOf(u"tt-chromium"_s) - 0.2) < 0.01);
        QCOMPARE(a.calls.size(), 1); // no more to the player
        QVERIFY(cubicOf(u"tt-other-app"_s) > 0.99);
    }

    void aWorkingVolumeStaysThePlayers()
    {
        FakePlayer a(u"elisa"_s);
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        MediaVolumeBinding v;
        v.setSource(&s);
        StreamProcess helper;
        helper.startChild(u"tt-elisa"_s);
        QTRY_VERIFY(cubicOf(u"tt-elisa"_s) > 0.99);
        QTest::qWait(300);
        QCOMPARE(v.route(), u"player"_s);
        QCOMPARE(v.value(), 0.5);
        v.requestValue(0.7);
        QTRY_COMPARE(a.calls.size(), 1);
        QVERIFY(a.calls.constFirst().startsWith(u"Volume=0.7"_s));
        QTest::qWait(2000); // past the check that it took it
        QCOMPARE(v.route(), u"player"_s);
        QVERIFY(cubicOf(u"tt-elisa"_s) > 0.99); // its stream is left alone
    }

    void aPulseAudioClientsStream()
    {
        // Browsers play through PulseAudio's interface, PipeWire's
        // pipewire-pulse: a helper's stream that way (pacat, a child).
        if (qEnvironmentVariable("TT_PULSE") != "1"_L1 || QStandardPaths::findExecutable(u"pacat"_s).isEmpty()) {
            QSKIP("needs pipewire-pulse and pacat");
        }
        FakePlayer a(u"chromium"_s);
        a.player.remove(u"Volume"_s);
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        MediaVolumeBinding v;
        v.setSource(&s);
        QProcess pacat;
        pacat.start(u"pacat"_s, {u"--playback"_s, u"--client-name=tt-pulse"_s, u"/dev/zero"_s});
        QVERIFY(pacat.waitForStarted());
        const QString pid = QString::number(pacat.processId());
        QTRY_VERIFY_WITH_TIMEOUT(cubicOf(pid, u"application.process.id"_s) > 0.99, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(v.available(), 5000);
        QCOMPARE(v.route(), u"stream"_s);
        v.requestValue(0.6);
        QTRY_VERIFY(std::abs(cubicOf(pid, u"application.process.id"_s) - 0.6) < 0.01);
        pacat.kill();
        pacat.waitForFinished(2000);
        QTRY_VERIFY(!v.available());
    }

    void anotherPlayerOtherStreams()
    {
        // The stream follows the player the control shows.
        FakePlayer a(u"firefox"_s), b(u"other"_s, u"Paused"_s);
        a.player.remove(u"Volume"_s);
        b.player.remove(u"Volume"_s);
        a.appear();
        b.appear();
        MediaPlayerSource s;
        QTRY_COMPARE(s.players().size(), 3);
        QTRY_COMPARE(s.playerId(), a.name);
        MediaVolumeBinding v;
        v.setSource(&s);
        StandInStream own;
        QVERIFY(own.start("tt-firefox"));
        QTRY_VERIFY_WITH_TIMEOUT(v.available(), 5000);
        // Both fake players are this process: a pid can't tell them apart,
        // so choosing the other shows the same stream. Without a player, none.
        QVERIFY(s.choose(b.name));
        QTRY_COMPARE(s.playerId(), b.name);
        QVERIFY(v.available());
        a.leave();
        b.leave();
        QTRY_VERIFY(!s.available());
        QTRY_VERIFY(!v.available());
    }
};

int main(int argc, char **argv)
{
    if (argc > 2 && std::strcmp(argv[1], "--stand-in-stream") == 0) {
        StandInStream stream;
        if (!stream.start(argv[2])) {
            return 1;
        }
        alarm(120); // never outlives a test that crashed: SIGALRM ends it
        for (;;) {
            pause();
        }
    }
    QGuiApplication app(argc, argv);
    StreamVolumeTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "streamvolume_test.moc"
