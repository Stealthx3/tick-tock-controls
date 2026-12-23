// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control in ControlHost and ControlLayer, with the real pie engine:
// opened from its slice, driven by the calls PieInputArea makes, its volume
// dial and the reel of further players in its place, its room near an edge.

#include <QAccessible>
#include <QDir>
#include <QElapsedTimer>
#include <QIcon>
#include <QLineF>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <memory>

#include "standinplayer.h"

class MusicHostTest : public QObject
{
    Q_OBJECT

    QQmlEngine m_engine;
    std::unique_ptr<QObject> m_window;
    std::unique_ptr<StandIn> m_player;
    QObject *m_pie = nullptr;
    QObject *m_host = nullptr;
    QObject *m_volume = nullptr;

    QObject *get(const char *name) const { return m_host->property(name).value<QObject *>(); }
    QObject *music() const { return get("music"); }
    void call(const char *method) { QVERIFY(QMetaObject::invokeMethod(m_host, method)); }
    void call(const char *method, int n) { QVERIFY(QMetaObject::invokeMethod(m_host, method, Q_ARG(int, n))); }
    void at(const char *method, QPointF p) { QVERIFY(QMetaObject::invokeMethod(m_host, method, Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y()))); }
    void click(QPointF p)
    {
        at("pointerMoved", p);
        at("pointerPressed", p);
        at("pointerReleased", p);
    }
    /// A point of the control as drawn, at zoom 1: clockwise from 12, so far out.
    QPointF polar(double angle, double r) const
    {
        const double a = (angle - 90) * M_PI / 180, z = m_host->property("shownZoom").toDouble();
        return m_host->property("shownCenter").toPointF() + QPointF(std::cos(a), std::sin(a)) * r * z;
    }
    double orbit() const { return music()->property("orbitRadius").toDouble() / music()->property("zoom").toDouble(); }
    void open(QPointF at = {640, 400}, int players = 1, int chosen = 0)
    {
        m_player->open(players, chosen);
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(m_window.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, at.x()), Q_ARG(QVariant, at.y())));
        QVERIFY2(ok.toBool(), qPrintable(m_pie->property("lastError").toString()));
        QVERIFY(QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, 0)));
        QVERIFY(music());
        m_player->calls.clear();
        QCoreApplication::processEvents(); // the view's ring
    }
    bool controlsOpen() const { return m_pie->property("open").toBool() && m_host->property("controlActive").toBool(); }
    QQuickItem *layerItem(const QString &name, QQuickItem *from = nullptr) const
    {
        from = from ? from : m_window->property("layer").value<QQuickItem *>();
        for (QQuickItem *c : from->childItems()) {
            if (c->objectName() == name) {
                return c;
            }
            if (QQuickItem *found = layerItem(name, c)) {
                return found;
            }
        }
        return nullptr;
    }
    static QQuickItem *find(QQuickItem *from, const QString &name)
    {
        if (from->objectName() == name) {
            return from;
        }
        for (QQuickItem *c : from->childItems()) {
            if (QQuickItem *found = find(c, name)) {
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
    void shoot(const QString &name)
    {
        const QString dir = qEnvironmentVariable("TICKTOCK_RENDERER_SNAPSHOT");
        if (!dir.isEmpty()) {
            auto *w = qobject_cast<QQuickWindow *>(m_window.get());
            QVERIFY(w->grabWindow().save(u"%1/%2@%3.png"_s.arg(dir, name).arg(w->effectiveDevicePixelRatio())));
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (const QString icons = qEnvironmentVariable("TICKTOCK_TEST_ICONS"); !icons.isEmpty()) {
            QIcon::setThemeSearchPaths({icons});
            QIcon::setThemeName(u"hicolor"_s);
        }
        for (const QString &p : QStringLiteral(EXTRA_QML_DIRS).split(u':', Qt::SkipEmptyParts)) {
            m_engine.addImportPath(p);
        }
        m_engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(u"org/ticktock/controls/"_s));
        QQmlComponent c(&m_engine, QUrl::fromLocalFile(QStringLiteral(HARNESS)));
        m_window.reset(c.create());
        QVERIFY2(m_window, qPrintable(c.errorString()));
        m_pie = m_window->property("pie").value<QObject *>();
        m_host = m_window->property("host").value<QObject *>();
        m_volume = m_window->property("volume").value<QObject *>();
        m_player = std::make_unique<StandIn>();
        m_host->setProperty("mediaSource", QVariant::fromValue<QObject *>(m_player.get()));
        QVERIFY(QTest::qWaitForWindowExposed(qobject_cast<QQuickWindow *>(m_window.get())));
        // An engine before tick-tock-pie-engine#127 has no such control.
        QVariant ok;
        QMetaObject::invokeMethod(m_window.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, 640), Q_ARG(QVariant, 400));
        if (!ok.toBool() || m_pie->metaObject()->indexOfProperty("controlRoom") < 0) {
            QSKIP("the pie engine does not know the music control");
        }
        QMetaObject::invokeMethod(m_pie, "dismiss");
    }
    void cleanup()
    {
        m_window.reset();
        m_player.reset();
    }

    void itOpensAndCloses()
    {
        open();
        QCOMPARE(m_host->property("activeType").toString(), u"music"_s);
        QCOMPARE(m_host->property("activeTitle").toString(), u"Music"_s);
        QCOMPARE(layerItem(u"musicTitle"_s)->property("text").toString(), u"Paper Lanterns"_s);
        shoot(u"hosted"_s);
        // The release of the press that opened it does nothing.
        at("pointerReleased", polar(0, 10));
        QVERIFY(m_player->calls.isEmpty());
        click(polar(0, 10));
        QCOMPARE(m_player->calls, QStringList{u"playPause"_s});
        click(polar(225, orbit())); // Back
        QVERIFY(!controlsOpen() && m_pie->property("open").toBool());
        QVERIFY(!music());
        QCOMPARE(m_pie->property("aimedIndex").toInt(), 0);
        // The last player goes away: back to the pie.
        open();
        m_player->available = false;
        Q_EMIT m_player->changed();
        QVERIFY(!controlsOpen() && m_pie->property("open").toBool());
        m_player->available = true;
    }

    void everyKey()
    {
        open({640, 400}, 2);
        call("step", 1); // Up
        QCOMPARE(m_player->calls.takeLast(), u"setVolume 0.66"_s);
        call("step2", 1); // Right
        QCOMPARE(m_player->calls.takeLast(), u"next"_s);
        call("step2", -1);
        QCOMPARE(m_player->calls.takeLast(), u"previous"_s);
        call("jump", 1); // Page Up
        QTRY_VERIFY(!m_player->calls.isEmpty() && m_player->calls.constLast().startsWith(u"seekTo"_s));
        call("select"); // Enter, nothing aimed
        QCOMPARE(m_player->calls.takeLast(), u"playPause"_s);
        call("stepStop", 1); // Tab
        QCOMPARE(music()->property("aimed").toString(), u"pill"_s);
        QCOMPARE(music()->property("stopText").toString(), u"Elisa, Playing"_s);
        call("primaryAction"); // Space plays and pauses whatever is aimed
        QCOMPARE(m_player->calls.takeLast(), u"playPause"_s);
        call("select"); // Enter chooses it
        QCOMPARE(m_player->calls.takeLast(), u"choose p1"_s);
        call("secondaryAction"); // Ctrl+Enter
        QCOMPARE(m_player->calls.takeLast(), u"openPlayer"_s);
        QVERIFY(controlsOpen()); // not before it has answered
        Q_EMIT m_player->playerOpened();
        QVERIFY(!m_pie->property("open").toBool());
        // On the pie itself they do nothing.
        open();
        call("back");
        m_player->calls.clear();
        for (const char *method : {"primaryAction", "secondaryAction"}) {
            call(method);
        }
        call("stepStop", 1);
        QVERIFY(m_player->calls.isEmpty() && m_pie->property("open").toBool());
    }

    void itsVolumeDial()
    {
        open();
        const QPointF centre = m_host->property("shownCenter").toPointF();
        click(polar(0, 110));
        QVERIFY(!music());
        QObject *dial = get("dial");
        QVERIFY(dial);
        QCOMPARE(dial->property("bindingId").toString(), u"media-volume"_s);
        QCOMPARE(dial->property("label").toString(), u"Elisa"_s);
        QCOMPARE(dial->property("center").toPointF(), centre);
        QCOMPARE(m_host->property("activeTitle").toString(), u"Volume"_s);
        call("step", 1);
        QCOMPARE(m_volume->property("value").toDouble(), 0.52);
        for (const char *method : {"primaryAction", "secondaryAction"}) { // the music control's only
            call(method);
        }
        QVERIFY(m_player->calls.isEmpty());
        shoot(u"hosted-volume"_s);
        call("back");
        QVERIFY(music() && !get("dial"));
        QCOMPARE(m_host->property("activeType").toString(), u"music"_s);
        QCOMPARE(music()->property("center").toPointF(), centre);
        // Its own Back too, and then the pie's.
        click(polar(0, 110));
        dial = get("dial");
        click(dial->property("backCenter").toPointF());
        QVERIFY(music());
        call("back");
        QVERIFY(!controlsOpen() && m_pie->property("open").toBool());
        // No player left while the dial is up: the pie. The pie closing: all of it.
        open();
        click(polar(0, 110));
        m_player->available = false;
        Q_EMIT m_player->changed();
        QVERIFY(!controlsOpen() && !get("dial") && m_pie->property("open").toBool());
        m_player->available = true;
        open();
        click(polar(0, 110));
        call("dismiss");
        QVERIFY(!controlsOpen() && !get("dial") && !music());
        open(); // and a fresh one after that
        QVERIFY(music() && !get("dial"));
    }

    void morePlayersAsAReel()
    {
        open({640, 400}, 9);
        click(polar(55, orbit()));
        QObject *reel = get("reel");
        QVERIFY(reel && !music());
        QCOMPARE(m_host->property("activeType").toString(), u"reel"_s);
        QCOMPARE(reel->property("markerLabel").toString(), u"Cloud"_s); // Automatic and six have pills
        QCOMPARE(layerItem(u"reelHubText"_s)->property("text").toString(), qEnvironmentVariableIsSet("TICKTOCK_TEST_ICONS") ? u"Choose"_s : u"Cloud"_s); // its name without its icon
        shoot(u"hosted-more"_s);
        call("step", -1);
        QTRY_VERIFY(reel->property("markerLabel").toString().startsWith(u"Extra"_s)); // it glides there
        const QString second = reel->property("markerLabel").toString();
        call("select");
        QCOMPARE(m_player->calls, QStringList{second == u"Extra 1"_s ? u"choose p8"_s : u"choose p9"_s});
        QVERIFY(music() && !get("reel") && controlsOpen());
        // Opened on the chosen one, when it is among them.
        m_player->open(9, 9);
        Q_EMIT m_player->playersChanged();
        click(polar(55, orbit()));
        QCOMPARE(get("reel")->property("markerLabel").toString(), u"Extra 2"_s);
        // A phone's player there: KDE Connect's icon.
        call("back");
        m_player->open(9, 9);
        QVariantMap phone = m_player->players.at(9).toMap();
        phone.insert({{u"icon"_s, u"kdeconnect"_s}, {u"through"_s, u"KDE Connect"_s}});
        m_player->players[9] = phone;
        Q_EMIT m_player->playersChanged();
        click(polar(55, orbit()));
        QCOMPARE(get("reel")->property("markerIcon").toString(), u"kdeconnect"_s);
        // One goes: the reel follows. They all have pills again: so does it.
        m_player->open(8);
        Q_EMIT m_player->playersChanged();
        QVERIFY(get("reel"));
        QCOMPARE(get("reel")->property("markerLabel").toString(), u"Cloud"_s);
        m_player->open(7);
        Q_EMIT m_player->playersChanged();
        QVERIFY(music() && !get("reel"));
        m_player->open(9);
        Q_EMIT m_player->playersChanged();
        click(polar(55, orbit()));
        QVERIFY(get("reel"));
        call("back");
        QVERIFY(music());
    }

    void morePlayersHaveTheTickRing()
    {
        // The reel of the players without a pill has the tick ring of every
        // reel: the look's own (ThemedLook's reelRing, the Apps reel's too),
        // its inner edge on the reel's rim and its centre the reel's, in
        // every frame of a zoom. The music control draws its own ring, so the
        // look's shows only while that reel is open.
        open({640, 400}, 9);
        auto *window = qobject_cast<QQuickWindow *>(m_window.get());
        QQuickItem *ring = find(window->contentItem(), u"reelRing"_s);
        QQuickItem *shape = find(window->contentItem(), u"reelRingShape"_s);
        QQuickItem *look = ring;
        while (look && !look->property("controlRingShown").isValid()) {
            look = look->parentItem();
        }
        if (!shape || !look) {
            QSKIP("needs tick-tock-themes with controlRingShown");
        }
        // Where the look leaves the ring to the reel (controlDrawsRing), the
        // reel draws it itself (ReelView's reelTickRing), round itself alone.
        const bool ownRing = look->property("controlDrawsRing").isValid();
        const auto reelRing = [&]() -> QQuickItem * {
            QQuickItem *own = ownRing ? layerItem(u"reelTickRing"_s) : nullptr;
            return own && own->isVisible() && !ring->isVisible() ? own : ring->isVisible() && shape->isVisible() && !own ? shape : nullptr;
        };
        QVERIFY(!ring->isVisible());
        click(polar(55, orbit())); // More
        QVERIFY(get("reel") && !music());
        QVERIFY(reelRing());
        QCOMPARE(reelRing() == shape, !ownRing);
        QQuickItem *disc = layerItem(u"reelDisc"_s);
        QVERIFY(disc);
        const auto apart = [&] {
            QQuickItem *stage = window->contentItem();
            const QPointF centre = disc->mapToItem(stage, QPointF(disc->width() / 2, disc->height() / 2));
            const double rim = QLineF(centre, disc->mapToItem(stage, QPointF(disc->width(), disc->height() / 2))).length();
            QQuickItem *drawn = reelRing();
            if (!drawn) {
                return 1e9;
            }
            const QPointF ringCentre = drawn->mapToItem(stage, QPointF(0, 0));
            const double inner = QLineF(ringCentre, drawn->mapToItem(stage, QPointF(drawn->property("r0").toDouble(), 0))).length();
            return std::max(QLineF(centre, ringCentre).length(), std::abs(rim - inner));
        };
        QTRY_VERIFY2(apart() < 0.1, qPrintable(QString::number(apart())));
        shoot(u"hosted-more-ring"_s);
        // A zoom: they grow as one.
        m_host->setProperty("zoomMs", 300);
        call("zoomBy", 4);
        const double to = m_pie->property("controlZoom").toDouble();
        int frames = 0;
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000 && m_host->property("shownZoom").toDouble() != to) {
            QVERIFY2(apart() < 0.1, qPrintable(u"frame %1: %2"_s.arg(frames).arg(apart())));
            ++frames;
            QTest::qWait(1);
        }
        QVERIFY(frames > 2);
        QTRY_VERIFY2(apart() < 0.1, qPrintable(QString::number(apart())));
        m_host->setProperty("zoomMs", 0);
        call("zoomBy", -4);
        // Back to the music control: the ring stays while the reel fades
        // out, under the music control's own ring fading in; then that alone.
        call("back");
        QVERIFY(music());
        QVERIFY(ring->isVisible());
        QTRY_VERIFY(!ring->isVisible());
        // A player chosen there: the same.
        click(polar(55, orbit()));
        QTest::qWait(200); // the music control has faded out
        QVERIFY(get("reel") && reelRing());
        call("select");
        QVERIFY(music() && ring->isVisible());
        QTRY_VERIFY(!ring->isVisible());
        // Back before the music control had faded out: it fades back in,
        // and the ring goes once it is there.
        click(polar(55, orbit()));
        call("back");
        QVERIFY(music() && ring->isVisible());
        QTRY_VERIFY(!ring->isVisible());
        QTRY_COMPARE(layerItem(u"musicTitle"_s) ? shown(layerItem(u"musicTitle"_s)) : 0.0, 1.0);
        // Closed with the pie from the reel: nothing is left on.
        click(polar(55, orbit()));
        call("dismiss");
        QVERIFY(!ring->isVisible() || !m_pie->property("open").toBool());
        QTRY_COMPARE(look->property("controlRingShown").toBool(), false);
    }

    void itFoldsAwayWithoutAWord()
    {
        // With its motions: the controllers outlive their views, whose
        // bindings would complain (init() fails on that).
        m_window->property("layer").value<QObject *>()->setProperty("motionScale", 0.3);
        open({640, 400}, 9);
        click(polar(0, 110)); // the dial and back
        QTest::qWait(150);
        call("back");
        QTest::qWait(150);
        click(polar(55, orbit())); // the reel, another reel, and back
        m_player->open(8);
        Q_EMIT m_player->playersChanged();
        QTest::qWait(150);
        call("back");
        QTest::qWait(150);
        call("back"); // folds into the pie
        QVERIFY(!controlsOpen());
        QTRY_VERIFY(!get("closing"));
        QTest::qWait(50);
        // Opened again while the last one still folds.
        open();
        call("back");
        QVERIFY(QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, 0)));
        call("dismiss");
        QTRY_VERIFY(!get("closing"));
        QTest::qWait(50);
    }

    void itsOrbitsStayOnScreen()
    {
        // At the top edge: one player, then pills.
        open({640, 100});
        const auto top = [this] {
            return m_host->property("shownCenter").toPointF().y();
        };
        const double alone = top();
        const double ring = music()->property("ringOuter").toDouble();
        QVERIFY2(alone >= ring - 0.01 && alone < ring + 1, qPrintable(u"%1 %2"_s.arg(alone).arg(ring)));
        m_host->setProperty("zoomMs", 200);
        m_player->open(3);
        Q_EMIT m_player->playersChanged();
        QCOMPARE(top(), alone); // it eases there
        const double reach = music()->property("orbitRadius").toDouble() + music()->property("backRadius").toDouble();
        QTRY_VERIFY2(std::abs(top() - std::ceil(reach * 4) / 4) < 0.3, qPrintable(u"%1 %2"_s.arg(top()).arg(reach)));
        QTRY_COMPARE(m_host->property("shownScale").toDouble(), 1.0);
        QTRY_COMPARE(music()->property("center").toPointF().y(), top()); // settled
        shoot(u"hosted-top-edge"_s);
        m_player->open(1);
        Q_EMIT m_player->playersChanged();
        QTRY_VERIFY(std::abs(top() - alone) < 0.3);
        // In a corner, larger: Back and the bead too.
        m_host->setProperty("zoomMs", 0);
        call("dismiss");
        open({1270, 790}, 3);
        call("zoomBy", 3);
        const double z = m_host->property("shownZoom").toDouble();
        QVERIFY(z > 1.1);
        const QPointF c = m_host->property("shownCenter").toPointF();
        const double out = (orbit() * std::sin(M_PI / 3) + 16) * z;
        QVERIFY2(c.x() + out <= 1280.01, qPrintable(QString::number(c.x() + out)));
        QVERIFY(c.y() + (orbit() * std::cos(M_PI / 4) + 16) * z <= 800.01);
        // The pie's own place is untouched.
        call("back");
        QVERIFY(m_pie->property("controlRoom").toRectF().isEmpty());
    }

    void whatIsDrawnIsHitWhileItZooms()
    {
        open({640, 400}, 2);
        m_host->setProperty("zoomMs", 400);
        call("zoomBy", 4);
        QTRY_VERIFY(m_host->property("shownScale").toDouble() > 1.05);
        const QPointF bead = polar(135, orbit());
        at("pointerMoved", bead);
        QCOMPARE(music()->property("aimed").toString(), u"open"_s);
        at("pointerMoved", polar(0, orbit()));
        QCOMPARE(music()->property("aimedPill").toString(), u"p1"_s);
        m_host->setProperty("zoomMs", 0);
    }

    void screenReaders()
    {
        QAccessible::setActive(true);
        open({640, 400}, 2);
        QQuickItem *bead = layerItem(u"musicOpen"_s);
        QVERIFY(bead);
        QAccessibleInterface *i = QAccessible::queryAccessibleInterface(bead);
        QVERIFY(i && i->actionInterface());
        i->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(m_player->calls.constLast(), u"openPlayer"_s);
        for (const QString &stop : {u"Elisa, Playing"_s, u"Firefox, Paused"_s, u"Open Elisa"_s, u"Back"_s, u"Automatic, Playing"_s}) {
            call("stepStop", 1);
            QCOMPARE(music()->property("stopText").toString(), stop);
        }
    }
};

QTEST_MAIN(MusicHostTest)
#include "musichost_test.moc"
