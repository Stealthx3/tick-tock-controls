// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control (MusicController) and the volume dial's binding
// (MediaVolume) on MediaPlayerSource, against a fake player on a private
// session bus: what a press, a drag, a flick and a key send to the player.

#include <QSignalSpy>
#include <QTest>

#include <cmath>

#include "bindings/mediavolume.h"
#include "fakeplayer.h"
#include "media/mediaplayersource.h"
#include "musiccontroller.h"

class MusicControlTest : public QObject
{
    Q_OBJECT

    static QPointF at(double angle, double radius)
    {
        const double a = angle * M_PI / 180;
        return {400 + radius * std::sin(a), 300 - radius * std::cos(a)};
    }
    static void click(MusicController &c, const QPointF &p)
    {
        c.pointerMoved(p.x(), p.y());
        c.pointerPressed(p.x(), p.y());
        c.pointerReleased(p.x(), p.y());
    }
    /// Turns the ring by `degrees` in real time, and lets go.
    static void flick(MusicController &c, double from, double degrees, int ms)
    {
        QPointF p = at(from, 160);
        c.pointerPressed(p.x(), p.y());
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            QTest::qWait(6);
            p = at(from + degrees * std::min(1.0, double(t.elapsed()) / ms), 160);
            c.pointerMoved(p.x(), p.y());
        }
        c.pointerReleased(p.x(), p.y());
    }
    static qint64 seekOf(const QString &call)
    {
        return call.startsWith("SetPosition"_L1) ? call.section(u' ', 2).toLongLong() / 1000 : -1;
    }

