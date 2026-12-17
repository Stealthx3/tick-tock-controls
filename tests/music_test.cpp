// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control's model (core music.h): its parts, its slices, and the
// seek ring, dragged, scrolled and flung, against a player the test plays.

#include <QTest>

#include <music.h>

#include <cmath>

using namespace ticktock::controls;

namespace
{
/// A player that does what it is told, when it is told to.
class TestPlayer : public MusicPlayer
{
public:
    TestPlayer()
    {
        s.available = s.playing = s.hasPosition = s.canSeek = s.canPlay = s.canNext = s.canPrevious = s.canSetVolume = s.canShuffle = s.canLoop = true;
        s.track = "one";
        s.length = 240;
        s.volume = 0.5;
        open({"elisa"});
    }
    /// The sources: automatic, following the first, and these players.
    void open(const std::vector<std::string> &players, const std::string &chosen = {})
    {
        s.sources = {{"", chosen.empty(), s.playing}};
        for (const std::string &p : players) {
            s.sources.push_back({p, p == chosen, p == players.front() && s.playing});
        }
    }
    void choose(const std::string &id) override { calls << QStringLiteral("choose ") + QString::fromStdString(id); }
    State state() const override { return s; }
    double position() const override { return at; }
    void playPause() override { calls << QStringLiteral("playPause"); }
    void next() override { calls << QStringLiteral("next"); }
    void previous() override { calls << QStringLiteral("previous"); }
    void seekTo(double seconds) override { seeks << seconds; }
    void setVolume(double volume) override { volumes << volume; }
    void setShuffle(bool on) override { calls << QStringLiteral("shuffle %1").arg(on); }
    void setLoop(Loop loop) override { calls << QStringLiteral("loop %1").arg(int(loop)); }

    State s;
    double at = 60;
    QStringList calls;
    QList<double> seeks;
    QList<double> volumes;
};

/// The model with a pointer and a clock.
struct Rig {
    explicit Rig(double length = 240)
        : model(player)
    {
        player.s.length = length;
        player.at = length / 4;
        model.setGeometry({400, 300}, 150, 1);
        model.playerChanged(0);
        model.ticked = [this](int d) {
            ticks << d;
        };
    }
    Point ring(double angle) const { return pointAt({400, 300}, angle, 160); }
    Point slice(double angle) const { return pointAt({400, 300}, angle, 120); }
    /// Drags the ring from `from` by `degrees` over `ms`, 8 ms a sample, and lets go.
    void flick(double from, double degrees, double ms, bool letGo = true)
    {
        model.press(ring(from), t);
        const int n = std::max(1, int(ms / 8));
        for (int i = 1; i <= n; ++i) {
            t += ms / n;
            last = from + degrees * i / n;
            model.move(ring(last), t);
        }
        if (letGo) {
            model.release(ring(last), t);
        }
    }
    void run(double ms)
    {
        for (const double end = t + ms; t < end;) {
            t += 16;
            model.advance(t);
        }
    }
    void rest()
    {
        for (int i = 0; i < 1000 && model.coasting(); ++i) {
            run(16);
        }
    }

    TestPlayer player;
    MusicModel model;
    QList<int> ticks;
    double t = 1000;
    double last = 0;
};
bool near(double a, double b, double by)
{
    return std::abs(a - b) <= by;
}
} // namespace

class MusicTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void itsParts()
    {
        Rig r;
        const auto at = [&r](double angle, double radius) {
            return r.model.partAt(pointAt({400, 300}, angle, radius));
        };
        QCOMPARE(at(0, 0), MusicPart::Cover);
        QCOMPARE(at(90, 89), MusicPart::Cover);
        // Clockwise from the top, Next and Previous at 3 and 9 o'clock.
        QCOMPARE(at(0, 120), MusicPart::Volume);
        QCOMPARE(at(51, 120), MusicPart::Volume);
        QCOMPARE(at(309, 120), MusicPart::Volume);
        QCOMPARE(at(90, 120), MusicPart::Next);
        QCOMPARE(at(129, 120), MusicPart::Shuffle);
        QCOMPARE(at(179, 120), MusicPart::Shuffle);
        QCOMPARE(at(181, 120), MusicPart::Repeat);
        QCOMPARE(at(231, 120), MusicPart::Repeat);
        QCOMPARE(at(270, 120), MusicPart::Previous);
        QCOMPARE(at(90, 160), MusicPart::Ring);
        QCOMPARE(at(90, 172), MusicPart::Ring);
        QCOMPARE(at(90, 190), MusicPart::None);
        QCOMPARE(r.model.partAt(r.model.backCenter()), MusicPart::Back);
        // Back clears the ring, as the look draws it, by the reel's gap.
        r.model.setRingOuter(170);
        QCOMPARE(distance({400, 300}, r.model.backCenter()), 170.0 + 6 + 16);
        QCOMPARE(angleOf({400, 300}, r.model.backCenter()), 225.0);
    }

    void pressingIts()
    {
        Rig r;
        const auto click = [&r](Point p) {
            r.model.press(p, r.t);
            return r.model.release(p, r.t += 50);
        };
        QList<bool> flips;
        r.model.flipped = [&flips](bool on) {
            flips << on;
        };
        QCOMPARE(click({400, 300}), MusicModel::Outcome::None);
        click(r.slice(90));
        click(r.slice(270));
        click(r.slice(145));
        click(r.slice(215));
        r.player.s.loop = MusicPlayer::Loop::List;
        r.model.playerChanged(r.t);
        click(r.slice(215));
        r.player.s.loop = MusicPlayer::Loop::Track;
        r.model.playerChanged(r.t);
        click(r.slice(215));
        QCOMPARE(r.player.calls,
                 (QStringList{QStringLiteral("playPause"), QStringLiteral("next"), QStringLiteral("previous"), QStringLiteral("shuffle 1"), QStringLiteral("loop 1"),
                              QStringLiteral("loop 2"), QStringLiteral("loop 0")})); // off, all, one, off
        // Each turns over with a flip slice's sound: Shuffle on, Repeat on,
        // still on (one), off (maintainer, 2026-12-17).
        QCOMPARE(flips, (QList<bool>{true, true, true, false}));
        QCOMPARE(click(r.slice(0)), MusicModel::Outcome::OpenVolume);
        QCOMPARE(click(r.model.backCenter()), MusicModel::Outcome::Back);
        // Let go elsewhere: nothing.
        r.player.calls.clear();
        r.model.press(r.slice(90), r.t);
        QCOMPARE(r.model.pressed(), MusicPart::Next);
        r.model.move({400, 300}, r.t);
        QCOMPARE(r.model.pressed(), MusicPart::None);
        r.model.release({400, 300}, r.t);
        QVERIFY(r.player.calls.isEmpty());
        QVERIFY(r.player.seeks.isEmpty());
    }

    void whatThePlayerCannotDo()
    {
        Rig r;
        r.player.s.canNext = r.player.s.canShuffle = r.player.s.canSetVolume = r.player.s.canSeek = false;
        r.model.playerChanged(r.t);
        for (const MusicPart p : {MusicPart::Next, MusicPart::Shuffle, MusicPart::Volume, MusicPart::Ring}) {
            QVERIFY(!r.model.enabled(p));
        }
        QVERIFY(r.model.enabled(MusicPart::Previous) && r.model.enabled(MusicPart::Back));
        r.model.hover(r.slice(90));
        QCOMPARE(r.model.aimed(), MusicPart::None); // dimmed: not aimed
        r.flick(90, 90, 100);
        r.model.hover(r.slice(0));
        r.model.scroll(3, r.t);
        r.model.stepVolume(1, r.t);
        r.model.stepSong(1);
        r.model.stepSeek(1, r.t);
        QVERIFY(r.player.calls.isEmpty() && r.player.seeks.isEmpty() && r.player.volumes.isEmpty());
        QCOMPARE(r.model.position(), 60.0);
    }

    // ---- The ring, dragged ----

    void draggingMovesAtOnceAndSeeksNowAndThen()
    {
        Rig r;
        r.model.press(r.ring(90), r.t); // a quarter: 60 s of 240
        QCOMPARE(r.model.position(), 60.0);
        double angle = 90;
        for (int i = 0; i < 125; ++i) { // one second
            angle += 0.72;
            r.t += 8;
            r.model.move(r.ring(angle), r.t);
            QVERIFY(near(r.model.position(), angle / 360 * 240, 1e-6));
            r.player.at = 61; // what the player says meanwhile
            r.model.playerChanged(r.t);
            QVERIFY(near(r.model.position(), angle / 360 * 240, 1e-6)); // does not pull it back
        }
        QCOMPARE(r.player.seeks.size(), 3); // one in 300 ms
        r.run(400); // held still
        QCOMPARE(r.player.seeks.size(), 4); // the last place, once
        QCOMPARE(r.player.seeks.constLast(), r.model.position());
        r.run(1000);
        QCOMPARE(r.player.seeks.size(), 4);
        r.model.release(r.ring(angle), r.t);
        QCOMPARE(r.player.seeks.size(), 5); // and one exact at the end
        QVERIFY(near(r.player.seeks.constLast(), 120, 1e-6));
        QVERIFY(!r.model.coasting());
        // Until the player is there, the control's own clock goes on.
        r.run(512);
        QVERIFY(near(r.model.position(), 120.5, 0.05));
        r.player.at = 121.3;
        r.run(1000);
        QCOMPARE(r.model.position(), 121.3); // then the player's
    }

    void aTapGoesThere()
    {
        Rig r;
        r.model.press(r.ring(180), r.t);
        QCOMPARE(r.model.position(), 120.0);
        QVERIFY(r.player.seeks.isEmpty()); // not before it is let go
        r.model.release(r.ring(180), r.t += 60);
        QCOMPARE(r.player.seeks, QList<double>{120});
    }

    void itStopsAtTheStartAndJustBeforeTheEnd()
    {
        Rig r;
        r.flick(340, 60, 2000, false); // past 12 o'clock: no jump to the start
        QCOMPARE(r.model.position(), 239.0); // a second before the end
        for (double a = 40; a > -20; a -= 2) { // back the same way
            r.model.move(r.ring(a), r.t += 8);
        }
        QVERIFY(near(r.model.position(), 340.0 / 360 * 240, 2)); // under the pointer again
        r.model.release(r.ring(-20), r.t += 500);
        Rig s;
        s.flick(20, -60, 2000);
        QCOMPARE(s.model.position(), 0.0);
        QCOMPARE(s.player.seeks.constLast(), 0.0);
        QVERIFY(s.player.calls.isEmpty()); // no other song
    }

    void ticksAsItTurns()
    {
        Rig r;
        r.flick(90, 60, 1500); // ten marks
        QCOMPARE(r.ticks.size(), 10);
        QVERIFY(!r.ticks.contains(-1));
        r.ticks.clear();
        r.flick(150, -30, 1500);
        QCOMPARE(r.ticks.count(-1), 5);
    }

    // ---- Flung ----

    void aFlickCoasts()
    {
        Rig r;
        r.flick(90, 36, 100); // 60 marks a second: a turn a second
        QVERIFY(r.model.coasting());
        const double from = r.model.position();
        QVERIFY(near(from, 84, 1e-6));
        r.run(200);
        const double soon = r.model.position();
        QVERIFY(soon > from + 5);
        r.run(200);
        QVERIFY(r.model.position() - soon < soon - from); // slowing
        const double began = r.t;
        r.rest();
        QVERIFY2(r.t - began < 4000, qPrintable(QString::number(r.t - began)));
        // 60 marks a second, a second of music for each, over 760 ms.
        QVERIFY2(near(r.model.position() - from, 45.6, 1.5), qPrintable(QString::number(r.model.position() - from)));
        QCOMPARE(r.model.position(), std::round(r.model.position())); // on a whole second
        QCOMPARE(r.player.seeks.constLast(), r.model.position()); // exactly there
        QVERIFY2(r.player.seeks.size() >= 4 && r.player.seeks.size() <= 12, qPrintable(QString::number(r.player.seeks.size())));
        r.run(100);
        const qsizetype n = r.player.seeks.size();
        r.run(2000);
        QCOMPARE(r.player.seeks.size(), n);
    }

    void theSameFlickCoversTheSameTime()
    {
        const auto coast = [](double length) {
            Rig r(length);
            r.flick(90, 36, 100);
            const double from = r.model.position();
            r.rest();
            return r.model.position() - from;
        };
        const double song = coast(240);
        QVERIFY2(near(coast(7200), song, 1.5), qPrintable(QString::number(coast(7200))));
        QVERIFY2(near(coast(150), song, 1.5), qPrintable(QString::number(coast(150))));
    }

    void aSlowDragOrARestDoesNotFling()
    {
        Rig r;
        r.flick(90, 30, 1000); // 5 marks a second
        QVERIFY(!r.model.coasting());
        Rig s;
        s.flick(90, 36, 100, false);
        s.model.release(s.ring(s.last), s.t += 80); // rested before letting go
        QVERIFY(!s.model.coasting());
        QCOMPARE(s.player.seeks.size(), 1);
        // A mouse needs more than a finger: 10 marks a second.
        Rig m;
        m.flick(90, 12, 200);
        QVERIFY(!m.model.coasting());
        Rig f;
        f.model.setPointerInput(false);
        f.flick(90, 12, 200);
        QVERIFY(f.model.coasting());
    }

    void itNeverCoastsIntoAnotherSong()
    {
        Rig r;
        r.flick(320, 36, 60); // 100 marks a second, at 237 s of 240
        r.rest();
        QCOMPARE(r.model.position(), 239.0);
        Rig s;
        s.flick(40, -36, 60);
        s.rest();
        QCOMPARE(s.model.position(), 0.0);
        QCOMPARE(s.player.seeks.constLast(), 0.0);
        QVERIFY(s.player.calls.isEmpty());
        for (const double p : std::as_const(r.player.seeks)) {
            QVERIFY(p <= 239.0);
        }
    }

    void aPressOrATapStopsIt()
    {
        Rig r;
        r.flick(90, 36, 100);
        r.run(160);
        const double there = r.model.position();
        r.model.press(r.ring(10), r.t); // somewhere else on the ring
        QVERIFY(!r.model.coasting());
        QCOMPARE(r.model.position(), there); // stays
        r.model.release(r.ring(10), r.t += 60);
        QCOMPARE(r.model.position(), there);
        QCOMPARE(r.player.seeks.constLast(), there);
        // Pressed and dragged on: from where it stopped.
        r.run(2000);
        r.player.at = there;
        r.flick(90, 36, 100);
        r.run(160);
        const double then = r.model.position();
        r.model.press(r.ring(200), r.t);
        for (int i = 1; i <= 30; ++i) {
            r.model.move(r.ring(200 + i), r.t += 30);
        }
        QVERIFY(near(r.model.position(), then + 20, 1e-6));
        r.model.release(r.ring(230), r.t += 200);
    }

    void aPressElsewhereStopsItToo()
    {
        Rig r;
        r.flick(90, 36, 100);
        r.run(160);
        const double there = r.model.position();
        r.model.press({400, 300}, r.t);
        QVERIFY(!r.model.coasting());
        QCOMPARE(r.player.seeks.constLast(), there);
        r.model.release({400, 300}, r.t += 40);
        QCOMPARE(r.player.calls, QStringList{QStringLiteral("playPause")});
    }

    void aScrollStopsIt()
    {
        Rig r;
        r.flick(90, 36, 100);
        r.run(160);
        const double there = r.model.position();
        for (int i = 0; i < 10; ++i) { // one long touchpad scroll
            r.model.scroll(0.4, r.t += 16);
        }
        QVERIFY(!r.model.coasting());
        QCOMPARE(r.player.seeks.constLast(), there);
        QVERIFY(near(r.model.position(), there + 0.16, 0.2));
        r.run(400);
        r.player.at = r.model.position();
        const double from = r.model.position();
        r.model.scroll(1, r.t); // another scroll seeks
        QVERIFY(near(r.model.position(), from + 5, 1e-6));
    }

    void closingFinishesTheSeek()
    {
        Rig r;
        r.flick(90, 36, 100);
        r.run(160);
        const double there = r.model.position();
        r.model.finish(r.t);
        QCOMPARE(r.player.seeks.constLast(), there);
        QVERIFY(!r.model.coasting());
        Rig d; // closed while dragging
        d.flick(90, 36, 100, false);
        d.model.finish(d.t);
        QVERIFY(near(d.player.seeks.constLast(), 84, 1e-6));
        Rig n; // nothing on its way: no seek
        n.model.finish(n.t);
        QVERIFY(n.player.seeks.isEmpty());
    }

    void anotherSongStopsIt()
    {
        Rig r;
        r.flick(90, 36, 100);
        r.run(160);
        const qsizetype seeks = r.player.seeks.size();
        r.player.s.track = "two";
        r.player.at = 0.2;
        r.model.playerChanged(r.t);
        QVERIFY(!r.model.coasting());
        QCOMPARE(r.model.position(), 0.2);
        r.run(1000);
        QCOMPARE(r.player.seeks.size(), seeks); // the new song is left alone
        // While dragging: the drag is over.
        Rig d;
        d.flick(90, 36, 100, false);
        d.player.s.track = "two";
        d.player.at = 0;
        d.model.playerChanged(d.t);
        d.model.move(d.ring(200), d.t += 16);
        d.model.release(d.ring(200), d.t += 16);
        QCOMPARE(d.model.position(), 0.0);
        QVERIFY(d.player.seeks.isEmpty());
    }

    void withReducedMotionItStopsWhereItIsLetGo()
    {
        Rig r;
        r.model.setCoasts(false);
        r.flick(90, 36, 100);
        QVERIFY(!r.model.coasting());
        QCOMPARE(r.player.seeks.size(), 1);
        QVERIFY(near(r.player.seeks.constLast(), 84, 1e-6));
    }

    void aSeekThePlayerRefuses()
    {
        Rig r;
        r.model.press(r.ring(180), r.t);
        r.model.release(r.ring(180), r.t += 60);
        QCOMPARE(r.model.position(), 120.0);
        r.model.refused(MusicPart::Ring);
        QCOMPARE(r.model.position(), 60.0); // where it is
    }

    // ---- Scroll, keys, stick ----

    void scrollingOverTheRingSeeks()
    {
        Rig r;
        r.model.hover(r.ring(0));
        for (int i = 0; i < 4; ++i) {
            r.model.scroll(1, r.t += 40);
        }
        QCOMPARE(r.model.position(), 80.0); // 5 s each, at once
        QVERIFY(r.player.seeks.size() <= 1);
        r.run(400);
        QCOMPARE(r.player.seeks.constLast(), 80.0); // exactly, once it rests
        r.model.hover({400, 300}); // over the cover it does nothing
        r.player.at = 80;
        r.run(2000);
        r.model.scroll(1, r.t);
        QCOMPARE(r.model.position(), 80.0);
        // Two fingers turn it.
        r.model.twist(90, r.t);
        QCOMPARE(r.model.position(), 140.0);
        r.run(400);
        QCOMPARE(r.player.seeks.constLast(), 140.0);
    }

    void volumeBySliceAndKeys()
    {
        Rig r;
        r.model.hover(r.slice(0));
        r.model.scroll(0.5, r.t);
        QVERIFY(r.player.volumes.isEmpty());
        r.model.scroll(0.5, r.t); // half notches add up
        r.model.scroll(1, r.t);
        r.model.stepVolume(1, r.t);
        QCOMPARE(r.player.volumes.size(), 3); // and steps, before the player answers
        QVERIFY(near(r.model.volume(), 0.56, 1e-9));
        r.player.s.volume = 0.56;
        r.model.playerChanged(r.t);
        r.player.s.volume = 0.4; // changed elsewhere
        r.model.playerChanged(r.t);
        QVERIFY(near(r.model.volume(), 0.4, 1e-9));
        r.model.stepVolume(-1, r.t);
        r.model.refused(MusicPart::Volume);
        QVERIFY(near(r.model.volume(), 0.4, 1e-9));
        r.model.stepVolume(-30, r.t);
        QVERIFY(near(r.model.volume(), 0, 1e-9));
        r.run(2100); // no answer at all: the player's again
        QVERIFY(near(r.model.volume(), 0.4, 1e-9));
        QVERIFY(!r.model.busy());
    }

    // The volume's steps report themselves (the volume's own tick sound,
    // maintainer 2026-12-17); without that callback they tick as before.
    void volumeStepsAreTheVolumes()
    {
        Rig r;
        QList<int> volumeTicks;
        r.model.volumeTicked = [&volumeTicks](int d) {
            volumeTicks << d;
        };
        r.model.stepVolume(1, r.t);
        r.model.stepVolume(-1, r.t);
        QCOMPARE(volumeTicks, (QList<int>{1, -1}));
        QVERIFY(r.ticks.isEmpty());
        r.model.volumeTicked = nullptr;
        r.model.stepVolume(1, r.t);
        QCOMPARE(r.ticks, QList<int>{1});
    }

    void keysAndTheStick()
    {
        Rig r;
        r.model.hover(r.slice(90)); // Space is for the cover, wherever the pointer is
        r.model.activate(MusicPart::Cover);
        r.model.stepSong(1);
        r.model.stepSong(-1);
        QCOMPARE(r.player.calls, (QStringList{QStringLiteral("playPause"), QStringLiteral("next"), QStringLiteral("previous")}));
        r.model.aim(145, 0.9);
        QCOMPARE(r.model.aimed(), MusicPart::Shuffle);
        r.model.select();
        QCOMPARE(r.player.calls.constLast(), QStringLiteral("shuffle 1"));
        r.model.aim(0, 1);
        QCOMPARE(r.model.select(), MusicModel::Outcome::OpenVolume);
        r.model.aim(0, 0.1); // let go: the cover again
        r.model.select();
        QCOMPARE(r.player.calls.constLast(), QStringLiteral("playPause"));
        r.model.stepSeek(1, r.t);
        QCOMPARE(r.model.position(), 70.0);
        r.run(400);
        QCOMPARE(r.player.seeks.constLast(), 70.0);
    }

    // ---- The pills ----

    void pillsShareTheArcEvenly()
    {
        Rig r;
        QVERIFY(r.model.pills().empty()); // one player: nothing to choose
        for (const std::size_t n : {2, 3, 5, 7}) {
            std::vector<std::string> players;
            for (std::size_t i = 0; i < n; ++i) {
                players.push_back("p" + std::to_string(i));
            }
            r.player.open(players);
            r.model.playerChanged(r.t);
            r.run(400);
            const auto &pills = r.model.pills();
            QCOMPARE(pills.size(), n + 1);
            QVERIFY(pills.front().automatic && pills.front().chosen && pills.front().id.empty());
            QVERIFY(near(pills.front().from, -60, 1e-6) && near(pills.back().to, 60, 1e-6)); // 10 to 2 o'clock
            for (std::size_t i = 0; i < pills.size(); ++i) {
                QVERIFY(near(pills[i].to - pills[i].from, pills[0].to - pills[0].from, 1e-6));
                QVERIFY(i == 0 || near(pills[i].from - pills[i - 1].to, 2.4, 1e-6));
                QVERIFY(i == 0 || pills[i].id == players[i - 1]);
                QCOMPARE(pills[i].grown, 1.0);
            }
        }
        // On Back's orbit.
        QCOMPARE(r.model.orbitRadius(), distance({400, 300}, r.model.backCenter()));
        QVERIFY(!r.model.busy());
    }

    void aPillChoosesItsPlayer()
    {
        Rig r;
        r.player.open({"elisa", "firefox"});
        r.model.playerChanged(r.t);
        r.run(400);
        const auto at = [&r](double angle) {
            return pointAt({400, 300}, angle, r.model.orbitRadius());
        };
        const auto click = [&r](Point p) {
            r.model.press(p, r.t);
            return r.model.release(p, r.t += 50);
        };
        r.model.hover(at(0));
        QCOMPARE(r.model.aimed(), MusicPart::Pill);
        QCOMPARE(r.model.aimedPill(), std::string("elisa"));
        click(at(0));
        click(at(50));
        click(at(-50));
        QCOMPARE(r.player.calls, (QStringList{QStringLiteral("choose elisa"), QStringLiteral("choose firefox"), QStringLiteral("choose ")}));
        // Pressed and let go on another: nothing.
        r.model.press(at(0), r.t);
        r.model.release(at(50), r.t += 50);
        // Between two, and below the arc's ends.
        QVERIFY(r.model.partAt(at(r.model.pills()[0].to + 1.2)) != MusicPart::Pill);
        QVERIFY(r.model.partAt(at(65)) != MusicPart::Pill);
        QCOMPARE(r.player.calls.size(), 3);
    }

    void pillsEaseWhenAPlayerComesOrGoes()
    {
        Rig r;
        r.player.open({"elisa", "firefox"});
        r.model.playerChanged(r.t);
        r.run(400);
        const double was = r.model.pills()[1].from;
        r.player.open({"elisa", "firefox", "phone"});
        r.model.playerChanged(r.t);
        QCOMPARE(r.model.pills().size(), 4u);
        QCOMPARE(r.model.pills()[1].from, was); // from where it was
        QCOMPARE(r.model.pills()[3].grown, 0.0); // the new one from nothing
        r.run(96);
        const auto mid = r.model.pills();
        QVERIFY(mid[1].from < was && mid[1].from > -60 + 28.2 + 2.4 - 0.01);
        QVERIFY(mid[3].grown > 0 && mid[3].grown < 1);
        QVERIFY(r.model.busy());
        // The pointer hits them where they are drawn now.
        for (const MusicPill &k : mid) {
            r.model.hover(pointAt({400, 300}, (k.from + k.to) / 2, r.model.orbitRadius()));
            QCOMPARE(r.model.aimedPill(), k.id);
        }
        r.run(400);
        QVERIFY(!r.model.busy());
        // One goes: it shrinks away, and takes no click meanwhile.
        r.player.open({"firefox", "phone"});
        r.model.playerChanged(r.t);
        QCOMPARE(r.model.pills().size(), 4u);
        QVERIFY(r.model.pills().back().leaving);
        QCOMPARE(r.model.activatePill("elisa"), MusicModel::Outcome::None);
        QVERIFY(r.player.calls.isEmpty());
        r.run(400);
        QCOMPARE(r.model.pills().size(), 3u);
        // Down to one player: none at all.
        r.player.open({"firefox"});
        r.model.playerChanged(r.t);
        r.run(400);
        QVERIFY(r.model.pills().empty());
        // Without motion: at once.
        r.model.setPillsEase(0);
        r.player.open({"firefox", "phone"});
        r.model.playerChanged(r.t);
        QVERIFY(near(r.model.pills()[2].to, 60, 1e-6) && !r.model.busy());
    }

    void aClickWhileTheyMoveHitsWhatWasUnderThePointer()
    {
        Rig r;
        r.player.open({"elisa", "firefox"});
        r.model.playerChanged(r.t);
        r.run(400);
        // Near Elisa's right end; then three more open between press and release.
        const Point p = pointAt({400, 300}, r.model.pills()[1].to - 1, r.model.orbitRadius());
        r.model.press(p, r.t);
        r.player.open({"elisa", "firefox", "phone", "radio", "cloud"});
        r.model.playerChanged(r.t);
        r.run(400);
        QVERIFY(r.model.partAt(p) != MusicPart::Pill || r.model.pills()[1].to < 19); // another is there now
        QCOMPARE(r.model.pressedPill(), std::string("elisa"));
        r.model.release(p, r.t);
        QCOMPARE(r.player.calls, QStringList{QStringLiteral("choose elisa")});
    }

    void moreThanFit()
    {
        Rig r;
        std::vector<std::string> players;
        for (int i = 1; i <= 10; ++i) {
            players.push_back("p" + std::to_string(i));
        }
        r.player.open(players);
        r.model.playerChanged(r.t);
        r.run(400);
        QCOMPARE(r.model.pills().size(), 8u);
        const MusicPill more = r.model.pills().back();
        QVERIFY(more.more && !more.chosen && !more.playing);
        QCOMPARE(r.model.moreSources(), (std::vector<std::string>{"p7", "p8", "p9", "p10"}));
        QCOMPARE(r.model.activatePill(more.id), MusicModel::Outcome::MorePlayers);
        QVERIFY(r.player.calls.isEmpty());
        r.player.open(players, "p9"); // the chosen one is behind More
        r.model.playerChanged(r.t);
        QVERIFY(r.model.pills().back().chosen && !r.model.pills().front().chosen);
        // Seven players and Automatic fit.
        players.resize(7);
        r.player.open(players);
        r.model.playerChanged(r.t);
        r.run(400);
        QCOMPARE(r.model.pills().size(), 8u);
        QVERIFY(!r.model.pills().back().more && r.model.moreSources().empty());
    }

    void tabStepsThroughTheStops()
    {
        Rig r;
        const auto stop = [&r] {
            const MusicPart part = r.model.aimed();
            return part == MusicPart::Pill ? QStringLiteral("pill ") + QString::fromStdString(r.model.aimedPill())
                : part == MusicPart::Open  ? QStringLiteral("open")
                : part == MusicPart::Back  ? QStringLiteral("back")
                                           : QStringLiteral("none");
        };
        // One player and nothing to open: only Back.
        r.model.stepStop(1);
        QCOMPARE(stop(), QStringLiteral("back"));
        QCOMPARE(r.model.select(), MusicModel::Outcome::Back);
        r.player.s.canOpen = true;
        r.player.open({"elisa", "firefox"});
        r.model.playerChanged(r.t);
        r.run(400);
        // From the chosen one, round and round: the pills, the bead, Back.
        QStringList seen;
        for (int i = 0; i < 6; ++i) {
            r.model.stepStop(1);
            seen << stop();
        }
        QCOMPARE(seen, (QStringList{QStringLiteral("pill elisa"), QStringLiteral("pill firefox"), QStringLiteral("open"), QStringLiteral("back"),
                                    QStringLiteral("pill "), QStringLiteral("pill elisa")}));
        r.model.stepStop(-1);
        r.model.stepStop(-1);
        QCOMPARE(stop(), QStringLiteral("back"));
        r.model.stepStop(-1);
        r.model.aim(0, 0); // a stick at rest leaves it
        QCOMPARE(stop(), QStringLiteral("open"));
        QCOMPARE(r.model.select(), MusicModel::Outcome::OpenPlayer);
        QVERIFY(!r.model.atStop());
        r.model.stepStop(1);
        r.model.select();
        QCOMPARE(r.player.calls, QStringList{QStringLiteral("choose elisa")});
        // Chosen: Enter then plays and pauses again.
        r.model.select();
        QCOMPARE(r.player.calls.constLast(), QStringLiteral("playPause"));
        // The pointer takes over, and Enter is for what it aims at.
        r.model.stepStop(1);
        r.model.hover(pointAt({400, 300}, 90, 120));
        QVERIFY(!r.model.atStop());
        r.model.select();
        QCOMPARE(r.player.calls.constLast(), QStringLiteral("next"));
        r.model.hover(pointAt({400, 300}, 50, r.model.orbitRadius()));
        r.model.select();
        QCOMPARE(r.player.calls.constLast(), QStringLiteral("choose firefox"));
        r.model.stepStop(1); // and the keys from the chosen one
        QCOMPARE(stop(), QStringLiteral("pill elisa"));
    }

    void theBeadThatOpensThePlayer()
    {
        Rig r;
        const Point bead = r.model.openCenter();
        const Point back = r.model.backCenter();
        QVERIFY(near(bead.x - 400, 400 - back.x, 1e-9) && near(bead.y, back.y, 1e-9)); // mirrors Back
        QCOMPARE(r.model.partAt(bead), MusicPart::Open);
        QCOMPARE(r.model.partAt({bead.x + 15, bead.y}), MusicPart::Open); // as large as Back
        // Nothing to open: dimmed, never aimed.
        r.model.hover(bead);
        QCOMPARE(r.model.aimed(), MusicPart::None);
        QCOMPARE(r.model.activate(MusicPart::Open), MusicModel::Outcome::None);
        r.player.s.canOpen = true;
        r.model.playerChanged(r.t);
        QCOMPARE(r.model.aimed(), MusicPart::Open);
        r.model.press(bead, r.t);
        QCOMPARE(r.model.pressed(), MusicPart::Open);
        QCOMPARE(r.model.release(bead, r.t += 50), MusicModel::Outcome::OpenPlayer);
        r.model.press(bead, r.t);
        QCOMPARE(r.model.release({400, 300}, r.t += 50), MusicModel::Outcome::None); // let go elsewhere
        QVERIFY(r.player.calls.isEmpty());
    }

    void theRoomItNeeds()
    {
        Rig r;
        const double ring = r.model.ringOuter();
        MusicModel::Room room = r.model.room();
        QCOMPARE(room.top, ring);
        QCOMPARE(room.right, ring);
        r.player.open({"elisa", "firefox"});
        r.model.playerChanged(r.t);
        room = r.model.room();
        QCOMPARE(room.top, r.model.orbitRadius() + 16);
        QVERIFY(room.right > ring && near(room.left, room.right, 1e-6));
        QVERIFY(room.bottom >= ring);
    }

    void aPressThatBecomesAnotherGesture()
    {
        Rig r;
        r.model.press(r.slice(90), r.t);
        r.model.cancel(r.t);
        QVERIFY(r.player.calls.isEmpty());
        r.flick(90, 36, 100, false);
        r.model.cancel(r.t);
        QVERIFY(!r.model.coasting());
        QVERIFY(near(r.player.seeks.constLast(), 84, 1e-6));
    }
};

QTEST_GUILESS_MAIN(MusicTest)
#include "music_test.moc"
