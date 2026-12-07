// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The hub pad (rule 2.16): two linked values on one pad, up for the first and
// right for the second; presets as slices round it from 12 o'clock; the wheel
// and keys step the first value, a twist the second; a tick per step; Back.

#include "hubpad.h"

#include <QTest>

#include <cmath>

using namespace ticktock::controls;

namespace
{
const Point centre{600, 500};

BindingDescription nightLight()
{
    BindingDescription d;
    d.id = "night-light";
    d.kind = BindingKind::Pair;
    d.step = 0.05;
    d.page = 0.2;
    d.step2 = 0.05;
    d.padTop = "brighter";
    d.padLeft = "cool";
    d.padRight = "warm";
    d.presets = {{"Day", 1, 0}, {"Reading", 0.8, 0.4}, {"Evening", 0.6, 0.7}, {"Night", 0.3, 1}};
    return d;
}

struct Pad {
    MemoryBinding binding{nightLight(), 0.5};
    HubPadModel model{binding};
    std::vector<int> ticks;
    Pad()
    {
        binding.setValue2(0.5);
        model.setGeometry(centre, 48, 150, 1);
        model.ticked = [this](int d) {
            ticks.push_back(d);
        };
    }
};

bool same(double a, double b)
{
    return std::abs(a - b) < 1e-9;
}
} // namespace

class HubPadTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void padGeometry()
    {
        Pad p;
        QCOMPARE(p.model.padRadius(), 75.0);
        QCOMPARE(p.model.puck().x, centre.x);
        QCOMPARE(p.model.puck().y, centre.y);
    }

    void dragSetsBoth()
    {
        Pad p;
        // Halfway to the rim at 3 o'clock: warmer, as bright as before.
        p.model.press({centre.x + 37.5, centre.y});
        QVERIFY(same(p.binding.value(), 0.5));
        QVERIFY(same(p.binding.value2(), 0.75));
        QCOMPARE(p.ticks.size(), std::size_t(5));
        QVERIFY(std::abs(p.model.puck().x - (centre.x + 37.5)) < 1e-9);
        // The pad is round (rule 2.16): the rim at half past one is the
        // corner of both ranges, brightest and warmest.
        const double diag = 75 / std::sqrt(2.0);
        p.model.move({centre.x + diag, centre.y - diag});
        QVERIFY(same(p.binding.value(), 1));
        QVERIFY(same(p.binding.value2(), 1));
        QVERIFY(distance(p.model.puck(), {centre.x + diag, centre.y - diag}) < 1e-6);
        // At 12 o'clock on the rim: brightest, warmth in the middle.
        p.model.move({centre.x, centre.y - 75});
        QVERIFY(same(p.binding.value(), 1));
        QVERIFY(same(p.binding.value2(), 0.5));
        // Past the rim, the puck holds to it.
        p.model.move({centre.x - 300, centre.y + 300});
        QVERIFY(same(p.binding.value(), 0));
        QVERIFY(same(p.binding.value2(), 0));
        QVERIFY(std::abs(distance(p.model.puck(), centre) - 75) < 1e-6);
        QCOMPARE(p.model.release({centre.x - 300, centre.y + 300}), HubPadModel::Outcome::None);
        QCOMPARE(p.binding.requests(), std::size_t(4));
    }

    void presetsAreSlicesFrom12()
    {
        Pad p;
        QCOMPARE(p.model.presetCount(), std::size_t(4));
        QCOMPARE(p.model.presetFrom(0), -45.0);
        QCOMPARE(p.model.presetTo(1), 135.0);
        std::size_t i = 99;
        QCOMPARE(p.model.partAt({centre.x + 140, centre.y}, &i), HubPadModel::Part::Preset); // 3 o'clock
        QCOMPARE(i, std::size_t(1));
        QCOMPARE(p.model.partAt({centre.x - 2, centre.y - 600}, &i), HubPadModel::Part::Preset); // to the screen edge
        QCOMPARE(i, std::size_t(0));
        // Pressed and released on Evening: it applies.
        const Point evening{centre.x, centre.y + 140};
        p.model.press(evening);
        QCOMPARE(p.binding.requests(), std::size_t(0)); // not on the press
        QCOMPARE(p.model.release(evening), HubPadModel::Outcome::Preset);
        QVERIFY(same(p.binding.value(), 0.6));
        QVERIFY(same(p.binding.value2(), 0.7));
        QCOMPARE(p.model.currentPreset(), std::optional<std::size_t>(2));
        // Pressed on one and released on another: nothing.
        p.model.press({centre.x + 140, centre.y});
        QCOMPARE(p.model.release({centre.x - 140, centre.y}), HubPadModel::Outcome::None);
        QVERIFY(same(p.binding.value(), 0.6));
    }

    void rightAndLeftStepTheSecondValue()
    {
        // step2 (Right and Left, matrix format version 3).
        Pad p;
        QCOMPARE(p.model.step2(2), 2);
        QVERIFY(same(p.binding.value2(), 0.6));
        QVERIFY(same(p.binding.value(), 0.5));
        p.model.step2(-20);
        QVERIFY(same(p.binding.value2(), 0));
        QCOMPARE(p.model.step2(-1), 0);
    }

    void inputsStepEachValue()
    {
        Pad p;
        p.model.turn(2);
        QVERIFY(same(p.model.value(), 0.6));
        p.model.step(-1);
        p.model.jump(1);
        QVERIFY(same(p.model.value(), 0.75));
        p.model.twist(-13); // two steps of 6 degrees: cooler
        QVERIFY(same(p.model.value2(), 0.4));
        QVERIFY(same(p.model.value(), 0.75));
        QCOMPARE(p.ticks.back(), -1);
        p.model.step(100); // the end: held at the maximum
        QVERIFY(same(p.model.value(), 1));
        QCOMPARE(p.model.step(1), 0);
    }

    void reachesAnEndFromOffTheGrid()
    {
        // Audit CT-04, as on the dial.
        Pad p;
        p.binding.setValue(0.991);
        QCOMPARE(p.model.step(1), 1);
        QVERIFY(same(p.binding.value(), 1));
        p.binding.setValue2(0.009);
        QCOMPARE(p.model.step2(-1), 1);
        QVERIFY(same(p.binding.value2(), 0));
    }

    void pendingUntilTheSourceConfirms()
    {
        Pad p;
        p.binding.setDeferred(true);
        p.model.step(1);
        p.model.step(1);
        QVERIFY(same(p.model.value(), 0.6));
        QVERIFY(same(p.binding.value(), 0.5));
        p.binding.deliver();
        QVERIFY(same(p.model.value(), 0.6));
    }

    void aRefusedRequestShowsTheSourceAgain()
    {
        // Audits CT-08 and CT-18.
        Pad p;
        p.binding.setDeferred(true);
        p.model.step2(1);
        QVERIFY(!same(p.model.value2(), p.binding.value2()));
        p.binding.reject();
        QVERIFY(same(p.model.value2(), p.binding.value2()));
        QVERIFY(same(p.model.value(), p.binding.value()));
    }

    void backAndUnavailable()
    {
        Pad p;
        const Point b = p.model.backCenter();
        p.model.press(b);
        QCOMPARE(p.model.release(b), HubPadModel::Outcome::Back);
        p.binding.setAvailable(false);
        QCOMPARE(p.model.step(1), 0);
        QCOMPARE(p.model.applyPreset(0), 0);
        QCOMPARE(p.binding.requests(), std::size_t(0));
    }

    void secondAxisText()
    {
        BindingDescription d = nightLight();
        d.unit2 = "K";
        d.minimum2 = 6500;
        d.maximum2 = 2700;
        QCOMPARE(formatValue(d.secondAxis(), 4000), std::string("4000 K"));
    }
};

QTEST_GUILESS_MAIN(HubPadTest)
#include "hubpad_test.moc"