private Q_SLOTS:
    void pressesAndKeys()
    {
        FakePlayer a(u"alpha"_s);
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        MusicController c(&s, u"Music"_s);
        c.setGeometry({400, 300}, 150, 1);
        QCOMPARE(c.song(), u"Song of alpha"_s);
        QVERIFY(c.timeText().endsWith(u" / 3:20"_s));
        QSignalSpy volume(&c, &MusicController::volumeRequested), back(&c, &MusicController::backRequested);

        click(c, {400, 300});
        QTRY_VERIFY(!c.playing());
        c.select();
        QTRY_VERIFY(c.playing());
        click(c, at(90, 120));
        click(c, at(270, 120));
        c.step2(1);
        click(c, at(145, 120));
        QTRY_VERIFY(c.shuffle());
        click(c, at(215, 120));
        QTRY_COMPARE(c.loop(), u"list"_s);
        click(c, at(215, 120));
        QTRY_COMPARE(c.loop(), u"track"_s);
        QCOMPARE(a.calls, (QStringList{u"Pause"_s, u"Play"_s, u"Next"_s, u"Previous"_s, u"Next"_s, u"Shuffle=true"_s, u"LoopStatus=Playlist"_s, u"LoopStatus=Track"_s}));
        click(c, at(0, 120));
        QCOMPARE(volume.count(), 1);
        // Another player: pills, and a click switches while the control stays.
        QCOMPARE(c.pills()->rowCount(), 0);
        FakePlayer b(u"beta"_s, u"Paused"_s);
        b.appear();
        QTRY_COMPARE(c.pills()->rowCount(), 3);
        QTest::qWait(400);
        const QPointF third = at(50, c.orbitRadius());
        click(c, third);
        QTRY_COMPARE(s.playerId(), b.name);
        QVERIFY(!s.automatic());
        QCOMPARE(c.song(), u"Song of beta"_s);
        QCOMPARE(c.hubTitle(), u"BETA"_s);
        QCOMPARE(c.hubStatus(), u"Paused"_s);
        click(c, at(-50, c.orbitRadius()));
        QTRY_VERIFY(s.automatic());
        QCOMPARE(c.hubTitle(), u"Automatic"_s);
        QCOMPARE(c.hubLine(), u"Follows ALPHA"_s);
        c.pointerMoved(0, 0);
        c.stepPill(1);
        c.stepPill(1);
        c.select();
        QTRY_COMPARE(s.playerId(), b.name);
        b.leave(); // the chosen one goes: no pills, automatic again
        QTRY_COMPARE(c.pills()->rowCount(), 0);
        QCOMPARE(s.playerId(), a.name);
        click(c, c.backCenter());
        QCOMPARE(back.count(), 1);
    }

    void theBeadOpensThePlayerItShows()
    {
        FakePlayer a(u"alpha"_s), b(u"beta"_s, u"Paused"_s);
        a.appear();
        b.appear();
        MediaPlayerSource s;
        QTRY_COMPARE(s.players().size(), 3);
        QTRY_COMPARE(s.playerId(), a.name);
        MusicController c(&s, u"Music"_s);
        c.setGeometry({400, 300}, 150, 1);
        QSignalSpy close(&c, &MusicController::closeRequested), back(&c, &MusicController::backRequested);
        c.pointerMoved(c.openCenter().x(), c.openCenter().y());
        QCOMPARE(c.aimed(), u"open"_s);
        QCOMPARE(c.hubTitle(), u"Open ALPHA"_s); // automatic: the one it follows
        click(c, c.openCenter());
        QCOMPARE(close.count(), 0); // only once it has been asked
        QTRY_COMPARE(close.count(), 1);
        QCOMPARE(a.calls, QStringList{u"Raise"_s});
        // The chosen one; it refuses, so the control stays and says so.
        s.choose(b.name);
        QTRY_COMPARE(c.openLabel(), u"Open BETA"_s);
        b.refuses = true;
        c.openPlayer();
        QTRY_COMPARE(c.notice(), u"BETA did not open"_s);
        QCOMPARE(c.hubTitle(), u"BETA did not open"_s);
        QVERIFY(c.hubLine().isEmpty() && c.hubStatus().isEmpty());
        QCOMPARE(close.count(), 1);
        QCOMPARE(back.count(), 0);
        b.refuses = false;
        c.openPlayer(); // and again
        QVERIFY(c.notice().isEmpty());
        QTRY_COMPARE(close.count(), 2);
    }

    void aFlickOnTheRing()
    {
        FakePlayer a(u"alpha"_s);
        a.runs = true;
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        MusicController c(&s, u"Music"_s);
        c.setGeometry({400, 300}, 150, 1);
        QTest::qWait(1200); // past the position's second reading
        flick(c, 90, 36, 100); // of 200 s: from 50 s to 70 s, a turn a second
        QVERIFY(c.coasting());
        // The player says where it is now and then: the knob does not mind.
        double last = c.position();
        while (c.coasting()) {
            a.seeked(qlonglong(1'000'000));
            QTest::qWait(30);
            QVERIFY2(c.position() >= last - 1e-6, qPrintable(u"%1 after %2"_s.arg(c.position()).arg(last)));
            last = c.position();
        }
        QVERIFY2(c.position() > 90 && c.position() < 140, qPrintable(QString::number(c.position())));
        QTRY_VERIFY(!a.calls.isEmpty() && std::abs(seekOf(a.calls.constLast()) - std::round(last) * 1000) < 1);
        QVERIFY2(a.calls.size() <= 14, qPrintable(a.calls.join(u", "_s)));
        QVERIFY(!a.calls.contains(u"Next"_s));
        // And the song goes on from there.
        QTest::qWait(1500);
        QVERIFY2(c.position() > last + 1 && c.position() < last + 2.5, qPrintable(u"%1 after %2"_s.arg(c.position()).arg(last)));
    }

    void anotherSongWhileItCoasts()
    {
        FakePlayer a(u"alpha"_s);
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        MusicController c(&s, u"Music"_s);
        c.setGeometry({400, 300}, 150, 1);
        flick(c, 90, 36, 100);
        QVERIFY(c.coasting());
        a.player.insert(u"Position"_s, qlonglong(0));
        a.announce({{u"Metadata"_s, metadata(u"Next one"_s)}}); // under the same id, as a browser's
        QTRY_VERIFY(!c.coasting());
        QTRY_COMPARE(c.song(), u"Next one"_s);
        QTest::qWait(50);
        const qsizetype calls = a.calls.size();
        QTest::qWait(700);
        QCOMPARE(a.calls.size(), calls);
        QTRY_VERIFY(c.position() < 5);
    }

    void closingItFinishesTheSeek()
    {
        FakePlayer a(u"alpha"_s);
        a.appear();
        MediaPlayerSource s;
        QTRY_VERIFY(s.available());
        double there = 0;
        {
            MusicController c(&s, u"Music"_s);
            c.setGeometry({400, 300}, 150, 1);
            QCOMPARE(s.positionInterval(), 250);
            flick(c, 90, 36, 100);
            QTest::qWait(200);
            QVERIFY(c.coasting());
            there = c.position();
        }
        QCOMPARE(s.positionInterval(), 0); // and nothing ticks for it any more
        QTRY_VERIFY2(!a.calls.isEmpty() && std::abs(seekOf(a.calls.constLast()) / 1000.0 - there) < 1.5, qPrintable(a.calls.join(u", "_s)));
    }

    void withoutAPlayerItGoesBack()
    {
        FakePlayer a(u"alpha"_s), b(u"beta"_s, u"Paused"_s);
        a.appear();
        b.appear();
        MediaPlayerSource s;
        QTRY_COMPARE(s.players().size(), 3);
        MusicController c(&s, u"Music"_s);
        QSignalSpy back(&c, &MusicController::backRequested);
        a.leave();
        QTRY_COMPARE(c.song(), u"Song of beta"_s); // the other one: it stays
        QCOMPARE(back.count(), 0);
        b.leave();
        QTRY_COMPARE(back.count(), 1);
        QVERIFY(!c.available());
    }

    void thePlayersVolume()
    {
        FakePlayer a(u"alpha"_s);
        a.appear();
        MediaPlayerSource s;
        MediaVolumeBinding v;
        v.setSource(&s);
        QVERIFY(!v.available());
        QTRY_VERIFY(v.available());
        QCOMPARE(v.bindingId(), u"media-volume"_s);
        QCOMPARE(v.labelText(), u"ALPHA"_s);
        QCOMPARE(v.value(), 0.5);
        QCOMPARE(v.valueText(), u"50%"_s);
        v.request(0.64);
        QTRY_COMPARE(v.value(), 0.64);
        QSignalSpy rejected(&v, &ValueBinding::rejected);
        a.refuses = true;
        v.request(0.8);
        QTRY_COMPARE(rejected.count(), 1);
        QCOMPARE(v.value(), 0.64);
        // The control's keys change the same volume.
        a.refuses = false;
        MusicController c(&s, u"Music"_s);
        c.step(1);
        QTRY_VERIFY(std::abs(v.value() - 0.66) < 1e-6);
        a.leave();
        QTRY_VERIFY(!v.available());
        QVERIFY(!c.available());
    }
};

QTEST_GUILESS_MAIN(MusicControlTest)
#include "musiccontrol_test.moc"
