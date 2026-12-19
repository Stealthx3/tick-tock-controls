// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control's view on a stand-in player: it draws without a warning,
// its knob and slices are where the pointer finds them, and a screen reader
// sees its parts. With TICKTOCK_RENDERER_SNAPSHOT=<folder> it also saves
// pictures of its states (QT_SCALE_FACTOR=1.25 for another scale).

#include <QAccessible>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QLinearGradient>
#include <QPainter>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QRegularExpression>
#include <QSGRendererInterface>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "standinplayer.h"
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

using namespace Qt::StringLiterals;

/// By the names MusicController reads (docs/media-player.md).
class MusicViewTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    StandIn m_player;
    std::unique_ptr<QQuickView> m_window;
    QObject *m_music = nullptr;

    QString art()
    {
        // The mock-up's cover: a sunset of two discs.
        QImage image(600, 600, QImage::Format_RGB32);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0, 0, 600, 600);
        g.setColorAt(0, QColor(u"#e0563f"_s));
        g.setColorAt(1, QColor(u"#5b2a6e"_s));
        p.fillRect(image.rect(), g);
        p.setPen(Qt::NoPen);
        QColor sun(u"#f2b05e"_s);
        sun.setAlphaF(0.85f);
        p.setBrush(sun);
        p.drawEllipse(QPointF(390, 195), 108, 108);
        sun.setAlphaF(0.35f);
        p.setBrush(sun);
        p.drawEllipse(QPointF(180, 405), 180, 180);
        p.end();
        const QString file = m_dir.filePath(u"cover.png"_s);
        image.save(file);
        return file;
    }
    void call(const char *method, double angle, double radius)
    {
        const double a = angle * M_PI / 180;
        QVERIFY(QMetaObject::invokeMethod(m_music, method, qreal(210 + radius * std::sin(a)), qreal(215 - radius * std::cos(a))));
    }
    void changed()
    {
        Q_EMIT m_player.changed();
        Q_EMIT m_player.positionChanged();
    }
    QQuickItem *named(const QString &name, QQuickItem *in = nullptr)
    {
        in = in ? in : m_window->rootObject();
        for (QQuickItem *c : in->childItems()) {
            if (c->objectName() == name) {
                return c;
            }
            if (QQuickItem *found = named(name, c)) {
                return found;
            }
        }
        return nullptr;
    }
    /// The pills drawn now, from left to right.
    QList<QQuickItem *> pills()
    {
        QList<QQuickItem *> out;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            for (QQuickItem *c : item->childItems()) {
                if (c->objectName() == "musicPill"_L1) {
                    out << c;
                }
                look(c);
            }
        };
        look(m_window->rootObject()->property("view").value<QQuickItem *>());
        std::sort(out.begin(), out.end(), [](QQuickItem *a, QQuickItem *b) {
            return a->property("from").toDouble() < b->property("from").toDouble();
        });
        return out;
    }

    void shoot(const QString &name)
    {
        const QString dir = qEnvironmentVariable("TICKTOCK_RENDERER_SNAPSHOT");
        if (dir.isEmpty()) {
            return;
        }
        QTest::qWait(500); // the highlights have run
        const QImage shot = m_window->grabWindow();
        QVERIFY(!shot.isNull());
        QVERIFY(shot.save(dir + u'/' + name + u'@' + QString::number(m_window->devicePixelRatio()) + ".png"_L1));
    }

