// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Pull past the rim (rule 2.14): measured from the centre past its grab, in
// any direction (the rotating pull, 2026-12-10), it lags the pointer more and
// more toward the notch, snaps at the notch with one click, then follows
// the pointer freely with no pulses, unsnaps as soon as it is brought back out
// of the snap range, confirms only when let go snapped, and pulses faster and
// stronger toward the notch (maintainer, 2026-12-13).

#include "pull.h"

#include <QTest>

using namespace ticktock::controls;

namespace
{
const Point centre{600, 500};
// The slice points straight down (180 degrees); the rim is at 150.
Point down(double d, double sideways = 0)
{
    return {centre.x + sideways, centre.y + d};
}

struct Pull {
    PullModel model;
    std::vector<bool> locks;
    std::vector<double> pulses;
    explicit Pull(Point grab = down(100), double zoom = 1, double reach = 0)
        : model(centre, 180, 150, zoom, grab, reach)
    {
        model.lockChanged = [this](bool l) {
            locks.push_back(l);
        };
        model.pulsed = [this](double s) {
            pulses.push_back(s);
        };
    }
};
} // namespace

class PullTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void grabbedAtTheRimOrBeyond()
    {
        QCOMPARE(Pull(down(100)).model.grab(), 150.0); // inside the rim: from the rim
        QCOMPARE(Pull(down(260)).model.grab(), 260.0); // past it: from where it was grabbed
        QCOMPARE(Pull().model.notch(), 72.0);
    }

    void stretchesInAnyDirection()
    {
        Pull p;
        QCOMPARE(p.model.direction(), 180.0); // the slice's own, until pulled
        p.model.move(down(120));
        QCOMPARE(p.model.stretch(), 0.0);
        QVERIFY(!p.model.active());
        QCOMPARE(p.model.direction(), 180.0);
        p.model.move(down(186));
        QCOMPARE(p.model.stretch(), 36.0);
        QCOMPARE(p.model.progress(), 0.5);
        QVERIFY(p.model.active());
        // Off to the side: measured from the centre, and the slice turns there.
        p.model.move({centre.x + 186, centre.y});
        QCOMPARE(p.model.stretch(), 36.0);
        QCOMPARE(p.model.direction(), 90.0);
        p.model.move({centre.x, centre.y - 200}); // straight up, the other way
        QCOMPARE(p.model.stretch(), 50.0);
        QCOMPARE(p.model.direction(), 0.0);
        // Back inside the grab: not pulled, and it keeps pointing where it was.
        p.model.move({centre.x - 100, centre.y});
        QCOMPARE(p.model.stretch(), 0.0);
        QCOMPARE(p.model.direction(), 0.0);
    }

    void locksInAnyDirection()
    {
        Pull p;
        p.model.move({centre.x - 222, centre.y}); // to the left, at the notch
        QVERIFY(p.model.locked());
        QCOMPARE(p.model.direction(), 270.0);
        QCOMPARE(p.model.release(), PullModel::Outcome::Confirm);
    }

    void resistanceLagsThenSnaps()
    {
        Pull p;
        double last = 0;
        for (double d = 151; d < 222; d += 1) {
            p.model.move(down(d));
            const double drawn = p.model.drawn();
            QVERIFY2(drawn > last && drawn < p.model.stretch(), qPrintable(QString::number(d)));
            last = drawn;
        }
        // At the pointer's last pixel short of the notch, the drawn pull is
        // still well short of it (40% of the way at resistance 1.5): the rest
        // is the snap.
        QVERIFY2(p.model.tension() < 0.41 && p.model.tension() > 0.39, qPrintable(QString::number(p.model.tension())));
        QVERIFY(!p.model.locked());
        p.model.move(down(222));
        QVERIFY(p.model.locked());
        QCOMPARE(p.model.drawn(), 72.0);
        QCOMPARE(p.model.tension(), 1.0);
        QCOMPARE(p.model.release(), PullModel::Outcome::Confirm);
        QCOMPARE(p.model.drawn(), 0.0);
    }

    void hapticsFollowTheTensionToTheSnap()
    {
        struct Recorder : Haptics {
            std::vector<double> tension;
            int snaps = 0;
            void pullTension(double t) override
            {
                tension.push_back(t);
            }
            void pullSnapped() override
            {
                ++snaps;
            }
        } haptics;
        Pull p;
        p.model.setHaptics(&haptics);
        p.model.move(down(170));
        p.model.move(down(200));
        p.model.move(down(230));
        p.model.move(down(240)); // still locked: no second snap
        QCOMPARE(haptics.snaps, 1);
        QCOMPARE(haptics.tension.size(), std::size_t(4));
        QVERIFY(haptics.tension[0] > 0 && haptics.tension[0] < haptics.tension[1]);
        QCOMPARE(haptics.tension[2], 1.0);
        // The default does nothing, and none is needed.
        Haptics none;
        Pull q;
        q.model.setHaptics(&none);
        q.model.move(down(230));
        QVERIFY(q.model.locked());
    }

    void locksAtTheNotchAndConfirms()
    {
        Pull p;
        p.model.move(down(221));
        QVERIFY(!p.model.locked());
        p.model.move(down(222));
        QVERIFY(p.model.locked());
        QCOMPARE(p.locks, std::vector<bool>{true});
        QCOMPARE(p.model.progress(), 1.0);
        p.model.move(down(400)); // further out: still locked, no second click
        QCOMPARE(p.locks.size(), std::size_t(1));
        QCOMPARE(p.model.release(), PullModel::Outcome::Confirm);
        QVERIFY(!p.model.active());
    }

    void aPointExactlyOnTheNotchLocks()
    {
        // Audit CT-35: a full trigger puts the point exactly on the notch;
        // projected back, float error may leave it a hair short.
        int tried = 0;
        for (int x = 0; x < 5; ++x) {
            for (int y = 0; y < 5; ++y) {
                for (const double zoom : {0.5, 1.0, 1.25, 2.0}) {
                    for (double angle = 0; angle < 360; angle += 7.5) {
                        const Point c{100.0 + 291.7 * x, 80.0 + 157.3 * y};
                        PullModel m(c, angle, 150 * zoom, zoom, c, 0);
                        m.move(pointAt(c, angle, m.grab() + m.notch()));
                        QVERIFY2(m.locked(), qPrintable(QStringLiteral("%1,%2 zoom %3 angle %4").arg(c.x).arg(c.y).arg(zoom).arg(angle)));
                        ++tried;
                    }
                }
            }
        }
        QCOMPARE(tried, 25 * 4 * 48);
    }

    void aLongFrameGapPulsesOnce()
    {
        // Audit CT-24: a stalled second owes one pulse, not a burst.
        Pull p;
        p.model.move(down(186));
        QCOMPARE(p.model.advance(1000), 1);
        QCOMPARE(p.pulses.size(), std::size_t(1));
    }

    void snappedItFollowsFreelyWithNoPulses()
    {
        Pull p;
        p.model.move(down(222));
        QVERIFY(p.model.locked());
        // Past the notch the pull follows the pointer, with no resistance.
        for (double d = 223; d <= 260; d += 1) {
            p.model.move(down(d));
            QCOMPARE(p.model.drawn(), d - 150);
            QCOMPARE(p.model.tension(), 1.0);
        }
        // No vibration while snapped.
        QCOMPARE(p.model.pulseInterval(), 0.0);
        QCOMPARE(p.model.advance(1000), 0);
        QVERIFY(p.pulses.empty());
        QCOMPARE(p.model.release(), PullModel::Outcome::Confirm);
    }

    void outOfTheSnapItUnsnapsAndReleasingCancels()
    {
        Pull p;
        p.model.move(down(240));
        QVERIFY(p.model.locked());
        p.model.move(down(219)); // 3 px inside the notch: the hysteresis
        QVERIFY(p.model.locked());
        p.model.move(down(217)); // 5 px: out of the snap range
        QVERIFY(!p.model.locked());
        QCOMPARE(p.locks, (std::vector<bool>{true, false}));
        // The resistance and the pulses are back.
        QVERIFY(p.model.drawn() < p.model.stretch() - 20);
        QVERIFY(p.model.pulseInterval() > 0);
        QVERIFY(p.model.advance(200) > 0);
        // Let go there: nothing happens.
        QCOMPARE(p.model.release(), PullModel::Outcome::Cancel);
    }

    void releasedJustShortOfTheNotchAfterASnapCancels()
    {
        // Under the old 25 px of give this ran the action.
        Pull p;
        p.model.move(down(230));
        p.model.move(down(205)); // 17 px short of the notch
        QCOMPARE(p.model.release(), PullModel::Outcome::Cancel);
    }

    void releasedEarlyCancels()
    {
        Pull p;
        p.model.move(down(210));
        QCOMPARE(p.model.release(), PullModel::Outcome::Cancel);
        QCOMPARE(p.model.stretch(), 0.0);
        QVERIFY(p.locks.empty());
    }

    void pulsesQuickenTowardTheNotch()
    {
        Pull p;
        QCOMPARE(p.model.advance(1000), 0); // not pulled: no pulses
        p.model.move(down(150.5));
        QVERIFY(std::abs(p.model.pulseInterval() - 120) < 1);
        p.model.move(down(150 + 54)); // three quarters of the way
        QCOMPARE(p.model.pulseInterval(), 120 - 96 * 0.75);
        int fired = 0;
        for (int frame = 0; frame < 6; ++frame) {
            fired += p.model.advance(16); // 96 ms of frames: every 48 ms
        }
        QCOMPARE(fired, 2);
        QCOMPARE(p.pulses, (std::vector<double>{0.75, 0.75}));
        p.model.move(down(230)); // locked: it holds still
        QCOMPARE(p.model.pulseInterval(), 0.0);
        QCOMPARE(p.model.advance(1000), 0);
    }

    void scalesWithZoom()
    {
        Pull p(down(100), 2);
        QCOMPARE(p.model.notch(), 144.0);
        p.model.move(down(150 + 144));
        QVERIFY(p.model.locked());
        p.model.move(down(150 + 144 - 7)); // the hysteresis is 8 at zoom 2
        QVERIFY(p.model.locked());
        p.model.move(down(150 + 144 - 9));
        QVERIFY(!p.model.locked());
    }

    void notchStaysOnScreen()
    {
        // The screen edge 190 px below the centre: the notch moves in to 38.
        Pull p(down(100), 1, 190);
        QCOMPARE(p.model.notch(), 38.0);
        // Never closer than the minimum.
        QCOMPARE(Pull(down(100), 1, 160).model.notch(), 32.0);
    }
};

QTEST_GUILESS_MAIN(PullTest)
#include "pull_test.moc"
