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
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace Qt::StringLiterals;

/// By the names MusicController reads (docs/media-player.md).
class StandIn : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available MEMBER available NOTIFY changed)
    Q_PROPERTY(bool playing MEMBER playing NOTIFY changed)
    Q_PROPERTY(bool responding MEMBER yes NOTIFY changed)
    Q_PROPERTY(QString track MEMBER title NOTIFY changed)
    Q_PROPERTY(QString title MEMBER title NOTIFY changed)
    Q_PROPERTY(QString artist MEMBER artist NOTIFY changed)
    Q_PROPERTY(QUrl cover MEMBER cover NOTIFY coverChanged)
    Q_PROPERTY(QString playerName MEMBER playerName NOTIFY changed)
    Q_PROPERTY(QString playerIcon MEMBER playerIcon NOTIFY changed)
    Q_PROPERTY(qint64 length MEMBER length NOTIFY changed)
    Q_PROPERTY(qint64 position MEMBER position NOTIFY positionChanged)
    Q_PROPERTY(bool hasPosition MEMBER yes NOTIFY changed)
    Q_PROPERTY(int positionInterval MEMBER interval NOTIFY changed)
    Q_PROPERTY(double rate MEMBER rate NOTIFY changed)
    Q_PROPERTY(double volume MEMBER volume NOTIFY changed)
    Q_PROPERTY(bool canSetVolume MEMBER canSetVolume NOTIFY changed)
    Q_PROPERTY(bool shuffle MEMBER shuffle NOTIFY changed)
    Q_PROPERTY(bool hasShuffle MEMBER yes NOTIFY changed)
    Q_PROPERTY(QString loop MEMBER loop NOTIFY changed)
    Q_PROPERTY(bool hasLoop MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canControl MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canPlay MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canPause MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canGoNext MEMBER canGoNext NOTIFY changed)
    Q_PROPERTY(bool canGoPrevious MEMBER yes NOTIFY changed)
    Q_PROPERTY(bool canSeek MEMBER canSeek NOTIFY changed)
    Q_PROPERTY(QVariantList players MEMBER players NOTIFY playersChanged)
    Q_PROPERTY(bool canOpenPlayer MEMBER canOpenPlayer NOTIFY changed)
    Q_PROPERTY(QString followedName MEMBER followedName NOTIFY playersChanged)

public:
    bool available = true, playing = true, yes = true, canSetVolume = true, shuffle = true, canGoNext = true, canSeek = true;
    QString title = u"Paper Lanterns"_s, artist = u"The Quiet Hours"_s, playerName = u"Elisa"_s, playerIcon = u"none"_s, loop = u"off"_s;
    QUrl cover;
    qint64 length = 227000, position = 71000;
    int interval = 0;
    double rate = 1, volume = 0.64;
    QVariantList players;
    QString followedName = u"Elisa"_s;
    bool canOpenPlayer = true;
    StandIn() { open(1); }
    /// Automatic and `n` players, the first of them playing; `chosen` is one of them, or 0 for automatic.
    void open(int n, int chosen = 0)
    {
        static const struct { const char *name, *icon, *title; } all[] = {
            {"Elisa", "tt-music", "Paper Lanterns"}, {"Firefox", "tt-browser", "Northbound"}, {"Phone", "tt-phone", "Two Rivers"},
            {"Videos", "tt-tv", "Harbor Nights"}, {"Podcasts", "tt-headphones", "Episode 4"}, {"Radio", "tt-cast", "Evening"}, {"Cloud", "tt-cloud", "Drift"},
            {"Extra 1", "tt-music", ""}, {"Extra 2", "tt-music", ""}};
        players = {QVariantMap{{u"id"_s, QString()}, {u"automatic"_s, true}, {u"name"_s, u"Choose player automatically"_s}, {u"status"_s, u"playing"_s}, {u"current"_s, chosen == 0}}};
        for (int i = 1; i <= n; ++i) {
            const auto &p = all[i - 1];
            players << QVariantMap{{u"id"_s, u"p%1"_s.arg(i)}, {u"automatic"_s, false}, {u"name"_s, QString::fromLatin1(p.name)}, {u"icon"_s, QString::fromLatin1(p.icon)},
                                   {u"title"_s, QString::fromLatin1(p.title)}, {u"status"_s, i == 1 ? u"playing"_s : u"paused"_s}, {u"current"_s, chosen == i}};
        }
    }
    QStringList calls;

    Q_INVOKABLE bool playPause() { calls << u"playPause"_s; return true; }
    Q_INVOKABLE bool next() { calls << u"next"_s; return true; }
    Q_INVOKABLE bool previous() { calls << u"previous"_s; return true; }
    Q_INVOKABLE bool seekTo(qint64 ms) { calls << u"seekTo %1"_s.arg(ms); return true; }
    Q_INVOKABLE bool setVolume(double v) { calls << u"setVolume %1"_s.arg(v); return true; }
    Q_INVOKABLE bool setShuffle(bool on) { calls << u"setShuffle %1"_s.arg(on); return true; }
    Q_INVOKABLE bool setLoop(const QString &l) { calls << u"setLoop "_s + l; return true; }
    Q_INVOKABLE bool openPlayer() { calls << u"openPlayer"_s; return true; }
    Q_INVOKABLE bool choose(const QString &id) { calls << u"choose "_s + id; return true; }
    Q_INVOKABLE void refresh() { }

Q_SIGNALS:
    void changed();
    void coverChanged();
    void positionChanged();
    void playersChanged();
    void requestFailed(const QString &action);
};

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
        for (QQuickItem *c : m_window->rootObject()->property("view").value<QQuickItem *>()->childItems()) {
            if (c->objectName() == "musicPill"_L1) {
                out << c;
            }
        }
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
        // Every name is there, a piece for each letter along the arc.
        open(2);
        int letters = 0;
        for (QQuickItem *c : pills().at(1)->childItems()) {
            letters += c->property("modelData").isValid() ? 1 : 0;
        }
        QCOMPARE(letters, 5); // Elisa
        open(1);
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