private Q_SLOTS:
    void init()
    {
        // Anything the control's QML complains about.
        QTest::failOnWarning(QRegularExpression(u"org/ticktock/controls/"_s));
    }
    void initTestCase()
    {
        m_player.cover = QUrl::fromLocalFile(art());
        m_window = std::make_unique<QQuickView>();
        m_window->engine()->addImportPath(QStringLiteral(QML_IMPORT_DIR));
        for (const QString &dir : QStringLiteral(EXTRA_QML_DIRS).split(u':', Qt::SkipEmptyParts)) {
            m_window->engine()->addImportPath(dir);
        }
        m_window->setInitialProperties({{u"source"_s, QVariant::fromValue<QObject *>(&m_player)}});
        QFile f(m_dir.filePath(u"Stage.qml"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("import QtQuick\nimport org.ticktock.controls\nimport org.ticktock.themes\n"
                "Rectangle {\n id: stage; width: 420; height: 450\n required property QtObject source\n property alias music: music\n property alias view: view\n"
                " gradient: Gradient { GradientStop { position: 0; color: '#16303a' } GradientStop { position: 0.5; color: '#1c2533' } GradientStop { position: 1; color: '#2b2230' } }\n"
                " MusicController { id: music; source: stage.source }\n"
                " MusicView { id: view; anchors.fill: parent; music: music }\n}\n");
        f.close();
        m_window->setSource(QUrl::fromLocalFile(f.fileName()));
        QVERIFY2(m_window->rootObject(), qPrintable(m_window->errors().isEmpty() ? QString() : m_window->errors().constFirst().toString()));
        m_music = m_window->rootObject()->property("music").value<QObject *>();
        QVERIFY(QMetaObject::invokeMethod(m_music, "setGeometry", QPointF(210, 215), 150.0, 1.0));
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
        QTest::qWait(700); // the cover loads, Back arrives
    }

    void itDraws()
    {
        QCOMPARE(named(u"musicTitle"_s)->property("text").toString(), u"Paper Lanterns"_s);
        QCOMPARE(named(u"musicTime"_s)->property("text").toString(), u"1:11 / 3:47"_s);
        // The knob on the ring, at the song's share of the turn.
        const QQuickItem *knob = named(u"musicKnob"_s);
        const QPointF at = knob->mapToScene(QPointF(knob->width() / 2, knob->height() / 2)) - QPointF(210, 215);
        const double angle = std::fmod(std::atan2(at.x(), -at.y()) * 180 / M_PI + 360, 360);
        QVERIFY2(std::abs(angle - 71.0 / 227 * 360) < 0.5, qPrintable(QString::number(angle)));
        QVERIFY(std::abs(std::hypot(at.x(), at.y()) - 161.5) < 0.5);
        // The cover is there, with or without a GPU: its sun, top right.
        const QImage shot = m_window->grabWindow();
        const double by = m_window->devicePixelRatio();
        const QColor sun = shot.pixelColor(int((210 + 27) * by), int((215 - 32) * by));
        QVERIFY2(sun.red() > 200 && sun.green() > 130 && sun.blue() < 130, qPrintable(sun.name()));
        shoot(u"playing"_s);
    }

    // The Volume slice's picture follows the volume, at Plasma's steps.
    void theVolumeGlyphFollowsTheVolume()
    {
        const double before = m_player.volume;
        QQuickItem *view = m_window->rootObject()->property("view").value<QQuickItem *>();
        for (const auto &[volume, glyph] : {std::pair{0.0, "tt-mute"}, {0.2, "tt-volume-low"}, {0.5, "tt-volume"}, {0.75, "tt-volume"}, {0.9, "tt-volume-high"}}) {
            m_player.volume = volume;
            changed();
            QVariant look;
            QVERIFY(QMetaObject::invokeMethod(view, "look", Q_RETURN_ARG(QVariant, look), Q_ARG(QVariant, u"volume"_s)));
            QCOMPARE(look.value<QJSValue>().property(u"glyph"_s).toString(), QLatin1String(glyph));
        }
        m_player.volume = before;
        changed();
    }

    void aimedAndPaused()
    {
        call("pointerMoved", 0, 120);
        QCOMPARE(m_music->property("aimed").toString(), u"volume"_s);
        shoot(u"volume-aimed"_s);
        call("pointerMoved", 90, 120);
        m_player.playing = false;
        m_player.loop = u"track"_s;
        changed();
        QTRY_COMPARE(named(u"musicMark"_s)->opacity(), 1.0); // the mark stays while paused
        shoot(u"paused-next-aimed"_s);
        call("pointerMoved", 120, 161);
        QCOMPARE(m_music->property("aimed").toString(), u"ring"_s);
        shoot(u"ring-aimed"_s);
        m_player.playing = true;
        m_player.loop = u"off"_s;
        changed();
        call("pointerMoved", 0, 300);
        QTRY_COMPARE(named(u"musicMark"_s)->opacity(), 0.0);
        call("pointerMoved", 0, 10);
        QTRY_COMPARE(named(u"musicMark"_s)->opacity(), 1.0); // and shows when aimed
        call("pointerMoved", 0, 300);
    }

    void playersAsPills()
    {
        QVERIFY(pills().isEmpty()); // one player
        shoot(u"players-1"_s);
        const auto open = [this](int n, int chosen = 0) {
            m_player.open(n, chosen);
            Q_EMIT m_player.playersChanged();
            QTest::qWait(600); // eased
        };
        open(2);
        QCOMPARE(pills().size(), 3);
        QCOMPARE(pills().at(0)->property("shown").toString(), u"Automatic"_s);
        QCOMPARE(pills().at(1)->property("shown").toString(), u"Elisa"_s);
        QCOMPARE(pills().at(2)->property("shown").toString(), u"Firefox"_s);
        shoot(u"players-2"_s);
        open(3, 2);
        QStringList shown;
        for (QQuickItem *p : pills()) {
            shown << p->property("shown").toString();
        }
        QCOMPARE(shown.mid(1), (QStringList{u"Elisa"_s, u"Firefox"_s, u"Phone"_s}));
        QVERIFY2(shown.at(0) == u"Auto"_s || shown.at(0).isEmpty(), qPrintable(shown.at(0))); // each on its own
        // The hub names the one aimed at.
        const double orbit = m_music->property("orbitRadius").toDouble();
        const QQuickItem *phone = pills().at(3);
        call("pointerMoved", (phone->property("from").toDouble() + phone->property("to").toDouble()) / 2, orbit);
        QCOMPARE(m_music->property("aimed").toString(), u"pill"_s);
        QCOMPARE(named(u"musicTitle"_s)->property("text").toString(), u"Phone"_s);
        QCOMPARE(named(u"musicTime"_s)->property("text").toString(), u"Paused"_s);
        shoot(u"players-3"_s);
        m_player.calls.clear();
        call("pointerPressed", 50, orbit);
        call("pointerReleased", 50, orbit);
        QCOMPARE(m_player.calls, QStringList{u"choose p3"_s});
        call("pointerMoved", 180, 300);
        QCOMPARE(named(u"musicTitle"_s)->property("text").toString(), u"Paper Lanterns"_s);
        open(7);
        QCOMPARE(pills().size(), 8);
        QVERIFY(pills().at(4)->property("shown").toString().isEmpty()); // the glyph alone
        shoot(u"players-7"_s);
        open(9);
        QCOMPARE(pills().size(), 8);
        QCOMPARE(pills().last()->property("name").toString(), u"More"_s);
        QSignalSpy more(m_music, SIGNAL(morePlayersRequested()));
        call("pointerPressed", 55, orbit);
        call("pointerReleased", 55, orbit);
        QCOMPARE(more.count(), 1);
        shoot(u"players-9"_s);
        // Screen readers: the full name, and which is chosen.
        QAccessible::setActive(true);
        QAccessibleInterface *first = QAccessible::queryAccessibleInterface(pills().first());
        QVERIFY(first);
        QCOMPARE(first->role(), QAccessible::RadioButton);
        QCOMPARE(first->text(QAccessible::Name), u"Automatic"_s);
        QVERIFY(first->state().checked);
        call("pointerMoved", 180, 300);
        open(1);
        QVERIFY(pills().isEmpty());
        // The bead opposite Back.
        call("pointerMoved", 135, orbit);
        QCOMPARE(m_music->property("aimed").toString(), u"open"_s);
        QVERIFY(named(u"musicTitle"_s)->property("text").toString().startsWith(u"Open "_s));
        shoot(u"open-aimed"_s);
        m_player.calls.clear();
        call("pointerPressed", 135, orbit);
        call("pointerReleased", 135, orbit);
        QCOMPARE(m_player.calls, QStringList{u"openPlayer"_s});
        QQuickItem *bead = named(u"musicOpen"_s);
        QAccessibleInterface *button = QAccessible::queryAccessibleInterface(bead);
        QVERIFY(button);
        QCOMPARE(button->text(QAccessible::Name), u"Open Elisa"_s);
        QVERIFY(!button->state().disabled);
        m_player.canOpenPlayer = false; // a phone
        Q_EMIT m_player.changed();
        QVERIFY(bead->opacity() < 0.5 && button->state().disabled);
        QVERIFY(m_music->property("aimed").toString().isEmpty());
        call("pointerMoved", 180, 300);
        shoot(u"open-dimmed"_s);
        m_player.canOpenPlayer = true;
        Q_EMIT m_player.changed();
        // A phone's player: KDE Connect's app, by its name.
        Q_EMIT m_player.playerOpened(); // the press above is answered
        m_player.playerName = u"Songs - Phone"_s;
        m_player.openName = u"KDE Connect"_s;
        Q_EMIT m_player.changed();
        call("pointerMoved", 135, orbit);
        QCOMPARE(m_music->property("aimed").toString(), u"open"_s);
        QCOMPARE(named(u"musicTitle"_s)->property("text").toString(), u"Open KDE Connect"_s);
        QCOMPARE(button->text(QAccessible::Name), u"Open KDE Connect"_s);
        QCOMPARE(bead->property("glyph").toString(), u"tt-open"_s);
        QVERIFY(QMetaObject::invokeMethod(m_music, "openPlayer"));
        Q_EMIT m_player.requestFailed(u"openPlayer"_s);
        QCOMPARE(named(u"musicTitle"_s)->property("text").toString(), u"KDE Connect did not open"_s);
        QVERIFY(QMetaObject::invokeMethod(m_music, "openPlayer")); // takes the notice away
        Q_EMIT m_player.playerOpened();
        call("pointerMoved", 180, 300);
        m_player.playerName = u"Elisa"_s;
        m_player.openName.clear();
        Q_EMIT m_player.changed();
        // Every name is there, a piece for each letter along the arc.
        open(2);
        int letters = 0;
        for (QQuickItem *c : pills().at(1)->childItems()) {
            letters += c->property("modelData").isValid() ? 1 : 0;
        }
        QCOMPARE(letters, 5); // Elisa
        open(1);
    }

    /// The shown ThemeIcon of a pill, or null.
    static QQuickItem *iconOf(QQuickItem *in)
    {
        for (QQuickItem *c : in->childItems()) {
            if (QByteArrayView(c->metaObject()->className()).startsWith("ThemeIcon") && c->isVisible() && c->property("valid").toBool()) {
                return c;
            }
            if (QQuickItem *found = iconOf(c)) {
                return found;
            }
        }
        return nullptr;
    }

    void aPhonesPill()
    {
        // An icon theme of its own, with KDE Connect's icon and one more: the
        // pill draws KDE Connect's, with a name that fits and one that doesn't.
        const QStringList paths = QIcon::themeSearchPaths();
        const QString theme = QIcon::themeName();
        const QString icons = m_dir.filePath(u"icons"_s);
        QVERIFY(QDir().mkpath(icons + u"/phone/apps"_s));
        const auto write = [](const QString &file, const QByteArray &text) {
            QFile f(file);
            return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
        };
        QVERIFY(write(icons + u"/phone/index.theme"_s, "[Icon Theme]\nName=phone\nDirectories=apps\n[apps]\nSize=32\nMinSize=8\nMaxSize=256\nType=Scalable\n"));
        QImage mark(32, 32, QImage::Format_ARGB32);
        mark.fill(QColor(u"#1565c0"_s)); // a color of its own: not tinted
        QVERIFY(mark.save(icons + u"/phone/apps/kdeconnect.png"_s));
        QIcon::setThemeSearchPaths(QStringList{icons} + paths);
        QIcon::setThemeName(u"phone"_s);
        QAccessible::setActive(true);
        for (const auto &[name, fits] : {std::pair(u"Hi - Phone"_s, true), std::pair(u"Songs of the Evening - Phone"_s, false)}) {
            for (const int chosen : {0, 2}) {
                m_player.open(2, chosen);
                QVariantMap phone = m_player.players.at(2).toMap();
                phone.insert({{u"name"_s, name}, {u"icon"_s, u"kdeconnect"_s}, {u"through"_s, u"KDE Connect"_s}, {u"shortName"_s, u"Phone"_s}, {u"status"_s, u"playing"_s}});
                m_player.players[2] = phone;
                Q_EMIT m_player.playersChanged();
                QTest::qWait(600); // eased
                QQuickItem *pill = pills().at(2);
                QCOMPARE(pill->property("shown").toString(), fits ? name : u"Phone"_s);
                QCOMPARE(pill->property("chosen").toBool(), chosen == 2);
                QQuickItem *icon = iconOf(pill);
                QVERIFY(icon);
                QCOMPARE(icon->property("name").toString(), u"kdeconnect"_s);
                const QPointF at = icon->mapToScene(QPointF(icon->width() / 2, icon->height() / 2));
                const double by = m_window->devicePixelRatio();
                const QColor drawn = m_window->grabWindow().pixelColor(int(at.x() * by), int(at.y() * by));
                QVERIFY2(drawn.blue() > 150 && drawn.red() < 80, qPrintable(drawn.name()));
                const QAccessibleInterface *a = QAccessible::queryAccessibleInterface(pill);
                QVERIFY(a);
                QCOMPARE(a->text(QAccessible::Name), name);
                QCOMPARE(a->text(QAccessible::Description), chosen == 2 ? u"Through KDE Connect"_s : u"Playing through KDE Connect"_s);
            }
        }
        QIcon::setThemeSearchPaths(paths);
        QIcon::setThemeName(theme);
        m_player.open(1);
        Q_EMIT m_player.playersChanged();
        QTest::qWait(600);
    }

    void aPhonesName()
    {
        const auto phones = [this](int players, const QStringList &names, const QString &shortName) {
            m_player.open(players);
            for (int i = 0; i < names.size(); ++i) { // the last ones
                QVariant &p = m_player.players[players - names.size() + 1 + i];
                QVariantMap m = p.toMap();
                m.insert({{u"name"_s, names.at(i)}, {u"icon"_s, u"kdeconnect"_s}, {u"through"_s, u"KDE Connect"_s}, {u"shortName"_s, shortName}});
                p = m;
            }
            Q_EMIT m_player.playersChanged();
            QTest::qWait(600); // eased
        };
        const auto shown = [this](int i) {
            return pills().at(i)->property("shown").toString();
        };
        phones(2, {u"Hi - Phone"_s}, u"Phone"_s);
        QCOMPARE(shown(2), u"Hi - Phone"_s);
        phones(2, {u"Songs of the Evening - Phone"_s}, u"Phone"_s);
        QCOMPARE(shown(2), u"Phone"_s);
        // A long name is cut short, with five letters or more.
        phones(2, {u"Songs - Tablet on the Kitchen Counter"_s}, u"Tablet on the Kitchen Counter"_s);
        QVERIFY2(shown(2).startsWith(u"Table"_s) && shown(2).endsWith(u"…"_s), qPrintable(shown(2)));
        // No room for five letters: the glyph alone.
        phones(7, {u"Songs - Tablet on the Kitchen Counter"_s}, u"Tablet on the Kitchen Counter"_s);
        QCOMPARE(shown(7), QString());
        // An app's own long name is not cut.
        phones(2, {}, {});
        QVariantMap app = m_player.players.at(2).toMap();
        app.insert(u"name"_s, u"A Player With a Long Name"_s);
        m_player.players[2] = app;
        Q_EMIT m_player.playersChanged();
        QTest::qWait(600);
        QCOMPARE(shown(2), QString());
        // Two players on one phone: the hub has their full names.
        phones(3, {u"Songs - Phone"_s, u"Talks - Phone"_s}, u"Phone"_s);
        QCOMPARE(shown(2), u"Phone"_s);
        QCOMPARE(shown(3), u"Phone"_s);
        for (const auto &[i, name] : {std::pair(2, u"Songs - Phone"_s), std::pair(3, u"Talks - Phone"_s)}) {
            const QQuickItem *pill = pills().at(i);
            call("pointerMoved", (pill->property("from").toDouble() + pill->property("to").toDouble()) / 2, m_music->property("orbitRadius").toDouble());
            QCOMPARE(named(u"musicTitle"_s)->property("text").toString(), name);
            QVERIFY(!named(u"musicTitle"_s)->property("truncated").toBool());
        }
        call("pointerMoved", 180, 300);
        phones(1, {}, {});
    }

    void longNamesAndNoCover()
    {
        const QString title = std::exchange(m_player.title, u"A Very Long Song Title That Never Seems to End"_s);
        const QString artist = std::exchange(m_player.artist, u"An Equally Long Orchestra Name and Friends"_s);
        changed();
        QVERIFY(named(u"musicTitle"_s)->property("truncated").toBool());
        shoot(u"long-names"_s);
        m_player.title = title;
        m_player.artist = artist;
        const QUrl cover = std::exchange(m_player.cover, QUrl());
        m_player.canSeek = m_player.canSetVolume = m_player.canGoNext = false;
        Q_EMIT m_player.coverChanged();
        changed();
        shoot(u"no-cover-dimmed"_s);
        m_player.cover = cover;
        m_player.canSeek = m_player.canSetVolume = m_player.canGoNext = true;
        Q_EMIT m_player.coverChanged();
        changed();
    }

    // The maintainer, 2026-12-18: on the GPU, Qt's curve renderer drew the
    // Volume slice (the one across 12 o'clock) garbled. Each slice, drawn as
    // it is, matches the same slice drawn by the geometry renderer, at three
    // sizes, everywhere but within a few pixels of its edges. The run in a
    // headless KWin (e2e.music-slices) draws with OpenGL; this one may not.
    void slicesKeepTheirShape()
    {
        QQuickItem *view = m_window->rootObject()->property("view").value<QQuickItem *>();
        QList<QQuickItem *> slices;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            for (QQuickItem *c : item->childItems()) {
                if (c->objectName().startsWith("musicSlice-"_L1)) {
                    slices << c;
                }
                look(c);
            }
        };
        look(view);
        QVERIFY(slices.size() >= 5);
        // Paused: the knob stays where it is between the two pictures.
        m_player.playing = false;
        changed();
        const auto api = m_window->rendererInterface()->graphicsApi();
        qInfo("graphics: %d (OpenGL is %d)", int(api), int(QSGRendererInterface::OpenGL));
        if (qEnvironmentVariableIsSet("TICKTOCK_TEST_NEEDS_GPU_API")) {
            QVERIFY2(api == QSGRendererInterface::OpenGL || api == QSGRendererInterface::Vulkan, "the curve renderer needs OpenGL or Vulkan here");
        }
        const auto drawnWith = [&](int type) {
            for (QQuickItem *s : std::as_const(slices)) {
                s->setProperty("rendererType", type);
            }
            QTest::qWait(300);
            return m_window->grabWindow();
        };
        struct Size {
            double side, radius, zoom;
        };
        QStringList failed;
        for (const Size &size : {Size{450, 150, 1}, Size{450, 120, 1.25}, Size{450, 100, 1}, Size{560, 200, 1.5}, Size{700, 260, 1.5}, Size{900, 330, 2}}) {
            m_window->rootObject()->setSize(QSizeF(size.side, size.side));
            m_window->resize(int(size.side), int(size.side));
            const QPointF c(size.side / 2, size.side / 2);
            QVERIFY(QMetaObject::invokeMethod(m_music, "setGeometry", c, size.radius, size.zoom));
            QTest::qWait(400);
            const QImage curve = drawnWith(4);    // Shape.CurveRenderer
            const QImage geometry = drawnWith(1); // Shape.GeometryRenderer
            drawnWith(4);
            QCOMPARE(curve.size(), geometry.size());
            const double by = m_window->devicePixelRatio();
            // Every edge of every slice, as (angle) lines and (radius) circles.
            QList<double> edges;
            double inner = 0, outer = 0;
            for (QQuickItem *s : std::as_const(slices)) {
                const double gap = s->property("gap").toDouble();
                edges << s->property("from").toDouble() + gap << s->property("to").toDouble() - gap;
                inner = s->property("inner").toDouble();
                outer = s->property("radius").toDouble();
            }
            int wrong = 0;
            QString first;
            const double margin = 4 * size.zoom;
            for (int y = 0; y < curve.height(); y += 3) {
                for (int x = 0; x < curve.width(); x += 3) {
                    const QPointF p = QPointF(x, y) / by - c;
                    const double d = std::hypot(p.x(), p.y());
                    // Off the circles: the rim, the "on" edge 4 px inside it, the hole.
                    if (d > outer + 30 * size.zoom || std::abs(d - outer) < margin || std::abs(d - (outer - 4 * size.zoom)) < margin
                        || std::abs(d - inner) < margin) {
                        continue;
                    }
                    const double angle = std::fmod(std::atan2(p.x(), -p.y()) * 180 / M_PI + 360, 360);
                    const bool nearEdge = std::any_of(edges.cbegin(), edges.cend(), [&](double e) {
                        const double off = std::abs(std::remainder(angle - e, 360.0)) * M_PI / 180 * d;
                        return off < margin;
                    });
                    if (nearEdge) {
                        continue;
                    }
                    const QColor a = curve.pixelColor(x, y), b = geometry.pixelColor(x, y);
                    if (std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())}) > 12) {
                        if (wrong++ == 0) {
                            first = u"%1,%2 (%3 px out, at %4°): %5, not %6"_s.arg(x).arg(y).arg(d, 0, 'f', 1).arg(angle, 0, 'f', 1).arg(a.name(), b.name());
                        }
                    }
                }
            }
            if (const QString dir = qEnvironmentVariable("TICKTOCK_RENDERER_SNAPSHOT"); !dir.isEmpty()) {
                const QString tag = u"slices-r%1@%2"_s.arg(size.radius).arg(by);
                QVERIFY(curve.save(dir + u'/' + tag + u"-curve.png"_s));
                QVERIFY(geometry.save(dir + u'/' + tag + u"-geometry.png"_s));
            }
            if (wrong > 0) {
                failed << u"radius %1: %2 points differ; the first %3"_s.arg(size.radius).arg(wrong).arg(first);
            }
        }
        m_window->rootObject()->setSize(QSizeF(420, 450));
        m_window->resize(420, 450);
        QVERIFY(QMetaObject::invokeMethod(m_music, "setGeometry", QPointF(210, 215), 150.0, 1.0));
        m_player.playing = true;
        changed();
        QTest::qWait(300);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.join(u"; "_s)));
    }

    void screenReadersSeeIt()
    {
        QAccessible::setActive(true);
        QAccessibleInterface *root = QAccessible::queryAccessibleInterface(m_window->rootObject()->property("view").value<QObject *>());
        QVERIFY(root);
        QCOMPARE(root->role(), QAccessible::Grouping);
        QCOMPARE(root->text(QAccessible::Description), u"Paper Lanterns, The Quiet Hours"_s);
        QStringList names;
        QAccessibleInterface *slider = nullptr, *shuffle = nullptr;
        for (int i = 0; i < root->childCount(); ++i) {
            QAccessibleInterface *c = root->child(i);
            if (c->role() == QAccessible::Slider) {
                slider = c;
            } else if (c->text(QAccessible::Name) == u"Shuffle"_s) {
                shuffle = c;
            }
            names << c->text(QAccessible::Name);
        }
        for (const QString &name : {u"Pause"_s, u"Volume"_s, u"Next song"_s, u"Previous song"_s, u"Shuffle"_s, u"Repeat"_s, u"Position"_s, u"Back"_s}) {
            QVERIFY2(names.contains(name), qPrintable(name + u" in "_s + names.join(u", "_s)));
        }
        QVERIFY(slider && slider->valueInterface());
        QCOMPARE(slider->text(QAccessible::Description), u"1:11 / 3:47"_s);
        QCOMPARE(slider->valueInterface()->currentValue().toInt(), 71);
        QCOMPARE(slider->valueInterface()->maximumValue().toInt(), 227);
        QVERIFY(shuffle && shuffle->state().checked);
        m_player.calls.clear();
        shuffle->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(m_player.calls, QStringList{u"setShuffle 0"_s});
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (const QString icons = qEnvironmentVariable("TICKTOCK_TEST_ICONS"); !icons.isEmpty()) {
        QIcon::setThemeSearchPaths(QStringList{icons} + QIcon::themeSearchPaths());
        QIcon::setThemeName(u"hicolor"_s);
        qInfo("glyphs: %s", QIcon::hasThemeIcon(u"tt-next"_s) ? "found" : "missing");
    }
    MusicViewTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "musicview_test.moc"
