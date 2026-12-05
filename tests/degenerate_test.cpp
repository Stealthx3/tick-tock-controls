// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Robustness: every control driven by every input with bindings and
// geometry at their edges (an empty range, no step, a step larger than the
// range, one listed stop, no presets, an empty reel, a zero radius, a press
// on the centre). Nothing may crash, and nothing shown may become NaN or
// infinite.

#include "colorwheel.h"
#include "dial.h"
#include "hubpad.h"
#include "pull.h"
#include "reel.h"

#include <QTest>

#include <cmath>
#include <vector>

using namespace ticktock::controls;

namespace
{
bool isFinite(double v)
{
    return std::isfinite(v);
}
bool isFinite(Point p)
{
    return std::isfinite(p.x) && std::isfinite(p.y);
}

// Places a pointer may be: the centre, the hub's edge, the rim, far out, and
// a few angles between.
std::vector<Point> probes(Point c)
{
    return {c, {c.x + 1, c.y}, {c.x, c.y - 48}, {c.x + 150, c.y}, {c.x - 106, c.y + 106}, {c.x, c.y + 400}, {c.x - 2000, c.y - 2000}};
}

std::vector<BindingDescription> valueEdges()
{
    std::vector<BindingDescription> out;
    BindingDescription d;
    d.id = "edge";
    out.push_back(d); // the default
    d.minimum = d.maximum = 5; // an empty range
    out.push_back(d);
    d = {};
    d.step = 0; // no step
    out.push_back(d);
    d = {};
    d.step = -0.1; // a negative step
    out.push_back(d);
    d = {};
    d.step = 10; // a step larger than the range
    d.page = 0;
    out.push_back(d);
    d = {};
    d.minimum = 1;
    d.maximum = 0; // reversed
    out.push_back(d);
    d = {};
    d.detents = {0.5}; // one listed stop
    out.push_back(d);
    d = {};
    d.detents = {0.2, 0.2, 0.2}; // the same stop listed again
    out.push_back(d);
    d = {};
    d.unit = "";
    d.minimum = 0;
    d.maximum = 1e6;
    d.step = 1; // a million stops
    out.push_back(d);
    return out;
}
} // namespace

class DegenerateTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void dialAtTheEdges()
    {
        for (bool detent : {false, true}) {
            for (const BindingDescription &d : valueEdges()) {
                for (bool available : {true, false}) {
                    for (double radius : {150.0, 0.0}) {
                        MemoryBinding binding{d, d.minimum};
                        binding.setAvailable(available);
                        DialMetrics metrics;
                        metrics.detent = detent;
                        DialModel model{binding, metrics};
                        const Point c{200, 200};
                        model.setGeometry(c, radius / 3, radius, radius > 0 ? 1 : 0);
                        model.turn(3);
                        model.twist(-45);
                        model.step(-5);
                        model.jump(2);
                        double t = 0;
                        for (Point p : probes(c)) {
                            model.press(p, t);
                            for (Point q : probes(c)) {
                                model.move(q, t += 4);
                            }
                            model.release(p, t += 4);
                            for (int i = 0; i < 200 && model.advance(16); ++i) { // a fling's momentum
                            }
                        }
                        QVERIFY2(isFinite(model.value()) && isFinite(model.fraction()) && isFinite(model.rotation()), d.id.c_str());
                        QVERIFY(isFinite(model.arcAngle()) && isFinite(model.degreesPerStep()) && isFinite(model.arcStart()));
                        QVERIFY(isFinite(model.backCenter()) && isFinite(model.muteCenter()));
                        if (d.maximum - d.minimum < 1e5) { // a million labels are not drawn
                            for (const DialLabel &l : model.labels()) {
                                QVERIFY(isFinite(l.angle) && isFinite(l.value));
                            }
                        }
                        model.resync();
                    }
                }
            }
        }
    }

    void hubPadAtTheEdges()
    {
        for (const BindingDescription &base : valueEdges()) {
            for (std::size_t presets : {0u, 1u, 4u, 7u}) {
                BindingDescription d = base;
                d.kind = BindingKind::Pair;
                d.minimum2 = d.minimum;
                d.maximum2 = d.maximum;
                d.step2 = d.step;
                for (std::size_t i = 0; i < presets; ++i) {
                    d.presets.push_back({"P", d.minimum, d.maximum});
                }
                MemoryBinding binding{d, d.minimum};
                binding.setValue2(d.minimum2);
                HubPadModel model{binding};
                const Point c{200, 200};
                for (double radius : {150.0, 0.0}) {
                    model.setGeometry(c, radius / 3, radius, 1);
                    model.turn(2);
                    model.twist(30);
                    model.step(-3);
                    model.step2(4);
                    model.jump(-1);
                    for (std::size_t i = 0; i < presets + 1; ++i) {
                        model.applyPreset(i); // one past the end too
                    }
                    for (Point p : probes(c)) {
                        model.press(p);
                        for (Point q : probes(c)) {
                            model.move(q);
                        }
                        model.release(p);
                    }
                    QVERIFY(isFinite(model.value()) && isFinite(model.value2()));
                    QVERIFY(isFinite(model.fraction()) && isFinite(model.fraction2()));
                    QVERIFY(isFinite(model.puck()) && isFinite(model.padRadius()));
                    for (std::size_t i = 0; i < model.presetCount(); ++i) {
                        QVERIFY(isFinite(model.presetFrom(i)) && isFinite(model.presetTo(i)));
                    }
                }
            }
        }
    }

    void colorWheelAtTheEdges()
    {
        BindingDescription d;
        d.id = "color";
        d.kind = BindingKind::Color;
        for (Hsv start : {Hsv{0, 0, 0}, Hsv{0, 0, 1}, Hsv{359.99, 1, 1}, Hsv{720, 2, -1}}) {
            for (bool available : {true, false}) {
                MemoryBinding binding{d};
                binding.setColor(start);
                binding.setAvailable(available);
                ColorWheelModel model{binding};
                const Point c{200, 200};
                for (double radius : {150.0, 0.0}) {
                    model.setGeometry(c, radius / 3, radius, 1);
                    model.turn(5);
                    model.twist(-400);
                    model.step(73);
                    model.jump(-13);
                    model.aim(-1000);
                    model.step2(-20);
                    model.step2(20);
                    for (Point p : probes(c)) {
                        model.press(p);
                        for (Point q : probes(c)) {
                            model.move(q);
                        }
                        model.release(p);
                    }
                    const Hsv h = model.color();
                    QVERIFY(isFinite(h.h) && isFinite(h.s) && isFinite(h.v));
                    QVERIFY(isFinite(model.hueMark()) && isFinite(model.softMark()) && isFinite(model.backCenter()));
                }
            }
        }
    }

    void reelAtTheEdges()
    {
        const std::vector<std::vector<ReelItem>> lists = {
            {},
            {{"", true, 0}},
            {{"Only", false, 0}},
            {{"9", true, 0}, {"#tag", true, 1}, {"émile", true, 2}, {"zed", true, 3}},
        };
        for (const auto &items : lists) {
            ReelModel model{items};
            const Point c{200, 200};
            for (double radius : {150.0, 0.0}) {
                model.setGeometry(c, radius / 3, radius, 1);
                model.step(5);
                model.turn(-2.5);
                model.twist(720);
                model.jump(1);
                model.jump(-1);
                model.spinToLetter(0);
                model.spinToLetter(1000);
                model.showMenuIndex(1000);
                double t = 0;
                for (Point p : probes(c)) {
                    model.press(p, t);
                    for (Point q : probes(c)) {
                        model.move(q, t += 4);
                    }
                    model.release(p, t += 4);
                }
                for (int i = 0; i < 200 && model.advance(16); ++i) {
                }
                QVERIFY(isFinite(model.position()) && isFinite(model.backCenter()));
                for (std::size_t i = 0; i < items.size(); ++i) {
                    QVERIFY(isFinite(model.itemAngle(i)));
                }
            }
        }
    }

    void pullAtTheEdges()
    {
        const Point c{200, 200};
        for (double zoom : {1.0, 0.0}) {
            for (double rim : {150.0, 0.0}) {
                // Grabbed at the centre itself, on the rim, and far out.
                for (Point grab : {c, Point{c.x + rim, c.y}, Point{c.x + 5000, c.y}}) {
                    PullModel model{c, 90, rim, zoom, grab};
                    for (Point p : probes(c)) {
                        model.move(p);
                        model.advance(16);
                    }
                    QVERIFY(isFinite(model.progress()) && isFinite(model.stretch()) && isFinite(model.notch()));
                    QVERIFY(isFinite(model.pulseInterval()));
                    model.release();
                }
            }
        }
    }
};

QTEST_GUILESS_MAIN(DegenerateTest)
#include "degenerate_test.moc"
