// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The A to Z reel's state (rules 2.15, 2.21): sorting, the letters ring,
// stepping, jumps, flicks and the pick at the marker.

#include "reel.h"

#include <QTest>

#include <cmath>

using namespace ticktock::controls;

namespace
{
const char *names[] = {"Dana", "ana", "Ben", "Bea", "Cam", "Eli", "Farah", "Kim", "Kai", "Zoe", "7-Zip", "Mona", "Nils", "Olga", "Pia", "Quinn"};

struct Reel {
    ReelModel model;
    std::vector<int> ticks;
    const Point centre{600, 500};

    static std::vector<ReelItem> items()
    {
        std::vector<ReelItem> out;
        std::size_t i = 0;
        for (const char *n : names) {
            out.push_back({n, std::string(n) != "Eli", i++});
        }
        return out;
    }
    Reel()
        : model(items())
    {
        model.setGeometry(centre, 48, 150, 1);
        model.ticked = [this](int d) {
            ticks.push_back(d);
        };
    }
    void settle()
    {
        for (int i = 0; i < 400 && model.advance(16); ++i) {
        }
    }
    std::string atMarker() const
    {
        return model.item(model.marker()).label;
    }
    std::size_t letter(char c) const
    {
        return c == '#' ? 0 : std::size_t(c - 'A' + 1);
    }
};
} // namespace

class ReelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sortsAtoZ()
    {
        Reel r;
        QCOMPARE(r.model.size(), std::size_t(16));
        QCOMPARE(r.model.item(0).label, std::string("7-Zip")); // "#" first
        QCOMPARE(r.model.item(1).label, std::string("ana")); // case does not matter
        QCOMPARE(r.model.item(2).label, std::string("Bea"));
        QCOMPARE(r.model.item(3).label, std::string("Ben"));
        QCOMPARE(r.model.item(15).label, std::string("Zoe"));
        QVERIFY(r.model.letters()[r.letter('K')].present);
        QCOMPARE(r.model.item(r.model.letters()[r.letter('K')].first).label, std::string("Kai"));
        QVERIFY(!r.model.letters()[r.letter('G')].present);
        QCOMPARE(r.model.letters().size(), std::size_t(27));
    }

    void keptOrderKeepsTheItemsAsGiven()
    {
        // The clipboard history: newest first, no letters (ReelOrder::Kept).
        std::vector<ReelItem> items;
        std::size_t i = 0;
        for (const char *n : names) {
            items.push_back({n, true, i++});
        }
        ReelModel model(items, {}, ReelOrder::Kept);
        model.setGeometry({600, 500}, 48, 150, 1);
        QVERIFY(model.order() == ReelOrder::Kept);
        QCOMPARE(model.size(), std::size_t(16));
        for (std::size_t k = 0; k < model.size(); ++k) {
            QCOMPARE(model.item(k).label, std::string(names[k]));
            QCOMPARE(model.item(k).index, k);
        }
        QVERIFY(model.letters().empty());
        QCOMPARE(*model.pick(), std::size_t(0)); // the first given at the marker
        // The first given is where the reel stops: nothing before it.
        model.step(3);
        for (int n = 0; n < 400 && model.advance(16); ++n) {
        }
        QCOMPARE(model.marker(), std::size_t(0));
        // Letters do nothing: none to type, tap, hover or slide to.
        QVERIFY(!model.typeLetter("K"));
        const Point band = pointAt({600, 500}, 180, (model.letterBandInner() + model.letterBandOuter()) / 2);
        QVERIFY(!model.letterAt(band));
        model.hover(band);
        QVERIFY(!model.aimedLetter());
        model.press(band, 0);
        QVERIFY(!model.bandHeld()); // the band is the names' to drag
        model.cancel();
        for (int n = 0; n < 400 && model.advance(16); ++n) {
        }
    }

    void keptOrderJumpsAPage()
    {
        std::vector<ReelItem> items;
        for (std::size_t i = 0; i < 12; ++i) {
            items.push_back({"entry", true, i});
        }
        ReelMetrics metrics;
        metrics.keptJump = 5;
        ReelModel model(items, metrics, ReelOrder::Kept);
        model.setGeometry({600, 500}, 48, 150, 1);
        const auto settle = [&] {
            for (int n = 0; n < 400 && model.advance(16); ++n) {
            }
        };
        model.jump(-1); // Page Down: five older
        settle();
        QCOMPARE(model.marker(), std::size_t(5));
        model.jump(-1);
        model.jump(-1); // stops at the last
        settle();
        QCOMPARE(model.marker(), std::size_t(11));
        model.jump(1); // Page Up: five newer
        settle();
        QCOMPARE(model.marker(), std::size_t(6));
        model.jump(1);
        model.jump(1);
        settle();
        QCOMPARE(model.marker(), std::size_t(0));
    }

    void stepsAndTicks()
    {
        Reel r;
        r.model.step(-1); // toward Z
        r.settle();
        QCOMPARE(r.atMarker(), std::string("ana"));
        QCOMPARE(r.ticks, std::vector<int>{-1});
        r.model.step(-1);
        r.model.step(-1); // steps add up while it moves
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Ben"));
        r.model.turn(1); // the wheel up: toward A
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Bea"));
        r.model.step(10); // stops at the first name
        r.settle();
        QCOMPARE(r.model.marker(), std::size_t(0));
        QCOMPARE(r.model.position(), 0.0);
    }

    void lettersJump()
    {
        Reel r;
        r.model.jump(-1); // Page Down: the next letter
        r.settle();
        QCOMPARE(r.atMarker(), std::string("ana"));
        r.model.jump(-1);
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Bea"));
        r.model.step(-1);
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Ben"));
        r.model.jump(1); // Page Up: the start of this letter ...
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Bea"));
        r.model.jump(1); // ... then the letter before
        r.settle();
        QCOMPARE(r.atMarker(), std::string("ana"));
    }

    void lettersAndNamesHaveTheirOwnRings()
    {
        for (const double zoom : {0.5, 1.0, 2.0}) {
            Reel r;
            r.model.setGeometry(r.centre, 53 * zoom, 150 * zoom, zoom);
            const double in = r.model.letterBandInner(), out = r.model.letterBandOuter();
            QVERIFY(in > 53 * zoom);
            QVERIFY(out < 150 * zoom);
            const double k = r.model.letters()[r.letter('K')].angle;
            QCOMPARE(r.model.letterAt(pointAt(r.centre, k, in + 1)), std::optional<std::size_t>(r.letter('K')));
            QCOMPARE(r.model.letterAt(pointAt(r.centre, k, out - 1)), std::optional<std::size_t>(r.letter('K')));
            QVERIFY(!r.model.letterAt(pointAt(r.centre, k, out + 1)));
            const std::size_t m = r.model.marker();
            const double a = r.model.itemAngle(m + 1);
            QVERIFY(!r.model.nameAt(pointAt(r.centre, a, out - 1)));
            QCOMPARE(r.model.nameAt(pointAt(r.centre, a, out + 1)), std::optional<std::size_t>(m + 1));
            // A tap on a name brings it to the marker.
            const Point name = pointAt(r.centre, a, (out + 150 * zoom) / 2);
            r.model.press(name, 0);
            QCOMPARE(r.model.release(name, 40), ReelModel::Outcome::None);
            r.model.advance(r.model.metrics().letterSpin + 1);
            QCOMPARE(r.model.marker(), m + 1);
        }
    }

    void tapALetter()
    {
        Reel r;
        const Point k = r.model.letterCenter(r.letter('K'));
        QCOMPARE(r.model.letterAt(k), std::optional<std::size_t>(r.letter('K')));
        r.model.press(k, 0);
        QCOMPARE(r.model.release(k, 50), ReelModel::Outcome::Letter);
        QVERIFY(r.model.moving());
        // The spin takes the approved mock-up's 260 ms (maintainer, 2026-12-10).
        QCOMPARE(r.model.metrics().bandSpin, 260.0);
        r.model.advance(r.model.metrics().bandSpin / 2);
        QVERIFY(r.model.moving());
        r.model.advance(r.model.metrics().bandSpin / 2 + 1);
        QVERIFY(!r.model.moving());
        QCOMPARE(r.atMarker(), std::string("Kai"));
        // A letter with no names does nothing.
        r.model.spinToLetter(r.letter('G'));
        QVERIFY(!r.model.moving());
    }

    void aTypedLetterSpinsToIt()
    {
        // LW-53: a letter typed while the reel is open spins to it, either case.
        Reel r;
        QVERIFY(r.model.typeLetter("k"));
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Kai"));
        QVERIFY(r.model.typeLetter("Zebra"));
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Zoe"));
        QVERIFY(r.model.typeLetter("7"));
        r.settle();
        QCOMPARE(r.atMarker(), std::string("7-Zip"));
        // No name under it, or nothing typed: not taken, nothing moves.
        QVERIFY(!r.model.typeLetter("g"));
        QVERIFY(!r.model.typeLetter(""));
        QVERIFY(!r.model.moving());
        QCOMPARE(r.atMarker(), std::string("7-Zip"));
    }

    void hubPicksAtTheMarker()
    {
        Reel r;
        r.model.step(-2);
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Bea"));
        r.model.press(r.centre, 0);
        QCOMPARE(r.model.release(r.centre, 80), ReelModel::Outcome::Pick);
        QCOMPARE(r.model.pick(), std::optional<std::size_t>(3)); // its place in the menu
        // A dimmed name cannot be picked.
        r.model.showMenuIndex(5); // Eli
        QCOMPARE(r.atMarker(), std::string("Eli"));
        QCOMPARE(r.model.pick(), std::nullopt);
    }

    // The speed deadzone (maintainer, 2026-12-13). A drag along the rim at
    // `itemsPerSecond`, sampled every `stepMs` for `ms`, then `stillMs` held
    // where it is, then released with `jitterItems` of last-moment wobble.
    // Returns whether the release flung.
    static bool drag(bool pointer, double itemsPerSecond, double ms, double stepMs, double stillMs = 0, double jitterItems = 0)
    {
        Reel r;
        r.model.setPointerInput(pointer);
        const double degreesPerMs = itemsPerSecond * r.model.metrics().degreesPerItem / 1000;
        double t = 0, a = 100;
        r.model.press(pointAt(r.centre, a, 140), t);
        while (t < ms) {
            t += stepMs;
            a -= degreesPerMs * stepMs; // counterclockwise: toward Z
            r.model.move(pointAt(r.centre, a, 140), t);
        }
        for (double s = 0; s < stillMs; s += stepMs) {
            t += stepMs;
            r.model.move(pointAt(r.centre, a, 140), t);
        }
        if (jitterItems != 0) {
            t += 4;
            r.model.move(pointAt(r.centre, a - jitterItems * r.model.metrics().degreesPerItem, 140), t);
        }
        r.model.release(pointAt(r.centre, a - jitterItems * r.model.metrics().degreesPerItem, 140), t + 2);
        const double atRelease = r.model.position();
        r.settle();
        // A release that does not fling settles on the nearest name; a fling
        // carries on (at 8 items a second or more, over 6 names).
        return std::abs(r.model.position() - std::round(atRelease)) >= 1;
    }

    void aSlowDragDoesNotFling()
    {
        // 5 items a second (90°/s) for 600 ms, let go while still moving.
        QVERIFY(!drag(true, 5, 600, 8));
        QVERIFY(!drag(false, 5, 600, 8));
    }

    void aPauseBeforeTheReleaseDoesNotFling()
    {
        // A fast drag, held still 70 ms, let go: no speed left.
        QVERIFY(drag(true, 30, 200, 8)); // the same drag let go at once flings
        QVERIFY(!drag(true, 30, 200, 8, 70));
        QVERIFY(!drag(false, 30, 200, 8, 70));
    }

    void aFastFlickFlings()
    {
        QVERIFY(drag(true, 30, 120, 8));
        QVERIFY(drag(false, 30, 120, 8));
    }

    void aJitterAtTheReleaseDoesNotFling()
    {
        // A short slow drag (past a tap's slack), held still, then a 0.04-item
        // wobble in the last 4 ms: 10 items a second on that event alone.
        QVERIFY(!drag(true, 5, 100, 8, 200, 0.04));
        QVERIFY(!drag(false, 5, 100, 8, 200, 0.04));
        // After a fast drag and a pause, too.
        QVERIFY(!drag(false, 30, 200, 8, 100, 0.04));
    }

    void aMouseNeedsAFasterFlingThanAFinger()
    {
        // 11 items a second: over a finger's bar, under a mouse's.
        const MomentumMetrics m = ReelMetrics{}.momentum;
        QVERIFY(m.minFling < 11 && 11 < m.minFlingPointer);
        QVERIFY(drag(false, 11, 300, 8));
        QVERIFY(!drag(true, 11, 300, 8));
    }

    void theSpeedIsTheSameAtAnyEventRate()
    {
        // The same drag sampled at 1000, 120 and 60 events a second measures
        // the same speed, in items a second (no frames, no pixels).
        for (const double step : {1.0, 1000.0 / 120, 1000.0 / 60}) {
            Momentum m;
            m.press(0, 0);
            double t = 0;
            while (t + step <= 300) {
                t += step;
                m.move(t, t * 12 / 1000.0); // 12 items a second
            }
            QVERIFY2(std::abs(m.velocity() * 1000 - 12) < 0.01, qPrintable(QString::number(m.velocity() * 1000)));
        }
    }

    void flickSpinsAndSettlesOnAName()
    {
        Reel r;
        // A fast drag counterclockwise along the rim: names come up toward Z.
        double t = 0;
        r.model.press(pointAt(r.centre, 100, 140), t);
        for (int i = 1; i <= 4; ++i) {
            t += 10;
            r.model.move(pointAt(r.centre, 100 - 9.0 * i, 140), t);
        }
        const double atRelease = r.model.position();
        QCOMPARE(atRelease, 2.0); // 36° at 18° a name
        QCOMPARE(r.model.release(pointAt(r.centre, 64, 140), t + 5), ReelModel::Outcome::None);
        QVERIFY(r.model.moving());
        r.settle();
        QVERIFY(r.model.position() > atRelease + 1); // momentum carried it on
        QCOMPARE(r.model.position(), std::round(r.model.position())); // at rest on a name
        // A slow drag just settles where it is.
        Reel s;
        s.model.press(pointAt(s.centre, 90, 140), 0);
        s.model.move(pointAt(s.centre, 80, 140), 500);
        s.model.release(pointAt(s.centre, 80, 140), 1000);
        s.settle();
        QCOMPARE(s.model.marker(), std::size_t(1));
    }

    void motionScaleTimesTheGlidesNotTheFlick()
    {
        // The animation speed setting: slower doubles a letter's spin, off
        // makes it instant; a flick's momentum follows the finger alone.
        Reel r;
        r.model.setMotionScale(2);
        r.model.jump(-1);
        r.model.advance(r.model.metrics().letterSpin + 1);
        QVERIFY(r.model.moving());
        r.model.advance(r.model.metrics().letterSpin);
        QVERIFY(!r.model.moving());
        Reel off;
        off.model.setMotionScale(0);
        off.model.jump(-1);
        QVERIFY(!off.model.moving());
        QCOMPARE(off.model.position(), r.model.position());

        Reel a, b;
        b.model.setMotionScale(2);
        for (Reel *x : {&a, &b}) {
            double t = 0;
            x->model.press(pointAt(x->centre, 100, 140), t);
            for (int i = 1; i <= 4; ++i) {
                x->model.move(pointAt(x->centre, 100 - 9.0 * i, 140), t += 10);
            }
            x->model.release(pointAt(x->centre, 64, 140), t + 5);
            x->model.advance(300);
        }
        QCOMPARE(a.model.position(), b.model.position());
    }

    void twistSpins()
    {
        Reel r;
        r.model.twist(-40); // counterclockwise: toward Z
        r.settle();
        QCOMPARE(r.model.marker(), std::size_t(2));
    }

    void slowTwistSpins()
    {
        // Audit CT-02: a twist sent a degree a frame (touch, a touchpad's
        // twist, the stick) moves the names, as one big twist does.
        for (const double perFrame : {1.0, 0.5}) {
            Reel r;
            r.model.setMotionScale(0);
            r.model.step(-8);
            QCOMPARE(r.model.marker(), std::size_t(8));
            r.model.setMotionScale(1);
            for (double turned = 0; turned < 90 - 1e-9; turned += perFrame) {
                r.model.twist(perFrame); // clockwise: toward A
                r.model.advance(16);
            }
            r.settle();
            QCOMPARE(r.model.marker(), std::size_t(3)); // 90° at 18° a name
            QVERIFY(!r.model.moving());
        }
    }

    void turnForgivesRounding()
    {
        // Audit CT-23: ten tenths of a notch are one step.
        Reel r;
        r.model.setMotionScale(0);
        r.model.step(-10);
        for (int i = 0; i < 10; ++i) {
            r.model.turn(0.1);
        }
        QCOMPARE(r.model.marker(), std::size_t(9));
    }

    void aFlickIntoTheEndStopsWithinASecond()
    {
        // Audit CT-34: flicked past Z it eases into the end, no creeping.
        Reel r;
        double t = 0;
        r.model.press(pointAt(r.centre, 100, 140), t);
        for (int i = 1; i <= 6; ++i) {
            r.model.move(pointAt(r.centre, 100 - 15.0 * i, 140), t += 8);
        }
        r.model.release(pointAt(r.centre, 10, 140), t + 5);
        QVERIFY(r.model.moving());
        double ms = 0;
        while (r.model.advance(16) && ms < 10000) {
            ms += 16;
        }
        QVERIFY2(ms < 1000, qPrintable(QString::number(ms)));
        QCOMPARE(r.model.position(), double(r.model.size() - 1));
    }

    void aHubTapDuringASpinStopsThenPicks()
    {
        // Maintainer decision on CT-20 (2026-12-08): a hub tap during a spin
        // stops the reel on the marked name; a second tap picks it.
        Reel r;
        double t = 0;
        r.model.press(pointAt(r.centre, 100, 140), t);
        for (int i = 1; i <= 4; ++i) {
            r.model.move(pointAt(r.centre, 100 - 9.0 * i, 140), t += 10);
        }
        r.model.release(pointAt(r.centre, 64, 140), t + 5);
        r.model.advance(100);
        QVERIFY(r.model.spinning());
        const std::size_t marked = r.model.marker();
        r.model.press(r.centre, t += 120);
        QVERIFY(!r.model.moving()); // stopped at once, on the marked name
        QCOMPARE(r.model.position(), double(marked));
        QCOMPARE(r.model.release(r.centre, t += 50), ReelModel::Outcome::None);
        r.model.press(r.centre, t += 100);
        QCOMPARE(r.model.release(r.centre, t += 50), ReelModel::Outcome::Pick);
        QCOMPARE(r.model.marker(), marked);
        // A step's settle onto the marked name is not a spin: the tap picks.
        r.model.step(-1);
        r.model.advance(r.model.metrics().settle * 0.8);
        QVERIFY(r.model.moving());
        QVERIFY(!r.model.spinning());
        r.model.press(r.centre, t += 100);
        QCOMPARE(r.model.release(r.centre, t += 50), ReelModel::Outcome::Pick);
    }

    // The letters' band (maintainer, 2026-12-10, the approved mock-up).
    void hoverAimsALetterWithNames()
    {
        Reel r;
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>());
        r.model.hover(r.model.letterCenter(r.letter('K')));
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('K')));
        r.model.hover(r.model.letterCenter(r.letter('G'))); // no names: dimmed, not aimed
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>());
        r.model.hover(r.centre);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>());
    }

    void aTapLandsWithAPulse()
    {
        Reel r;
        std::vector<std::pair<std::size_t, bool>> landed;
        r.model.letterLanded = [&](std::size_t k, bool tapped) {
            landed.push_back({k, tapped});
        };
        const Point k = r.model.letterCenter(r.letter('K'));
        r.model.press(k, 0);
        QCOMPARE(r.model.release(k, 80), ReelModel::Outcome::Letter);
        QCOMPARE(landed.size(), std::size_t(1));
        QCOMPARE(landed.front().first, r.letter('K'));
        QVERIFY(landed.front().second); // tapped: the view pulses and sweeps
        // A letter with no names: nothing lands.
        const Point g = r.model.letterCenter(r.letter('G'));
        r.model.press(g, 200);
        QCOMPARE(r.model.release(g, 260), ReelModel::Outcome::None);
        QCOMPARE(landed.size(), std::size_t(1));
    }

    // Sliding round the band (maintainer, 2026-12-18: at once, with no hold).
    void aSlideStartsAtOnce()
    {
        Reel r;
        const Point k = r.model.letterCenter(r.letter('K'));
        r.model.press(k, 0);
        QVERIFY(r.model.bandHeld());
        QVERIFY(!r.model.scrubbing());
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('K')));
        // A few pixels, at the same letter: still a tap with an unsteady hand.
        r.model.move({k.x, k.y - 3}, 5);
        QVERIFY(!r.model.scrubbing());
        // Past them it slides, from the pressed letter, with no time gone by.
        r.model.move({k.x, k.y - 5}, 6);
        QVERIFY(r.model.scrubbing());
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('K')));
        QVERIFY(r.model.moving()); // the reel is on its way to K already
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Kai"));
        // The few pixels grow with the zoom.
        Reel z;
        z.model.setGeometry(z.centre, 96, 300, 2);
        const Point at = z.model.letterCenter(z.letter('K'));
        z.model.press(at, 0);
        z.model.move({at.x, at.y - 7}, 5);
        QVERIFY(!z.model.scrubbing());
        z.model.move({at.x, at.y - 9}, 6);
        QVERIFY(z.model.scrubbing());
    }

    void reachingAnotherLetterSlidesWithoutTheSlop()
    {
        Reel r;
        // Pressed just short of the line between M and N, and over it by a pixel.
        const double line = (r.model.letters()[r.letter('M')].angle + r.model.letters()[r.letter('N')].angle) / 2;
        const double d = distance(r.model.letterCenter(r.letter('M')), r.centre);
        const Point before = pointAt(r.centre, line - 0.3, d), after = pointAt(r.centre, line + 0.3, d);
        QVERIFY(distance(before, after) < 1);
        r.model.press(before, 0);
        r.model.move(after, 1);
        QVERIFY(r.model.scrubbing());
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('N')));
    }

    void aLongStillPressIsATap()
    {
        Reel r;
        std::vector<std::pair<std::size_t, bool>> landed;
        r.model.letterLanded = [&](std::size_t k, bool tapped) {
            landed.push_back({k, tapped});
        };
        const Point k = r.model.letterCenter(r.letter('K'));
        r.model.press(k, 0);
        for (int i = 0; i < 200; ++i) {
            r.model.advance(16); // over three seconds
        }
        QVERIFY(!r.model.scrubbing());
        QVERIFY(!r.model.moving());
        QCOMPARE(r.model.release({k.x + 2, k.y}, 3200), ReelModel::Outcome::Letter);
        QCOMPARE(landed.size(), std::size_t(1));
        QCOMPARE(landed.front().first, r.letter('K'));
        QVERIFY(landed.front().second); // a tap: the pulse and the sweep
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Kai"));
        // A still press on a letter with no names does nothing, wherever on
        // the letter it is.
        for (const double off : {-4.0, 0.0, 4.0}) {
            const Point g = pointAt(r.centre, r.model.letters()[r.letter('H')].angle + off, distance(k, r.centre));
            r.model.press(g, 4000);
            QCOMPARE(r.model.release(g, 4050), ReelModel::Outcome::None);
        }
        QCOMPARE(landed.size(), std::size_t(1));
    }

    void slidingFollowsLetterByLetterAndSkipsEmptyOnes()
    {
        Reel r;
        std::vector<std::pair<std::size_t, bool>> landed;
        r.model.letterLanded = [&](std::size_t k, bool tapped) {
            landed.push_back({k, tapped});
        };
        r.model.press(r.model.letterCenter(r.letter('K')), 0);
        // Round the band to H, which has no names: the nearest with names is F.
        r.model.move(r.model.letterCenter(r.letter('H')), 16);
        QVERIFY(r.model.scrubbing());
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('F')));
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Farah")); // the reel follows live
        // Far outside the pie it still slides by direction: on to Z.
        const Point z = r.model.letterCenter(r.letter('Z'));
        const Point far{r.centre.x + (z.x - r.centre.x) * 6, r.centre.y + (z.y - r.centre.y) * 6};
        r.model.move(far, 500);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('Z')));
        QCOMPARE(r.model.release(far, 520), ReelModel::Outcome::Letter);
        QVERIFY(!r.model.scrubbing());
        QVERIFY(!r.model.bandHeld());
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Zoe")); // release lands on the letter
        QCOMPARE(landed.size(), std::size_t(1));
        QCOMPARE(landed.front().first, r.letter('Z'));
        QVERIFY(!landed.front().second); // not a tap: no pulse
    }

    void theCentreKeepsTheLetter()
    {
        Reel r;
        r.model.press(r.model.letterCenter(r.letter('K')), 0);
        r.model.move(r.model.letterCenter(r.letter('C')), 10);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('C')));
        // Round the centre itself, the direction turns through every letter.
        for (int a = 0; a < 360; a += 15) {
            r.model.move(pointAt(r.centre, a, 8), 20 + a);
            QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('C')));
        }
        r.model.move(r.centre, 400);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('C')));
        // Out on the other side, still over the hub, it follows again.
        r.model.move(pointAt(r.centre, r.model.letters()[r.letter('P')].angle, 30), 410);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('P')));
        // Let go in the middle: it lands, and the hub picks nothing.
        r.model.move(r.centre, 420);
        QCOMPARE(r.model.release(r.centre, 430), ReelModel::Outcome::Letter);
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Pia"));
    }

    void releasesOverTheOrbitsOnlyLand()
    {
        for (const bool more : {false, true}) {
            Reel r;
            r.model.setMore(true);
            const Point over = more ? r.model.moreCenter() : r.model.backCenter();
            r.model.press(r.model.letterCenter(r.letter('K')), 0);
            r.model.move(over, 10);
            QVERIFY(r.model.aimedOrbit() == ReelModel::Orbit::None);
            QVERIFY(r.model.pressedOrbit() == ReelModel::Orbit::None);
            QCOMPARE(r.model.release(over, 20), ReelModel::Outcome::Letter);
        }
    }

    void aFastSlideStaysWithThePointer()
    {
        Reel r;
        const auto first = [&](char c) {
            return double(r.model.letters()[r.letter(c)].first);
        };
        const double d = distance(r.model.letterCenter(r.letter('K')), r.centre);
        const double a = r.model.letters()[r.letter('A')].angle;
        r.model.press(pointAt(r.centre, a, d), 0);
        // A to Z in 8 frames, then at rest: one step's glide later it is there.
        for (int i = 1; i <= 8; ++i) {
            r.model.move(pointAt(r.centre, a + (r.model.metrics().lettersSpan * 25.0 / 26.0) * i / 8, d), i * 16);
            r.model.advance(16);
        }
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('Z')));
        r.model.advance(r.model.metrics().scrubStep);
        QCOMPARE(r.model.position(), first('Z'));
        // One move over half the band misses no letter on the way: each name
        // passes the marker, with its tick.
        r.ticks.clear();
        r.model.move(r.model.letterCenter(r.letter('C')), 200);
        r.model.advance(r.model.metrics().scrubStep);
        QCOMPARE(r.model.position(), first('C'));
        QCOMPARE(double(r.ticks.size()), first('Z') - first('C'));
        // On past Z, over the gap, the band begins again.
        r.model.move(r.model.letterCenter(r.letter('Z')), 300);
        r.model.move(pointAt(r.centre, r.model.letters()[r.letter('Z')].angle + 40, d), 310);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('Z')));
        r.model.move(pointAt(r.centre, r.model.letters()[r.letter('Z')].angle + 80, d), 320);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('#')));
        r.model.move(r.model.letterCenter(r.letter('A')), 330);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('A')));
        // And back over it, from # to Z.
        r.model.move(r.model.letterCenter(r.letter('#')), 340);
        r.model.move(pointAt(r.centre, r.model.letters()[r.letter('Z')].angle + 40, d), 350);
        QCOMPARE(r.model.aimedLetter(), std::optional<std::size_t>(r.letter('Z')));
    }

    void aLostGrabLandsTheSlide()
    {
        Reel r;
        std::vector<std::pair<std::size_t, bool>> landed;
        r.model.letterLanded = [&](std::size_t k, bool tapped) {
            landed.push_back({k, tapped});
        };
        r.model.press(r.model.letterCenter(r.letter('K')), 0);
        r.model.move(r.model.letterCenter(r.letter('D')), 10);
        r.model.cancel();
        QVERIFY(!r.model.scrubbing());
        QVERIFY(!r.model.bandHeld());
        QCOMPARE(landed.size(), std::size_t(1));
        QCOMPARE(landed.front().first, r.letter('D'));
        QVERIFY(!landed.front().second);
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Dana"));
        // Its late release does nothing, and neither do moves.
        QCOMPARE(r.model.release(r.model.letterCenter(r.letter('Z')), 600), ReelModel::Outcome::None);
        r.model.move(r.model.letterCenter(r.letter('Z')), 610);
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Dana"));
        // A press that had not slid chooses nothing when it is lost.
        r.model.press(r.model.letterCenter(r.letter('K')), 700);
        r.model.cancel();
        QVERIFY(!r.model.bandHeld());
        r.settle();
        QCOMPARE(r.atMarker(), std::string("Dana"));
        QCOMPARE(landed.size(), std::size_t(1));
        // Nor does one whose release has no position (a host that lost it).
        r.model.press(r.model.letterCenter(r.letter('K')), 800);
        QCOMPARE(r.model.release({std::nan(""), std::nan("")}, 810), ReelModel::Outcome::None);
    }

    void backButton()
    {
        Reel r;
        r.model.press(r.model.backCenter(), 0);
        QCOMPARE(r.model.release(r.model.backCenter(), 50), ReelModel::Outcome::Back);
    }

    void moreButtonOnlyWhenShown()
    {
        Reel r;
        // Off by default: a press there is a press on the rim.
        QVERIFY(!r.model.hasMore());
        r.model.press(r.model.moreCenter(), 0);
        QVERIFY(r.model.release(r.model.moreCenter(), 50) != ReelModel::Outcome::More);
        r.model.setMore(true);
        r.model.press(r.model.moreCenter(), 100);
        QCOMPARE(r.model.release(r.model.moreCenter(), 150), ReelModel::Outcome::More);
        // Slid off before the release: nothing.
        r.model.press(r.model.moreCenter(), 200);
        QCOMPARE(r.model.release(r.model.backCenter(), 250), ReelModel::Outcome::None);
        // Clear of Back and of the rim.
        QVERIFY(distance(r.model.moreCenter(), r.model.backCenter()) > r.model.moreRadius() + r.model.backRadius());
        QVERIFY(distance(r.model.moreCenter(), r.model.center()) > r.model.radius() + r.model.moreRadius());
    }

    void orbitsAreAimedAndPressed()
    {
        // The orbits' highlight (maintainer, 2026-12-13).
        Reel r;
        r.model.setMore(true);
        QCOMPARE(r.model.aimedOrbit(), ReelModel::Orbit::None);
        r.model.hover(r.model.backCenter());
        QCOMPARE(r.model.aimedOrbit(), ReelModel::Orbit::Back);
        r.model.hover(r.model.moreCenter());
        QCOMPARE(r.model.aimedOrbit(), ReelModel::Orbit::More);
        r.model.hover(r.centre);
        QCOMPARE(r.model.aimedOrbit(), ReelModel::Orbit::None);
        // Pressed while held on it; slid off, it lets go of the press.
        r.model.press(r.model.backCenter(), 0);
        QCOMPARE(r.model.pressedOrbit(), ReelModel::Orbit::Back);
        QCOMPARE(r.model.aimedOrbit(), ReelModel::Orbit::Back);
        r.model.move(r.centre, 20);
        QCOMPARE(r.model.pressedOrbit(), ReelModel::Orbit::None);
        QCOMPARE(r.model.release(r.centre, 40), ReelModel::Outcome::None);
        QCOMPARE(r.model.pressedOrbit(), ReelModel::Orbit::None);
    }

    void orbitsKeepAGapOutsideTheRing()
    {
        // "The orbits need some space between them and the tick-ring": with
        // the theme's ring reach known, each orbit's edge is orbitGap (zoomed)
        // outside it; without, the old placement.
        for (const double zoom : {1.0, 1.6}) {
            Reel r;
            r.model.setGeometry(r.centre, 48 * zoom, 150 * zoom, zoom);
            r.model.setMore(true);
            const double before = distance(r.model.backCenter(), r.centre);
            QCOMPARE(before, 150 * zoom + r.model.metrics().backOrbit * zoom);
            const double ring = 150 * zoom * 1.129 + 0.75 * zoom; // Ember's controlRingOuter
            r.model.setRingOuter(ring);
            for (const auto &[at, radius] : {std::pair{r.model.backCenter(), r.model.backRadius()}, std::pair{r.model.moreCenter(), r.model.moreRadius()}}) {
                const double edge = distance(at, r.centre) - radius;
                QVERIFY2(std::abs(edge - ring - r.model.metrics().orbitGap * zoom) < 1e-9, qPrintable(QString::number(edge - ring)));
            }
            // A press there still lands on the orbit.
            r.model.press(r.model.backCenter(), 0);
            QCOMPARE(r.model.release(r.model.backCenter(), 30), ReelModel::Outcome::Back);
            r.model.setRingOuter(-1);
            QCOMPARE(distance(r.model.backCenter(), r.centre), before);
        }
    }

    void theRingGrowsWithTheReel()
    {
        // A zoom that settles takes the orbits along in one step: the view
        // says the ring's new reach only a moment later, and it is the same.
        Reel r;
        r.model.setGeometry(r.centre, 48, 150, 1);
        r.model.setRingOuter(170);
        const double before = distance(r.model.backCenter(), r.centre);
        r.model.setGeometry(r.centre, 96, 300, 2);
        QCOMPARE(distance(r.model.backCenter(), r.centre), 2 * before);
        int changes = 0;
        r.model.changed = [&changes] {
            ++changes;
        };
        r.model.setRingOuter(340);
        QCOMPARE(changes, 0);
    }

    void namesAlongTheRim()
    {
        Reel r;
        r.model.showMenuIndex(4); // Cam, sorted 4
        QCOMPARE(r.model.itemAngle(4), r.model.metrics().markerAngle);
        QVERIFY(r.model.itemVisible(3));
        QVERIFY(!r.model.itemVisible(15));
        QVERIFY(r.model.itemAngle(5) > r.model.itemAngle(4)); // later names further clockwise
    }
};

QTEST_GUILESS_MAIN(ReelTest)
#include "reel_test.moc"
