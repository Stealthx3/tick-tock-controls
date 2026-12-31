// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// MediaPlayerSource against fake players on a private session bus
// (dbus-run-session), each on a connection of its own, that leave things
// out, send the wrong types, ignore what they are told or hang. Apps, config
// and cache are in private folders. With TICKTOCK_REAL_PLAYER=1 only the
// last case runs, and only reads: whatever real player is on the bus.

#include <KService>
#include <KSycoca>
#include <QBuffer>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include "fakeplayer.h"
#include "media/mediaplayersource.h"

using namespace Qt::StringLiterals;

namespace
{
QByteArray png(const QColor &color)
{
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(color);
    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return out;
}

QColor colorOf(const QUrl &file)
{
    return QImage(file.toLocalFile()).pixelColor(1, 1);
}
} // namespace

/// Serves covers: /red and /blue, /html, /big, /svg, and 404 for the rest.
class CoverServer : public QTcpServer
{
public:
    CoverServer()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    const QByteArray path = s->readAll().split(' ').value(1);
                    asked << QString::fromLatin1(path);
                    if (path.startsWith("/slow")) {
                        return;
                    }
                    QByteArray body = path.startsWith("/red") ? png(Qt::red)
                        : path.startsWith("/blue")            ? png(Qt::blue)
                        : path.startsWith("/html")            ? QByteArray("<html>no picture</html>")
                        : path.startsWith("/svg")             ? QByteArray("<svg xmlns='http://www.w3.org/2000/svg' width='8' height='8'/>")
                        : path.startsWith("/big")             ? QByteArray(CoverCache::maxBytes + 1, 'x')
                                                              : QByteArray();
                    s->write((body.isEmpty() ? "HTTP/1.1 404 Not Found" : "HTTP/1.1 200 OK") + QByteArray("\r\nConnection: close\r\nContent-Length: ")
                             + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    s->disconnectFromHost();
                });
            }
        });
    }
    QString url(const QString &path) const
    {
        return u"http://127.0.0.1:%1/%2"_s.arg(serverPort()).arg(path);
    }
    QStringList asked;
};

class MediaPlayerTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_home;

    static bool real()
    {
        return qEnvironmentVariableIntValue("TICKTOCK_REAL_PLAYER") == 1;
    }
    /// Near `expected` on the clock.
    static bool near(qint64 ms, qint64 expected, qint64 by = 400)
    {
        return std::abs(ms - expected) <= by;
    }
    static QStringList ids(const MediaPlayerSource &s)
    {
        QStringList out;
        for (const QVariant &p : s.players()) {
            const QVariantMap m = p.toMap();
            if (!m.value(u"automatic"_s).toBool()) {
                out << m.value(u"id"_s).toString().mid(mpris.size());
            }
        }
        return out;
    }
    void installApp(const QString &id, const QString &exec)
    {
        QDir().mkpath(m_home.filePath(u"data/applications"_s));
        QFile f(m_home.filePath(u"data/applications/%1.desktop"_s.arg(id)));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(u"[Desktop Entry]\nType=Application\nName=App %1\nIcon=icon-%1\nExec=%2\nMimeType=audio/mpeg;\n"_s.arg(id, exec).toUtf8());
    }
    static void rebuildSycoca()
    {
        QProcess p;
        p.start(u"kbuildsycoca6"_s, {u"--noincremental"_s});
        QVERIFY2(p.waitForFinished(30000), "kbuildsycoca6");
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (real()) {
            return;
        }
        // No app but the test's own: only the MIME types are the system's.
        for (const char *dir : {"data", "dirs", "config", "cache"}) {
            QVERIFY(QDir(m_home.path()).mkpath(QString::fromLatin1(dir)));
        }
        // KDE's database lists the apps of a menu; a session names Plasma's
        // (XDG_MENU_PREFIX), and not every system has one without a prefix.
        QVERIFY(QDir(m_home.path()).mkpath(u"config/menus"_s));
        QFile menu(m_home.filePath(u"config/menus/applications.menu"_s));
        QVERIFY(menu.open(QIODevice::WriteOnly));
        menu.write("<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/><Include><All/></Include></Menu>\n");
        menu.close();
        qunsetenv("XDG_MENU_PREFIX");
        QFile::link(u"/usr/share/mime"_s, m_home.filePath(u"dirs/mime"_s));
        qputenv("XDG_DATA_HOME", m_home.filePath(u"data"_s).toUtf8());
        qputenv("XDG_DATA_DIRS", m_home.filePath(u"dirs"_s).toUtf8());
        qputenv("XDG_CONFIG_HOME", m_home.filePath(u"config"_s).toUtf8());
        qputenv("XDG_CACHE_HOME", m_home.filePath(u"cache"_s).toUtf8());
        rebuildSycoca();
    }
    void init()
    {
        const bool realCase = QLatin1StringView(QTest::currentTestFunction()) == "aRealPlayer"_L1;
        if (real() != realCase) {
            QSKIP(real() ? "only the real player's case" : "set TICKTOCK_REAL_PLAYER=1 with a player on the session bus");
        }
    }

    // ---- What it gives ----

    void withoutAPlayer()
    {
        MediaPlayerSource s;
        QTest::qWait(100);
        QVERIFY(!s.available());
        QVERIFY(s.players().isEmpty());
        QCOMPARE(s.status(), u"stopped"_s);
        QCOMPARE(s.position(), 0);
        QVERIFY(!s.canPlay() && !s.canSeek() && !s.hasVolume() && !s.hasPosition());
        QVERIFY(s.responding());
        QVERIFY(!s.playPause() && !s.next() && !s.seekTo(5) && !s.setVolume(1) && !s.setLoop(u"track"_s) && !s.raise());
        QVERIFY(!s.choose(mpris + "nobody"_L1));
        QVERIFY(s.choose({}));
    }

    void readsAPlayer()
    {
        FakePlayer a(u"alpha"_s);
        a.player.insert(u"LoopStatus"_s, u"Playlist"_s);
        a.player.insert(u"Shuffle"_s, true);
        a.appear(); // there first
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        QCOMPARE(s.playerId(), a.name);
        QCOMPARE(s.playerName(), u"ALPHA"_s);
        QCOMPARE(s.playerIcon(), u"emblem-music-symbolic"_s); // Plasma's, without a desktop entry
        QVERIFY(s.playing());
        QCOMPARE(s.title(), u"Song of alpha"_s);
        QCOMPARE(s.artist(), u"Ann, Bob"_s);
        QCOMPARE(s.album(), u"First"_s);
        QCOMPARE(s.length(), 200000);
        QVERIFY(s.hasPosition());
        QVERIFY2(near(s.position(), 10000), qPrintable(QString::number(s.position())));
        QCOMPARE(s.volume(), 0.5);
        QVERIFY(s.hasVolume() && s.canSetVolume());
        QVERIFY(s.hasShuffle() && s.shuffle());
        QCOMPARE(s.loop(), u"list"_s);
        QVERIFY(s.canControl() && s.canPlay() && s.canPause() && s.canGoNext() && s.canGoPrevious() && s.canSeek() && s.canRaise());
        QVERIFY(!s.canQuit() && !s.canSetFullscreen());
        // The list: automatic first, which is the choice and follows it.
        QCOMPARE(s.players().size(), 2);
        const QVariantMap automatic = s.players().at(0).toMap();
        QCOMPARE(automatic.value(u"automatic"_s).toBool(), true);
        QCOMPARE(automatic.value(u"name"_s).toString(), u"Choose player automatically"_s);
        QCOMPARE(automatic.value(u"title"_s).toString(), u"Song of alpha"_s);
        QCOMPARE(automatic.value(u"current"_s).toBool(), true);
        QCOMPARE(s.players().at(1).toMap().value(u"current"_s).toBool(), false);
        QVERIFY(s.automatic());
        QCOMPARE(s.followedId(), a.name);
        QCOMPARE(s.followedName(), u"ALPHA"_s);
        // And when it goes, nothing of it stays.
        a.leave();
        QTRY_VERIFY(!s.available());
        QCOMPARE(s.title(), QString());
        QCOMPARE(s.status(), u"stopped"_s);
        QVERIFY(s.players().isEmpty());
    }

    // ---- Which one counts ----

    // As Plasma's media widget (libkmpris 6.6 to 6.8).

    void automaticFollowsWhatPlays()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s, u"Paused"_s), b(u"beta"_s, u"Paused"_s), c(u"gamma"_s, u"Stopped"_s);
        a.appear();
        QTRY_COMPARE(s.playerId(), a.name); // the first there is, playing or not
        b.appear();
        QTRY_COMPARE(ids(s), (QStringList{u"alpha"_s, u"beta"_s}));
        c.appear();
        QTRY_COMPARE(ids(s).size(), 3);
        QCOMPARE(s.playerId(), a.name);
        b.setStatus(u"Playing"_s);
        QTRY_COMPARE(s.playerId(), b.name); // the one that plays
        a.setStatus(u"Playing"_s);
        c.setStatus(u"Playing"_s);
        QTest::qWait(100);
        QCOMPARE(s.playerId(), b.name); // kept while it plays, whoever else starts
        b.setStatus(u"Paused"_s);
        QTRY_COMPARE(s.playerId(), a.name); // the first that still plays
        c.setStatus(u"Paused"_s);
        a.setStatus(u"Paused"_s);
        QTRY_COMPARE(s.status(), u"paused"_s);
        QCOMPARE(s.playerId(), a.name); // none plays: kept
        a.setStatus(u"Stopped"_s);
        QTRY_COMPARE(s.status(), u"stopped"_s);
        QCOMPARE(s.playerId(), a.name);
        a.leave();
        QTRY_COMPARE(s.playerId(), b.name); // gone: the first there is
    }

    void aNewPlayerThatPlays()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s, u"Paused"_s), b(u"beta"_s), c(u"gamma"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        b.appear();
        QTRY_COMPARE(s.playerId(), b.name); // nothing played
        c.appear();
        QTRY_COMPARE(ids(s).size(), 3);
        QCOMPARE(s.playerId(), b.name); // b does
    }

    void theChosenOneStaysUntilItGoes()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s), b(u"beta"_s, u"Paused"_s);
        a.appear();
        b.appear();
        QTRY_COMPARE(ids(s).size(), 2);
        QCOMPARE(s.playerId(), a.name);
        QSignalSpy changed(&s, &MediaPlayerSource::changed);
        QVERIFY(s.choose(b.name));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(s.playerId(), b.name);
        QVERIFY(!s.automatic());
        QCOMPARE(s.followedId(), a.name); // automatic would still be there
        a.setStatus(u"Paused"_s);
        a.setStatus(u"Playing"_s);
        QTest::qWait(100);
        QCOMPARE(s.playerId(), b.name);
        // Another, and back to automatic.
        QVERIFY(s.choose(a.name));
        QCOMPARE(s.playerId(), a.name);
        QVERIFY(!s.automatic()); // the same player as automatic's, but chosen
        changed.clear();
        QVERIFY(s.choose({}));
        QVERIFY(s.automatic());
        QCOMPARE(s.playerId(), a.name);
        QCOMPARE(changed.count(), 1);
        // Gone: automatic again, and not chosen when it comes back.
        QVERIFY(s.choose(b.name));
        b.leave();
        QTRY_VERIFY(s.automatic());
        QCOMPARE(s.playerId(), a.name);
        FakePlayer again(u"beta"_s, u"Paused"_s);
        again.appear();
        QTRY_COMPARE(ids(s).size(), 2);
        QVERIFY(s.automatic());
    }

    void onePlayerUnderTwoNames()
    {
        MediaPlayerSource s;
        FakePlayer vlc(u"vlc"_s);
        vlc.appear();
        QVERIFY(vlc.alsoNamed(mpris + "vlc.instance42"_L1));
        QTRY_VERIFY(s.available());
        QTest::qWait(100);
        QCOMPARE(ids(s), QStringList{u"vlc"_s});
        QVERIFY(s.choose(mpris + "vlc.instance42"_L1));
        QVERIFY(vlc.dropName(vlc.name));
        QTRY_COMPARE(ids(s), QStringList{u"vlc.instance42"_s});
        QCOMPARE(s.playerId(), mpris + "vlc.instance42"_L1);
        QVERIFY(!s.automatic());
    }

    void noProxies()
    {
        MediaPlayerSource s;
        FakePlayer proxy(u"playerctld"_s);
        proxy.appear();
        QTest::qWait(200);
        QVERIFY(!s.available());
    }

    void aPlayerWithoutANameIsNone()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.root.remove(u"Identity"_s);
        a.appear();
        QTest::qWait(300);
        QVERIFY(!s.available());
    }

    void browserIntegrationStandsForTheBrowser()
    {
        MediaPlayerSource s;
        FakePlayer own(u"chromium.instance7"_s), extra(u"plasma-browser-integration"_s, u"Paused"_s), other(u"other"_s, u"Paused"_s);
        own.appear();
        QTRY_COMPARE(s.playerId(), own.name);
        QVERIFY(s.choose(own.name));
        // Browser integration names the browser's process (here the test's).
        QVariantMap m = metadata(u"Clip"_s);
        m.insert(u"kde:pid"_s, uint(QCoreApplication::applicationPid()));
        extra.player.insert(u"Metadata"_s, m);
        extra.appear();
        QTRY_COMPARE(ids(s), QStringList{u"plasma-browser-integration"_s});
        QCOMPARE(s.playerId(), extra.name);
        QVERIFY(s.automatic()); // what was chosen is out of the list
        extra.leave();
        QTRY_COMPARE(ids(s), QStringList{u"chromium.instance7"_s}); // and back
        QCOMPARE(s.playerId(), own.name);
    }

    void namesAndIcons()
    {
        installApp(u"org.example.Tunes"_s, u"/bin/true"_s);
        rebuildSycoca();
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.root.insert(u"DesktopEntry"_s, u"org.example.Tunes"_s);
        a.appear();
        QTRY_COMPARE(s.playerName(), u"ALPHA"_s); // its own name, not its launcher's
        QCOMPARE(s.playerIcon(), u"icon-org.example.Tunes"_s);
        a.leave();
        QVERIFY(QFile::remove(m_home.filePath(u"data/applications/org.example.Tunes.desktop"_s)));
        rebuildSycoca();
    }

    void phonesCount()
    {
        MediaPlayerSource s;
        FakePlayer phone(u"kdeconnect.mpris_000001"_s);
        phone.root.insert(u"Identity"_s, u"Tunes - Phone"_s);
        phone.root.insert(u"CanRaise"_s, false);
        phone.appear();
        QTRY_COMPARE(s.playerName(), u"Tunes - Phone"_s);
        // It announces its position in PropertiesChanged.
        phone.announce({{u"Position"_s, qlonglong(60'000'000)}});
        QTRY_VERIFY(near(s.position(), 60000));
    }

    void aPhonesPlayerHasKdeConnectsIcon()
    {
        const auto entry = [](const MediaPlayerSource &s, int i) {
            return s.players().value(i).toMap();
        };
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s, u"Paused"_s);
        a.appear();
        QTRY_COMPARE(s.players().size(), 2);
        QCOMPARE(entry(s, 1).value(u"through"_s).toString(), QString());
        // KDE Connect's bus name and desktop entry, which is not installed here.
        FakePlayer phone(u"kdeconnect.mpris_0123456789abcdef0123456789abcdef"_s);
        phone.root.insert(u"Identity"_s, u"Tunes - Phone"_s);
        phone.root.insert(u"CanRaise"_s, false);
        phone.root.insert(u"DesktopEntry"_s, u"org.kde.kdeconnect.app"_s);
        phone.appear();
        QTRY_COMPARE(s.players().size(), 3);
        QCOMPARE(entry(s, 2).value(u"name"_s).toString(), u"Tunes - Phone"_s);
        QCOMPARE(entry(s, 2).value(u"icon"_s).toString(), u"kdeconnect"_s);
        QCOMPARE(entry(s, 2).value(u"through"_s).toString(), u"KDE Connect"_s);
        QCOMPARE(entry(s, 2).value(u"shortName"_s).toString(), u"Phone"_s);
        QCOMPARE(entry(s, 1).value(u"shortName"_s).toString(), QString()); // not a phone's
        QCOMPARE(s.playerIcon(), u"kdeconnect"_s); // it plays: automatic's
        // One that names another app, or none: the same.
        FakePlayer other(u"kdeconnect.mpris_2"_s);
        other.root.insert(u"DesktopEntry"_s, u"org.example.Tunes"_s);
        other.appear();
        FakePlayer none(u"kdeconnect.mpris_3"_s);
        none.appear();
        QTRY_COMPARE(s.players().size(), 5);
        QCOMPARE(entry(s, 3).value(u"icon"_s).toString(), u"kdeconnect"_s);
        QCOMPARE(entry(s, 4).value(u"icon"_s).toString(), u"kdeconnect"_s);
        QCOMPARE(entry(s, 4).value(u"shortName"_s).toString(), QString()); // no " - " in its name
        // The last " - " counts: right for a player's, the known limit for a phone's.
        FakePlayer dashed(u"kdeconnect.mpris_4"_s);
        dashed.root.insert(u"Identity"_s, u"Tunes - Beta - Phone"_s);
        dashed.appear();
        QTRY_COMPARE(s.players().size(), 6);
        QCOMPARE(entry(s, 5).value(u"shortName"_s).toString(), u"Phone"_s);
        // Another app's player with " - " in its name keeps all of it.
        FakePlayer local(u"other"_s);
        local.root.insert(u"Identity"_s, u"Tunes - Beta"_s);
        local.appear();
        QTRY_COMPARE(s.players().size(), 7);
        QCOMPARE(entry(s, 6).value(u"shortName"_s).toString(), QString());
    }

    // ---- The position ----

    void aClockKeepsThePosition()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        a.player.insert(u"Position"_s, qlonglong(11'000'000)); // as a second later
        QTest::qWait(MprisPlayer::recheckMs + 300);
        const int reads = a.positionReads;
        const qint64 from = s.position();
        QTest::qWait(1000);
        QVERIFY2(near(s.position() - from, 1000, 200), qPrintable(QString::number(s.position() - from)));
        QCOMPARE(a.positionReads, reads); // not asked for meanwhile

        QSignalSpy moved(&s, &MediaPlayerSource::positionChanged);
        a.seeked(qlonglong(90'000'000));
        QTRY_VERIFY(near(s.position(), 90000));
        QVERIFY(moved.count() >= 1);
        QCOMPARE(a.positionReads, reads);

        a.player.insert(u"Position"_s, qlonglong(90'200'000));
        a.setStatus(u"Paused"_s);
        QTRY_VERIFY(!s.playing());
        QTRY_COMPARE(s.position(), 90200);
        QTest::qWait(300);
        QCOMPARE(s.position(), 90200); // stands still

        a.announce({{u"PlaybackStatus"_s, u"Playing"_s}, {u"Rate"_s, 2.0}});
        QTRY_COMPARE(s.rate(), 2.0);
        QTest::qWait(700);
        QVERIFY2(s.position() > 91200 && s.position() < 92400, qPrintable(QString::number(s.position())));

        a.seeked(qlonglong(200'000'000 - 100'000));
        QTRY_VERIFY(s.position() > 190000);
        a.player.insert(u"Position"_s, qlonglong(200'000'000));
        QTRY_COMPARE(s.position(), 200000);
        QTest::qWait(300);
        QCOMPARE(s.position(), 200000); // not past the end
    }

    void thePositionTicksOnlyWhenAsked()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        QTest::qWait(MprisPlayer::recheckMs + 300);
        QSignalSpy ticks(&s, &MediaPlayerSource::positionChanged);
        QTest::qWait(500);
        QCOMPARE(ticks.count(), 0);
        s.setPositionInterval(50);
        QTest::qWait(500);
        QVERIFY(ticks.count() >= 5);
        a.setStatus(u"Paused"_s);
        QTRY_VERIFY(!s.playing());
        QTest::qWait(MprisPlayer::recheckMs + 300);
        ticks.clear();
        QTest::qWait(300);
        QCOMPARE(ticks.count(), 0);
    }

    void anotherTrackStartsAtItsBeginning()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.insert(u"Position"_s, qlonglong(150'000'000));
        a.appear();
        QTRY_VERIFY(near(s.position(), 150000));
        // Its position still says the old place, then the new one; it never
        // emits Seeked.
        a.announce({{u"Metadata"_s, metadata(u"Next one"_s, u"/track/2"_s, 100000)}});
        QTRY_COMPARE(s.title(), u"Next one"_s);
        a.player.insert(u"Position"_s, qlonglong(1'000'000));
        QTRY_VERIFY_WITH_TIMEOUT(near(s.position(), 1000, 600), 3000);
    }

    void anotherTrackUnderTheSameId()
    {
        // Browser integration and KDE Connect name every track alike.
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.insert(u"Position"_s, qlonglong(150'000'000));
        a.appear();
        QTRY_VERIFY(near(s.position(), 150000));
        const QString before = s.track();
        QVERIFY(!before.isEmpty());
        a.player.insert(u"Position"_s, qlonglong(500'000));
        a.announce({{u"Metadata"_s, metadata(u"Next one"_s)}});
        QTRY_VERIFY(near(s.position(), 500));
        QVERIFY(s.track() != before);
    }

    // ---- Players that leave things out, or lie ----

    void noPosition()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.remove(u"Position"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        QTest::qWait(100);
        QVERIFY(!s.hasPosition());
        QCOMPARE(s.position(), 0);
    }

    void aPositionThatStaysAtZero()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.insert(u"Position"_s, qlonglong(0));
        a.appear();
        QTRY_VERIFY(s.available());
        a.setStatus(u"Paused"_s);
        QTRY_VERIFY(!s.playing());
        a.setStatus(u"Playing"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!s.hasPosition(), 3000);
    }

    void noUsableLength_data()
    {
        QTest::addColumn<QVariant>("length");
        QTest::newRow("zero") << QVariant(qlonglong(0));
        QTest::newRow("missing") << QVariant();
        QTest::newRow("negative") << QVariant(qlonglong(-1));
        QTest::newRow("a stream's largest number") << QVariant(std::numeric_limits<qlonglong>::max());
        QTest::newRow("not a number") << QVariant(std::numeric_limits<double>::quiet_NaN());
        QTest::newRow("text") << QVariant(u"long"_s);
    }
    void noUsableLength()
    {
        QFETCH(QVariant, length);
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        QVariantMap m = metadata(u"Stream"_s);
        m.remove(u"mpris:length"_s);
        if (length.isValid()) {
            m.insert(u"mpris:length"_s, length);
        }
        a.player.insert(u"Metadata"_s, m);
        a.appear();
        QTRY_COMPARE(s.title(), u"Stream"_s);
        QCOMPARE(s.length(), 0);
        QVERIFY(s.position() >= 10000); // and the clock is not cut off at 0
    }

    void wrongTypes()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.insert(u"Metadata"_s,
                        QVariantMap{{u"mpris:trackid"_s, u"spotify:track:123"_s},
                                    {u"mpris:length"_s, 61'500'000.0},
                                    {u"xesam:title"_s, u"Two\nlines\tof  title"_s},
                                    {u"xesam:artist"_s, u"Only One"_s},
                                    {u"xesam:album"_s, 7}});
        a.player.insert(u"Volume"_s, 1); // a whole number
        a.player.insert(u"Rate"_s, 0.0); // and plays
        a.player.insert(u"Position"_s, 5'000'000u);
        a.player.remove(u"CanControl"_s);
        a.appear();
        QTRY_COMPARE(s.title(), u"Two lines of title"_s);
        QCOMPARE(s.artist(), u"Only One"_s);
        QCOMPARE(s.album(), QString());
        QCOMPARE(s.length(), 61500);
        QCOMPARE(s.volume(), 1.0);
        QCOMPARE(s.rate(), 1.0);
        QVERIFY(near(s.position(), 5000));
        QVERIFY(s.canControl() && s.canPlay());
        // That id names no track: a seek goes from where it is.
        QVERIFY(s.seekTo(30000));
        QTRY_COMPARE(a.calls.size(), 1);
        QVERIFY2(a.calls.constFirst().startsWith("Seek 2"_L1), qPrintable(a.calls.constFirst()));
        QVERIFY(near(s.position(), 30000));
        // Metadata that is no map at all.
        a.announce({{u"Metadata"_s, u"none"_s}});
        QTRY_COMPARE(s.title(), QString());
        QVERIFY(s.available());
    }

    void aFileWithoutATitle()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.insert(u"Metadata"_s, QVariantMap{{u"xesam:url"_s, u"file:///music/My%20Song.ogg"_s}, {u"xesam:albumArtist"_s, QStringList{u"Band"_s}}});
        a.appear();
        QTRY_COMPARE(s.title(), u"My Song.ogg"_s);
        QCOMPARE(s.artist(), u"Band"_s);
        QCOMPARE(s.album(), u"music"_s); // its folder, as Plasma's widget
    }

    void metadataThatComesLate()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        a.player.remove(u"Metadata"_s);
        a.appear();
        QTRY_VERIFY(s.playing());
        QCOMPARE(s.title(), QString());
        QCOMPARE(s.length(), 0);
        a.announce({{u"Metadata"_s, QVariantMap{{u"xesam:title"_s, u"Half"_s}}}});
        QTRY_COMPARE(s.title(), u"Half"_s);
        a.announce({{u"Metadata"_s, metadata(u"Whole"_s)}});
        QTRY_COMPARE(s.title(), u"Whole"_s);
        QCOMPARE(s.length(), 200000);
        // Named as changed without a value: asked for.
        a.player.insert(u"Metadata"_s, metadata(u"Asked for"_s, u"/track/9"_s));
        a.signal({}, {u"Metadata"_s});
        QTRY_COMPARE(s.title(), u"Asked for"_s);
    }

    void whatItCannotDoIsNotSent()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        for (const QString &gone : {u"Volume"_s, u"Shuffle"_s, u"LoopStatus"_s}) {
            a.player.remove(gone);
        }
        a.player.insert(u"CanSeek"_s, false);
        a.player.insert(u"CanGoNext"_s, false);
        a.player.insert(u"CanPause"_s, false);
        a.root.insert(u"CanRaise"_s, false);
        a.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(!s.hasVolume() && !s.canSetVolume() && !s.hasShuffle() && !s.hasLoop() && !s.canSeek() && !s.canGoNext());
        QCOMPARE(s.loop(), u"off"_s);
        QVERIFY(!s.setVolume(0.2) && !s.setShuffle(true) && !s.setLoop(u"list"_s) && !s.seekTo(1000) && !s.seekBy(1000) && !s.next() && !s.raise());
        QVERIFY(!s.playPause()); // it plays and cannot pause
        QVERIFY(s.previous());
        QTRY_COMPARE(a.calls, QStringList{u"Previous"_s});
        // And one that can be controlled in nothing.
        a.announce({{u"CanControl"_s, false}});
        QTRY_VERIFY(!s.canControl());
        QVERIFY(!s.canPlay() && !s.canGoPrevious() && !s.previous());
    }

    // ---- What it does ----

    void theCalls()
    {
        MediaPlayerSource s;
        QSignalSpy failed(&s, &MediaPlayerSource::requestFailed);
        FakePlayer a(u"alpha"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(s.playPause());
        QTRY_COMPARE(s.status(), u"paused"_s);
        QVERIFY(s.next() && s.previous() && s.raise());
        QVERIFY(s.seekBy(-5000));
        QVERIFY(s.seekTo(42000));
        QVERIFY(near(s.position(), 42000, 10)); // at once
        QVERIFY(s.setVolume(0.75));
        QVERIFY(s.setShuffle(true));
        QVERIFY(s.setLoop(u"track"_s));
        QVERIFY(!s.setLoop(u"sideways"_s));
        QTRY_COMPARE(a.calls,
                     (QStringList{u"Pause"_s, u"Next"_s, u"Previous"_s, u"Raise"_s, u"Seek -5000000"_s, u"SetPosition /track/1 42000000"_s,
                                  u"Volume=0.75"_s, u"Shuffle=true"_s, u"LoopStatus=Track"_s}));
        QTRY_COMPARE(s.volume(), 0.75);
        QTRY_VERIFY(s.shuffle());
        QTRY_COMPARE(s.loop(), u"track"_s);
        QVERIFY(s.seekTo(999999)); // past the end: to the end
        QTRY_COMPARE(a.calls.constLast(), u"SetPosition /track/1 200000000"_s);
        QVERIFY(s.setVolume(7));
        QTRY_COMPARE(a.calls.constLast(), u"Volume=1"_s);
        QTest::qWait(MprisPlayer::verifyMs + 200);
        QCOMPARE(failed.count(), 0);
    }

    void aPlayerThatDoesItWithoutSayingSo()
    {
        MediaPlayerSource s;
        QSignalSpy failed(&s, &MediaPlayerSource::requestFailed);
        FakePlayer a(u"alpha"_s, u"Paused"_s);
        a.silent = true;
        a.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(s.setVolume(0.9) && s.setShuffle(true) && s.seekTo(70000));
        QTRY_COMPARE_WITH_TIMEOUT(s.volume(), 0.9, 4000);
        QTRY_VERIFY(s.shuffle());
        QCOMPARE(s.position(), 70000);
        QCOMPARE(failed.count(), 0);
        // refresh() finds the rest.
        a.player.insert(u"CanGoNext"_s, false);
        QVERIFY(s.canGoNext());
        s.refresh();
        QTRY_VERIFY(!s.canGoNext());
    }

    void aPlayerThatIgnoresIt()
    {
        MediaPlayerSource s;
        QSignalSpy failed(&s, &MediaPlayerSource::requestFailed);
        FakePlayer a(u"alpha"_s, u"Paused"_s);
        a.ignores = true;
        a.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(s.setVolume(0.9) && s.seekTo(70000) && s.setLoop(u"list"_s));
        QCOMPARE(s.position(), 70000);
        QTRY_COMPARE_WITH_TIMEOUT(s.position(), 10000, 4000); // it never went
        QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 2, 4000);
        QCOMPARE(failed.at(0).at(0).toString(), u"volume"_s);
        QCOMPARE(failed.at(1).at(0).toString(), u"loop"_s);
        QCOMPARE(s.volume(), 0.5);
        QVERIFY(s.hasVolume() && !s.canSetVolume()); // its volume is for show
        a.announce({{u"Volume"_s, 0.3}});
        QTRY_VERIFY(s.canSetVolume()); // or not
    }

    void aPlayerThatRefuses()
    {
        MediaPlayerSource s;
        QSignalSpy failed(&s, &MediaPlayerSource::requestFailed);
        FakePlayer a(u"alpha"_s, u"Paused"_s);
        a.refuses = true;
        a.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(s.seekTo(70000) && s.next());
        QTRY_COMPARE(failed.count(), 2);
        QCOMPARE(failed.at(0).at(0).toString(), u"seek"_s);
        QCOMPARE(failed.at(1).at(0).toString(), u"next"_s);
        QCOMPARE(s.position(), 10000);
        QVERIFY(s.responding()); // it does answer
    }

    void onlyTheNewestOfManyFollows()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s, u"Paused"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        for (int i = 1; i <= 50; ++i) {
            QVERIFY(s.setVolume(i / 50.0));
            QVERIFY(s.seekTo(i * 1000));
        }
        QTRY_COMPARE(s.volume(), 1.0);
        QTRY_COMPARE(a.calls, (QStringList{u"Volume=0.02"_s, u"SetPosition /track/1 1000000"_s, u"Volume=1"_s, u"SetPosition /track/1 50000000"_s}));
        QCOMPARE(s.position(), 50000);
    }

    // ---- Players that hang or go ----

    void aPlayerThatHangs()
    {
        MediaPlayerSource s;
        QSignalSpy failed(&s, &MediaPlayerSource::requestFailed);
        FakePlayer a(u"alpha"_s, u"Paused"_s);
        a.appear();
        QTRY_VERIFY(s.available());
        a.hangs = true;
        QElapsedTimer t;
        t.start();
        QVERIFY(s.playPause());
        QVERIFY(s.seekTo(70000));
        QVERIFY(s.setVolume(0.6) && s.setVolume(0.7));
        QVERIFY2(t.elapsed() < 100, "a call waited for the player");
        QTRY_VERIFY_WITH_TIMEOUT(!s.responding(), MprisPlayer::callTimeoutMs + 2000);
        QTRY_COMPARE(failed.count(), 3); // each once
        QCOMPARE(s.position(), 10000); // where it was
        QVERIFY(s.available());
        QVERIFY(!s.next() && !s.playPause()); // nothing piles up for when it wakes
        a.player.insert(u"Metadata"_s, metadata(u"Awake"_s, u"/track/5"_s));
        a.wake();
        QTRY_VERIFY(s.responding());
        QTRY_COMPARE(s.title(), u"Awake"_s);
        QVERIFY(!a.calls.contains(u"Next"_s));
        QVERIFY(s.next());
        QTRY_VERIFY(a.calls.contains(u"Next"_s));
        QCOMPARE(failed.count(), 3);
    }

    void aPlayerThatGoesInMidCall()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s), b(u"beta"_s, u"Paused"_s);
        a.appear();
        b.appear();
        QTRY_COMPARE(ids(s).size(), 2);
        QCOMPARE(s.playerId(), a.name);
        a.hangs = true;
        QStringList failed;
        connect(&s, &MediaPlayerSource::requestFailed, &s, [&](const QString &action) {
            failed << action;
            QCOMPARE(s.playerId(), b.name); // whoever hears it sees the state after
        });
        QVERIFY(s.next() && s.setVolume(0.6) && s.setVolume(0.7));
        QTest::qWait(50);
        a.leave();
        QTRY_COMPARE(s.playerId(), b.name);
        QTRY_COMPARE(failed.size(), 2);
        failed.sort();
        QCOMPARE(failed, (QStringList{u"next"_s, u"volume"_s}));
        QTest::qWait(MprisPlayer::callTimeoutMs + 300);
        QCOMPARE(failed.size(), 2);
        QCOMPARE(ids(s).size(), 1);
        QVERIFY(s.playPause());
        QTRY_COMPARE(s.status(), u"playing"_s);
    }

    void aPlayerThatHangsFromTheStart()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s), b(u"beta"_s, u"Paused"_s);
        a.hangs = true;
        a.appear();
        b.appear();
        QTRY_COMPARE(s.playerId(), b.name); // not held up by it
        QCOMPARE(ids(s).size(), 1);
        a.wake();
        QTRY_COMPARE_WITH_TIMEOUT(ids(s).size(), 2, 8000);
        QCOMPARE(s.playerId(), a.name);
    }

    void theSourceGoesInMidCall()
    {
        FakePlayer a(u"alpha"_s);
        a.appear();
        auto s = std::make_unique<MediaPlayerSource>();
        QTRY_VERIFY(s->available());
        a.hangs = true;
        QVERIFY(s->next() && s->setVolume(0.6));
        s.reset();
        a.wake();
        QTest::qWait(100);
    }

    // ---- Covers ----

    void localCovers()
    {
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        const auto show = [&a](const QString &art, const QString &title) {
            QVariantMap m = metadata(title, u"/track/"_s + title);
            m.insert(u"mpris:artUrl"_s, art);
            a.announce({{u"Metadata"_s, m}});
        };
        a.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(s.cover().isEmpty());
        show(u"file:///tmp/My%20Cover.png"_s, u"a"_s);
        QTRY_COMPARE(s.cover(), QUrl::fromLocalFile(u"/tmp/My Cover.png"_s));
        show(u"data:image/png;base64,"_s + QString::fromLatin1(png(Qt::green).toBase64()), u"b"_s);
        QTRY_COMPARE(s.title(), u"b"_s);
        QVERIFY(s.cover().isLocalFile());
        QCOMPARE(colorOf(s.cover()), QColor(Qt::green));
        for (const QString &bad : {u"data:image/png;base64,AAAA"_s, u"data:text/html,<b>x</b>"_s, u"file://server/share/x.png"_s, u"javascript:alert(1)"_s, u"nonsense"_s}) {
            show(bad, u"c"_s + QString::number(bad.size()));
            QTRY_COMPARE(s.title(), u"c"_s + QString::number(bad.size()));
            QVERIFY2(s.cover().isEmpty(), qPrintable(bad));
        }
        a.leave();
        QTRY_VERIFY(!s.available());
        QVERIFY(s.cover().isEmpty());
    }

    void coversFromTheWeb()
    {
        CoverServer web;
        MediaPlayerSource s;
        FakePlayer a(u"alpha"_s);
        const auto show = [&](const QString &path, const QString &album) {
            QVariantMap m = metadata(path, u"/track/"_s + album);
            m.insert(u"mpris:artUrl"_s, web.url(path));
            m.insert(u"xesam:album"_s, album);
            a.announce({{u"Metadata"_s, m}});
        };
        a.appear();
        QTRY_VERIFY(s.available());
        show(u"red"_s, u"One"_s);
        QTRY_VERIFY(!s.cover().isEmpty());
        QVERIFY(s.cover().isLocalFile());
        QCOMPARE(colorOf(s.cover()), QColor(Qt::red));
        // Another track: the old cover goes at once, not when the new one is there.
        show(u"slow"_s, u"Two"_s);
        QTRY_COMPARE(s.title(), u"slow"_s);
        QVERIFY(s.cover().isEmpty());
        QTRY_COMPARE(web.asked.count(u"/slow"_s), 1); // on its way, before the next track cuts it off
        show(u"blue"_s, u"Three"_s);
        QTRY_VERIFY(!s.cover().isEmpty());
        QCOMPARE(colorOf(s.cover()), QColor(Qt::blue));
        // Back: from the cache. Another track of that album likewise.
        const qsizetype asked = web.asked.size();
        show(u"red"_s, u"One"_s);
        QTRY_VERIFY(!s.cover().isEmpty() && colorOf(s.cover()) == QColor(Qt::red));
        QCOMPARE(web.asked.size(), asked);
        // The one left half-way is no failure: asked for again.
        show(u"slow"_s, u"Two"_s);
        QTRY_COMPARE(web.asked.count(u"/slow"_s), 2);
        // No pictures.
        for (const QString &bad : {u"html"_s, u"svg"_s, u"big"_s, u"missing"_s}) {
            show(bad, bad);
            QTRY_VERIFY(web.asked.contains(u'/' + bad));
            QTest::qWait(150);
            QVERIFY2(s.cover().isEmpty(), qPrintable(bad));
        }
        // Readable by the user only.
        const QFileInfo dir(m_home.filePath(u"cache/tick-tock/covers"_s));
        QVERIFY(dir.isDir());
        QCOMPARE(dir.permissions() & (QFile::ReadGroup | QFile::ReadOther | QFile::ExeOther), QFile::Permissions());
    }

    // ---- The default music app ----

    void theDefaultMusicApp()
    {
        MediaPlayerSource s;
        QSignalSpy app(&s, &MediaPlayerSource::defaultAppChanged);
        // None plays audio.
        QVERIFY(!s.hasDefaultApp());
        QCOMPARE(s.defaultAppName(), QString());
        QVERIFY(!s.openDefaultApp());

        const QString mark = m_home.filePath(u"started"_s);
        installApp(u"one"_s, u"/bin/false"_s);
        installApp(u"two"_s, u"/usr/bin/touch "_s + mark);
        QFile f(m_home.filePath(u"config/mimeapps.list"_s)); // as System Settings writes it
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Default Applications]\naudio/mpeg=two.desktop\n");
        f.close();
        rebuildSycoca();
        QTRY_VERIFY_WITH_TIMEOUT(app.count() > 0, 10000);
        QVERIFY(s.hasDefaultApp());
        QCOMPARE(s.defaultAppName(), u"App two"_s);
        QCOMPARE(s.defaultAppIcon(), u"icon-two"_s);
        QVERIFY(s.openDefaultApp());
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(mark), 10000);

        // Set to one whose program is not there.
        QSignalSpy failed(&s, &MediaPlayerSource::requestFailed);
        installApp(u"two"_s, u"/nowhere/player"_s);
        rebuildSycoca();
        // KSycoca hears of the new database from KDirWatch, which gathers changes
        // for 500 ms; until then the old program is still the one that starts.
        const auto program = [] {
            const KService::Ptr two = KService::serviceByStorageId(u"two.desktop"_s);
            return two ? two->exec() : QString();
        };
        QTRY_COMPARE_WITH_TIMEOUT(program(), u"/nowhere/player"_s, 10000);
        if (s.openDefaultApp()) {
            QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 10000);
            QCOMPARE(failed.at(0).at(0).toString(), u"openDefaultApp"_s);
        }
    }

    void openingThePlayer()
    {
        MediaPlayerSource s;
        QSignalSpy opened(&s, &MediaPlayerSource::playerOpened), failed(&s, &MediaPlayerSource::requestFailed);
        QVERIFY(!s.canOpenPlayer() && !s.openPlayer());
        FakePlayer a(u"alpha"_s);
        a.appear();
        QTRY_VERIFY(s.canOpenPlayer());
        QVERIFY(s.openPlayer());
        QVERIFY(!s.openPlayer()); // once at a time
        QCOMPARE(opened.count(), 0); // not before it has answered
        QTRY_COMPARE(opened.count(), 1);
        QCOMPARE(a.calls, QStringList{u"Raise"_s});
        // It says no; then it can be asked again.
        a.refuses = true;
        QVERIFY(s.openPlayer());
        QTRY_COMPARE(failed.count(), 1);
        QCOMPARE(failed.at(0).at(0).toString(), u"openPlayer"_s);
        // It goes away while asked.
        a.refuses = false;
        a.hangs = true;
        QVERIFY(s.openPlayer());
        QTest::qWait(100);
        a.leave();
        QTRY_COMPARE(failed.count(), 2);
        QCOMPARE(failed.at(1).at(0).toString(), u"openPlayer"_s);
        QCOMPARE(opened.count(), 1);

        // Without CanRaise: its app, if there is one.
        const QString mark = m_home.filePath(u"brought-forward"_s);
        installApp(u"three"_s, u"/usr/bin/touch "_s + mark);
        rebuildSycoca();
        FakePlayer b(u"beta"_s);
        b.root.insert(u"CanRaise"_s, false);
        b.appear();
        QTRY_VERIFY(s.available());
        QVERIFY(!s.canOpenPlayer() && !s.openPlayer());
        b.leave();
        QTRY_VERIFY(!s.available());
        FakePlayer c(u"gamma"_s);
        c.root.insert(u"CanRaise"_s, false);
        c.root.insert(u"DesktopEntry"_s, u"three"_s);
        c.appear();
        QTRY_VERIFY_WITH_TIMEOUT(s.canOpenPlayer(), 10000); // once KDE has noticed the new app
        QVERIFY(s.openPlayer());
        QTRY_COMPARE_WITH_TIMEOUT(opened.count(), 2, 10000);
        QTRY_VERIFY(QFile::exists(mark));
        QVERIFY(c.calls.isEmpty());
        c.leave();
        QTRY_VERIFY(!s.available());
    }

    void openingAPhonesPlayer()
    {
        MediaPlayerSource s;
        QSignalSpy opened(&s, &MediaPlayerSource::playerOpened), failed(&s, &MediaPlayerSource::requestFailed);
        FakePlayer phone(u"kdeconnect.mpris_000001"_s);
        phone.root.insert(u"CanRaise"_s, false);
        phone.root.insert(u"DesktopEntry"_s, u"org.kde.kdeconnect.app"_s);
        phone.appear();
        QTRY_VERIFY(s.available());
        // KDE Connect's app is not installed.
        QVERIFY(!s.canOpenPlayer() && !s.openPlayer());
        QCOMPARE(s.openName(), u"KDE Connect"_s);
        // It is, while the player is there: that app, by its own name.
        const QString mark = m_home.filePath(u"kdeconnect-opened"_s);
        const QString program = m_home.filePath(u"kdeconnect-app"_s);
        QFile script(program);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write(u"#!/bin/sh\n: >'%1'\n"_s.arg(mark).toUtf8());
        script.close();
        QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        installApp(u"org.kde.kdeconnect.app"_s, program);
        rebuildSycoca();
        QTRY_VERIFY_WITH_TIMEOUT(s.canOpenPlayer(), 10000);
        QCOMPARE(s.openName(), u"App org.kde.kdeconnect.app"_s);
        QCOMPARE(s.playerIcon(), u"kdeconnect"_s); // not the test's icon-org.kde.kdeconnect.app
        QVERIFY(s.openPlayer());
        QVERIFY(!s.openPlayer()); // once at a time
        QTRY_COMPARE_WITH_TIMEOUT(opened.count(), 1, 10000);
        QTRY_VERIFY(QFile::exists(mark));
        QVERIFY(phone.calls.isEmpty()); // it was not asked to raise
        // Its program is not there: it says so.
        QVERIFY(QFile::remove(program));
        QVERIFY(s.openPlayer());
        QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 10000);
        QCOMPARE(failed.at(0).at(0).toString(), u"openPlayer"_s);
        QCOMPARE(opened.count(), 1);
        phone.leave();
        QTRY_VERIFY(!s.available());
        // One that could be raised would be.
        FakePlayer raises(u"kdeconnect.mpris_000002"_s);
        raises.appear();
        QTRY_VERIFY(s.canOpenPlayer());
        QCOMPARE(s.openName(), u"KDECONNECT.MPRIS_000002"_s);
        QVERIFY(s.openPlayer());
        QTRY_COMPARE(raises.calls, QStringList{u"Raise"_s});
        QVERIFY(QFile::remove(m_home.filePath(u"data/applications/org.kde.kdeconnect.app.desktop"_s)));
        rebuildSycoca();
    }

    void inQml()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
        QQmlComponent c(&engine);
        c.setData("import QtQuick\nimport org.ticktock.controls.desktop\n"
                  "Item { property alias source: s; property string shown: s.title + '/' + s.status + '/' + s.length; MediaPlayerSource { id: s } }",
                  QUrl());
        const std::unique_ptr<QObject> item(c.create());
        QVERIFY2(item, qPrintable(c.errorString()));
        FakePlayer a(u"alpha"_s);
        a.appear();
        QTRY_COMPARE(item->property("shown").toString(), u"Song of alpha/playing/200000"_s);
        bool sent = false;
        QVERIFY(QMetaObject::invokeMethod(item->property("source").value<QObject *>(), "playPause", qReturnArg(sent)));
        QVERIFY(sent);
        QTRY_COMPARE(item->property("shown").toString(), u"Song of alpha/paused/200000"_s);
    }

    // ---- A real player, read only ----

    void aRealPlayer()
    {
        MediaPlayerSource s;
        QTRY_VERIFY_WITH_TIMEOUT(s.available(), 10000);
        QTest::qWait(MprisPlayer::recheckMs + 500);
        qInfo().noquote() << "players:" << ids(s).join(u", "_s);
        qInfo().noquote() << s.playerName() << s.playerIcon() << s.status() << "| position known" << s.hasPosition() << "length known" << (s.length() > 0)
                          << "rate" << s.rate() << "volume" << s.hasVolume() << s.volume() << "shuffle" << s.hasShuffle() << "loop" << s.hasLoop() << s.loop();
        qInfo() << "can: play" << s.canPlay() << "pause" << s.canPause() << "next" << s.canGoNext() << "previous" << s.canGoPrevious() << "seek"
                << s.canSeek() << "raise" << s.canRaise() << "title" << !s.title().isEmpty() << "artist" << !s.artist().isEmpty() << "cover" << !s.cover().isEmpty();
        QVERIFY(s.responding());
        QVERIFY(!s.playerName().isEmpty());
        if (s.playing() && s.hasPosition()) {
            // The clock against the player's own word, five seconds on.
            QTest::qWait(5000);
            QDBusMessage m = QDBusMessage::createMethodCall(s.playerId(), u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
            m << playerInterface << u"Position"_s;
            const QDBusMessage r = QDBusConnection::sessionBus().call(m);
            const qint64 said = r.arguments().constFirst().value<QDBusVariant>().variant().toLongLong() / 1000;
            qInfo() << "the clock" << s.position() << "the player" << said;
            QVERIFY(near(s.position(), said, 500));
        }
    }
};

QTEST_MAIN(MediaPlayerTest)
#include "mediaplayer_test.moc"
