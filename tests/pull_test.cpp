// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Pull past the rim (rule 2.14): measured along the slice from its grab, it
// locks at the notch with one click, holds still, unlocks when dragged back
// past the give, confirms only when let go locked, and pulses faster and
// stronger toward the notch.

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

    void stretchesAlongTheSlice()
    {
        Pull p;
        p.model.move(down(120));
        QCOMPARE(p.model.stretch(), 0.0);
        QVERIFY(!p.model.active());
        p.model.move(down(186, 40)); // sideways is ignored
        QCOMPARE(p.model.stretch(), 36.0);
        QCOMPARE(p.model.progress(), 0.5);
        QVERIFY(p.model.active());
        p.model.move({centre.x, centre.y - 300}); // the other way: not pulled
        QCOMPARE(p.model.stretch(), 0.0);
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

    void giveThenUnlocks()
    {
        Pull p;
        p.model.move(down(230));
        QVERIFY(p.model.locked());
        p.model.move(down(198)); // 24 px inside the notch: within the give
        QVERIFY(p.model.locked());
        p.model.move(down(196)); // 26 px: out of the notch
        QVERIFY(!p.model.locked());
        QCOMPARE(p.locks, (std::vector<bool>{true, false}));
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
        QCOMPARE(p.model.advance(100), 2); // every 48 ms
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
        p.model.move(down(150 + 144 - 49)); // give is 50 at zoom 2
        QVERIFY(p.model.locked());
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
