// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A pie turns into each control and back (ControlStage.qml), with the real pie
// engine and the theme's real look: the view is made one frame after the
// choice and not before, any input finishes the morph at once, every way out
// leaves nothing behind, and nothing is built again while it moves. Run twice:
// with the pie's ring (Qt's null graphics backend, a real render thread), and
// on the software renderer, where all of it is a cross-fade.

#include "rebuildwatch.h"
#include "ringwatch.h"
#include "standinplayer.h"

#include <QElapsedTimer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTest>
#include <QThread>

#include <memory>

class MorphTest : public QObject
{
    Q_OBJECT

    // PieController.ControlState and ControlStage.Phase.
    enum State { NoControl, Waiting, Ready, Settled };
    enum Phase { Nothing, Choosing, Making, Coming, There, Leaving };

    QQmlEngine m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<StandIn> m_player;
    QObject *m_pie = nullptr;
    QObject *m_host = nullptr;
    QQuickItem *m_look = nullptr;

    void load(double speed = 1)
    {
        QQmlComponent c(&m_engine, QUrl::fromLocalFile(QStringLiteral(MORPH_HARNESS)));
        m_window.reset(qobject_cast<QQuickWindow *>(c.createWithInitialProperties({{u"speed"_s, speed}})));
        QVERIFY2(m_window, qPrintable(c.errorString()));
        // A display's pace: without one the null backend draws as fast as it can.
        connect(m_window.get(), &QQuickWindow::afterRendering, this, [] { QThread::msleep(8); }, Qt::DirectConnection);
        m_pie = m_window->property("pie").value<QObject *>();
        m_host = m_window->property("host").value<QObject *>();
        m_look = m_window->property("look").value<QQuickItem *>();
        m_player = std::make_unique<StandIn>();
        m_player->open(8);
        m_host->setProperty("mediaSource", QVariant::fromValue<QObject *>(m_player.get()));
        QVERIFY(m_pie && m_host && m_look);
        if (m_pie->metaObject()->indexOfProperty("controlMorph") < 0 || m_look->metaObject()->indexOfProperty("ringDrawn") < 0) {
            QSKIP("the pie engine or the look has no morph");
        }
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    }
    void summon(QPointF at = {450, 400})
    {
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(m_window.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, at.x()), Q_ARG(QVariant, at.y())));
        QVERIFY2(ok.toBool(), qPrintable(m_pie->property("lastError").toString()));
        QTest::qWait(m_window->property("speed").toDouble() > 0 ? 400 : 50);
    }
    void choose(int index)
    {
        QVERIFY(QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, index)));
    }
    void call(const char *method)
    {
        QVERIFY(QMetaObject::invokeMethod(m_host, method));
    }
    int state() const
    {
        return m_pie->property("controlState").toInt();
    }
    /// The stages that show, make or take out a control.
    QList<QQuickItem *> stages() const
    {
        QList<QQuickItem *> out;
        const QList<QQuickItem *> layers = m_window->property("layer").value<QQuickItem *>()->childItems();
        for (QQuickItem *in : layers) {
            for (QQuickItem *c : in->childItems()) {
                if (c->property("phase").isValid() && c->property("phase").toInt() != Nothing) {
                    out << c;
                }
            }
        }
        return out;
    }
    static QQuickItem *viewOf(QQuickItem *stage)
    {
        return stage->property("item").value<QQuickItem *>();
    }
    bool ring() const
    {
        return m_look->property("ringDrawn").toBool();
    }
    /// The ring can be drawn here: shaders compiled in, and not the software renderer.
    bool rides() const
    {
        return find(m_look, u"morphRing"_s)->property("usable").toBool() && m_window->property("speed").toDouble() > 0;
    }
    static QQuickItem *find(QQuickItem *root, const QString &name)
    {
        if (root->objectName() == name) {
            return root;
        }
        for (QQuickItem *child : root->childItems()) {
            if (QQuickItem *found = find(child, name)) {
                return found;
            }
        }
        return nullptr;
    }
    /// How see-through an item is, with all it is in.
    static double shown(QQuickItem *item)
    {
        double o = 1;
        for (; item; item = item->parentItem()) {
            o *= item->isVisible() ? item->opacity() : 0;
        }
        return o;
    }
    /// Every item in it: seen, and where it belongs.
    static void atRest(QQuickItem *item, QStringList &faults)
    {
        // MorphPart and MorphSwing: the ones with a morph and a share of it.
        if (item->property("fadeBegin").isValid() && (item->opacity() != 1 || item->scale() != 1 || item->rotation() != 0)) {
            faults << u"%1: opacity %2, scale %3, rotation %4"_s.arg(QString::fromLatin1(item->metaObject()->className())).arg(item->opacity()).arg(item->scale()).arg(item->rotation());
        }
        for (QQuickItem *c : item->childItems()) {
            atRest(c, faults);
        }
    }
    void kinds()
    {
        QTest::addColumn<int>("index");
        int i = 0;
        for (const char *kind : {"dial", "detent-dial", "color-wheel", "hub-pad", "reel", "music"}) {
            QTest::newRow(kind) << i++;
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        for (const QString &p : QStringLiteral(EXTRA_QML_DIRS).split(u':', Qt::SkipEmptyParts)) {
            m_engine.addImportPath(p);
        }
        m_engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"org/ticktock/controls/|Binding loop|was not (ready|settled)"_s));
    }
    void cleanup()
    {
        m_window.reset();
        m_player.reset();
    }

    void aPieTurnsIntoEachControlAndBack_data() { kinds(); }
    void aPieTurnsIntoEachControlAndBack()
    {
        QFETCH(int, index);
        load();
        summon();
        // The software renderer's nodes are others, and it only fades here.
        const auto watch = rides() ? std::make_unique<RebuildWatch>(m_window.get()) : nullptr;
        choose(index);
        // The model is there and takes input; the view is not, so the gather's
        // first frame goes out before this thread is kept busy making it.
        QVERIFY(m_host->property("controlActive").toBool());
        QCOMPARE(state(), int(Waiting));
        QCOMPARE(ring(), rides());
        QCOMPARE(stages().size(), 1);
        QPointer<QQuickItem> stage = stages().constFirst();
        QVERIFY(!rides() || !viewOf(stage));
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Ready), 3000);
        QVERIFY(viewOf(stage));
        QCOMPARE(stage->property("phase").toInt(), int(Coming));
        QTest::qWait(60); // past what the hand-over itself builds
        if (watch) {
            watch->start();
        }
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        const double share = watch ? watch->share() : 0;
        QVERIFY2(share < 0.35, qPrintable(u"built again in %1 of the frames"_s.arg(share)));
        QCOMPARE(stage->property("phase").toInt(), int(There));
        QCOMPARE(shown(viewOf(stage)), 1.0);
        QStringList faults;
        atRest(viewOf(stage), faults);
        QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u"; "_s)));

        call("back");
        QVERIFY(m_pie->property("open").toBool());
        QCOMPARE(stage->property("phase").toInt(), int(Leaving));
        QVERIFY(viewOf(stage)); // kept for the way back
        QCOMPARE(ring(), rides());
        QTRY_VERIFY_WITH_TIMEOUT(stages().isEmpty(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!m_host->property("closing").value<QObject *>(), 3000);
        QTRY_VERIFY(!ring());
        // And again: nothing of the first time is in the way.
        choose(index);
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        QCOMPARE(stages().size(), 1);
        QCOMPARE(shown(viewOf(stages().constFirst())), 1.0);
    }

    // The tick ring round the reel and the reel are one object (maintainer,
    // 2026-12-22: "it comes apart during transitions"): in every frame drawn
    // while the reel shows, its ring is drawn too, round the same centre, its
    // inner edge on the reel's rim, as see-through as the reel. Only while
    // the pie's ring turns into it, or back, does the look's MorphRing have
    // it. Measured on the scene graph as drawn, animators included. Before
    // the ring was drawn with the reel, the fold into the hub, Back and the
    // cross-fades each left the ring behind or took it away early.
    void theRingStaysWithTheReel_data()
    {
        QTest::addColumn<QByteArray>("how");
        QTest::addColumn<double>("speed");
        QTest::addColumn<bool>("seen"); // frames that show the reel and not MorphRing
        QTest::newRow("coming") << QByteArray("open") << 1.0 << true;
        QTest::newRow("Back") << QByteArray("back") << 1.0 << false;
        QTest::newRow("folded with the pie") << QByteArray("dismiss") << 1.0 << true;
        QTest::newRow("zoomed") << QByteArray("zoomBy") << 1.0 << true;
        QTest::newRow("coming, effects off") << QByteArray("open") << 0.0 << true;
        QTest::newRow("Back, effects off") << QByteArray("back") << 0.0 << true;
        QTest::newRow("closed, effects off") << QByteArray("dismiss") << 0.0 << false; // at once
    }
    void theRingStaysWithTheReel()
    {
        QFETCH(QByteArray, how);
        QFETCH(double, speed);
        QFETCH(bool, seen);
        load(speed);
        summon();
        RingWatch watch(m_window.get());
        if (how == "open") {
            watch.start();
        }
        choose(4);
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        QTest::qWait(150);
        if (how != "open") {
            watch.start();
            if (how == "zoomBy") {
                QVERIFY(QMetaObject::invokeMethod(m_host, "zoomBy", Q_ARG(int, 3)));
            } else {
                call(how.constData());
            }
        }
        if (how == "back" || how == "dismiss") {
            QTRY_VERIFY_WITH_TIMEOUT(stages().isEmpty(), 3000);
        } else {
            QTest::qWait(600);
        }
        const QList<RingWatch::Frame> frames = watch.stop();
        int checked = 0;
        for (int i = 0; i < frames.size(); ++i) {
            const RingWatch::Frame &f = frames.at(i);
            if (!f.reel.shown || f.reel.opacity < 0.02 || f.morphing) {
                continue;
            }
            ++checked;
            const QString at = u"frame %1 of %2: reel at %3,%4 r %5 opacity %6; "_s.arg(i).arg(frames.size()).arg(f.reel.centre.x()).arg(f.reel.centre.y()).arg(f.reel.radius).arg(f.reel.opacity);
            QVERIFY2(f.ring.shown, qPrintable(at + u"no ring"_s));
            const QString ring = u"ring (%1) at %2,%3 r %4 opacity %5"_s.arg(f.ringName).arg(f.ring.centre.x()).arg(f.ring.centre.y()).arg(f.ring.radius).arg(f.ring.opacity);
            QVERIFY2(QLineF(f.reel.centre, f.ring.centre).length() < 0.5, qPrintable(at + ring));
            QVERIFY2(std::abs(f.reel.radius - f.ring.radius) < 0.5, qPrintable(at + ring));
            QVERIFY2(std::abs(f.reel.opacity - f.ring.opacity) < 0.02, qPrintable(at + ring));
        }
        // The way back is MorphRing's from its first frame; a reel closed
        // with effects off is gone at once.
        if (seen) {
            QVERIFY2(checked > 2, qPrintable(u"%1 of %2 frames"_s.arg(checked).arg(frames.size())));
        }
    }

    void anyInputFinishesIt_data()
    {
        QTest::addColumn<int>("after");
        QTest::addColumn<QByteArray>("input");
        for (const int after : {0, 100, 250}) {
            for (const char *input : {"turn", "step", "twist", "jump", "zoomBy", "press"}) {
                QTest::addRow("%s after %d ms", input, after) << after << QByteArray(input);
            }
        }
    }
    void anyInputFinishesIt()
    {
        QFETCH(int, after);
        QFETCH(QByteArray, input);
        load();
        summon();
        choose(0);
        QObject *volume = m_window->property("volume").value<QObject *>();
        const double before = volume->property("current").toDouble();
        if (after > 0) {
            QTest::qWait(after);
        }
        if (input == "turn" || input == "twist") {
            QVERIFY(QMetaObject::invokeMethod(m_host, input.constData(), Q_ARG(qreal, input == "turn" ? 1 : 12)));
        } else if (input == "press") {
            const QPointF c = m_host->property("shownCenter").toPointF();
            QVERIFY(QMetaObject::invokeMethod(m_host, "pointerPressed", Q_ARG(qreal, c.x() + 110), Q_ARG(qreal, c.y())));
        } else {
            QVERIFY(QMetaObject::invokeMethod(m_host, input.constData(), Q_ARG(int, 1)));
        }
        // The control answered, and it is all there by now.
        if (input != "press" && input != "zoomBy") {
            QVERIFY(volume->property("current").toDouble() > before);
        }
        QCOMPARE(state(), int(Settled));
        QCOMPARE(stages().size(), 1);
        QQuickItem *stage = stages().constFirst();
        QCOMPARE(stage->property("phase").toInt(), int(There));
        QVERIFY(viewOf(stage));
        QCOMPARE(shown(viewOf(stage)), 1.0);
        QStringList faults;
        atRest(viewOf(stage), faults);
        QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u"; "_s)));
        QVERIFY(!ring());
        // Nothing left running takes it away again.
        QTest::qWait(500);
        QCOMPARE(stage->property("phase").toInt(), int(There));
        QCOMPARE(shown(viewOf(stage)), 1.0);
    }

    void leavingEarlyLeavesNothingBehind_data()
    {
        QTest::addColumn<int>("after");
        QTest::addColumn<QByteArray>("how");
        for (const int after : {0, 60, 200, 300}) {
            QTest::addRow("Back after %d ms", after) << after << QByteArray("back");
            QTest::addRow("dismissed after %d ms", after) << after << QByteArray("dismiss");
        }
    }
    void leavingEarlyLeavesNothingBehind()
    {
        QFETCH(int, after);
        QFETCH(QByteArray, how);
        load();
        summon();
        choose(4);
        if (after > 0) {
            QTest::qWait(after);
        }
        call(how.constData());
        QCOMPARE(state(), int(NoControl));
        QCOMPARE(m_pie->property("open").toBool(), how == "back");
        QTRY_VERIFY_WITH_TIMEOUT(stages().isEmpty(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!m_host->property("closing").value<QObject *>(), 3000);
        QTest::qWait(300);
        QVERIFY(stages().isEmpty()); // no view was made after all
        QCOMPARE(state(), int(NoControl));
        if (how == "back") {
            choose(0);
            QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
            QCOMPARE(stages().size(), 1);
        }
    }

    void anotherControlTakesOverFromOneGoing()
    {
        load();
        summon();
        choose(4);
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        call("back");
        QTest::qWait(50);
        choose(0);
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        QCOMPARE(stages().size(), 1);
        QCOMPARE(m_host->property("activeType").toString(), u"dial"_s);
        QCOMPARE(shown(viewOf(stages().constFirst())), 1.0);
    }

    void nearAnEdgeItGlidesWithTheRing()
    {
        load();
        summon({60, 400});
        choose(0);
        const QPointF shift = m_host->property("shift").toPointF();
        QVERIFY(shift.x() < -20);
        if (!rides()) {
            QSKIP("a cross-fade does not move");
        }
        QQuickItem *stage = stages().constFirst();
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Ready), 3000);
        // An animator tells the item where it is only when it ends.
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        const QPointF c = m_host->property("dial").value<QObject *>()->property("center").toPointF();
        const QPointF origin = m_host->property("origin").toPointF();
        QVERIFY((viewOf(stage)->mapToScene(c) - (c - origin)).manhattanLength() < 0.01);
    }

    void withEffectsOffItIsACrossFade()
    {
        load(0);
        summon();
        QElapsedTimer clock;
        clock.start();
        choose(4);
        QVERIFY(!ring());
        QVERIFY(viewOf(stages().constFirst())); // nothing moves: made at once
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        QVERIFY2(clock.elapsed() >= 100, qPrintable(QString::number(clock.elapsed())));
        QCOMPARE(shown(viewOf(stages().constFirst())), 1.0);
        call("back");
        QTRY_VERIFY_WITH_TIMEOUT(stages().isEmpty(), 3000);
    }

    void aControlFromWithinAControlCrossFades()
    {
        load();
        summon();
        choose(5);
        QTRY_COMPARE_WITH_TIMEOUT(state(), int(Settled), 3000);
        QObject *music = m_host->property("music").value<QObject *>();
        QVERIFY(music);
        // Its volume dial: both are drawn for a moment, then the dial alone.
        QVERIFY(QMetaObject::invokeMethod(music, "activate", Q_ARG(QString, u"volume"_s)));
        QVERIFY(m_host->property("dial").value<QObject *>());
        QCOMPARE(stages().size(), 2);
        QCOMPARE(state(), int(Settled));
        QVERIFY(!ring());
        QTRY_COMPARE_WITH_TIMEOUT(stages().size(), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(stages().constFirst()->property("phase").toInt(), int(There), 3000);
        QCOMPARE(shown(viewOf(stages().constFirst())), 1.0);
        // And back.
        call("back");
        QCOMPARE(m_host->property("music").value<QObject *>(), music);
        QCOMPARE(stages().size(), 2);
        QTRY_COMPARE_WITH_TIMEOUT(stages().size(), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(stages().constFirst()->property("phase").toInt(), int(There), 3000);
        QCOMPARE(shown(viewOf(stages().constFirst())), 1.0);
        // The players that have no pill: a reel, with the pie's tick ring round
        // it: drawn by the reel itself where the look leaves it so, else by the look.
        QQuickItem *ticks = find(m_look, u"reelRing"_s);
        const bool rings = m_look->metaObject()->indexOfProperty("controlRingShown") >= 0;
        const bool ownRing = m_look->metaObject()->indexOfProperty("controlDrawsRing") >= 0;
        QVERIFY(!ticks->isVisible());
        QMetaObject::invokeMethod(music, "morePlayersRequested");
        QVERIFY(m_host->property("reel").value<QObject *>());
        if (ownRing) {
            QTRY_VERIFY(find(m_window->contentItem(), u"reelTickRing"_s) && find(m_window->contentItem(), u"reelTickRing"_s)->isVisible());
            QVERIFY(!ticks->isVisible());
        } else {
            QCOMPARE(ticks->isVisible(), rings);
        }
        // Closed from there, all of it goes.
        QTest::qWait(30);
        call("dismiss");
        QTRY_VERIFY_WITH_TIMEOUT(stages().isEmpty(), 3000);
    }
};

QTEST_MAIN(MorphTest)
#include "morph_test.moc"
