// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Pull past the rim (rule 2.14): measured from the centre past its grab, in
// any direction (the rotating pull, 2026-12-10), it lags the pointer more and
// more toward the notch, snaps at the notch with one click and is drawn no
// further, with no pulses, unsnaps as soon as it is brought back out of the
// snap range and comes in with the pointer (the maintainer, 2026-12-16), confirms only when let go snapped, and pulses faster and
// stronger toward the notch (maintainer, 2026-12-13).

#include "pull.h"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <cstdint>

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
        QCOMPARE(Pull().model.notch(), 150.0);
    }

    void stretchesInAnyDirection()
    {
        Pull p;
        QCOMPARE(p.model.direction(), 180.0); // the slice's own, until pulled
        p.model.move(down(120));
        QCOMPARE(p.model.stretch(), 0.0);
        QVERIFY(!p.model.active());
        QCOMPARE(p.model.direction(), 180.0);
        p.model.move(down(225));
        QCOMPARE(p.model.stretch(), 75.0);
        QCOMPARE(p.model.progress(), 0.5);
        QVERIFY(p.model.active());
        // Off to the side: measured from the centre, and the slice turns there.
        p.model.move({centre.x + 225, centre.y});
        QCOMPARE(p.model.stretch(), 75.0);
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
        p.model.move({centre.x - 300, centre.y}); // to the left, at the notch
        QVERIFY(p.model.locked());
        QCOMPARE(p.model.direction(), 270.0);
        QCOMPARE(p.model.release(), PullModel::Outcome::Confirm);
    }

    void resistanceLagsThenSnaps()
    {
        Pull p;
        double last = 0;
        for (double d = 151; d < 300; d += 1) {
            p.model.move(down(d));
            const double drawn = p.model.drawn();
            QVERIFY2(drawn > last && drawn < p.model.stretch(), qPrintable(QString::number(d)));
            last = drawn;
        }
        // At the pointer's last pixel short of the notch, the drawn pull has
        // hardly given way (1 / (1 + resistance) of the way, a sixth): the
        // rest is the snap (the maintainer, 2026-12-20).
        const double before = 1 / (1 + PullSettings{}.resistance);
        QVERIFY(before <= 0.2);
        QVERIFY2(std::abs(p.model.tension() - before) < 0.01, qPrintable(QString::number(p.model.tension())));
        QVERIFY(!p.model.locked());
        p.model.move(down(300));
        QVERIFY(p.model.locked());
        QCOMPARE(p.model.drawn(), 150.0);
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
        p.model.move(down(310));
        p.model.move(down(320)); // still locked: no second snap
        QCOMPARE(haptics.snaps, 1);
        QCOMPARE(haptics.tension.size(), std::size_t(4));
        QVERIFY(haptics.tension[0] > 0 && haptics.tension[0] < haptics.tension[1]);
        QCOMPARE(haptics.tension[2], 1.0);
        // The default does nothing, and none is needed.
        Haptics none;
        Pull q;
        q.model.setHaptics(&none);
        q.model.move(down(310));
        QVERIFY(q.model.locked());
    }

    void locksAtTheNotchAndConfirms()
    {
        Pull p;
        p.model.move(down(299));
        QVERIFY(!p.model.locked());
        p.model.move(down(300));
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

    void snappedItIsDrawnAtTheNotchWithNoPulses()
    {
        for (const double zoom : {1.0, 1.6}) {
            Pull p(down(100), zoom);
            const double notch = p.model.notch();
            p.model.move(down(150 + notch));
            QVERIFY(p.model.locked());
            // However far out the pointer goes, the stretch ends at the notch.
            for (const double past : {1.0, 10.0, 40.0, 300.0, 5000.0, 40.0}) {
                p.model.move(down(150 + notch + past));
                QCOMPARE(p.model.drawn(), notch);
                QCOMPARE(p.model.tension(), 1.0);
                QCOMPARE(p.model.stretch(), notch + past);
            }
            // It still turns with the pointer.
            p.model.move({centre.x + 150 + notch + 50, centre.y});
            QCOMPARE(p.model.direction(), 90.0);
            QCOMPARE(p.model.drawn(), notch);
            // No vibration while snapped.
            QCOMPARE(p.model.pulseInterval(), 0.0);
            QCOMPARE(p.model.advance(1000), 0);
            QVERIFY(p.pulses.empty());
            QCOMPARE(p.model.release(), PullModel::Outcome::Confirm);
        }
    }

    void outOfTheSnapItUnsnapsAndReleasingCancels()
    {
        Pull p;
        p.model.move(down(320));
        QVERIFY(p.model.locked());
        p.model.move(down(297)); // 3 px inside the notch: the hysteresis
        QVERIFY(p.model.locked());
        QCOMPARE(p.model.drawn(), 147.0); // but already in with the pointer
        p.model.move(down(295)); // 5 px: out of the snap range
        QVERIFY(!p.model.locked());
        QCOMPARE(p.locks, (std::vector<bool>{true, false}));
        // The pulses are back.
        QVERIFY(p.model.pulseInterval() > 0);
        QVERIFY(p.model.advance(200) > 0);
        // Let go there: nothing happens.
        QCOMPARE(p.model.release(), PullModel::Outcome::Cancel);
    }

    void releasedJustShortOfTheNotchAfterASnapCancels()
    {
        // Under the old 25 px of give this ran the action.
        Pull p;
        p.model.move(down(310));
        p.model.move(down(283)); // 17 px short of the notch
        QCOMPARE(p.model.release(), PullModel::Outcome::Cancel);
    }

    void broughtBackItComesInWithThePointer()
    {
        // The maintainer, 2026-12-16: it follows the pointer back to the
        // centre. From the snap in it is at the pointer, to the rim.
        for (const double zoom : {0.7, 1.0, 1.6}) {
            for (const double step : {0.5, 3.0, 17.0}) {
                Pull p(down(100), zoom);
                const double notch = p.model.notch();
                p.model.move(down(150 + notch + 60));
                for (double s = notch; s > 0; s -= step) {
                    p.model.move(down(150 + s));
                    QVERIFY2(std::abs(p.model.drawn() - s) < 1e-9, qPrintable(QStringLiteral("%1 at %2").arg(p.model.drawn()).arg(s)));
                }
                p.model.move(down(140)); // inside the rim
                QCOMPARE(p.model.drawn(), 0.0);
                // A fresh pull from there is on the resistance curve again.
                p.model.move(down(150 + notch / 2));
                Pull fresh(down(100), zoom);
                fresh.model.move(down(150 + notch / 2));
                QCOMPARE(p.model.drawn(), fresh.model.drawn());
            }
        }
    }

    void outAgainFromPartWayItGoesOnWithoutAJump()
    {
        // In and out between the rim and the notch after a snap, at random:
        // the slice moves the pointer's way, never further than the pointer
        // does, never past it, and never behind the resistance curve.
        std::uint32_t seed = 12345;
        const auto random = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 8) / double(1u << 24);
        };
        Pull p;
        const double notch = p.model.notch();
        p.model.move(down(150 + notch + 20));
        p.model.move(down(150 + notch - 10));
        double s = notch - 10;
        double drawn = p.model.drawn();
        QCOMPARE(drawn, s);
        for (int i = 0; i < 5000; ++i) {
            const double to = std::clamp(s + (random() - 0.5) * 30, 0.0, notch - 1);
            p.model.move(down(150 + to));
            QVERIFY(!p.model.locked());
            const double now = p.model.drawn();
            const double curve = to / (1 + PullSettings{}.resistance * to / notch);
            const QByteArray at = QStringLiteral("move %1: %2 -> %3 drew %4 -> %5").arg(i).arg(s).arg(to).arg(drawn).arg(now).toUtf8();
            QVERIFY2(std::abs(now - drawn) <= std::abs(to - s) + 1e-9, at.constData());
            QVERIFY2((now - drawn) * (to - s) >= -1e-9, at.constData());
            QVERIFY2(now <= to + 1e-9 && now >= curve - 1e-9, at.constData());
            s = to;
            drawn = now;
        }
        // Outward it is resisted: from half way in, it falls behind.
        Pull q;
        q.model.move(down(150 + notch));
        q.model.move(down(150 + notch / 2));
        q.model.move(down(150 + notch - 1));
        QVERIFY(q.model.drawn() > notch / 2 && q.model.drawn() < notch - 10);
        // And at the notch it snaps again.
        q.model.move(down(150 + notch));
        QVERIFY(q.model.locked());
        QCOMPARE(q.model.drawn(), notch);
        QCOMPARE(q.locks, (std::vector<bool>{true, false, true}));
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
        p.model.move(down(150 + 112.5)); // three quarters of the way
        QCOMPARE(p.model.pulseInterval(), 120 - 96 * 0.75);
        int fired = 0;
        for (int frame = 0; frame < 6; ++frame) {
            fired += p.model.advance(16); // 96 ms of frames: every 48 ms
        }
        QCOMPARE(fired, 2);
        QCOMPARE(p.pulses, (std::vector<double>{0.75, 0.75}));
        p.model.move(down(310)); // locked: it holds still
        QCOMPARE(p.model.pulseInterval(), 0.0);
        QCOMPARE(p.model.advance(1000), 0);
    }

    void scalesWithZoom()
    {
        Pull p(down(100), 2);
        QCOMPARE(p.model.notch(), 300.0);
        p.model.move(down(150 + 300));
        QVERIFY(p.model.locked());
        p.model.move(down(150 + 300 - 7)); // the hysteresis is 8 at zoom 2
        QVERIFY(p.model.locked());
        p.model.move(down(150 + 300 - 9));
        QVERIFY(!p.model.locked());
    }

    void notchStaysOnScreen()
    {
        // The screen edge 210 px below the centre: the notch moves in to 58.
        Pull p(down(100), 1, 210);
        QCOMPARE(p.model.notch(), 58.0);
        // All of it holds over the shorter way: the stretch ends at that
        // notch, and comes back in with the pointer.
        p.model.move(down(210));
        QVERIFY(p.model.locked());
        QCOMPARE(p.model.drawn(), 58.0);
        p.model.move(down(180));
        QCOMPARE(p.model.drawn(), 30.0);
        // Never closer than the minimum.
        QCOMPARE(Pull(down(100), 1, 160).model.notch(), 48.0);
    }
};

QTEST_GUILESS_MAIN(PullTest)
#include "pull_test.moc"
