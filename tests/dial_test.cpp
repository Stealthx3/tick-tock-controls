// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The binding model and the dial's state (exit check: "tests cover the
// binding model and each control's state"). The README's done-when check,
// "one binding works unchanged with every input row", starts here: every input
// the dial takes moves the same binding by the same steps.

#include "dial.h"
#include "reel.h"

#include <QTest>

#include <algorithm>
#include <cmath>

using namespace ticktock::controls;

namespace
{
BindingDescription volume()
{
    BindingDescription d;
    d.id = "output-volume";
    d.minimum = 0;
    d.maximum = 1;
    d.step = 0.02; // rule 2.10: "2% or 10 seconds"
    d.page = 0.1;
    d.unit = "%";
    d.hasToggle = true;
    d.toggleLabel = "Mute";
    return d;
}

struct Dial {
    MemoryBinding binding{volume(), 0.5};
    DialModel model{binding};
    std::vector<int> ticks;
    const Point centre{500, 400};

    Dial()
    {
        model.setGeometry(centre, 48, 150, 1);
        model.ticked = [this](int d) {
            ticks.push_back(d);
        };
    }
    // A sweep around the hub at `dist`, from `from` to `to` degrees in small moves.
    void sweep(double from, double to, double dist)
    {
        model.press(pointAt(centre, from, dist));
        const int n = 30;
        for (int i = 1; i <= n; ++i) {
            model.move(pointAt(centre, from + (to - from) * i / n, dist));
        }
        model.release(pointAt(centre, to, dist));
    }
    // A fling of the grip at 120 px: `moves` moves of one step (6°) each,
    // `ms` apart, let go 5 ms after the last.
    void fling(double from, int moves, double ms, int direction = 1)
    {
        double t = 0;
        model.press(pointAt(centre, from, 120), t);
        for (int i = 1; i <= moves; ++i) {
            model.move(pointAt(centre, from + direction * 6.0 * i, 120), t += ms);
        }
        model.release(pointAt(centre, from + direction * 6.0 * moves, 120), t + 5);
    }
    void settle()
    {
        for (int i = 0; i < 1000 && model.advance(16); ++i) {
        }
    }
};
} // namespace

class DialTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void bindingClampsToTheStepGrid()
    {
        MemoryBinding b(volume(), 0.5);
        QCOMPARE(b.clamped(0.531), 0.54);
        QCOMPARE(b.clamped(1.7), 1.0);
        QCOMPARE(b.clamped(-0.2), 0.0);
        int notified = 0;
        const auto id = b.subscribe([&] {
            ++notified;
        });
        b.requestValue(0.7);
        QCOMPARE(b.value(), 0.7);
        b.setLabel("Speakers");
        b.setToggled(true);
        QCOMPARE(notified, 3);
        b.unsubscribe(id);
        b.setValue(0.1);
        QCOMPARE(notified, 3);
    }

    void formatsTheHubValue()
    {
        QCOMPARE(formatValue(volume(), 0.62), std::string("62%"));
        BindingDescription seek;
        seek.unit = "s";
        seek.minimum = 0;
        seek.maximum = 7200;
        QCOMPARE(formatValue(seek, 10), std::string("10 s"));
    }

    void wheelOneTickPerNotch()
    {
        Dial d;
        QCOMPARE(d.model.turn(1), 1);
        QCOMPARE(d.binding.value(), 0.52);
        QCOMPARE(d.model.rotation(), 6.0); // one tick mark (6°) per step
        QCOMPARE(d.ticks, std::vector<int>{1});
        QCOMPARE(d.model.turn(-3), -3);
        QCOMPARE(d.binding.value(), 0.46);
        QCOMPARE(d.ticks.size(), std::size_t(4));
        QCOMPARE(d.model.valueText(), std::string("46%"));
    }

    void touchpadScrollAddsUp()
    {
        Dial d;
        QCOMPARE(d.model.turn(0.4), 0);
        QCOMPARE(d.model.turn(0.4), 0);
        QCOMPARE(d.model.turn(0.4), 1);
        QCOMPARE(d.binding.value(), 0.52);
    }

    void twistTurnsWithTheFingers()
    {
        Dial d;
        QCOMPARE(d.model.twist(13), 2); // 6° a tick
        QCOMPARE(d.model.twist(5), 1); // 1° left over, plus 5
        QCOMPARE(d.binding.value(), 0.56);
        QCOMPARE(d.model.twist(-6), -1);
    }

    void keysStepAndJump()
    {
        Dial d;
        QCOMPARE(d.model.step(1), 1);
        QCOMPARE(d.model.jump(1), 5); // a page of 10% at 2% a tick
        QCOMPARE(d.binding.value(), 0.62);
        QCOMPARE(d.model.jump(-1), -5);
    }

    void stopsAtTheEnds()
    {
        Dial d;
        d.binding.setValue(0.98);
        QCOMPARE(d.model.turn(5), 1);
        QCOMPARE(d.binding.value(), 1.0);
        const double r = d.model.rotation();
        QCOMPARE(d.model.turn(1), 0);
        QCOMPARE(d.model.rotation(), r); // GUESS: an end stop, no tick
        QCOMPARE(d.ticks.size(), std::size_t(1));
    }

    void reachesAnEndFromOffTheGrid()
    {
        // Audit CT-04: set elsewhere to 99.1%, the volume still turns up to
        // 100%, and from 0.9% down to 0, by every input.
        Dial d;
        d.binding.setValue(0.991);
        QCOMPARE(d.model.step(1), 1);
        QCOMPARE(d.binding.value(), 1.0);
        QCOMPARE(d.ticks.size(), std::size_t(1));
        Dial t;
        t.binding.setValue(0.991);
        QCOMPARE(t.model.twist(30), 1);
        QCOMPARE(t.binding.value(), 1.0);
        Dial e;
        e.binding.setValue(0.009);
        QCOMPARE(e.model.step(-5), -1);
        QCOMPARE(e.binding.value(), 0.0);
        QCOMPARE(e.model.step(-1), 0);
    }

    void offTheGridStepsToTheNextGridPoint()
    {
        // Live walk LW-44: from 25% (off the 2% grid) one tick up is 26% and
        // one tick down 24%, the grid point next in that direction; so up
        // then down from 25% gives 24%.
        Dial d;
        d.binding.setValue(0.25);
        QCOMPARE(d.model.step(1), 1);
        QCOMPARE(d.binding.value(), 0.26);
        QCOMPARE(d.model.step(-1), -1);
        QCOMPARE(d.binding.value(), 0.24);
        Dial e;
        e.binding.setValue(0.25);
        QCOMPARE(e.model.step(-1), -1);
        QCOMPARE(e.binding.value(), 0.24);
        QCOMPARE(e.model.jump(1), 5);
        QCOMPARE(e.binding.value(), 0.34);
    }

    void aFlingIntoAnEndStopsWithinASecond()
    {
        // Audit CT-34: flung past the top it eases into the end, no creeping.
        Dial d;
        d.binding.setValue(0.3);
        d.fling(0, 4, 10);
        double ms = 0;
        while (d.model.advance(16) && ms < 10000) {
            ms += 16;
        }
        QVERIFY2(ms < 1000, qPrintable(QString::number(ms)));
        QCOMPARE(d.binding.value(), 1.0);
        QCOMPARE(d.ticks.size(), std::size_t(35));
    }

    void slowSourceLosesNoStep()
    {
        Dial d;
        d.binding.setDeferred(true);
        d.model.turn(1);
        d.model.turn(1);
        d.model.turn(1);
        QCOMPARE(d.binding.value(), 0.5); // not confirmed yet
        QCOMPARE(d.model.value(), 0.56); // the hub shows where it is going
        QCOMPARE(d.binding.requests(), std::size_t(3));
        d.binding.deliver();
        QCOMPARE(d.binding.value(), 0.56);
        // Caught up: a change from elsewhere shows again.
        d.binding.setValue(0.3);
        QCOMPARE(d.model.value(), 0.3);
    }

    void aRefusedRequestShowsTheSourceAgain()
    {
        // Audit CT-08: the source refuses; the dial does not keep showing a
        // value that was never applied, and turns on from the source's.
        Dial d;
        d.binding.setDeferred(true);
        d.model.turn(2);
        QCOMPARE(d.model.value(), 0.54);
        d.binding.reject();
        QCOMPARE(d.binding.rejections(), std::size_t(1));
        QCOMPARE(d.model.value(), 0.5);
        d.model.turn(1);
        QCOMPARE(d.model.value(), 0.52);
    }

    void percentFromZeroReadsAFloorAsItself()
    {
        // Maintainer decision on CT-16: a 5% floor reads 5%, not 0%; and a
        // raised maximum still writes 100% at fullScale (CT-05).
        BindingDescription d;
        d.minimum = 0.05;
        d.maximum = 1;
        QCOMPARE(formatValue(d, 0.05), std::string("0%"));
        d.percentFromZero = true;
        QCOMPARE(formatValue(d, 0.05), std::string("5%"));
        QCOMPARE(formatValue(d, 0.6), std::string("60%"));
        BindingDescription v;
        v.maximum = 1.5;
        v.fullScale = 1;
        QCOMPARE(formatValue(v, 1.2), std::string("120%"));
    }

    void pointerDragsTheBar()
    {
        Dial d;
        d.model.press({d.model.barLeft(), d.model.barY()});
        QCOMPARE(d.model.pressedPart(), DialPart::Bar);
        QCOMPARE(d.binding.value(), 0.0);
        d.model.move({(d.model.barLeft() + d.model.barRight()) / 2, d.model.barY() + 5});
        QCOMPARE(d.binding.value(), 0.5);
        d.model.move({d.model.barRight() + 40, d.model.barY()});
        QCOMPARE(d.binding.value(), 1.0);
        d.model.release({d.model.barRight() + 40, d.model.barY()});
        QCOMPARE(d.ticks.size(), std::size_t(25 + 25 + 25)); // a tick for every step crossed
    }

    void fingerCirclesTheRim()
    {
        Dial d;
        d.sweep(0, 30, 120); // within the rim: the dial turns under the finger
        QCOMPARE(d.binding.value(), 0.6);
        d.sweep(30, 0, 120);
        QCOMPARE(d.binding.value(), 0.5);
        // Twice as far out, the same sweep turns it half as much (GUESS).
        d.sweep(0, 30, 300);
        QCOMPARE(d.binding.value(), 0.54);
        // Across 12 o'clock.
        d.binding.setValue(0.5);
        d.sweep(-10, 10, 120); // 350° to 10°
        QCOMPARE(d.binding.value(), 0.56);
    }

    void gripFlingCarriesTheDialOn()
    {
        // Maintainer decision 2026-11-30: spun by its grip, the dial carries
        // on as the reel does, and comes to rest on a whole step.
        Dial d;
        d.fling(0, 4, 40);
        QCOMPARE(d.binding.value(), 0.58); // four steps under the finger
        QVERIFY(d.model.moving());
        d.settle();
        QVERIFY(!d.model.moving());
        QVERIFY(d.binding.value() > 0.58 + 0.1); // momentum carried it on
        QVERIFY(d.binding.value() < 1.0);
        const double steps = (d.binding.value() - 0.5) / 0.02;
        QVERIFY(std::abs(steps - std::round(steps)) < 1e-9); // on the step grid
        QCOMPARE(d.ticks.size(), std::size_t(std::lround(steps))); // a tick for every step
        QVERIFY(std::all_of(d.ticks.begin(), d.ticks.end(), [](int t) {
            return t == 1;
        }));
        // Counterclockwise it carries on down.
        Dial e;
        e.fling(0, 4, 40, -1);
        e.settle();
        QVERIFY(e.binding.value() < 0.42 - 0.1);
    }

    void gripFlingSettlesAtTheEnds()
    {
        // No wrap-around for volume: a hard fling stops at the top, and the
        // dial turns no further than the steps it took.
        Dial d;
        d.fling(0, 4, 10);
        d.settle();
        QCOMPARE(d.binding.value(), 1.0);
        QCOMPARE(d.ticks.size(), std::size_t(25));
        QCOMPARE(d.model.rotation(), 25 * 6.0);
        Dial e;
        e.binding.setValue(0.1);
        e.fling(90, 4, 10, -1);
        e.settle();
        QCOMPARE(e.binding.value(), 0.0);
        QCOMPARE(e.ticks.size(), std::size_t(5));
        // Already at the end: nothing to carry on to.
        e.fling(90, 4, 10, -1);
        QVERIFY(!e.model.moving());
    }

    void slowGripJustStops()
    {
        Dial d;
        double t = 0;
        d.model.press(pointAt(d.centre, 0, 120), t);
        d.model.move(pointAt(d.centre, 6, 120), t += 500);
        d.model.release(pointAt(d.centre, 6, 120), t += 500);
        QVERIFY(!d.model.moving());
        QCOMPARE(d.binding.value(), 0.52);
        // A fling of the bar does not carry on: only the grip spins.
        d.model.press({d.model.barLeft(), d.model.barY()}, 0);
        d.model.move({d.model.barRight(), d.model.barY()}, 10);
        d.model.release({d.model.barRight(), d.model.barY()}, 15);
        QVERIFY(!d.model.moving());
    }

    void anyInputStopsAFling()
    {
        Dial d;
        d.fling(0, 4, 40);
        d.model.advance(50);
        const double v = d.binding.value();
        d.model.step(1);
        QVERIFY(!d.model.moving());
        QVERIFY(!d.model.advance(500));
        QCOMPARE(d.binding.value(), v + 0.02);
        d.fling(0, 4, 40);
        d.model.press(pointAt(d.centre, 0, 120), 1000); // a finger stops it
        QVERIFY(!d.model.moving());
        // An unavailable source does not spin.
        Dial e;
        e.binding.setAvailable(false);
        e.fling(0, 4, 10);
        QVERIFY(!e.model.moving());
    }

    void gripFlingFeelsLikeTheReel()
    {
        // One momentum model and one set of numbers for both.
        const MomentumMetrics dial = DialMetrics{}.momentum;
        const MomentumMetrics reel = ReelMetrics{}.momentum;
        QCOMPARE(dial.timeConstant, reel.timeConstant);
        QCOMPARE(dial.minFling, reel.minFling);
        QCOMPARE(dial.window, reel.window);
        QCOMPARE(dial.minFlingPointer, reel.minFlingPointer);
        QCOMPARE(dial.pause, reel.pause);
        QCOMPARE(dial.still, reel.still);
    }

    void detentDialFlingRestsOnAStop()
    {
        // Listed stops: the fling walks them and settles on the last.
        BindingDescription d;
        d.id = "zoom";
        d.minimum = 0;
        d.maximum = 1;
        d.step = 0.01;
        d.detents = {0.25, 0.33, 0.5, 0.67, 0.75, 1.0};
        MemoryBinding zoom(d, 0.25);
        DialMetrics m;
        m.detent = true;
        DialModel dial(zoom, m);
        const Point c{500, 400};
        dial.setGeometry(c, 48, 150, 1);
        int ticks = 0;
        dial.ticked = [&](int) {
            ++ticks;
        };
        const double per = dial.degreesPerStep(); // 60°
        double t = 0;
        dial.press(pointAt(c, 0, 120), t);
        dial.move(pointAt(c, per, 120), t += 30);
        dial.move(pointAt(c, 2 * per, 120), t += 30);
        dial.release(pointAt(c, 2 * per, 120), t + 5);
        QCOMPARE(zoom.value(), 0.5);
        QVERIFY(dial.moving());
        for (int i = 0; i < 1000 && dial.advance(16); ++i) {
        }
        QCOMPARE(zoom.value(), 1.0);
        QCOMPARE(ticks, 5);
        QCOMPARE(dial.arcAngle(), m.detentSweep);
    }

    void muteAndBack()
    {
        Dial d;
        QVERIFY(d.model.hasMute());
        d.model.press(d.model.muteCenter());
        QCOMPARE(d.model.release(d.model.muteCenter()), DialModel::Outcome::ToggledMute);
        QVERIFY(d.binding.toggled());
        d.model.press(d.model.backCenter());
        QCOMPARE(d.model.release(d.model.backCenter()), DialModel::Outcome::Back);
        // A press that leaves the button does nothing.
        d.model.press(d.model.backCenter());
        QCOMPARE(d.model.release(d.centre), DialModel::Outcome::None);
        // Back orbits at half past seven, outside the rim.
        QVERIFY(d.model.backCenter().x < d.centre.x);
        QVERIFY(d.model.backCenter().y > d.centre.y);
        QVERIFY(distance(d.model.backCenter(), d.centre) > d.model.radius());
    }

    void hubIsTheDials()
    {
        Dial d;
        d.model.press({d.centre.x, d.centre.y - 30});
        QCOMPARE(d.model.pressedPart(), DialPart::Hub);
        d.model.move({d.centre.x + 20, d.centre.y - 30});
        QCOMPARE(d.model.release({d.centre.x + 20, d.centre.y - 30}), DialModel::Outcome::None);
        QCOMPARE(d.binding.value(), 0.5);
    }

    void unavailableSourceDoesNothing()
    {
        Dial d;
        d.binding.setAvailable(false);
        QCOMPARE(d.model.turn(3), 0);
        QCOMPARE(d.binding.value(), 0.5);
    }

    // README "Done when": one binding works unchanged with every input.
    void everyInputMovesTheSameBinding_data()
    {
        QTest::addColumn<int>("input");
        QTest::newRow("scroll wheel, 5 notches") << 0;
        QTest::newRow("touchpad two-finger scroll") << 1;
        QTest::newRow("two-finger twist, 30 degrees") << 2;
        QTest::newRow("arrow keys, 5 steps") << 3;
        QTest::newRow("page up") << 4;
        QTest::newRow("finger circling the rim, 30 degrees") << 5;
        QTest::newRow("pointer on the bar") << 6;
    }
    void everyInputMovesTheSameBinding()
    {
        QFETCH(int, input);
        Dial d;
        switch (input) {
        case 0:
            for (int i = 0; i < 5; ++i) {
                d.model.turn(1);
            }
            break;
        case 1:
            for (int i = 0; i < 20; ++i) {
                d.model.turn(0.25);
            }
            break;
        case 2:
            for (int i = 0; i < 10; ++i) {
                d.model.twist(3);
            }
            break;
        case 3:
            for (int i = 0; i < 5; ++i) {
                d.model.step(1);
            }
            break;
        case 4:
            d.model.jump(1);
            break;
        case 5:
            d.sweep(200, 230, 100);
            break;
        case 6: {
            const double x = d.model.barLeft() + 0.6 * (d.model.barRight() - d.model.barLeft());
            d.model.press({(d.model.barLeft() + d.model.barRight()) / 2, d.model.barY()});
            d.model.move({x, d.model.barY()});
            d.model.release({x, d.model.barY()});
            break;
        }
        }
        QCOMPARE(d.binding.value(), 0.6);
        QCOMPARE(d.model.valueText(), std::string("60%"));
    }

    void detentDialSpansFiveSixthsOfATurn()
    {
        // Rule 2.11, plates pp. 40 and 42: a timer, 0 to 60 minutes, a click
        // a minute; 61 stops over 300°, the gap at the bottom.
        BindingDescription d;
        d.id = "timer";
        d.maximum = 60;
        d.step = 1;
        d.page = 5;
        d.unit = "min";
        MemoryBinding timer(d, 25);
        DialMetrics m;
        m.detent = true;
        DialModel dial(timer, m);
        dial.setGeometry({500, 400}, 48, 150, 1);
        std::vector<int> ticks;
        dial.ticked = [&](int dir) {
            ticks.push_back(dir);
        };
        QCOMPARE(dial.detentCount(), 60);
        QCOMPARE(dial.degreesPerStep(), 5.0);
        QCOMPARE(dial.arcStart(), 210.0); // 0 at 7 o'clock
        QCOMPARE(dial.stopAngle(30), 0.0); // 30 at 12
        QCOMPARE(dial.stopAngle(60), 150.0); // 60 at 5 o'clock
        QCOMPARE(dial.arcAngle(), 125.0);
        QCOMPARE(dial.valueText(), std::string("25 min"));
        QVERIFY(!dial.hasMute());
        // Over twelve stops: round values a sixth of a turn apart (every 10,
        // 50°), bare numbers, plus the current one (plate p. 42).
        auto labels = dial.labels();
        std::vector<std::string> texts;
        for (const DialLabel &l : labels) {
            texts.push_back(l.text);
        }
        QCOMPARE(texts, (std::vector<std::string>{"0", "10", "20", "25", "30", "40", "50", "60"}));
        QCOMPARE(labels[2].angle, 310.0);
        QVERIFY(labels[3].current);
        QVERIFY(!labels[4].current);
        // Every input steps one detent at a time and clicks each.
        dial.turn(2);
        dial.step(-1);
        dial.jump(1);
        QCOMPARE(timer.value(), 31.0);
        QCOMPARE(ticks.size(), std::size_t(8));
        dial.twist(12); // two detents of 6 degrees
        QCOMPARE(timer.value(), 33.0);
        // The arc follows a finger round the ring, whatever the distance.
        dial.press(pointAt({500, 400}, 198, 300));
        for (int i = 1; i <= 10; ++i) {
            dial.move(pointAt({500, 400}, 198 + 3 * i, 300));
        }
        dial.release(pointAt({500, 400}, 228, 300));
        QCOMPARE(timer.value(), 39.0); // 30° at 5° a stop
        // The current one is labeled wherever it is; 30 is round anyway.
        QCOMPARE(dial.labels().size(), std::size_t(8));
        // End stops: no wrap past 60 or below 0, and no click there.
        ticks.clear();
        dial.turn(100);
        QCOMPARE(timer.value(), 60.0);
        QCOMPARE(dial.arcAngle(), 300.0);
        QCOMPARE(dial.labels().size(), std::size_t(7));
        QCOMPARE(ticks.size(), std::size_t(21));
        QCOMPARE(dial.turn(1), 0);
        QCOMPARE(ticks.size(), std::size_t(21));
        dial.turn(-100);
        QCOMPARE(timer.value(), 0.0);
        // A press on the hub's middle is not a bar on the detent dial.
        QCOMPARE(dial.partAt({500, 400 + 48 * 0.4}), DialPart::Hub);
    }

    void detentDialWithFewSteps()
    {
        // A zoom level: six stops, 60° apart, all labeled.
        BindingDescription d;
        d.id = "zoom";
        d.minimum = 50;
        d.maximum = 300;
        d.step = 50;
        d.unit = "%";
        MemoryBinding zoom(d, 100);
        DialMetrics m;
        m.detent = true;
        DialModel dial(zoom, m);
        QCOMPARE(dial.degreesPerStep(), 60.0);
        QCOMPARE(dial.labels().size(), std::size_t(6));
        QCOMPARE(dial.labels()[1].text, std::string("20")); // the current one, as the hub's 20%
        QVERIFY(dial.labels()[1].current);
        dial.twist(58);
        QCOMPARE(zoom.value(), 100.0);
        dial.twist(3);
        QCOMPARE(zoom.value(), 150.0);
    }

    void detentStepThatDoesNotDivideTheRange()
    {
        // Audit CT-09: 0 to 10 in steps of 4 has stops 0, 4, 8 and 10.
        BindingDescription d;
        d.id = "odd";
        d.minimum = 0;
        d.maximum = 10;
        d.step = 4;
        MemoryBinding odd(d, 8);
        DialMetrics m;
        m.detent = true;
        DialModel dial(odd, m);
        QCOMPARE(dial.detentCount(), 3);
        const std::vector<DialLabel> labels = dial.labels();
        QCOMPARE(labels.size(), std::size_t(4));
        QCOMPARE(labels.back().value, 10.0);
        for (const DialLabel &l : labels) {
            QVERIFY(l.value <= 10);
        }
        QVERIFY(labels[2].current);
        QCOMPARE(dial.arcAngle(), 200.0); // stop 2's own angle
        QCOMPARE(dial.step(1), 1);
        QCOMPARE(odd.value(), 10.0);
        QCOMPARE(dial.arcAngle(), 300.0);
        QVERIFY(dial.labels().back().current);
        QCOMPARE(dial.step(1), 0);
    }

    void detentDialWithListedStops()
    {
        // Binding interface version 4 (maintainer decision 2026-11-30): uneven
        // stops, spaced evenly over the sweep; the even grid is not used.
        BindingDescription d;
        d.id = "zoom";
        d.minimum = 0;
        d.maximum = 1;
        d.step = 0.01;
        d.page = 0.1;
        d.detents = {1.0, 0.33, 0.5, 0.67, 0.5}; // unsorted, a repeat
        MemoryBinding zoom(d, 0.5);
        DialMetrics m;
        m.detent = true;
        DialModel dial(zoom, m);
        dial.setGeometry({500, 400}, 48, 150, 1);
        std::vector<int> ticks;
        dial.ticked = [&](int dir) {
            ticks.push_back(dir);
        };
        QCOMPARE(dial.detentCount(), 3);
        QCOMPARE(dial.degreesPerStep(), 100.0);
        QCOMPARE(dial.arcAngle(), 100.0);
        QCOMPARE(dial.valueText(), std::string("50%"));
        const auto labels = dial.labels();
        QCOMPARE(labels.size(), std::size_t(4)); // every stop: twelve or fewer
        QCOMPARE(labels[0].text, std::string("33"));
        QCOMPARE(labels[1].text, std::string("50"));
        QVERIFY(labels[1].current);
        QCOMPARE(labels[3].text, std::string("100"));
        QCOMPARE(labels[3].angle, 150.0);
        // A step is one stop; a page is one stop too (placeholder).
        dial.turn(1);
        QCOMPARE(zoom.value(), 0.67);
        dial.jump(1);
        QCOMPARE(zoom.value(), 1.0);
        QCOMPARE(dial.arcAngle(), 300.0);
        QCOMPARE(dial.turn(1), 0); // end stop
        dial.step(-5);
        QCOMPARE(zoom.value(), 0.33);
        QCOMPARE(ticks.size(), std::size_t(5));
        // A twist of a third of the sweep is one stop.
        dial.twist(99);
        QCOMPARE(zoom.value(), 0.33);
        dial.twist(2);
        QCOMPARE(zoom.value(), 0.5);
        // A value from elsewhere snaps to the nearest stop.
        zoom.requestValue(0.62);
        QCOMPARE(zoom.value(), 0.67);
        // A slow source: fast steps go on from the last request.
        zoom.setDeferred(true);
        dial.step(-1);
        dial.step(-1);
        QCOMPARE(dial.value(), 0.33);
        zoom.deliver();
        QCOMPARE(zoom.value(), 0.33);
    }

    void detentLabelsAsThePlateDraws()
    {
        // Plate p. 42 (edition 5.13): zoom, 9 uneven stops, all labeled, 75 at 12 o'clock.
        BindingDescription z;
        z.minimum = 25;
        z.maximum = 200;
        z.unit = "";
        z.detents = {25, 33, 50, 67, 75, 100, 125, 150, 200};
        MemoryBinding zoom(z, 100);
        DialMetrics m;
        m.detent = true;
        DialModel zd(zoom, m);
        const auto zl = zd.labels();
        QCOMPARE(zl.size(), std::size_t(9));
        QCOMPARE(zl[0].angle, 210.0);
        QCOMPARE(zl[4].text, std::string("75"));
        QCOMPARE(zl[4].angle, 0.0);
        QCOMPARE(zl[8].angle, 150.0);
        QVERIFY(zl[5].current);

        // Over twelve uneven stops: the roundest values about 60° apart, from the first.
        BindingDescription u;
        u.unit = "";
        u.detents = {10, 25, 33, 50, 67, 75, 100, 125, 150, 200, 300, 400, 500};
        MemoryBinding big(u, 33);
        DialModel ud(big, m);
        QCOMPARE(ud.degreesPerStep(), 25.0);
        std::vector<std::string> texts;
        for (const DialLabel &l : ud.labels()) {
            texts.push_back(l.text);
        }
        QCOMPARE(texts, (std::vector<std::string>{"10", "33", "50", "100", "200", "500"}));
    }

    void endlessDialWithListedStops()
    {
        // The endless dial steps through listed stops too, and its bar snaps.
        BindingDescription d;
        d.detents = {0, 0.1, 0.5, 1};
        MemoryBinding b(d, 0);
        DialModel dial(b);
        dial.setGeometry({500, 400}, 48, 150, 1);
        dial.turn(2);
        QCOMPARE(b.value(), 0.5);
        dial.press({dial.barRight(), dial.barY()});
        dial.release({dial.barRight(), dial.barY()});
        QCOMPARE(b.value(), 1.0);
    }
};

QTEST_GUILESS_MAIN(DialTest)
#include "dial_test.moc"
