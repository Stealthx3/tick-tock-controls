// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The color wheel (rule 2.13): hue by direction and saturation by distance
// from the hub, the brightness kept, the hue turned by the wheel, keys and a
// twist with a tick per step, the code for the hub, and Back.

#include "colorwheel.h"

#include <QTest>

using namespace ticktock::controls;

namespace
{
const Point centre{600, 500};

BindingDescription accent()
{
    BindingDescription d;
    d.id = "accent";
    d.kind = BindingKind::Color;
    return d;
}

struct Wheel {
    MemoryBinding binding{accent()};
    ColorWheelModel model{binding};
    std::vector<int> ticks;
    Wheel()
    {
        binding.setColor({200, 0.5, 0.8});
        model.setGeometry(centre, 48, 150, 1);
        model.ticked = [this](int d) {
            ticks.push_back(d);
        };
    }
};
} // namespace

class ColorWheelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void colorCodes()
    {
        QCOMPARE(colorCode({0, 1, 1}), std::string("#FF0000"));
        QCOMPARE(colorCode({120, 1, 1}), std::string("#00FF00"));
        QCOMPARE(colorCode({240, 1, 0.5}), std::string("#000080"));
        QCOMPARE(colorCode({77, 0, 1}), std::string("#FFFFFF"));
        QCOMPARE(colorCode({360, 1, 1}), std::string("#FF0000"));
    }

    void theRingSetsTheHueOnly()
    {
        Wheel w; // hub 48, radius 150: the disc ends at 100.5
        QCOMPARE(w.model.discRadius(), 100.5);
        w.model.press({centre.x + 120, centre.y}); // 3 o'clock on the ring
        QVERIFY(std::abs(w.model.color().h - 90) < 1e-9);
        QCOMPARE(w.model.color().s, 0.5); // softness kept
        QCOMPARE(w.model.color().v, 0.8); // brightness kept
        QCOMPARE(w.binding.color(), w.model.color());
        // Past the rim, and a drag in over the disc: still the hue.
        w.model.move({centre.x, centre.y + 400});
        w.model.move({centre.x, centre.y + 60});
        QVERIFY(std::abs(w.model.color().h - 180) < 1e-9);
        QCOMPARE(w.model.color().s, 0.5);
        QVERIFY(std::abs(w.model.hueMark().y - (centre.y + 125.25)) < 1e-9);
        QCOMPARE(w.model.release({centre.x, centre.y + 60}), ColorWheelModel::Outcome::None);
        QCOMPARE(int(w.ticks.size()), 22 + 18); // 200 back to 90, then on to 180
    }

    void theDiscSetsTheSoftnessOnly()
    {
        Wheel w;
        w.model.press({centre.x + 48 + 52.5 * 0.2, centre.y});
        QVERIFY(std::abs(w.model.color().s - 0.2) < 1e-9);
        QCOMPARE(w.model.color().h, 200.0); // hue kept
        QCOMPARE(w.model.color().v, 0.8);
        // Dragged out over the ring: full color, the hue still kept.
        w.model.move({centre.x, centre.y - 140});
        QCOMPARE(w.model.color().s, 1.0);
        QCOMPARE(w.model.color().h, 200.0);
        w.model.move({centre.x, centre.y - 10}); // into the hub: none
        QCOMPARE(w.model.color().s, 0.0);
        QVERIFY(std::abs(distance(w.model.softMark(), centre) - 48) < 1e-9);
        w.model.release({centre.x, centre.y - 10});
        QVERIFY(w.ticks.empty());
    }

    void hubDoesNothing()
    {
        Wheel w;
        w.model.press({centre.x + 10, centre.y});
        w.model.move({centre.x + 20, centre.y});
        QCOMPARE(w.model.color(), (Hsv{200, 0.5, 0.8}));
        QCOMPARE(w.binding.requests(), std::size_t(0));
    }

    void inputsTurnTheHue()
    {
        Wheel w;
        QCOMPARE(w.model.turn(2), 2); // onto the 5-degree grid, then two steps
        QCOMPARE(w.model.color().h, 210.0);
        w.model.step(-1);
        QCOMPARE(w.model.color().h, 205.0);
        w.model.jump(1);
        QCOMPARE(w.model.color().h, 235.0);
        w.model.twist(-40);
        QCOMPARE(w.model.color().h, 195.0);
        w.model.step(-40); // round past red
        QCOMPARE(w.model.color().h, 355.0);
        QCOMPARE(w.model.color().s, 0.5);
        QCOMPARE(w.ticks.front(), 1);
        QCOMPARE(w.ticks.back(), -1);
    }

    void slowTwistTurnsTheHue()
    {
        // Audit CT-03: twists under half a degree add up, with their ticks.
        Wheel w;
        for (int i = 0; i < 100; ++i) {
            w.model.twist(0.4);
        }
        QVERIFY(std::abs(w.model.color().h - 240) < 1e-6);
        QCOMPARE(w.ticks.size(), std::size_t(8));
    }

    void aStickAimsTheHue()
    {
        // Matrix format version 3: the left stick's direction is the hue, on
        // the 5-degree grid; the softness and the brightness are kept.
        Wheel w;
        QCOMPARE(w.model.aim(92), -22); // 200 to 90 the short way: 22 steps back
        QCOMPARE(w.model.color(), (Hsv{90, 0.5, 0.8}));
        w.model.aim(358);
        QCOMPARE(w.model.color().h, 0.0);
        QCOMPARE(w.ticks.back(), -1);
    }

    void rightAndLeftStepTheSoftness()
    {
        // step2 (Right and Left): the softness, 10% a step (GUESS), held at the ends.
        Wheel w;
        QCOMPARE(w.model.step2(2), 2);
        QVERIFY(std::abs(w.model.color().s - 0.7) < 1e-9);
        QCOMPARE(w.model.color().h, 200.0);
        QCOMPARE(w.ticks, (std::vector<int>{1, 1}));
        w.model.step2(-10);
        QCOMPARE(w.model.color().s, 0.0);
        QCOMPARE(w.model.step2(-1), 0); // at none: no tick
        QCOMPARE(w.ticks.size(), std::size_t(9));
    }

    void greyGetsAHueToTurn()
    {
        Wheel w;
        w.binding.setColor({0, 0, 0.5});
        w.model.step(1);
        QCOMPARE(w.model.color(), (Hsv{5, 1, 0.5})); // PLACEHOLDER: full saturation
    }

    void pendingUntilTheSourceConfirms()
    {
        Wheel w;
        w.binding.setDeferred(true);
        w.model.step(1);
        w.model.step(1);
        QCOMPARE(w.model.color().h, 210.0); // keeps turning from its own request
        QCOMPARE(w.binding.color().h, 200.0);
        w.binding.deliver();
        QCOMPARE(w.model.color().h, 210.0);
    }

    void aRefusedRequestShowsTheSourceAgain()
    {
        // Audit CT-08.
        Wheel w;
        w.binding.setDeferred(true);
        w.model.step(1);
        QCOMPARE(w.model.color().h, 205.0);
        w.binding.reject();
        QCOMPARE(w.model.color().h, 200.0);
    }

    void unavailableDoesNothing()
    {
        Wheel w;
        w.binding.setAvailable(false);
        QCOMPARE(w.model.step(3), 0);
        QCOMPARE(w.binding.requests(), std::size_t(0));
    }

    void backButton()
    {
        Wheel w;
        const Point b = w.model.backCenter();
        w.model.press(b);
        QCOMPARE(w.model.release(b), ColorWheelModel::Outcome::Back);
        QCOMPARE(w.binding.requests(), std::size_t(0));
    }
};

QTEST_GUILESS_MAIN(ColorWheelTest)
#include "colorwheel_test.moc"
