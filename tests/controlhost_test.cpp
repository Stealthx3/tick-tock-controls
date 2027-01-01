// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// ControlHost with the real pie engine (tick-tock-pie-engine's PieController,
// menu format version 2): the dial bound to output volume turns from every
// input the input layer sends, flip slices follow their bindings, and long
// menus open as the A to Z reel in place of the engine's list. The calls are
// the ones PieInputArea makes (tick-tock-input), by name.

#include <QGuiApplication>
#include <QAccessible>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QPointer>
#include <QRegularExpression>
#include <QKeyEvent>
#include <QLibraryInfo>
#include <QVersionNumber>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPointingDevice>
#include <QWheelEvent>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlListReference>
#include <QMetaEnum>
#include <QColor>
#include <QLineF>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QImage>
#include <QHash>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace
{
const char *menu = R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"quick","label":"Quick","items":[
  {"id":"volume","label":"Volume","control":{"type":"dial","binding":"output-volume"}},
  {"id":"mute","label":"Mute","control":{"type":"flip","binding":"output-mute"}},
  {"id":"wifi","label":"Wi-Fi","control":{"type":"flip","binding":"wifi"}},
  {"id":"long","label":"Contacts","items":[
    {"id":"c0","label":"Zoe","action":{"type":"call"}},{"id":"c1","label":"ana","action":{"type":"call"}},
    {"id":"c2","label":"Ben","action":{"type":"call"}},{"id":"c3","label":"Bea","action":{"type":"call"}},
    {"id":"c4","label":"Cam","action":{"type":"call"}},{"id":"c5","label":"Dana","action":{"type":"call"}},
    {"id":"c6","label":"Eli","action":{"type":"call"}},{"id":"c7","label":"Farah","action":{"type":"call"}},
    {"id":"c8","label":"Kim","action":{"type":"call"}},{"id":"c9","label":"Mona","action":{"type":"call"}}]},
  {"id":"timer","label":"Timer","control":{"type":"detent-dial","binding":"timer"}},
  {"id":"trash","label":"Delete","control":{"type":"pull"},"action":{"type":"file.delete"}},
  {"id":"accent","label":"Accent","control":{"type":"color-wheel","binding":"accent"}},
  {"id":"night","label":"Night light","control":{"type":"hub-pad","binding":"night-light"}}
]}})";

QVariantMap newest(QObject *pie)
{
    const QVariantList levels = pie->property("levels").toList();
    return levels.isEmpty() ? QVariantMap() : levels.last().toMap();
}

/// The newest level's turn as drawn: levels[].rotation, plus the engine's
/// ringTurn when it turns the ring by a transform (pie-engine#117; an older
/// engine has no such properties).
double newestTurn(QObject *pie)
{
    const QVariantList levels = pie->property("levels").toList();
    if (levels.isEmpty()) {
        return 0;
    }
    double turn = levels.last().toMap().value(QStringLiteral("rotation")).toDouble();
    if (pie->property("ringTurnTransform").toBool() && pie->property("ringTurnLevel").toInt() == levels.size() - 1) {
        turn += pie->property("ringTurn").toDouble();
    }
    return turn;
}

QPointF sliceCentre(QObject *pie, int index)
{
    const QVariantMap lv = newest(pie);
    const QVariantMap s = lv.value(QStringLiteral("slices")).toList().at(index).toMap();
    const double a = (s.value(QStringLiteral("center")).toDouble() - 90) * M_PI / 180;
    const double r = (lv.value(QStringLiteral("innerRadius")).toDouble() + lv.value(QStringLiteral("radius")).toDouble()) / 2;
    return {lv.value(QStringLiteral("x")).toDouble() + r * std::cos(a), lv.value(QStringLiteral("y")).toDouble() + r * std::sin(a)};
}
/// The point `d` from the newest level's centre along slice `index`'s direction.
QPointF alongSlice(QObject *pie, int index, double d)
{
    const QVariantMap lv = newest(pie);
    const QVariantMap s = lv.value(QStringLiteral("slices")).toList().at(index).toMap();
    const double a = (s.value(QStringLiteral("center")).toDouble() - 90) * M_PI / 180;
    return {lv.value(QStringLiteral("x")).toDouble() + d * std::cos(a), lv.value(QStringLiteral("y")).toDouble() + d * std::sin(a)};
}
} // namespace

/// A pie engine whose open control has a zoom of its own
/// (PieController.separateControlZoom), as far as ControlHost uses one. It
/// counts the reads of `levels`, which with a long reel are slow.
class OwnZoomPie : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool controlsAvailable MEMBER controlsAvailable)
    Q_PROPERTY(bool open MEMBER open)
    Q_PROPERTY(bool controlActive MEMBER controlActive)
    Q_PROPERTY(QRectF screen MEMBER screen)
    Q_PROPERTY(double zoom MEMBER zoom)
    Q_PROPERTY(QVariantList levels READ levels)
    Q_PROPERTY(bool separateControlZoom MEMBER separateControlZoom)
    Q_PROPERTY(double controlZoom MEMBER controlZoom NOTIFY controlGeometryChanged)
    Q_PROPERTY(double controlHubRadius MEMBER controlHubRadius NOTIFY controlGeometryChanged)
    Q_PROPERTY(double controlRadius MEMBER controlRadius NOTIFY controlGeometryChanged)
    Q_PROPERTY(QPointF controlCenter MEMBER controlCenter NOTIFY controlGeometryChanged)

public:
    QVariantList levels() const
    {
        ++levelReads;
        QVariantList slices;
        for (int i = 0; i < 240; ++i) {
            slices << QVariantMap{{QStringLiteral("label"), QStringLiteral("App %1").arg(i)}, {QStringLiteral("enabled"), true}, {QStringLiteral("index"), i}};
        }
        // The level stays at the pie's zoom.
        return {QVariantMap{{QStringLiteral("form"), 4}, {QStringLiteral("path"), QStringList{QStringLiteral("apps")}}, {QStringLiteral("label"), QStringLiteral("Apps")},
                            {QStringLiteral("slices"), slices}, {QStringLiteral("x"), 640.0}, {QStringLiteral("y"), 400.0}, {QStringLiteral("radius"), 150.0},
                            {QStringLiteral("hubRadius"), 48.0}}};
    }
    bool controlsAvailable = false, open = true, controlActive = true, separateControlZoom = false;
    QRectF screen{0, 0, 1280, 800};
    double zoom = 1, controlZoom = 1.5, controlHubRadius = 72, controlRadius = 225;
    QPointF controlCenter{640, 400};
    mutable int levelReads = 0;

Q_SIGNALS:
    void changed();
    void controlGeometryChanged();
    void toggled(const QStringList &path, bool checked, const QString &binding, const QString &actionType, const QVariantMap &actionArgs);
};

class ControlHostTest : public QObject
{
    Q_OBJECT

    QQmlEngine engine;
    std::unique_ptr<QObject> root;
    QObject *pie = nullptr;
    QObject *host = nullptr;
    static inline QStringList announced; ///< Announcements seen (aFastTurnIsAnnouncedOnce()).
    QObject *volume = nullptr;
    QObject *wifi = nullptr;
    QTemporaryDir iconDir; ///< Icon files for the reel's hub (appsMenu()).
    QTemporaryDir configHome;

    void call(const char *method, QPointF p)
    {
        QVERIFY(QMetaObject::invokeMethod(host, method, Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y())));
    }
    void click(QPointF p)
    {
        call("pointerMoved", p);
        call("pointerPressed", p);
        call("pointerReleased", p);
    }
    void summon()
    {
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QString::fromUtf8(menu))));
        QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
    }
    QObject *dial() const
    {
        return host->property("dial").value<QObject *>();
    }
    QObject *reel() const
    {
        return host->property("reel").value<QObject *>();
    }
    QObject *pull() const
    {
        return host->property("pullSlice").value<QObject *>();
    }
    double rim() const
    {
        return newest(pie).value(QStringLiteral("radius")).toDouble();
    }
    /// How far past the rim the pull snaps, at zoom 1 (PullSettings).
    static constexpr double notch = 150;
    /// Press on the Delete slice and drag outward to `to` past the rim, in steps.
    void pullTo(double to, double from = 0)
    {
        const QPointF start = from > 0 ? alongSlice(pie, 5, from) : sliceCentre(pie, 5);
        call("pointerMoved", start);
        call("pointerPressed", start);
        for (double d = rim() - 10; d <= rim() + to; d += 8) {
            call("pointerMoved", alongSlice(pie, 5, d));
        }
        call("pointerMoved", alongSlice(pie, 5, rim() + to));
    }

private Q_SLOTS:
    void initTestCase()
    {
        // The engine remembers each zoom in ticktockrc: the tests' own, fresh
        // each run, never the user's.
        QVERIFY(configHome.isValid());
        qputenv("XDG_CONFIG_HOME", configHome.path().toLocal8Bit());
        for (const QString &p : QStringLiteral(EXTRA_QML_DIRS).split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
            engine.addImportPath(p);
        }
        // Last, so it is searched first: another build of this module in those
        // folders (a whole-shell build) must not stand in for the one under test.
        engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
        QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(HARNESS)));
        root.reset(c.create());
        QVERIFY2(root, qPrintable(c.errorString()));
        pie = root->property("pie").value<QObject *>();
        host = root->property("host").value<QObject *>();
        volume = root->property("volume").value<QObject *>();
        wifi = root->property("wifi").value<QObject *>();
        QVERIFY(pie && host && volume && wifi);
        QVERIFY(pie->property("controlsAvailable").toBool()); // set by ControlHost
    }

    void init()
    {
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 0);
        QMetaObject::invokeMethod(pie, "dismiss");
        host->setProperty("moreEnabled", false);
        volume->setProperty("current", 0.5);
        volume->setProperty("on", false);
        wifi->setProperty("on", true);
        summon();
    }

    void dialOpensInThePiesPlace()
    {
        const QVariantMap before = newest(pie);
        click(sliceCentre(pie, 0));
        QVERIFY(host->property("controlActive").toBool());
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("dial"));
        QVERIFY(dial());
        QCOMPARE(dial()->property("label").toString(), QStringLiteral("Speakers"));
        QCOMPARE(dial()->property("valueText").toString(), QStringLiteral("50%"));
        QCOMPARE(dial()->property("center").toPointF(), QPointF(before.value(QStringLiteral("x")).toDouble(), before.value(QStringLiteral("y")).toDouble()));
        // The pie it replaced is hidden, not a node (rule 2.7).
        const QVariantList levels = pie->property("levels").toList();
        QCOMPARE(levels.size(), 2);
        QVERIFY(levels.first().toMap().value(QStringLiteral("hidden")).toBool());
    }

    void dialTurnsFromEveryInput()
    {
        click(sliceCentre(pie, 0));
        QSignalSpy ticks(host, SIGNAL(ticked(QString, int)));
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 1)); // the wheel
        QCOMPARE(volume->property("value").toDouble(), 0.52);
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 0.5)); // a touchpad's two-finger scroll
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 0.5));
        QCOMPARE(volume->property("value").toDouble(), 0.54);
        QMetaObject::invokeMethod(host, "twist", Q_ARG(qreal, 12)); // two fingers
        QCOMPARE(volume->property("value").toDouble(), 0.58);
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1)); // a key
        QCOMPARE(volume->property("value").toDouble(), 0.56);
        QMetaObject::invokeMethod(host, "jump", Q_ARG(int, 1)); // Page Up
        QCOMPARE(volume->property("value").toDouble(), 0.66);
        // A finger circling the rim, a quarter turn at the rim's distance.
        const QPointF c = dial()->property("center").toPointF();
        const double r = dial()->property("radius").toDouble() * 0.8;
        call("pointerPressed", c + QPointF(0, -r));
        for (int i = 1; i <= 15; ++i) {
            const double a = (i * 2.0 - 90) * M_PI / 180; // 2° a move, 30° in all
            call("pointerMoved", c + QPointF(r * std::cos(a), r * std::sin(a)));
        }
        call("pointerReleased", c + QPointF(r * std::cos(-60 * M_PI / 180), r * std::sin(-60 * M_PI / 180)));
        QCOMPARE(volume->property("value").toDouble(), 0.76);
        QCOMPARE(ticks.size(), 1 + 1 + 2 + 1 + 5 + 5);
        QVERIFY(pie->property("open").toBool());
        // The pointer drags the bar in the hub.
        const double y = dial()->property("barY").toDouble();
        call("pointerPressed", QPointF(dial()->property("barLeft").toDouble(), y));
        call("pointerMoved", QPointF(dial()->property("barRight").toDouble(), y));
        call("pointerReleased", QPointF(dial()->property("barRight").toDouble(), y));
        QCOMPARE(volume->property("value").toDouble(), 1.0);
    }

    void theDialWritesPercentAsTheBindingSays()
    {
        // ObjectBinding passes fullScale (CT-05: a volume raised above 100%
        // reads 120%) and percentFromZero (CT-16: a 5% floor reads 5%).
        volume->setProperty("maximum", 1.5);
        volume->setProperty("fullScale", 1.0);
        volume->setProperty("current", 1.2);
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        QCOMPARE(dial()->property("valueText").toString(), QStringLiteral("120%"));
        QMetaObject::invokeMethod(host, "back");
        volume->setProperty("maximum", 1.0);
        volume->setProperty("fullScale", 0.0);
        volume->setProperty("minimum", 0.05);
        volume->setProperty("percentFromZero", true);
        volume->setProperty("current", 0.05);
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        QCOMPARE(dial()->property("valueText").toString(), QStringLiteral("5%"));
        QMetaObject::invokeMethod(host, "back");
        volume->setProperty("minimum", 0.0);
        volume->setProperty("percentFromZero", false);
    }

    void dialGripFlingCarriesOn()
    {
        // Spun by its grip, the dial carries on and settles at the top
        // (maintainer decision 2026-11-30).
        click(sliceCentre(pie, 0));
        QSignalSpy ticks(host, SIGNAL(ticked(QString, int)));
        const QPointF c = dial()->property("center").toPointF();
        const double r = dial()->property("radius").toDouble() * 0.8;
        const auto at = [&](double deg) {
            const double a = (deg - 90) * M_PI / 180;
            return c + QPointF(r * std::cos(a), r * std::sin(a));
        };
        call("pointerPressed", at(0));
        for (int i = 1; i <= 4; ++i) {
            QTest::qSleep(10);
            call("pointerMoved", at(6.0 * i));
        }
        call("pointerReleased", at(24));
        QCOMPARE(volume->property("value").toDouble(), 0.58);
        QVERIFY(dial()->property("moving").toBool());
        for (int i = 0; i < 20; ++i) {
            QMetaObject::invokeMethod(dial(), "advance", Q_ARG(double, 500));
        }
        QVERIFY(!dial()->property("moving").toBool());
        QCOMPARE(volume->property("value").toDouble(), 1.0);
        QCOMPARE(ticks.size(), 25);
        // Closed mid-fling, it stops where it is.
        volume->setProperty("current", 0.5);
        call("pointerPressed", at(0));
        for (int i = 1; i <= 4; ++i) {
            QTest::qSleep(10);
            call("pointerMoved", at(6.0 * i));
        }
        call("pointerReleased", at(24));
        QPointer<QObject> closing = dial();
        QVERIFY(closing->property("moving").toBool());
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!closing->property("moving").toBool());
        QCOMPARE(volume->property("value").toDouble(), 0.58);
    }

    void screenReadersSeeTheControls()
    {
        // Decision 12 (2026-12-01), the engine's convention
        // (tick-tock-pie-engine docs/accessibility.md, "For tick-tock-controls").
        QObject *layer = root->property("controlLayer").value<QObject *>();
        const auto accessible = [&](const char *type) {
            QList<QQuickItem *> out;
            std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
                for (QQuickItem *i : item->childItems()) {
                    if (QString::fromLatin1(i->metaObject()->className()).startsWith(QLatin1String(type))) {
                        out << i;
                    }
                    walk(i);
                }
            };
            walk(qobject_cast<QQuickItem *>(layer));
            return out;
        };
        click(sliceCentre(pie, 0));
        QList<QQuickItem *> dialAccess = accessible("ControlAccess");
        QCOMPARE(dialAccess.size(), 1);
        QQuickItem *a = dialAccess.first();
        QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(a);
        QVERIFY(iface);
        QCOMPARE(iface->role(), QAccessible::Dial);
        QCOMPARE(iface->text(QAccessible::Name), QStringLiteral("Volume")); // the slice's label
        QCOMPARE(iface->text(QAccessible::Description), QStringLiteral("50%"));
        QVERIFY(iface->valueInterface());
        QCOMPARE(iface->valueInterface()->currentValue().toDouble(), 50.0);
        QMetaObject::invokeMethod(a, "increase"); // a screen reader's increase action
        QCOMPARE(volume->property("value").toDouble(), 0.52);
        QCOMPARE(iface->text(QAccessible::Description), QStringLiteral("52%"));
        // Mute and Back are buttons; pressing them does what a click does.
        QList<QQuickItem *> buttons;
        std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
            for (QQuickItem *i : item->childItems()) {
                QAccessibleInterface *b = QAccessible::queryAccessibleInterface(i);
                if (b && b->role() == QAccessible::Button) {
                    buttons << i;
                }
                walk(i);
            }
        };
        walk(qobject_cast<QQuickItem *>(layer));
        QStringList names;
        for (QQuickItem *b : buttons) {
            names << QAccessible::queryAccessibleInterface(b)->text(QAccessible::Name);
        }
        QVERIFY2(names.contains(QStringLiteral("Back")) && names.size() == 2, qPrintable(names.join(QLatin1Char(','))));
        for (QQuickItem *b : buttons) {
            QAccessibleInterface *bi = QAccessible::queryAccessibleInterface(b);
            if (bi->text(QAccessible::Name) != QLatin1String("Back")) {
                QVERIFY(bi->actionInterface());
                bi->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
                QVERIFY(volume->property("toggled").toBool()); // Mute
            }
        }
        for (QQuickItem *b : buttons) {
            QAccessibleInterface *bi = QAccessible::queryAccessibleInterface(b);
            if (bi->text(QAccessible::Name) == QLatin1String("Back")) {
                bi->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
                break;
            }
        }
        QVERIFY(!dial());
        // The reel is a list of its names, the marked one selected.
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        QAccessibleInterface *list = nullptr;
        for (QQuickItem *i : accessible("ControlAccess")) {
            QAccessibleInterface *x = QAccessible::queryAccessibleInterface(i);
            if (x->role() == QAccessible::List) {
                list = x;
            }
        }
        QVERIFY(list);
        QCOMPARE(list->text(QAccessible::Name), reel()->property("title").toString());
        QCOMPARE(list->text(QAccessible::Description), QStringLiteral("ana"));
        int selected = 0;
        std::function<void(QQuickItem *)> items = [&](QQuickItem *item) {
            for (QQuickItem *i : item->childItems()) {
                QAccessibleInterface *x = QAccessible::queryAccessibleInterface(i);
                if (x && x->role() == QAccessible::ListItem && x->state().selected) {
                    ++selected;
                    QCOMPARE(x->text(QAccessible::Name), QStringLiteral("ana"));
                }
                items(i);
            }
        };
        items(qobject_cast<QQuickItem *>(layer));
        QCOMPARE(selected, 1);
        // The hub is a button that opens the marked name; the letters are not exposed (7.1).
        int hubs = 0;
        std::function<void(QQuickItem *)> hubWalk = [&](QQuickItem *item) {
            for (QQuickItem *i : item->childItems()) {
                QAccessibleInterface *x = QAccessible::queryAccessibleInterface(i);
                if (i->objectName() == QLatin1String("reelHub")) {
                    ++hubs;
                    QVERIFY(x);
                    QCOMPARE(x->role(), QAccessible::Button);
                    QCOMPARE(x->text(QAccessible::Name), QStringLiteral("Open ana"));
                }
                hubWalk(i);
            }
        };
        hubWalk(qobject_cast<QQuickItem *>(layer));
        QCOMPARE(hubs, 1);
    }

    static QQuickItem *findNamed(QQuickItem *item, const QString &name)
    {
        for (QQuickItem *c : item->childItems()) {
            if (c->objectName() == name) {
                return c;
            }
            if (QQuickItem *found = findNamed(c, name)) {
                return found;
            }
        }
        return nullptr;
    }
    static QList<QQuickItem *> controlAccess(QQuickItem *item)
    {
        QList<QQuickItem *> out;
        for (QQuickItem *c : item->childItems()) {
            if (QString::fromLatin1(c->metaObject()->className()).startsWith(QLatin1String("ControlAccess"))) {
                out << c;
            }
            out << controlAccess(c);
        }
        return out;
    }
    void screenReadersSeeTwoValueControlsRightly()
    {
        // Audit CT-10 and CT-36: the pad's two sliders sit over the pad (not
        // offset twice), report the binding's step, list increase and
        // decrease once, and do them; the group offers no actions.
        QObject *night = root->property("nightLight").value<QObject *>();
        QVERIFY(QMetaObject::invokeMethod(night, "requestPair", Q_ARG(double, 0.5), Q_ARG(double, 0.5)));
        click(sliceCentre(pie, 7));
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QQuickItem *group = nullptr;
        QList<QQuickItem *> sliders;
        for (QQuickItem *i : controlAccess(layer)) {
            QAccessibleInterface *x = QAccessible::queryAccessibleInterface(i);
            QVERIFY(x);
            if (x->role() == QAccessible::Grouping) {
                group = i;
            } else if (x->role() == QAccessible::Slider) {
                sliders << i;
            }
        }
        QVERIFY(group);
        QCOMPARE(sliders.size(), 2);
        QAccessibleInterface *g = QAccessible::queryAccessibleInterface(group);
        QVERIFY(!g->actionInterface() || !g->actionInterface()->actionNames().contains(QAccessibleActionInterface::increaseAction()));
        for (QQuickItem *s : sliders) {
            QCOMPARE(s->mapToItem(layer, QPointF()), group->mapToItem(layer, QPointF()));
            QAccessibleInterface *x = QAccessible::queryAccessibleInterface(s);
            QVERIFY(x->valueInterface());
            QCOMPARE(x->valueInterface()->minimumStepSize().toDouble(), 5.0); // 0.05 of 0 to 1
            const QStringList actions = x->actionInterface()->actionNames();
            QCOMPARE(actions.count(QAccessibleActionInterface::increaseAction()), 1);
            QCOMPARE(actions.count(QAccessibleActionInterface::decreaseAction()), 1);
        }
        QAccessibleInterface *first = QAccessible::queryAccessibleInterface(sliders.first());
        const double before = night->property("current").toDouble() + night->property("current2").toDouble();
        first->actionInterface()->doAction(QAccessibleActionInterface::increaseAction());
        QVERIFY(std::abs(night->property("current").toDouble() + night->property("current2").toDouble() - (before + 0.05)) < 1e-9);
        QMetaObject::invokeMethod(host, "back");
        // The dial: its step too, its actions once.
        click(sliceCentre(pie, 0));
        QList<QQuickItem *> dials = controlAccess(layer);
        QCOMPARE(dials.size(), 1);
        QAccessibleInterface *d = QAccessible::queryAccessibleInterface(dials.first());
        QCOMPARE(d->valueInterface()->minimumStepSize().toDouble(), 2.0);
        QCOMPARE(d->actionInterface()->actionNames().count(QAccessibleActionInterface::increaseAction()), 1);
        d->actionInterface()->doAction(QAccessibleActionInterface::increaseAction());
        QCOMPARE(volume->property("value").toDouble(), 0.52);
        QMetaObject::invokeMethod(host, "back");
    }

    static void collectAnnouncements(QAccessibleEvent *event)
    {
        if (event->type() == QAccessible::Announcement) {
            announced << static_cast<QAccessibleAnnouncementEvent *>(event)->message();
        }
    }
    void aFastTurnIsAnnouncedOnce()
    {
        // Audit CT-11: ten steps in a row are one announcement, of the last value.
        click(sliceCentre(pie, 0));
        QTest::qWait(400);
        announced.clear();
        QAccessible::installUpdateHandler(&ControlHostTest::collectAnnouncements);
        for (int i = 0; i < 10; ++i) {
            QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        }
        QTest::qWait(50);
        const int early = int(announced.size());
        QTest::qWait(500);
        QAccessible::installUpdateHandler(nullptr);
        QMetaObject::invokeMethod(host, "back");
        if (announced.isEmpty()) {
            QSKIP("announcements are not delivered to an update handler here");
        }
        QCOMPARE(early, 0);
        QCOMPARE(announced, QStringList{QStringLiteral("70%")});
    }

    void theHostSaysWhichPieAControlCameFrom()
    {
        // For the morph: the level it replaced, with the slice it was chosen from.
        const QVariantMap was = newest(pie);
        click(sliceCentre(pie, 4));
        QVERIFY(dial());
        const QVariantMap from = host->property("openedFrom").toMap();
        QCOMPARE(from.value(QStringLiteral("radius")), was.value(QStringLiteral("radius")));
        QCOMPARE(from.value(QStringLiteral("x")), was.value(QStringLiteral("x")));
        QCOMPARE(from.value(QStringLiteral("slices")).toList().at(4).toMap().value(QStringLiteral("chosen")).toBool(), true);
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!host->property("openedFrom").toMap().isEmpty()); // for the way back
    }

    void dialMuteBackAndEnter()
    {
        click(sliceCentre(pie, 0));
        click(dial()->property("muteCenter").toPointF());
        QVERIFY(volume->property("toggled").toBool());
        click(dial()->property("backCenter").toPointF()); // the orbiting Back
        QVERIFY(!host->property("controlActive").toBool());
        QCOMPARE(pie->property("levels").toList().size(), 1);
        QCOMPARE(pie->property("aimedIndex").toInt(), 0); // the previous pie, at the dial's slice
        QVERIFY(pie->property("open").toBool());
        QMetaObject::invokeMethod(host, "select"); // Enter opens it again
        QVERIFY(host->property("controlActive").toBool());
        QMetaObject::invokeMethod(host, "back"); // Esc
        QVERIFY(!host->property("controlActive").toBool());
        QMetaObject::invokeMethod(host, "select");
        QVERIFY(host->property("controlActive").toBool());
        QMetaObject::invokeMethod(host, "select"); // Enter on the dial (PLACEHOLDER: closes the pie)
        QVERIFY(!pie->property("open").toBool());
        QVERIFY(!host->property("controlActive").toBool());
    }

    void flipSlicesFollowTheirBindings()
    {
        // Wi-Fi's menu says off, its binding says on: the slice shows the binding.
        QVariantMap wifiSlice = newest(pie).value(QStringLiteral("slices")).toList().at(2).toMap();
        QVERIFY(wifiSlice.value(QStringLiteral("checked")).toBool());
        // This pie mixes switches with other slices, so it counts nothing; an
        // aimed switch says how to flip it (the engine's hub, plate ctl-toggles).
        call("pointerMoved", sliceCentre(pie, 2));
        QCOMPARE(pie->property("hubDescription").toString(), QStringLiteral("Click to flip"));
        // A click flips Mute, the bound switch follows, the pie stays open.
        click(sliceCentre(pie, 1));
        QVERIFY(volume->property("toggled").toBool());
        QVERIFY(pie->property("open").toBool());
        // Changed elsewhere (a mute key): the slice follows.
        volume->setProperty("on", false);
        QVERIFY(!newest(pie).value(QStringLiteral("slices")).toList().at(1).toMap().value(QStringLiteral("checked")).toBool());
        click(sliceCentre(pie, 2));
        QVERIFY(!wifi->property("toggled").toBool());
        // Back on the hub the hint goes.
        const QVariantMap lv = newest(pie);
        call("pointerMoved", QPointF(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble()));
        QCOMPARE(pie->property("hubDescription").toString(), QString());
    }

    void longMenuIsAReel()
    {
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        click(sliceCentre(pie, 3));
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("reel"));
        QVERIFY(reel());
        QCOMPARE(reel()->property("count").toInt(), 10);
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("ana")); // A to Z
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1)); // Down: toward Z
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Bea"));
        QMetaObject::invokeMethod(host, "jump", Q_ARG(int, -1)); // Page Down: the next letter
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Cam"));
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, -2)); // the wheel down
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Eli"));
        // The hub picks the name at the marker (rule 2.15).
        const QPointF hub = reel()->property("center").toPointF();
        call("pointerPressed", hub);
        call("pointerReleased", hub);
        QCOMPARE(activated.size(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), (QStringList{QStringLiteral("long"), QStringLiteral("c6")}));
        QVERIFY(!pie->property("open").toBool());
    }

    void theReelsMoreAsksForTheMarkersItem()
    {
        // Maintainer, 2026-12-13: right-click goes back on the reel (the
        // input matrix); a second corner orbit, More, asks the host for the
        // context pie of the item at the marker.
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QVERIFY(layer);
        const std::function<QQuickItem *(QQuickItem *)> moreButton = [&moreButton](QQuickItem *item) -> QQuickItem * {
            if (item->objectName() == QLatin1String("reelMore")) {
                return item;
            }
            for (QQuickItem *c : item->childItems()) {
                if (QQuickItem *found = moreButton(c)) {
                    return found;
                }
            }
            return nullptr;
        };
        QSignalSpy more(host, SIGNAL(moreRequested(int, QPointF)));
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        // Off by default: no orbit, and More does nothing.
        QVERIFY(!reel()->property("hasMore").toBool());
        QVERIFY(!moreButton(layer));
        QMetaObject::invokeMethod(host, "more");
        QCOMPARE(more.size(), 0);
        // A host that opens context pies turns it on: the orbit comes.
        host->setProperty("moreEnabled", true);
        QVERIFY(reel()->property("hasMore").toBool());
        QQuickItem *button = moreButton(layer);
        QVERIFY(button);
        QVERIFY(button->isVisible());
        QAccessibleInterface *face = QAccessible::queryAccessibleInterface(button);
        QVERIFY(face);
        QCOMPARE(face->role(), QAccessible::Button);
        QCOMPARE(face->text(QAccessible::Name), QStringLiteral("More"));
        // Clear of Back.
        const QPointF at = reel()->property("moreCenter").toPointF();
        const QPointF backAt = reel()->property("backCenter").toPointF();
        QVERIFY(QLineF(at, backAt).length() > reel()->property("moreRadius").toDouble() + reel()->property("backRadius").toDouble());
        // Step to Bea, then tap More: the host is asked for Bea's pie.
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Bea"));
        const int bea = reel()->property("markerMenuIndex").toInt();
        QVERIFY(bea >= 0);
        call("pointerPressed", at);
        call("pointerReleased", at);
        QCOMPARE(more.size(), 1);
        QCOMPARE(more.first().at(0).toInt(), bea);
        QCOMPARE(more.first().at(1).toPointF(), at);
        // Nothing ran, and the reel stays open under the context pie.
        QCOMPARE(activated.size(), 0);
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("reel"));
        QVERIFY(pie->property("open").toBool());
        // A screen reader's press is the same.
        face->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(more.size(), 2);
        QCOMPARE(more.last().at(0).toInt(), bea);
        // Back still goes back, and the orbits let go of the reel quietly
        // as it is torn down (home-search saw "of null" warnings).
        QTest::failOnWarning(QRegularExpression(QStringLiteral("of null")));
        call("pointerPressed", backAt);
        call("pointerReleased", backAt);
        QVERIFY(host->property("activeType").toString() != QStringLiteral("reel"));
        QCOMPARE(more.size(), 2);
        host->setProperty("moreEnabled", false);
    }

    /// A named item in the control layer's visual tree.
    QQuickItem *inLayer(const QString &name)
    {
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        const std::function<QQuickItem *(QQuickItem *)> find = [&](QQuickItem *item) -> QQuickItem * {
            if (item->objectName() == name) {
                return item;
            }
            for (QQuickItem *c : item->childItems()) {
                if (QQuickItem *found = find(c)) {
                    return found;
                }
            }
            return nullptr;
        };
        return layer ? find(layer) : nullptr;
    }

    /// Opens a reel of this many names in the harness's pie, with motion on.
    void openLongReel(int names)
    {
        QString items;
        for (int i = 0; i < names; ++i) {
            items += QStringLiteral("%1{\"id\":\"a%2\",\"label\":\"%3%2\",\"action\":{\"type\":\"run\"}}").arg(i ? QStringLiteral(",") : QString()).arg(i).arg(QChar(u'A' + i % 26));
        }
        const QString json = QStringLiteral(R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"home","label":"Home","items":[{"id":"apps","label":"Apps","items":[%1]},{"id":"b","label":"B","action":{"type":"run"}}]}})").arg(items);
        QMetaObject::invokeMethod(pie, "dismiss");
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, json)));
        QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
        click(sliceCentre(pie, 0));
        QVERIFY(reel());
        QCOMPARE(reel()->property("count").toInt(), names);
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        QVERIFY(host->property("zoomMs").toInt() > 0);
        QTest::qWait(700); // Back and More have orbited out, the pie's swap is over
    }

    /// Spies on everything a rebuild would touch in the control layer: shapes'
    /// paths, texts' fonts, words and layout, and every item's size and place.
    QList<QSharedPointer<QSignalSpy>> watchLayout(const QString &root)
    {
        QList<QSharedPointer<QSignalSpy>> spies;
        const std::function<void(QObject *)> watch = [&](QObject *o) {
            for (const char *signal : {"shapePathChanged()", "contentSizeChanged()", "implicitWidthChanged()", "widthChanged()", "heightChanged()", "xChanged()", "yChanged()"}) {
                if (const int i = o->metaObject()->indexOfSignal(signal); i >= 0) {
                    spies.append(QSharedPointer<QSignalSpy>::create(o, o->metaObject()->method(i)));
                }
            }
            if (const int i = o->metaObject()->indexOfSignal("changed()"); i >= 0 && QByteArray(o->metaObject()->className()).startsWith("QQuickPath")) {
                spies.append(QSharedPointer<QSignalSpy>::create(o, o->metaObject()->method(i)));
            }
            QSet<QObject *> seen;
            if (auto *item = qobject_cast<QQuickItem *>(o)) {
                for (QQuickItem *c : item->childItems()) {
                    seen << c;
                    watch(c);
                }
            }
            for (QObject *c : o->children()) {
                if (!seen.contains(c) && !qobject_cast<QQuickItem *>(c)) {
                    watch(c);
                }
            }
        };
        watch(inLayer(root));
        return spies;
    }

    void aZoomEasesAndRebuildsNothing()
    {
        // The maintainer, 2026-12-16: "A-Z reel zoom is still incredibly
        // laggy". A notch eases the reel as the pie eases, by one transform:
        // no shape is built again and no name laid out, with 240 names.
        openLongReel(240);
        const auto spies = watchLayout(QStringLiteral("reelZoomed"));
        QVERIFY2(spies.size() > 200, qPrintable(QString::number(spies.size())));
        QQuickItem *band = inLayer(QStringLiteral("reelLetterBand"));
        const auto drawn = [band] {
            return band->mapRectToScene(QRectF(0, 0, band->width(), band->height())).width();
        };
        QSignalSpy hostChanged(host, SIGNAL(shownChanged()));
        // Down to where the hub's words reach their smallest size on screen
        // and have to be laid out again, once, when the zoom has settled.
        const QList<int> zooms{1, 2, -8, 2};
        for (const int notches : zooms) {
            const double from = host->property("shownZoom").toDouble();
            const double width = drawn();
            hostChanged.clear();
            QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, notches));
            // The control's own zoom, with an engine that keeps one.
            const QVariant own = pie->property("controlZoom");
            const double to = own.isValid() ? own.toDouble() : pie->property("zoom").toDouble();
            QVERIFY2(std::abs(to - from) > 0.01, qPrintable(QStringLiteral("%1 %2").arg(from).arg(to)));
            // Not at once: it starts where it was drawn.
            QCOMPARE(host->property("shownZoom").toDouble(), from);
            QVERIFY(std::abs(drawn() - width) < 0.01);
            QTRY_COMPARE(host->property("shownZoom").toDouble(), to);
            QVERIFY2(hostChanged.count() > 2, qPrintable(QString::number(hostChanged.count()))); // eased over frames
            QVERIFY2(std::abs(drawn() / width - to / from) < 1e-3, qPrintable(QStringLiteral("%1 %2").arg(drawn() / width).arg(to / from)));
        }
        // Settled: the controller has the real size, and that shows nowhere.
        QTRY_VERIFY(std::abs(reel()->property("zoom").toDouble() - host->property("shownZoom").toDouble()) < 1e-9);
        QCOMPARE(host->property("shownScale").toDouble(), 1.0);
        QTest::qWait(50);
        for (const auto &spy : spies) {
            // A shape never; a word or its box at most once a settled zoom.
            const bool shape = spy->signal().startsWith("shapePath") || spy->signal().startsWith("changed");
            QVERIFY2(spy->count() <= (shape ? 0 : zooms.size()), qPrintable(QStringLiteral("%1 fired %2 times").arg(QString::fromLatin1(spy->signal())).arg(spy->count())));
        }
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, 3));
    }

    void inTheMiddleOfAZoomWhatIsDrawnIsHit()
    {
        openLongReel(240);
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, 4));
        // Wherever the ease is when this runs, the controller still has the
        // size it opened with.
        QTRY_VERIFY(host->property("shownScale").toDouble() > 1.05);
        const double scale = host->property("shownScale").toDouble();
        const QPointF offset = host->property("shownOffset").toPointF();
        const QPointF back = reel()->property("backCenter").toPointF() * scale + offset;
        QQuickItem *button = inLayer(QStringLiteral("reelBack"));
        QVERIFY(QLineF(back, button->mapToScene(QPointF(button->width() / 2, button->height() / 2)) + host->property("origin").toPointF()).length() < 1);
        call("pointerMoved", back);
        QVERIFY(reel()->property("backAimed").toBool());
        call("pointerPressed", back);
        call("pointerReleased", back);
        QVERIFY(!host->property("controlActive").toBool()); // Back went back
        // It folds from the size it was drawn at.
        QCOMPARE(host->property("closingScale").toDouble(), scale);
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, -4));
    }

    void theThemesRingFollowsTheControl()
    {
        // The tick ring round the reel is the look's, in the PieView beside
        // the layer: it gets the control's eased zoom and place, and 0 once no
        // control is open. An older look has neither property.
        QQmlComponent c(&engine);
        c.setData(R"(
import QtQuick
import org.ticktock.controls
Item {
    property alias ring: ringLook
    property var theHost
    Item { // as the engine's PieView: the look it has loaded, and its pie
        readonly property Item lookItem: ringLook
        readonly property var controller: parent.theHost.pie
        Item { id: ringLook; property real controlRingZoom: 0; property var controlRingCenter: undefined }
    }
    ControlLayer { id: controlLayer; anchors.fill: parent; host: parent.theHost; motionScale: 1 }
})", QUrl());
        QQmlComponent h(&engine);
        h.setData("import org.ticktock.controls\nControlHost {}", QUrl());
        std::unique_ptr<QObject> own(h.create());
        OwnZoomPie engineSide;
        engineSide.screen = QRectF(100, 50, 1280, 800);
        own->setProperty("pie", QVariant::fromValue<QObject *>(&engineSide));
        std::unique_ptr<QObject> scene(c.createWithInitialProperties({{QStringLiteral("theHost"), QVariant::fromValue(own.get())}}));
        QVERIFY2(scene, qPrintable(c.errorString()));
        QObject *ring = scene->property("ring").value<QObject *>();
        QCOMPARE(ring->property("controlRingZoom").toDouble(), 1.5);
        QCOMPARE(ring->property("controlRingCenter").toPointF(), QPointF(640, 400)); // the pie's coordinates
        QVERIFY(own->property("zoomMs").toInt() > 0);
        engineSide.controlZoom = 1.2;
        engineSide.controlRadius = 180;
        engineSide.controlHubRadius = 57.6;
        engineSide.controlCenter = QPointF(600, 380);
        int eased = 0;
        Q_EMIT engineSide.controlGeometryChanged();
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000 && own->property("shownZoom").toDouble() != 1.2) {
            QTest::qWait(1);
            const double zoom = own->property("shownZoom").toDouble();
            QCOMPARE(ring->property("controlRingZoom").toDouble(), zoom);
            QCOMPARE(ring->property("controlRingCenter").toPointF(), own->property("shownCenter").toPointF() - QPointF(100, 50));
            QCOMPARE(own->property("shownRadius").toDouble(), 180 * zoom / 1.2);
            eased += zoom > 1.2 && zoom < 1.5;
        }
        QVERIFY(eased > 0);
        QCOMPARE(ring->property("controlRingZoom").toDouble(), 1.2);
        engineSide.controlActive = false;
        Q_EMIT engineSide.changed();
        QCOMPARE(ring->property("controlRingZoom").toDouble(), 0.0);
        QVERIFY(!ring->property("controlRingCenter").isValid()); // the pie's own again
    }

    void whatIsDrawnZoomsTogether_data()
    {
        QTest::addColumn<int>("slice");
        QTest::addColumn<QPointF>("at");
        QTest::newRow("reel, middle") << 0 << QPointF(640, 400);
        // Where the engine moves a control as it grows, to keep it on screen.
        QTest::newRow("reel, near an edge") << 0 << QPointF(1080, 600);
        QTest::newRow("music, middle") << 1 << QPointF(640, 400);
        QTest::newRow("music, near an edge") << 1 << QPointF(1080, 600);
    }
    void whatIsDrawnZoomsTogether()
    {
        // The real engine and tick-tock-themes' own look, as a host puts them
        // together, measured as drawn in every frame of a zoom's ease: the
        // tick ring's inner edge is the reel's rim and their centres are one
        // (with #90 the ring stood at the size it was going to). The music
        // control draws its own ring: at ControlHost's eased size and place.
        QFETCH(int, slice);
        QFETCH(QPointF, at);
        QQmlComponent c(&engine);
        c.setData(R"(
import QtQuick
import org.ticktock.controls
import org.ticktock.pieengine
import org.ticktock.themes
Item {
    property alias pie: pie
    property alias host: host
    property alias view: view
    width: 1280; height: 800
    function summon(json, x, y) { return pie.summonJson(json, x, y, PieController.NodeChain, false, false) }
    PieController { id: pie; screen: Qt.rect(0, 0, 1280, 800) }
    ControlHost { id: host; pie: pie }
    PieView { id: view; anchors.fill: parent; controller: pie; look: ActiveTheme.look }
    ControlLayer { anchors.fill: parent; host: host; motionScale: 1 }
})", QUrl());
        std::unique_ptr<QObject> scene(c.create());
        if (!scene) {
            QSKIP(qPrintable(QStringLiteral("no themes module to draw with: %1").arg(c.errorString())));
        }
        auto *stage = qobject_cast<QQuickItem *>(scene.get());
        QObject *thePie = scene->property("pie").value<QObject *>();
        QObject *theHost = scene->property("host").value<QObject *>();
        if (!thePie->property("controlZoom").isValid()) {
            QSKIP("needs tick-tock-pie-engine#124");
        }
        QString names;
        for (int i = 0; i < 40; ++i) {
            names += QStringLiteral("%1{\"id\":\"n%2\",\"label\":\"%3%2\",\"action\":{\"type\":\"run\"}}").arg(i ? QStringLiteral(",") : QString()).arg(i).arg(QChar(u'A' + i % 26));
        }
        const QString json = QStringLiteral(R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"home","label":"Home","items":[
            {"id":"apps","label":"Apps","items":[%1]},{"id":"music","label":"Music","control":{"type":"music"}},{"id":"b","label":"B","action":{"type":"run"}}]}})").arg(names);
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(scene.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, json), Q_ARG(QVariant, at.x()), Q_ARG(QVariant, at.y())));
        if (!ok.toBool()) {
            QSKIP(qPrintable(QStringLiteral("this engine does not take the menu: %1").arg(thePie->property("lastError").toString())));
        }
        const QPointF p = sliceCentre(thePie, slice);
        for (const char *method : {"pointerMoved", "pointerPressed", "pointerReleased"}) {
            QMetaObject::invokeMethod(theHost, method, Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y()));
        }
        QCOMPARE(theHost->property("activeType").toString(), slice == 0 ? QStringLiteral("reel") : QStringLiteral("music"));
        const std::function<QQuickItem *(QQuickItem *, const std::function<bool(QQuickItem *)> &)> find = [&find](QQuickItem *item, const std::function<bool(QQuickItem *)> &is) -> QQuickItem * {
            if (is(item)) {
                return item;
            }
            for (QQuickItem *child : item->childItems()) {
                if (QQuickItem *found = find(child, is)) {
                    return found;
                }
            }
            return nullptr;
        };
        const auto named = [](const QString &name) {
            return [name](QQuickItem *item) {
                return item->objectName() == name;
            };
        };
        struct Circle {
            QPointF centre;
            double radius;
        };
        const auto drawn = [stage](QQuickItem *item, QPointF centre, double radius) -> Circle {
            const QPointF there = item->mapToItem(stage, centre);
            return {there, QLineF(there, item->mapToItem(stage, centre + QPointF(radius, 0))).length()};
        };
        const auto host = [theHost]() -> Circle {
            return {theHost->property("shownCenter").toPointF(), theHost->property("shownRadius").toDouble()};
        };
        std::function<Circle()> control; // the control's own disc
        std::function<Circle()> ring; // what must lie round it
        double ringShare = 1;
        if (slice == 0) {
            QQuickItem *zoomed = find(stage, named(QStringLiteral("reelZoomed")));
            QVERIFY(zoomed);
            QQuickItem *disc = find(zoomed, named(QStringLiteral("reelDisc")));
            QVERIFY(disc);
            control = [=] {
                return drawn(disc, QPointF(disc->width() / 2, disc->height() / 2), disc->width() / 2);
            };
            QQuickItem *shape = find(stage, named(QStringLiteral("reelRingShape")));
            if (!shape) {
                QSKIP("needs tick-tock-themes#150");
            }
            ring = [=] {
                return drawn(shape, QPointF(0, 0), shape->property("r0").toDouble());
            };
        } else {
            QQuickItem *view = find(stage, [](QQuickItem *item) {
                return item->property("music").isValid() && item->property("ringOuter").isValid();
            });
            QVERIFY(view);
            control = host;
            QObject *music = theHost->property("music").value<QObject *>();
            ring = [=] {
                return drawn(view, music->property("center").toPointF(), music->property("ringOuter").toDouble());
            };
            QTest::qWait(700); // it has glided to its place
            ringShare = ring().radius / control().radius;
            QVERIFY(ringShare >= 1);
        }
        const auto apart = [&] {
            const Circle a = control(), b = ring(), h = host();
            return std::max({QLineF(a.centre, b.centre).length(), std::abs(a.radius * ringShare - b.radius), QLineF(a.centre, h.centre).length(), std::abs(a.radius - h.radius)});
        };
        QTRY_VERIFY2(apart() < 0.1, qPrintable(QString::number(apart())));
        const Circle before = host();
        QMetaObject::invokeMethod(theHost, "zoomBy", Q_ARG(int, 4));
        const double to = thePie->property("controlZoom").toDouble();
        QVERIFY(to > theHost->property("shownZoom").toDouble() * 1.1);
        int eased = 0;
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000 && theHost->property("shownZoom").toDouble() != to) {
            const Circle a = control(), b = ring();
            QVERIFY2(apart() < 0.1, qPrintable(QStringLiteral("frame %1: control %2 at %3,%4; ring %5 at %6,%7").arg(eased).arg(a.radius).arg(a.centre.x()).arg(a.centre.y()).arg(b.radius).arg(b.centre.x()).arg(b.centre.y())));
            ++eased;
            QTest::qWait(1);
        }
        QVERIFY(eased > 2);
        if (slice == 0 && at.x() > 1000) {
            QVERIFY2(QLineF(before.centre, host().centre).length() > 1, "near the edge it should have moved as it grew");
        }
        QTest::qWait(250); // settled: laid out at the new size
        QVERIFY2(apart() < 0.1, qPrintable(QString::number(apart())));
        QMetaObject::invokeMethod(theHost, "zoomBy", Q_ARG(int, -4)); // the engine remembers it
    }

    void aControlsOwnZoomReadsNoLevels()
    {
        // The engine keeps a zoom for the open control apart from the pie's,
        // and says so with its own signal: the host takes it from there and
        // does not read the levels (240 items) again.
        QQmlComponent c(&engine);
        c.setData("import org.ticktock.controls\nControlHost {}", QUrl());
        std::unique_ptr<QObject> own(c.create());
        QVERIFY2(own, qPrintable(c.errorString()));
        OwnZoomPie engineSide;
        own->setProperty("pie", QVariant::fromValue<QObject *>(&engineSide));
        QVERIFY(engineSide.separateControlZoom);
        QObject *r = own->property("reel").value<QObject *>();
        QVERIFY(r);
        // It opens at the control's size, not the level's.
        QCOMPARE(r->property("radius").toDouble(), 225.0);
        QCOMPARE(own->property("shownZoom").toDouble(), 1.5);
        own->setProperty("zoomMs", 60);
        QSignalSpy changed(own.get(), SIGNAL(changed()));
        QSignalSpy reelChanged(r, SIGNAL(changed()));
        engineSide.levelReads = 0;
        engineSide.controlZoom = 2;
        engineSide.controlRadius = 300;
        engineSide.controlHubRadius = 96;
        engineSide.controlCenter = QPointF(620, 410);
        Q_EMIT engineSide.controlGeometryChanged();
        QCOMPARE(own->property("shownZoom").toDouble(), 1.5);
        QTRY_COMPARE(own->property("shownZoom").toDouble(), 2.0);
        QCOMPARE(own->property("shownRadius").toDouble(), 300.0);
        QCOMPARE(own->property("shownCenter").toPointF(), QPointF(620, 410));
        QCOMPARE(reelChanged.count(), 0); // not on the way
        QTRY_COMPARE(r->property("radius").toDouble(), 300.0);
        QCOMPARE(reelChanged.count(), 1); // once, settled
        QCOMPARE(r->property("center").toPointF(), QPointF(620, 410));
        QCOMPARE(changed.count(), 0);
        QCOMPARE(engineSide.levelReads, 0);
    }

    void aReelZoomsByOneTransform()
    {
        // "zoom is incredibly laggy" (maintainer, 2026-12-13): the reel is
        // drawn at zoom 1 and a zoom only scales it, so nothing inside is laid
        // out again: the letters' band and the hub keep their size and the
        // names their font, while what shows grows with the pie.
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        QQuickItem *zoomed = inLayer(QStringLiteral("reelZoomed"));
        QVERIFY(zoomed);
        QQuickItem *band = inLayer(QStringLiteral("reelLetterBand"));
        QQuickItem *hubItem = inLayer(QStringLiteral("reelHub"));
        QVERIFY(band && hubItem);
        const double zoomBefore = reel()->property("zoom").toDouble();
        const double radiusBefore = reel()->property("radius").toDouble();
        const double bandWidth = band->width();
        const double hubWidth = hubItem->width();
        const QRectF shownBefore = band->mapRectToScene(QRectF(0, 0, band->width(), band->height()));
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, 2));
        QTRY_VERIFY(reel()->property("zoom").toDouble() > zoomBefore * 1.05);
        const double zoom = reel()->property("zoom").toDouble();
        QTRY_VERIFY(std::abs(reel()->property("radius").toDouble() - radiusBefore * zoom / zoomBefore) < 0.5);
        QCOMPARE(band->width(), bandWidth);
        QCOMPARE(hubItem->width(), hubWidth);
        const QRectF shown = band->mapRectToScene(QRectF(0, 0, band->width(), band->height()));
        QVERIFY2(std::abs(shown.width() / shownBefore.width() - zoom / zoomBefore) < 0.01,
                 qPrintable(QStringLiteral("%1 vs %2").arg(shown.width() / shownBefore.width()).arg(zoom / zoomBefore)));
        // The orbits are where the model hit-tests them.
        QQuickItem *back = inLayer(QStringLiteral("reelBack"));
        QVERIFY(back);
        const QPointF backShown = back->mapToScene(QPointF(back->width() / 2, back->height() / 2));
        const QPointF backAt = reel()->property("backCenter").toPointF();
        // The model works in the intents' coordinates; the layer draws them
        // shifted by the pie's origin.
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        const QPointF origin = host->property("origin").toPointF();
        const QPointF backExpected = layer->mapToScene(backAt - origin);
        QVERIFY2(QLineF(backExpected, backShown).length() < 1,
                 qPrintable(QStringLiteral("%1,%2 vs %3,%4").arg(backShown.x()).arg(backShown.y()).arg(backExpected.x()).arg(backExpected.y())));
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, -2));
    }

    void reelOrbitsHighlightAndClearTheRing()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop")));
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        QQuickItem *back = inLayer(QStringLiteral("reelBack"));
        QVERIFY(back);
        const QPointF at = reel()->property("backCenter").toPointF();
        QCOMPARE(back->property("aimed").toBool(), false);
        // Hovered: aimed, its edge thicker (motion off in these tests).
        call("pointerMoved", at);
        QVERIFY(reel()->property("backAimed").toBool());
        QTRY_COMPARE(back->property("aimed").toBool(), true);
        QTRY_COMPARE(back->property("border").value<QObject *>()->property("width").toDouble(), 2.0);
        // Pressed while held on it; slid off and let go, nothing happens.
        call("pointerPressed", at);
        QVERIFY(reel()->property("backPressed").toBool());
        QTRY_COMPARE(back->property("pressed").toBool(), true);
        call("pointerMoved", reel()->property("center").toPointF());
        QVERIFY(!reel()->property("backPressed").toBool());
        call("pointerReleased", reel()->property("center").toPointF());
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("reel"));
        // Clear of the theme's ring, when the theme says where it ends.
        QObject *theme = nullptr;
        if (QObject *active = engine.singletonInstance<QObject *>("org.ticktock.themes", "ActiveTheme")) {
            theme = active->property("theme").value<QObject *>();
        }
        if (theme && theme->metaObject()->indexOfMethod("controlRingOuter(double,double)") >= 0) {
            double ring = 0;
            QMetaObject::invokeMethod(theme, "controlRingOuter", Q_RETURN_ARG(qreal, ring), Q_ARG(qreal, reel()->property("radius").toDouble()), Q_ARG(qreal, reel()->property("zoom").toDouble()));
            // Handed to the reel after the binding settles.
            QTRY_VERIFY(QLineF(reel()->property("center").toPointF(), reel()->property("backCenter").toPointF()).length() - reel()->property("backRadius").toDouble() > ring + 1);
            const double edge = QLineF(reel()->property("center").toPointF(), reel()->property("backCenter").toPointF()).length() - reel()->property("backRadius").toDouble();
            QVERIFY2(edge > ring + 1, qPrintable(QStringLiteral("%1 %2").arg(edge).arg(ring)));
        } else {
            qInfo("The theme module has no controlRingOuter yet: the orbits keep their old place");
        }
    }

    void backLightsUpOnEveryControl_data()
    {
        QTest::addColumn<int>("slice");
        QTest::addColumn<QString>("controller");
        QTest::newRow("dial") << 0 << QStringLiteral("dial");
        QTest::newRow("color wheel") << 6 << QStringLiteral("colorWheel");
        QTest::newRow("hub pad") << 7 << QStringLiteral("hubPad");
    }
    void backLightsUpOnEveryControl()
    {
        // The reel's orbits light up when aimed and pressed (2026-12-13);
        // so does Back on the dial, the colour wheel and the hub pad.
        QFETCH(int, slice);
        QFETCH(QString, controller);
        click(sliceCentre(pie, slice));
        QObject *control = host->property(controller.toLatin1().constData()).value<QObject *>();
        QVERIFY(control);
        const QPointF back = control->property("backCenter").toPointF();
        const QPointF centre = control->property("center").toPointF();
        QVERIFY(!host->property("backAimed").toBool());
        call("pointerMoved", back);
        QVERIFY(host->property("backAimed").toBool());
        QVERIFY(!host->property("backPressed").toBool());
        // The view's Back follows.
        const auto aimedBack = [&]() -> QQuickItem * {
            auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
            const std::function<QQuickItem *(QQuickItem *)> find = [&](QQuickItem *item) -> QQuickItem * {
                if (item->property("aimed").toBool() && item->property("radiusOfButton").isValid()) {
                    return item;
                }
                for (QQuickItem *c : item->childItems()) {
                    if (QQuickItem *found = find(c)) {
                        return found;
                    }
                }
                return nullptr;
            };
            return find(layer);
        };
        QTRY_VERIFY(aimedBack());
        // Pressed while held on it; slid off, neither.
        call("pointerPressed", back);
        QVERIFY(host->property("backPressed").toBool());
        QTRY_VERIFY(aimedBack() && aimedBack()->property("pressed").toBool());
        call("pointerMoved", centre);
        QVERIFY(!host->property("backAimed").toBool());
        QVERIFY(!host->property("backPressed").toBool());
        call("pointerReleased", centre);
        QVERIFY(host->property("controlActive").toBool()); // let go off Back: still open
        // Hovered again and clicked: Back goes back, and the highlight clears.
        call("pointerMoved", back);
        QVERIFY(host->property("backAimed").toBool());
        call("pointerPressed", back);
        call("pointerReleased", back);
        QVERIFY(!host->property("controlActive").toBool());
        QVERIFY(!host->property("backAimed").toBool());
        QVERIFY(!host->property("backPressed").toBool());
    }

    /// The reel's name Texts (list items) that show.
    QList<QQuickItem *> reelNames(QQuickItem *item)
    {
        QList<QQuickItem *> out;
        for (QQuickItem *c : item->childItems()) {
            if (c->isVisible() && c->objectName() == QLatin1String("reelName") && !c->property("text").toString().isEmpty()) {
                out << c;
            }
            out << reelNames(c);
        }
        return out;
    }
    /// What places a name: its slot.
    QQuickItem *slotOf(QQuickItem *name)
    {
        while (name && !name->property("item").isValid()) {
            name = name->parentItem();
        }
        return name;
    }

    void reelNamesAreNotRebuiltAsItSpins()
    {
        // Audit CT-07: a spin moves the names; it does not make them anew.
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        const QList<QQuickItem *> before = reelNames(layer);
        QVERIFY(before.size() >= 4);
        QHash<QQuickItem *, QPointF> at;
        for (QQuickItem *t : before) {
            at.insert(t, t->mapToScene(QPointF()));
        }
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
        for (int i = 0; i < 6; ++i) {
            QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 16));
        }
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        const QList<QQuickItem *> after = reelNames(layer);
        int kept = 0;
        int moved = 0;
        for (QQuickItem *t : after) {
            if (at.contains(t)) {
                ++kept;
                moved += at.value(t) != t->mapToScene(QPointF());
            }
        }
        QVERIFY2(kept >= before.size() - 1, qPrintable(QStringLiteral("kept %1 of %2").arg(kept).arg(before.size())));
        QCOMPARE(moved, kept);
        QMetaObject::invokeMethod(host, "back");
    }

    void reelNamesUseTheRoomTheyHave()
    {
        // Live walk LW-22: a name has the whole free chord of the ring at its
        // row wherever only the ring limits it (a fixed ~70 px before).
        QMetaObject::invokeMethod(pie, "dismiss");
        QString items;
        const QStringList labels{QStringLiteral("Activities"), QStringLiteral("Compress"), QStringLiteral("Create New"), QStringLiteral("Copy Location"),
                                 QStringLiteral("Duplicate"), QStringLiteral("Open With"), QStringLiteral("Properties"), QStringLiteral("Rename"),
                                 QStringLiteral("Share"), QStringLiteral("Tags"), QStringLiteral("Terminal"), QStringLiteral("Trash")};
        for (int i = 0; i < labels.size(); ++i) {
            items += QStringLiteral("%1{\"id\":\"n%2\",\"label\":\"%3\",\"action\":{\"type\":\"run\"}}").arg(i ? QStringLiteral(",") : QString()).arg(i).arg(labels[i]);
        }
        const QString json = QStringLiteral("{\"format\":\"org.ticktock.menu\",\"version\":2,\"menu\":{\"id\":\"m\",\"label\":\"M\",\"items\":["
                                            "{\"id\":\"all\",\"label\":\"More\",\"items\":[")
            + items + QStringLiteral("]},{\"id\":\"x\",\"label\":\"X\",\"action\":{\"type\":\"x\"}}]}}");
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, json)));
        QVERIFY(ok.toBool());
        click(sliceCentre(pie, 0));
        QVERIFY(reel());
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        int checked = 0;
        for (int n = 0; n < labels.size(); ++n) {
            for (QQuickItem *t : reelNames(layer)) {
                // Near 12 and 6 o'clock a neighbour's row overlaps and keeps
                // the name short by design; elsewhere only the ring does.
                QQuickItem *slot = slotOf(t);
                QVERIFY(slot);
                if (std::isfinite(slot->property("clear").toDouble())) {
                    continue;
                }
                ++checked;
                // The whole chord of the ring at its row is the name's (not
                // a fixed width), and it is cut only if wider than that. How
                // wide a name is depends on the font, so no fixed size here.
                const double room = slot->property("room").toDouble();
                const double chord = slot->property("outerX").toDouble() - slot->property("innerX").toDouble();
                const QString what = QStringLiteral("%1: room %2, chord %3, wanted %4, at %5 rad")
                                         .arg(t->property("text").toString())
                                         .arg(room)
                                         .arg(chord)
                                         .arg(t->property("implicitWidth").toDouble())
                                         .arg(slot->property("a").toDouble());
                QVERIFY2(std::abs(room - std::max(0.0, chord)) < 0.5, qPrintable(what));
                QVERIFY2(!t->property("truncated").toBool() || t->property("implicitWidth").toDouble() > room, qPrintable(what));
            }
            QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
            QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        }
        QVERIFY(checked >= labels.size()); // the marker's row and its near neighbours, at each step
        QMetaObject::invokeMethod(host, "back");
    }

    /// The letters' band: a letter's centre, in the intents' coordinates.
    QPointF letterPoint(const QString &letter) const
    {
        for (const QVariant &v : reel()->property("letters").toList()) {
            const QVariantMap l = v.toMap();
            if (l.value(QStringLiteral("letter")).toString() == letter) {
                return {l.value(QStringLiteral("x")).toDouble(), l.value(QStringLiteral("y")).toDouble()};
            }
        }
        return {};
    }
    /// The band letter's Text and plate in the view.
    static QList<QQuickItem *> allNamed(QQuickItem *item, const QString &name)
    {
        QList<QQuickItem *> out;
        if (item->objectName() == name) {
            out << item;
        }
        for (QQuickItem *c : item->childItems()) {
            out << allNamed(c, name);
        }
        return out;
    }

    void anAimedLetterGrowsInTheAccent()
    {
        // The approved mock-up (maintainer, 2026-12-10): the aimed letter
        // grows x1.35 in the accent with a soft accent plate behind it.
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        call("pointerMoved", letterPoint(QStringLiteral("B")));
        QCOMPARE(reel()->property("aimedLetterText").toString(), QStringLiteral("B"));
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QQuickItem *letter = nullptr;
        for (QQuickItem *t : allNamed(layer, QStringLiteral("reelLetter"))) {
            if (t->property("text").toString() == QStringLiteral("B")) {
                letter = t;
            }
        }
        QVERIFY(letter);
        QTRY_COMPARE(letter->scale(), 1.35); // motion off in tests: at once
        QQuickItem *plate = nullptr;
        for (QQuickItem *c : letter->parentItem()->childItems()) {
            if (c->objectName() == QStringLiteral("reelLetterPlate")) {
                plate = c;
            }
        }
        QVERIFY(plate && plate->opacity() > 0);
        QCOMPARE(letter->property("color").value<QColor>(), plate->property("color").value<QColor>()); // the accent
        // A letter with no names (X) is dimmed and never aimed.
        call("pointerMoved", letterPoint(QStringLiteral("X")));
        QCOMPARE(reel()->property("aimedLetter").toInt(), -1);
        call("pointerMoved", letterPoint(QStringLiteral("B")));
        // A snapshot of the aimed letter: the layer shown in a window of its
        // own for a moment (the harness has none), saved where asked.
        if (const QByteArray dir = qgetenv("TICKTOCK_RENDERER_SNAPSHOT"); !dir.isEmpty()) {
            QQuickWindow window;
            window.resize(1280, 800);
            window.setColor(Qt::black);
            QQuickItem *parent = layer->parentItem();
            layer->setParentItem(window.contentItem());
            window.show();
            if (QTest::qWaitForWindowExposed(&window)) {
                QTest::qWait(100);
                const QImage shot = window.grabWindow();
                QVERIFY(!shot.isNull());
                QVERIFY(shot.save(QString::fromLocal8Bit(dir) + QStringLiteral("/reel-aimed-letter.png")));
            }
            layer->setParentItem(parent);
        }
        QMetaObject::invokeMethod(host, "back");
    }

    /// Presses the band at K and slides to `letter` (the Contacts reel).
    void slideTo(const QString &letter)
    {
        call("pointerPressed", letterPoint(QStringLiteral("K")));
        call("pointerMoved", letterPoint(letter));
        QVERIFY(reel()->property("scrubbing").toBool());
        QVERIFY(host->property("ownsPointer").toBool());
        QCOMPARE(reel()->property("aimedLetterText").toString(), letter);
    }
    QPointF reelPoint(double clockwise, double distance) const
    {
        const QPointF c = reel()->property("center").toPointF();
        const double a = clockwise * M_PI / 180;
        return c + QPointF(std::sin(a), -std::cos(a)) * distance;
    }

    void slidingOnTheBandTurnsTheReel()
    {
        // Pressed on the band and moved, it slides letter by letter at once
        // (maintainer, 2026-12-18: no hold), the hub shows the letter large,
        // and release lands on it.
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QQuickItem *hubLetter = findNamed(layer, QStringLiteral("reelHubLetter"));
        QQuickItem *ring = findNamed(layer, QStringLiteral("reelSlideRing"));
        QVERIFY(hubLetter && ring);
        call("pointerPressed", letterPoint(QStringLiteral("K")));
        // However long it is held still, nothing starts and nothing fills.
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 2000));
        QVERIFY(!reel()->property("scrubbing").toBool());
        QVERIFY(!hubLetter->isVisible());
        QVERIFY(!ring->isVisible());
        // The slop scales with the zoom, which the engine remembers.
        const double zoom = reel()->property("zoom").toDouble();
        call("pointerMoved", letterPoint(QStringLiteral("K")) + QPointF(0, -3 * zoom));
        QVERIFY(!reel()->property("scrubbing").toBool());
        call("pointerMoved", letterPoint(QStringLiteral("K")) + QPointF(0, -5 * zoom));
        QVERIFY(reel()->property("scrubbing").toBool());
        QVERIFY(hubLetter->isVisible());
        QCOMPARE(ring->opacity(), 0.55);
        QCOMPARE(hubLetter->property("text").toString(), QStringLiteral("K"));
        call("pointerMoved", letterPoint(QStringLiteral("E")));
        QCOMPARE(hubLetter->property("text").toString(), QStringLiteral("E"));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Eli")); // followed live
        call("pointerReleased", letterPoint(QStringLiteral("E")));
        QVERIFY(!reel()->property("scrubbing").toBool());
        QVERIFY(!host->property("ownsPointer").toBool());
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Eli"));
        QVERIFY(pie->property("open").toBool()); // landing picks nothing
        QMetaObject::invokeMethod(host, "back");
    }

    void nothingElseReactsDuringASlide()
    {
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        host->setProperty("moreEnabled", true);
        QSignalSpy more(host, SIGNAL(moreRequested(int, QPointF)));
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        QVERIFY(more.isValid() && activated.isValid());
        slideTo(QStringLiteral("E"));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        const double at = reel()->property("position").toDouble();
        const double zoom = pie->property("zoom").toDouble();
        const double controlZoom = pie->property("controlZoom").toDouble();
        const int ticks = host->property("tickCount").toInt();

        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 3));
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 0.5)); // half a notch is not saved up either
        QMetaObject::invokeMethod(host, "twist", Q_ARG(qreal, 90));
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QMetaObject::invokeMethod(host, "step2", Q_ARG(int, -1));
        QMetaObject::invokeMethod(host, "jump", Q_ARG(int, -1));
        QMetaObject::invokeMethod(host, "stepStop", Q_ARG(int, 1));
        QMetaObject::invokeMethod(host, "primaryAction");
        QMetaObject::invokeMethod(host, "secondaryAction");
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 0), Q_ARG(qreal, 1));
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 120), Q_ARG(qreal, 1));
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.8));
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, 2));
        QMetaObject::invokeMethod(host, "more");
        QMetaObject::invokeMethod(host, "goHome");
        bool taken = false;
        QMetaObject::invokeMethod(host, "typeLetter", Q_RETURN_ARG(bool, taken), Q_ARG(QString, QStringLiteral("k")));
        QVERIFY(taken); // so the host starts no search
        taken = false;
        QMetaObject::invokeMethod(host, "typeLetter", Q_RETURN_ARG(bool, taken), Q_ARG(QString, QStringLiteral("x"))); // no names
        QVERIFY(taken);
        // Enter, held and let go: no lit hub, no pick.
        QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, true));
        QVERIFY(!reel()->property("hubLit").toBool());
        QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, false));
        QMetaObject::invokeMethod(host, "select");
        // A second press elsewhere is not taken.
        call("pointerPressed", reel()->property("backCenter").toPointF());
        QVERIFY(!reel()->property("backPressed").toBool());
        QVERIFY(reel()->property("scrubbing").toBool());
        call("pointerMoved", letterPoint(QStringLiteral("E")));

        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("position").toDouble(), at);
        QCOMPARE(host->property("tickCount").toInt(), ticks);
        QCOMPARE(pie->property("zoom").toDouble(), zoom);
        QCOMPARE(pie->property("controlZoom").toDouble(), controlZoom);
        QCOMPARE(more.count(), 0);
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());

        // Over the hub and the orbits, nothing lights up.
        const double hub = reel()->property("hubRadius").toDouble();
        for (const QPointF p : {reelPoint(0, 0), reelPoint(200, hub * 0.8), reel()->property("backCenter").toPointF(), reel()->property("moreCenter").toPointF()}) {
            call("pointerMoved", p);
            QVERIFY(reel()->property("scrubbing").toBool());
            QVERIFY(!reel()->property("hubLit").toBool());
            QVERIFY(!reel()->property("backAimed").toBool() && !reel()->property("moreAimed").toBool());
        }
        call("pointerMoved", letterPoint(QStringLiteral("E")));
        call("pointerReleased", letterPoint(QStringLiteral("E")));

        // Let go, everything answers again, from where things are.
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("position").toDouble(), at);
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, -1));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("position").toDouble(), at + 1);
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("position").toDouble(), at);
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, 1));
        QVERIFY(pie->property("zoom").toDouble() > zoom || pie->property("controlZoom").toDouble() > controlZoom);
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, -1));
        QMetaObject::invokeMethod(host, "typeLetter", Q_RETURN_ARG(bool, taken), Q_ARG(QString, QStringLiteral("x")));
        QVERIFY(!taken);
        QMetaObject::invokeMethod(host, "more");
        QCOMPARE(more.count(), 1);
        host->setProperty("moreEnabled", false);
        QMetaObject::invokeMethod(host, "back");
    }

    void aSlidesReleaseOnlyLands_data()
    {
        QTest::addColumn<QString>("over");
        for (const char *over : {"back", "more", "hub", "centre", "name", "outside", "screen corner"}) {
            QTest::newRow(over) << QString::fromLatin1(over);
        }
    }
    void aSlidesReleaseOnlyLands()
    {
        QFETCH(QString, over);
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        host->setProperty("moreEnabled", true);
        QSignalSpy more(host, SIGNAL(moreRequested(int, QPointF)));
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        QSignalSpy landed(reel(), SIGNAL(letterLanded(int, QString, bool)));
        QVERIFY(landed.isValid());
        const double radius = reel()->property("radius").toDouble();
        const double hub = reel()->property("hubRadius").toDouble();
        const QPointF p = over == QLatin1String("back") ? reel()->property("backCenter").toPointF()
            : over == QLatin1String("more")             ? reel()->property("moreCenter").toPointF()
            : over == QLatin1String("hub")              ? reelPoint(250, hub * 0.8)
            : over == QLatin1String("centre")           ? reelPoint(0, 0)
            : over == QLatin1String("name")             ? reelPoint(90 + 36, radius * 0.85)
            : over == QLatin1String("outside")          ? reelPoint(300, radius + 120)
                                                        : QPointF(2, 2);
        slideTo(QStringLiteral("E"));
        call("pointerMoved", p);
        const QString letter = reel()->property("aimedLetterText").toString();
        QVERIFY(!letter.isEmpty());
        call("pointerReleased", p);
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QVERIFY(pie->property("open").toBool());
        QVERIFY(host->property("controlActive").toBool());
        QCOMPARE(more.count(), 0);
        QCOMPARE(activated.count(), 0);
        QCOMPARE(landed.count(), 1);
        QCOMPARE(landed.first().at(1).toString(), letter);
        QVERIFY(!landed.first().at(2).toBool());
        const QString name = reel()->property("markerLabel").toString();
        QVERIFY2(letter == QLatin1String("#") ? !name.at(0).isLetter() : name.startsWith(letter, Qt::CaseInsensitive), qPrintable(name + letter));
        // A stray second release does nothing either.
        call("pointerReleased", p);
        QVERIFY(host->property("controlActive").toBool());
        QCOMPARE(activated.count(), 0);
        // The hover is where the pointer is now.
        QCOMPARE(reel()->property("backAimed").toBool(), over == QLatin1String("back"));
        QCOMPARE(reel()->property("moreAimed").toBool(), over == QLatin1String("more"));
        QCOMPARE(reel()->property("hubLit").toBool(), over == QLatin1String("hub") || over == QLatin1String("centre"));
        // And a click there means what it always does.
        if (over == QLatin1String("back")) {
            click(p);
            QVERIFY(!host->property("controlActive").toBool());
        } else {
            QMetaObject::invokeMethod(host, "back");
        }
        host->setProperty("moreEnabled", false);
    }

    void aLiftedFingerHoversNowhere()
    {
        const QVariant before = host->property("input");
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        host->setProperty("input", QStringLiteral("touch"));
        slideTo(QStringLiteral("E"));
        call("pointerReleased", reelPoint(0, 0));
        QVERIFY(!reel()->property("hubLit").toBool());
        QCOMPARE(reel()->property("aimedLetterText").toString(), QStringLiteral("E")); // where it landed
        host->setProperty("input", before);
        QMetaObject::invokeMethod(host, "back");
    }

    void aSlideCutShortLeavesNothingStuck()
    {
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        // The grab is lost: it lands on its letter.
        slideTo(QStringLiteral("E"));
        QMetaObject::invokeMethod(host, "pointerCancelled");
        QVERIFY(!host->property("ownsPointer").toBool());
        QVERIFY(!reel()->property("scrubbing").toBool());
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Eli"));
        const double at = reel()->property("position").toDouble();
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("position").toDouble(), at - 1);
        // Esc is a way out: the pie is back, and the button's late release
        // and moves choose nothing on it.
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        slideTo(QStringLiteral("E"));
        QPointer<QObject> slid = reel();
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!host->property("controlActive").toBool());
        QVERIFY(!host->property("ownsPointer").toBool());
        QVERIFY(!slid || !slid->property("scrubbing").toBool()); // folding, with no letter in its hub
        call("pointerMoved", sliceCentre(pie, 5));
        call("pointerReleased", sliceCentre(pie, 0));
        QVERIFY(!host->property("controlActive").toBool());
        QVERIFY(pie->property("open").toBool());
        QCOMPARE(activated.count(), 0);
        // The next press is an ordinary one.
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        QVERIFY(!host->property("ownsPointer").toBool());
        // The whole pie dismissed during a slide, likewise.
        slideTo(QStringLiteral("E"));
        QMetaObject::invokeMethod(host, "dismiss");
        QVERIFY(!pie->property("open").toBool());
        QVERIFY(!host->property("ownsPointer").toBool());
    }

    void reelBackRestoresThePie()
    {
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        click(reel()->property("backCenter").toPointF());
        QVERIFY(!host->property("controlActive").toBool());
        QVERIFY(pie->property("open").toBool());
        QCOMPARE(pie->property("aimedIndex").toInt(), 3);
    }

    /// Every edge the controls draw is anti-aliased (audit CT-01): a plain
    /// Rectangle is stair-stepped once it is round, rotated or under a
    /// rotation, and every Shape uses the curve renderer.
    static void checkEdges(QQuickItem *item, bool turned, QStringList &faults)
    {
        const QByteArray cls = item->metaObject()->className();
        bool under = turned || item->rotation() != 0;
        QQmlListReference transforms(item, "transform");
        if (transforms.isValid() && transforms.count() > 0) {
            under = true;
        }
        if (cls.startsWith("QQuickRectangle") && item->isVisible() && !item->antialiasing()
            && (item->property("radius").toDouble() > 0 || under)) {
            faults << QStringLiteral("Rectangle %1 (%2) in %3").arg(item->objectName(), QString::number(item->width()),
                                                                 item->parentItem() ? QString::fromUtf8(item->parentItem()->metaObject()->className()) : QString());
        }
        if (cls.startsWith("QQuickShape")) {
            const QMetaObject *mo = item->metaObject();
            const QMetaEnum e = mo->enumerator(mo->indexOfEnumerator("RendererType"));
            if (item->property("preferredRendererType").toInt() != e.keyToValue("CurveRenderer")) {
                faults << QStringLiteral("Shape without the curve renderer in %1").arg(QString::fromUtf8(item->parentItem()->metaObject()->className()));
            }
        }
        for (QQuickItem *child : item->childItems()) {
            checkEdges(child, under, faults);
        }
    }
    void everyEdgeIsAntiAliased()
    {
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QVERIFY(layer);
        // Volume (dial), Contacts (reel), Timer (detent), Accent (wheel), Night light (pad).
        for (const int slice : {0, 3, 4, 6, 7}) {
            click(sliceCentre(pie, slice));
            QVERIFY2(host->property("controlActive").toBool(), qPrintable(QString::number(slice)));
            // The reel's hub glow and the dial's trail show only while lit or turning.
            QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, true));
            QStringList faults;
            checkEdges(layer, false, faults);
            QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, false));
            QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QLatin1String("; "))));
            QMetaObject::invokeMethod(host, "back");
        }
        // The pull, held past the rim.
        pullTo(30);
        QVERIFY(pull());
        QStringList faults;
        checkEdges(layer, false, faults);
        call("pointerReleased", alongSlice(pie, 5, rim() + 30));
        QVERIFY2(faults.isEmpty(), qPrintable(faults.join(QLatin1String("; "))));
    }

    void aClosedControlFoldsIntoItsHub()
    {
        // A control that closes with the whole pie: its view folds into the hub
        // (360 ms at the default look's motion) before the host drops it.
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        click(sliceCentre(pie, 0));
        QPointer<QObject> closed = dial();
        QVERIFY(closed);
        click(closed->property("backCenter").toPointF());
        QVERIFY(!dial());
        QVERIFY(!host->property("controlActive").toBool());
        QCOMPARE(host->property("closing").value<QObject *>(), closed.data());
        QCOMPARE(host->property("closingType").toString(), QStringLiteral("dial"));
        QTest::qWait(100);
        QCOMPARE(host->property("closing").value<QObject *>(), closed.data()); // still folding
        // Done by the view, well before the host's own timeout.
        QTRY_VERIFY_WITH_TIMEOUT(!host->property("closing").value<QObject *>(), 1000);
        QTRY_VERIFY(closed.isNull());
    }

    void aControlNearAnEdgeSaysWhereThePieIs()
    {
        // Near a screen edge the engine moves the control to stay whole on
        // screen. The host says how far, for its view to glide there from the
        // pie's place and back with the morph (maintainer decision 2026-12-01:
        // the move is animated; morph_test.cpp).
        QMetaObject::invokeMethod(pie, "dismiss");
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summonAt", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QString::fromUtf8(menu)), Q_ARG(QVariant, 40),
                                          Q_ARG(QVariant, 400)));
        QVERIFY(ok.toBool());
        const QVariantMap pieLevel = newest(pie);
        const QPointF piePlace(pieLevel.value(QStringLiteral("x")).toDouble(), pieLevel.value(QStringLiteral("y")).toDouble());
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        const QPointF c = dial()->property("center").toPointF();
        const double r = dial()->property("radius").toDouble();
        QVERIFY(c.x() - r >= 0); // whole on screen
        const QPointF shift = host->property("shift").toPointF();
        QCOMPARE(c + shift, piePlace);
        QVERIFY(shift.x() < 0);
        QMetaObject::invokeMethod(host, "back");
        QCOMPARE(host->property("closingShift").toPointF(), shift);
        QCOMPARE(host->property("shift").toPointF(), QPointF());
        QTRY_VERIFY_WITH_TIMEOUT(!host->property("closing").value<QObject *>(), 1000);
        // In the middle of the screen nothing moves.
        QMetaObject::invokeMethod(pie, "dismiss");
        summon();
        click(sliceCentre(pie, 0));
        QCOMPARE(host->property("shift").toPointF(), QPointF());
    }

    void aControlOpeningStopsTheFold()
    {
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        QMetaObject::invokeMethod(host, "back");
        QCOMPARE(host->property("closingType").toString(), QStringLiteral("reel"));
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        QVERIFY(!host->property("closing").value<QObject *>());
    }

    void detentDialClicksAtEachStep()
    {
        QObject *timer = root->property("timer").value<QObject *>();
        timer->setProperty("current", 25);
        QSignalSpy ticked(host, SIGNAL(ticked(QString, int)));
        click(sliceCentre(pie, 4));
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("detent-dial"));
        QVERIFY(dial());
        QVERIFY(dial()->property("detent").toBool());
        QCOMPARE(dial()->property("valueText").toString(), QStringLiteral("25 min"));
        QCOMPARE(dial()->property("arcStart").toDouble(), 210.0);
        QCOMPARE(dial()->property("arcAngle").toDouble(), 125.0);
        QCOMPARE(dial()->property("stopCount").toInt(), 61);
        // 0, 10, ..., 60 and the current 25 (rule 2.11, plate p. 42).
        const QVariantList labels = dial()->property("labels").toList();
        QCOMPARE(labels.size(), 8);
        QCOMPARE(labels[3].toMap().value(QStringLiteral("text")).toString(), QStringLiteral("25"));
        QVERIFY(labels[3].toMap().value(QStringLiteral("current")).toBool());
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 3));
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
        QCOMPARE(timer->property("current").toDouble(), 27.0);
        QCOMPARE(ticked.count(), 4);
        QCOMPARE(ticked.first().at(0).toString(), QStringLiteral("detent-dial"));
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!host->property("controlActive").toBool());
        QVERIFY(!dial());
    }

    void detentDialStepsThroughListedStops()
    {
        // Binding interface version 4: a QML binding lists its detents.
        QObject *timer = root->property("timer").value<QObject *>();
        timer->setProperty("detents", QVariantList{1, 3, 5, 10, 15, 30, 60});
        timer->setProperty("current", 5);
        click(sliceCentre(pie, 4));
        QVERIFY(dial());
        QCOMPARE(dial()->property("degreesPerStep").toDouble(), 50.0);
        QCOMPARE(dial()->property("labels").toList().size(), 7);
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 2));
        QCOMPARE(timer->property("current").toDouble(), 15.0);
        QCOMPARE(dial()->property("arcAngle").toDouble(), 200.0);
        QMetaObject::invokeMethod(host, "back");
        timer->setProperty("detents", QVariantList{});
    }

    void pullOnlyAimsOnAClick()
    {
        // Rule 2.14: a click, Enter or a stroke never runs a pull slice.
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        click(sliceCentre(pie, 5));
        QCOMPARE(pie->property("aimedIndex").toInt(), 5);
        QMetaObject::invokeMethod(host, "select");
        QVERIFY(pie->property("open").toBool());
        QCOMPARE(activated.count(), 0);
        QVERIFY(!pull());
    }

    void pullPastTheNotchConfirms()
    {
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        QSignalSpy ticked(host, SIGNAL(ticked(QString, int)));
        pullTo(40);
        QVERIFY(pull());
        QVERIFY(pull()->property("held").toBool());
        QVERIFY(!pull()->property("locked").toBool());
        QCOMPARE(pull()->property("label").toString(), QStringLiteral("Delete"));
        QVERIFY(std::abs(pull()->property("progress").toDouble() - 40.0 / notch) < 1e-6);
        for (double d = 48; d <= notch + 10; d += 8) {
            call("pointerMoved", alongSlice(pie, 5, rim() + d));
        }
        QVERIFY(pull()->property("locked").toBool());
        QCOMPARE(ticked.count(), 1); // the one strong click
        QCOMPARE(ticked.first().at(0).toString(), QStringLiteral("pull"));
        call("pointerReleased", alongSlice(pie, 5, rim() + notch + 8));
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), QStringList{QStringLiteral("trash")});
        QVERIFY(!pie->property("open").toBool());
        QVERIFY(!pull());
    }

    void pullReleasedEarlySpringsBack()
    {
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        pullTo(60);
        // Dragged sideways over another slice and let go there: still only a cancel.
        const QPointF elsewhere = alongSlice(pie, 0, rim() + 60);
        call("pointerReleased", elsewhere);
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
        QCOMPARE(pie->property("aimedIndex").toInt(), 5);
        QVERIFY(pull());
        QVERIFY(!pull()->property("held").toBool()); // drawn while it springs back
        QTRY_VERIFY(!pull());
    }

    void aCancelledPressChoosesNothing()
    {
        // IN-2: a press that ends with no release (a touch hold that became
        // another gesture) ends with no outcome, wherever it is.
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        // A pull past the notch springs back.
        pullTo(notch + 18);
        QVERIFY(pull()->property("locked").toBool());
        QVERIFY(QMetaObject::invokeMethod(host, "pointerCancelled"));
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
        QTRY_VERIFY(!pull());
        // On the pie: the press is let go, nothing is chosen.
        if (pie->metaObject()->indexOfMethod("pointerCancelled()") >= 0) {
            const QPointF wifiSlice = sliceCentre(pie, 2);
            call("pointerMoved", wifiSlice);
            call("pointerPressed", wifiSlice);
            QVERIFY(QMetaObject::invokeMethod(host, "pointerCancelled"));
            QVERIFY(!pie->property("held").toBool());
            QVERIFY(wifi->property("on").toBool());
            QCOMPARE(activated.count(), 0);
        }
        // A dial spun by its grip stops where it is: no fling.
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        const QPointF c = dial()->property("center").toPointF();
        const double r = dial()->property("radius").toDouble() * 0.8;
        const auto at = [&](double deg) {
            const double a = (deg - 90) * M_PI / 180;
            return c + QPointF(r * std::cos(a), r * std::sin(a));
        };
        call("pointerPressed", at(0));
        for (int i = 1; i <= 4; ++i) {
            QTest::qSleep(10);
            call("pointerMoved", at(6.0 * i));
        }
        const double turned = volume->property("value").toDouble();
        QVERIFY(QMetaObject::invokeMethod(host, "pointerCancelled"));
        QVERIFY(!dial()->property("moving").toBool());
        QCOMPARE(volume->property("value").toDouble(), turned);
        // The release that never came does nothing if it comes late; neither
        // does a move.
        call("pointerMoved", at(60));
        call("pointerReleased", at(60));
        QCOMPARE(volume->property("value").toDouble(), turned);
        // A press on Back, cancelled, does not go back.
        const QPointF back = dial()->property("backCenter").toPointF();
        call("pointerPressed", back);
        QVERIFY(QMetaObject::invokeMethod(host, "pointerCancelled"));
        QVERIFY(dial());
    }

    void pullDraggedBackOutUnlocks()
    {
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        pullTo(notch + 18);
        QVERIFY(pull()->property("locked").toBool());
        call("pointerMoved", alongSlice(pie, 5, rim() + notch - 30));
        QVERIFY(!pull()->property("locked").toBool());
        call("pointerReleased", alongSlice(pie, 5, rim() + notch - 30));
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
    }

    void aPullSnappedThenBroughtBackShortOfTheNotchCancels()
    {
        // The maintainer, 2026-12-13: only a release while snapped runs the
        // action. Brought back out of the snap, even a little short of the
        // notch (inside the old 25 px of give), nothing happens.
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        QSignalSpy pulsed(host, SIGNAL(pulsed(QString, double)));
        pullTo(notch + 18);
        QVERIFY(pull()->property("locked").toBool());
        // Snapped: it is drawn at the notch, however far out the pointer
        // goes (the maintainer, 2026-12-16), and no pulses come.
        call("pointerMoved", alongSlice(pie, 5, rim() + notch + 60));
        QVERIFY(std::abs(pull()->property("drawn").toDouble() - notch) < 1e-6);
        pulsed.clear();
        QTest::qWait(300);
        QCOMPARE(pulsed.count(), 0);
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        const std::function<QQuickItem *(QQuickItem *, const QString &)> named = [&named](QQuickItem *item, const QString &name) -> QQuickItem * {
            if (item->objectName() == name) {
                return item;
            }
            for (QQuickItem *c : item->childItems()) {
                if (QQuickItem *found = named(c, name)) {
                    return found;
                }
            }
            return nullptr;
        };
        QQuickItem *view = named(layer, QStringLiteral("pullHint"))->parentItem();
        QCOMPARE(view->property("shake").toDouble(), 0.0);
        // Back out of the snap: it unsnaps and comes in with the pointer;
        // the pulses resume.
        call("pointerMoved", alongSlice(pie, 5, rim() + notch - 10));
        QVERIFY(!pull()->property("locked").toBool());
        QVERIFY(std::abs(pull()->property("drawn").toDouble() - (notch - 10)) < 1e-6);
        QVERIFY(std::abs(view->property("shown").toDouble() - (notch - 10)) < 1e-6);
        QTRY_VERIFY(pulsed.count() > 0);
        call("pointerReleased", alongSlice(pie, 5, rim() + notch - 10));
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
    }

    void theSnapEndsAtTheNotchAndFollowsBack()
    {
        // The maintainer, 2026-12-16: the stretch animation stops at the
        // click and does not extend past it, and it follows the pointer back.
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        layer->setProperty("motionScale", 1);
        const std::function<QQuickItem *(QQuickItem *)> findView = [&findView](QQuickItem *item) -> QQuickItem * {
            if (item->objectName() == QLatin1String("pullHint")) {
                return item->parentItem();
            }
            for (QQuickItem *c : item->childItems()) {
                if (QQuickItem *found = findView(c)) {
                    return found;
                }
            }
            return nullptr;
        };
        pullTo(notch - 4);
        QQuickItem *view = findView(layer);
        QVERIFY(view);
        const auto shown = [view] {
            return view->property("shown").toDouble();
        };
        const double before = shown();
        QVERIFY(before > 0 && before < notch - 20);
        // The snap only grows from where the slice was drawn, to the
        // notch and no further, while the pointer goes on out.
        call("pointerMoved", alongSlice(pie, 5, rim() + notch + 5));
        QVERIFY(pull()->property("locked").toBool());
        // Abrupt (the maintainer, 2026-12-20): in the very call that clicks it has
        // jumped a good part of the way, and the notch is at its brightest.
        QVERIFY2(before < 0.2 * notch, qPrintable(QString::number(before)));
        QVERIFY2(shown() - before >= 0.4 * (notch - before), qPrintable(QStringLiteral("%1 after %2").arg(shown()).arg(before)));
        QCOMPARE(view->property("snapMs").toDouble(), 75.0);
        const auto flash = [&] {
            return findNamed(layer, QStringLiteral("pullNotch"))->property("flash").toDouble();
        };
        QCOMPARE(flash(), 1.0);
        double last = shown();
        double out = notch + 5;
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000 && shown() < notch - 1e-6) {
            QTest::qWait(5);
            call("pointerMoved", alongSlice(pie, 5, rim() + (out += 1)));
            QVERIFY2(shown() >= last - 1e-6 && shown() <= notch + 1e-6, qPrintable(QStringLiteral("%1 after %2").arg(shown()).arg(last)));
            last = shown();
        }
        QVERIFY(std::abs(shown() - notch) < 1e-6);
        // Back in: at the pointer on every move, with nothing easing.
        for (double s = notch - 2; s > 30; s -= 9) {
            call("pointerMoved", alongSlice(pie, 5, rim() + s));
            QVERIFY2(std::abs(shown() - s) < 1e-6, qPrintable(QStringLiteral("%1 at %2").arg(shown()).arg(s)));
        }
        // Out, snapped, and turned back while the snap still plays: no leap
        // on any move, and never past the pointer.
        call("pointerMoved", alongSlice(pie, 5, rim() + notch + 1));
        QVERIFY(pull()->property("locked").toBool());
        QCOMPARE(flash(), 1.0);
        double at = notch;
        for (double s = notch - 3; s > 10; s -= 6) {
            const double was = shown();
            call("pointerMoved", alongSlice(pie, 5, rim() + s));
            QVERIFY2(std::abs(shown() - was) <= at - s + 1e-6, qPrintable(QStringLiteral("%1 after %2 at %3").arg(shown()).arg(was).arg(s)));
            QVERIFY(shown() <= s + 1e-6);
            // Unsnapping is as crisp: the flash is gone with it.
            QVERIFY(pull()->property("locked").toBool() || flash() == 0);
            at = s;
        }
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        call("pointerReleased", alongSlice(pie, 5, rim() + at));
        QCOMPARE(activated.count(), 0);
    }

    void aPullShakesHarderTowardTheNotch()
    {
        // Each pulse moves the red highlight at once, by more nearer the
        // notch, and it settles back over several frames (the Dell probe saw
        // the old 12 + 12 ms jog in one frame of fourteen).
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        layer->setProperty("motionScale", 1);
        const std::function<QQuickItem *(QQuickItem *, const QString &)> named = [&named](QQuickItem *item, const QString &name) -> QQuickItem * {
            if (item->objectName() == name) {
                return item;
            }
            for (QQuickItem *c : item->childItems()) {
                if (QQuickItem *found = named(c, name)) {
                    return found;
                }
            }
            return nullptr;
        };
        const auto peakShake = [&](double d) {
            call("pointerMoved", alongSlice(pie, 5, rim() + d));
            QQuickItem *view = named(layer, QStringLiteral("pullHint"))->parentItem();
            double peak = 0;
            QElapsedTimer t;
            t.start();
            while (t.elapsed() < 400) {
                QTest::qWait(5);
                peak = std::max(peak, std::abs(view->property("shake").toDouble()));
            }
            return peak;
        };
        pullTo(10);
        const double far = peakShake(15);
        const double near = peakShake(notch - 10);
        QVERIFY2(far > 0, qPrintable(QString::number(far)));
        QVERIFY2(near > 2.5 && near <= 4.0, qPrintable(QString::number(near)));
        QVERIFY2(far < near, qPrintable(QStringLiteral("%1 %2").arg(far).arg(near)));
        call("pointerReleased", alongSlice(pie, 5, rim() + notch - 10));
    }

    void aPullClosingWithThePieSaysNothing()
    {
        // Notifications NT-41: the pie closing under a held pull left the
        // pull's view reading a null pull (TypeErrors in the log).
        QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError")));
        pullTo(30);
        QVERIFY(pull());
        QMetaObject::invokeMethod(pie, "dismiss");
        QTRY_VERIFY(!pull());
        QTest::qWait(50);
    }

    void aPulledSliceKeepsItsWordsReadable()
    {
        // Audit CT-12: the slice's label is drawn over the danger fill, and
        // "pull to here" lies wholly past the notch's arc, inside the view.
        pullTo(40);
        QVERIFY(pull());
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QVERIFY(layer);
        // The views are in the visual tree, not always among QObject children.
        const std::function<QQuickItem *(QQuickItem *, const QString &)> named = [&named](QQuickItem *item, const QString &name) -> QQuickItem * {
            if (item->objectName() == name) {
                return item;
            }
            for (QQuickItem *c : item->childItems()) {
                if (QQuickItem *found = named(c, name)) {
                    return found;
                }
            }
            return nullptr;
        };
        QQuickItem *label = named(layer, QStringLiteral("pullLabel"));
        QQuickItem *hint = named(layer, QStringLiteral("pullHint"));
        QVERIFY(label && hint);
        QCOMPARE(label->property("text").toString(), QStringLiteral("Delete"));
        QQuickItem *view = hint->parentItem();
        const QPointF c(view->property("cx").toDouble(), view->property("cy").toDouble());
        const double arc = view->property("grab").toDouble() + view->property("notchAt").toDouble();
        const QRectF r(hint->position(), QSizeF(hint->width(), hint->height()));
        QVERIFY(r.width() > 0);
        // The nearest point of the text's box to the pie's centre is past the arc (3 px stroke).
        const QPointF nearest(std::clamp(c.x(), r.left(), r.right()), std::clamp(c.y(), r.top(), r.bottom()));
        QVERIFY2(QLineF(c, nearest).length() > arc + 1.5, qPrintable(QStringLiteral("%1 <= %2").arg(QLineF(c, nearest).length()).arg(arc)));
        QVERIFY(r.left() >= 0 && r.top() >= 0 && r.right() <= view->width() && r.bottom() <= view->height());
        call("pointerReleased", alongSlice(pie, 5, rim() + 40));
        QTRY_VERIFY(!pull());
    }

    void thePieTurnsWithThePull()
    {
        // The rotating pull (maintainer, 2026-12-10): pulled off to the side,
        // the pie turns so the slice points at the pointer, the pull is
        // measured from the centre, and the view draws along the turn. Let
        // go, the pie turns back. A trigger has no direction: no turn.
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104 (setPullAngle, endPull, levels[].rotation)");
        }
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        const auto rotation = [&] {
            return newestTurn(pie);
        };
        const double unturned = newest(pie).value(QStringLiteral("slices")).toList().at(5).toMap().value(QStringLiteral("center")).toDouble();
        const QPointF c(newest(pie).value(QStringLiteral("x")).toDouble(), newest(pie).value(QStringLiteral("y")).toDouble());
        const auto around = [&](double angle, double d) {
            const double a = (angle - 90) * M_PI / 180;
            return c + QPointF(d * std::cos(a), d * std::sin(a));
        };
        pullTo(20);
        QVERIFY(pull() && pull()->property("held").toBool());
        // Round 60 degrees, still 30 past the rim.
        const double turnedTo = unturned + 60;
        for (double a = unturned + 10; a <= turnedTo; a += 10) {
            call("pointerMoved", around(a, rim() + 30));
        }
        QVERIFY(std::abs(pull()->property("direction").toDouble() - std::fmod(turnedTo, 360)) < 1e-6);
        QVERIFY(std::abs(pull()->property("stretch").toDouble() - 30) < 1e-6);
        QVERIFY(std::abs(std::remainder(rotation() - 60, 360)) < 1e-6);
        // Where the slice is drawn: its centre in the levels, plus the part of
        // the turn the engine applies as a transform (ringTurn, #117).
        const double drawnAt = newest(pie).value(QStringLiteral("slices")).toList().at(5).toMap().value(QStringLiteral("center")).toDouble()
            + newestTurn(pie) - newest(pie).value(QStringLiteral("rotation")).toDouble();
        QVERIFY(std::abs(std::remainder(drawnAt - turnedTo, 360)) < 1e-6);
        // The drawn pull lags the pointer (resistance).
        QVERIFY(pull()->property("drawn").toDouble() < 30);
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        const std::function<QQuickItem *(QQuickItem *, const QString &)> named = [&named](QQuickItem *item, const QString &name) -> QQuickItem * {
            if (item->objectName() == name) {
                return item;
            }
            for (QQuickItem *child : item->childItems()) {
                if (QQuickItem *found = named(child, name)) {
                    return found;
                }
            }
            return nullptr;
        };
        QQuickItem *view = named(layer, QStringLiteral("pullHint"))->parentItem();
        QVERIFY(std::abs(std::remainder(view->property("angle").toDouble() - turnedTo, 360)) < 1e-6);
        {
            // The shapes are drawn unturned in a frame that turns with the
            // pie (pull performance): a point along the pull's own direction
            // lands where the turned drawing had it.
            QQuickItem *frame = named(layer, QStringLiteral("pullHighlight"))->parentItem();
            QVERIFY(frame);
            QCOMPARE(frame->rotation(), view->property("turn").toDouble());
            const double r = view->property("outer").toDouble();
            const double own = view->property("ownAngle").toDouble() * M_PI / 180;
            const double drawn = view->property("angle").toDouble() * M_PI / 180;
            const QPointF there = frame->mapToItem(view, QPointF(r * std::sin(own), -r * std::cos(own)));
            const QPointF expected(view->property("cx").toDouble() + r * std::sin(drawn), view->property("cy").toDouble() - r * std::cos(drawn));
            QVERIFY2(QLineF(there, expected).length() < 0.01, qPrintable(QStringLiteral("(%1, %2) vs (%3, %4)").arg(there.x()).arg(there.y()).arg(expected.x()).arg(expected.y())));
        }
        // A screen reader sees the pull as a progress bar named by its slice.
        QQuickItem *access = named(layer, QStringLiteral("pullAccess"));
        QVERIFY(access);
        QAccessibleInterface *pullFace = QAccessible::queryAccessibleInterface(access);
        QVERIFY(pullFace);
        QCOMPARE(pullFace->role(), QAccessible::ProgressBar);
        QCOMPARE(pullFace->text(QAccessible::Name), pull()->property("label").toString());
        QVERIFY(!pullFace->text(QAccessible::Name).isEmpty());
        QCOMPARE(pullFace->text(QAccessible::Description), QStringLiteral("%1%").arg(std::lround(100 * pull()->property("progress").toDouble())));
        // Qt Quick gives a ProgressBar item a value interface only from Qt 6.9.3
        // and 6.10 (and late 6.8 patches); before that the description above
        // carries the same number. Debian 13 ships Qt 6.8.2.
        if (QAccessibleValueInterface *pullValue = pullFace->valueInterface())
            QCOMPARE(pullValue->currentValue().toDouble(), double(std::lround(100 * pull()->property("progress").toDouble())));
        else if (QLibraryInfo::version() >= QVersionNumber(6, 10))
            QFAIL("The pull's progress bar has no value interface");
        else
            qInfo("Skipped the pull's value interface: Qt %s gives a QML ProgressBar none", qVersion());
        // Let go early: nothing runs, and the pie turns back.
        call("pointerReleased", around(turnedTo, rim() + 30));
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
        QTRY_VERIFY(std::abs(rotation()) < 1e-6);
        QTRY_VERIFY(!pull());
        // Pulled round and on to the notch there: the action runs.
        pullTo(20);
        for (double a = unturned - 10; a >= unturned - 90; a -= 10) {
            call("pointerMoved", around(a, rim() + 30));
        }
        call("pointerMoved", around(unturned - 90, rim() + notch + 8));
        QVERIFY(pull()->property("locked").toBool());
        QVERIFY(std::abs(std::remainder(rotation() + 90, 360)) < 1e-6);
        QCOMPARE(QAccessible::queryAccessibleInterface(named(layer, QStringLiteral("pullAccess")))->text(QAccessible::Description), QStringLiteral("Release to confirm"));
        call("pointerReleased", around(unturned - 90, rim() + notch + 8));
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), QStringList{QStringLiteral("trash")});
    }

    void aPieAtTheBottomEdgePullsUpward()
    {
        // The table's bug 1 (with pie-engine#104): a widget's ring low on the
        // screen has its pull slice pointing down, toward the edge. Pulled
        // out past the rim, then swung round and up to the notch, the ring
        // turns with it and the action runs. Every point is on screen.
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        // As the table's widget pie: a hollow ring round a small widget low
        // on the screen (rules 2.32, 2.39), which stays a whole ring at the
        // edge, with Remove, a pull, pointing down. (A pie summoned at a point
        // becomes a fan facing up near the bottom edge, and never points a
        // slice off it.) The engine's layout decides which slice points down:
        // summoned once to find it, then again with Remove there.
        const auto widget = [](int removeAt) {
            QStringList items;
            const char *others[] = {"open", "move", "settings"};
            for (int i = 0, other = 0; i < 4; ++i) {
                items << (i == removeAt ? QStringLiteral(R"({"id":"trash","label":"Remove","control":{"type":"pull"},"action":{"type":"remove"}})")
                                        : QStringLiteral(R"({"id":"%1","label":"%1","action":{"type":"%1"}})").arg(QLatin1String(others[other++])));
            }
            return QStringLiteral(R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"widget","label":"Widget","items":[%1]}})").arg(items.join(QLatin1Char(',')));
        };
        const auto summonWidget = [&](int removeAt) {
            QMetaObject::invokeMethod(pie, "dismiss");
            QVariant ok;
            QVERIFY(QMetaObject::invokeMethod(root.get(), "summonRing", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, widget(removeAt)), Q_ARG(QVariant, 600),
                                              Q_ARG(QVariant, 720), Q_ARG(QVariant, 80), Q_ARG(QVariant, 70)));
            QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
        };
        summonWidget(0);
        int remove = 0;
        double best = 360;
        const QVariantList first = newest(pie).value(QStringLiteral("slices")).toList();
        for (int i = 0; i < first.size(); ++i) {
            const double off = std::abs(std::remainder(first.at(i).toMap().value(QStringLiteral("center")).toDouble() - 180, 360));
            if (off < best) {
                best = off;
                remove = i;
            }
        }
        summonWidget(remove);
        const QRectF screen(0, 0, 1280, 800);
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const QVariantMap slice = lv.value(QStringLiteral("slices")).toList().at(remove).toMap();
        QCOMPARE(slice.value(QStringLiteral("label")).toString(), QStringLiteral("Remove"));
        const QString geometry = QStringLiteral("ring at %1,%2, rim %3, form %4, Remove at %5 degrees")
                                     .arg(c.x())
                                     .arg(c.y())
                                     .arg(rim())
                                     .arg(lv.value(QStringLiteral("form")).toInt())
                                     .arg(slice.value(QStringLiteral("center")).toDouble());
        // Straight down.
        QVERIFY2(std::abs(std::remainder(slice.value(QStringLiteral("center")).toDouble() - 180, 360)) < 1e-6, qPrintable(geometry));
        const double from = slice.value(QStringLiteral("from")).toDouble();
        const double to = slice.value(QStringLiteral("to")).toDouble();
        const auto around = [&](double angle, double d) {
            const double a = (angle - 90) * M_PI / 180;
            return c + QPointF(d * std::cos(a), d * std::sin(a));
        };
        // (The engine still keeps a pull's whole reach clear round a hollow
        // ring, so the notch straight down is on screen here too; the table's
        // widget may lie lower than this ring can follow. What is tested is
        // the way up: the pull swung round to 12 o'clock and confirmed there.)
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        const auto move = [&](const QPointF &p) {
            QVERIFY2(screen.contains(p), qPrintable(QStringLiteral("%1,%2 is off screen").arg(p.x()).arg(p.y())));
            call("pointerMoved", p);
        };
        // Press on the slice, then out past the rim near its upper side.
        const QPointF press = sliceCentre(pie, remove);
        call("pointerMoved", press);
        call("pointerPressed", press);
        const double side = std::cos(from * M_PI / 180) > std::cos(to * M_PI / 180) ? from + 3 : to - 3;
        for (double d = (lv.value(QStringLiteral("innerRadius")).toDouble() + rim()) / 2; d <= rim() + 4; d += 6) {
            move(around(side, d));
        }
        move(around(side, rim() + 4));
        QVERIFY(pull() && pull()->property("held").toBool());
        // Round the rim to 12 o'clock, the short way, then out to the notch.
        const double toTop = std::remainder(0 - side, 360);
        for (int i = 1; i <= 12; ++i) {
            move(around(side + toTop * i / 12, rim() + 4 + i));
        }
        for (double d = rim() + 20; d <= rim() + notch + 12; d += 8) {
            move(around(0, d));
        }
        QVERIFY(pull()->property("locked").toBool());
        QVERIFY(std::abs(std::remainder(pull()->property("direction").toDouble(), 360)) < 1e-6);
        // The ring has turned Remove from straight down to straight up.
        const double turned = newestTurn(pie);
        QVERIFY2(std::abs(std::remainder(turned - 180, 360)) < 1e-6, qPrintable(QString::number(turned)));
        call("pointerReleased", around(0, rim() + notch + 12));
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), QStringList{QStringLiteral("trash")});
        QVERIFY(!pie->property("open").toBool());
    }

    // The notch is 150 px out since 2026-12-20: still within reach wherever a
    // pie is summoned on a 1280 x 800 screen, at every zoom.
    void theNotchIsReachableAtTheEdgesOfASmallScreen_data()
    {
        QTest::addColumn<QPointF>("at");
        QTest::addColumn<int>("zoomBy");
        const std::pair<const char *, QPointF> places[] = {
            {"middle", {640, 400}},   {"left edge", {0, 400}},     {"right edge", {1279, 400}},      {"top edge", {640, 0}},
            {"bottom edge", {640, 799}}, {"a corner", {0, 799}}, {"near the bottom", {640, 640}}, {"near a corner", {1150, 690}},
        };
        for (const auto &[name, at] : places) {
            for (const int by : {-6, 0, 3, 6, 10}) { // zoom 0.51, 1, 1.4, 1.97 and 3 (the most)
                QTest::newRow(qPrintable(QStringLiteral("%1, zoom %2").arg(QLatin1String(name)).arg(std::min(3.0, std::pow(1.12, by)), 0, 'f', 2))) << at << by;
            }
        }
    }
    void theNotchIsReachableAtTheEdgesOfASmallScreen()
    {
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        QFETCH(QPointF, at);
        QFETCH(int, zoomBy);
        const QRectF pixels(0, 0, 1279, 799); // where a pointer can be
        struct Restore {
            QObject *pie;
            ~Restore()
            {
                QMetaObject::invokeMethod(pie, "dismiss");
                pie->setProperty("rememberZoom", true);
            }
        } restore{pie};
        QMetaObject::invokeMethod(pie, "dismiss");
        pie->setProperty("rememberZoom", false);
        // The pull is on a slice that can be pressed: at zoom 3 the pie is
        // taller than the screen, and at its left edge some slices lie off it.
        int slice = 5;
        QPointF press;
        for (;; --slice) {
            QVERIFY(slice >= 0);
            QStringList items;
            for (int n = 0; n < 6; ++n) {
                items << (n == slice ? QStringLiteral(R"({"id":"trash","label":"Delete","control":{"type":"pull"},"action":{"type":"file.delete"}})")
                                   : QStringLiteral(R"({"id":"item%1","label":"Item","action":{"type":"open"}})").arg(n));
            }
            const QString json = QStringLiteral(R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"file","label":"File","items":[%1]}})").arg(items.join(QLatin1Char(',')));
            QVariant ok;
            QMetaObject::invokeMethod(pie, "dismiss");
            QVERIFY(QMetaObject::invokeMethod(root.get(), "summonRingsAt", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, json), Q_ARG(QVariant, at.x()), Q_ARG(QVariant, at.y())));
            QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
            QMetaObject::invokeMethod(pie, "zoomBy", Q_ARG(int, zoomBy));
            press = sliceCentre(pie, slice);
            if (pixels.contains(press)) {
                break;
            }
        }
        const double zoom = pie->property("zoom").toDouble();
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const QString geometry = QStringLiteral("centre %1,%2, rim %3, zoom %4, pressed at %5,%6").arg(c.x()).arg(c.y()).arg(rim()).arg(zoom).arg(press.x()).arg(press.y());
        call("pointerMoved", press);
        call("pointerPressed", press);
        QVERIFY2(pull(), qPrintable(geometry));
        const double out = pull()->property("grab").toDouble() + pull()->property("notch").toDouble();
        // The directions in which the whole way to the notch is on screen.
        int free = 0, best = -1;
        for (int a = 0; a < 360; ++a) {
            const QPointF p = c + QPointF(out * std::sin(a * M_PI / 180), -out * std::cos(a * M_PI / 180));
            if (pixels.contains(p)) {
                ++free;
                best = a;
            }
        }
        qInfo("%s: notch %.0f px (%.0f at zoom 1), %d of 360 directions", qPrintable(geometry), pull()->property("notch").toDouble(), pull()->property("notch").toDouble() / zoom, free);
        QVERIFY2(pull()->property("notch").toDouble() <= notch * zoom + 1e-6, qPrintable(geometry));
        // Out past the rim along the slice, round to that direction (or the
        // farthest corner, where the notch came in to it), and out.
        const auto around = [&](double a, double d) {
            return c + QPointF(d * std::sin(a * M_PI / 180), -d * std::cos(a * M_PI / 180));
        };
        const QPointF end = free > 0 ? around(best, out) : QPointF(c.x() < 640 ? 1279 : 0, c.y() < 400 ? 799 : 0);
        const double dir = newest(pie).value(QStringLiteral("slices")).toList().at(slice).toMap().value(QStringLiteral("center")).toDouble();
        const double turn = std::remainder(std::atan2(end.x() - c.x(), c.y() - end.y()) * 180 / M_PI - dir, 360);
        for (int i = 0; i <= 20; ++i) {
            call("pointerMoved", around(dir + turn * i / 20, rim() + 4));
            QVERIFY2(pull() && pull()->property("held").toBool(), qPrintable(geometry));
        }
        call("pointerMoved", end);
        QVERIFY2(pull()->property("locked").toBool(), qPrintable(geometry));
        QVERIFY(QMetaObject::invokeMethod(host, "pointerCancelled"));
    }

    void aChildRingPullReachesItsNotchOnASmallScreen()
    {
        // Round 32, item 35: a child ring is centred on its pie, so from
        // about zoom 2 on a 1366 x 768 screen its rim plus the notch
        // (at zoom 1) lies further out than any point on screen. Pulled out
        // to the farthest corner, the slice never snapped, and a release
        // there only sprang back. The notch now comes in to that corner.
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        const QRectF screen(0, 0, 1366, 768);
        struct Restore {
            QObject *pie;
            ~Restore()
            {
                QMetaObject::invokeMethod(pie, "dismiss");
                pie->setProperty("screen", QRectF(0, 0, 1280, 800));
                pie->setProperty("rememberZoom", true);
            }
        } restore{pie};
        QMetaObject::invokeMethod(pie, "dismiss");
        pie->setProperty("rememberZoom", false); // starts at 1, and saves nothing
        pie->setProperty("screen", screen);
        const char *json = R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"file","label":"File","items":[
          {"id":"open","label":"Open","action":{"type":"open"}},
          {"id":"edit","label":"Edit","items":[
            {"id":"copy","label":"Copy","action":{"type":"copy"}},{"id":"rename","label":"Rename","action":{"type":"rename"}},
            {"id":"trash","label":"Delete","control":{"type":"pull"},"action":{"type":"file.delete"}},
            {"id":"share","label":"Share","action":{"type":"share"}}]},
          {"id":"info","label":"Info","action":{"type":"info"}},
          {"id":"pin","label":"Pin","action":{"type":"pin"}}]}})";
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summonRingsAt", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QString::fromUtf8(json)),
                                          Q_ARG(QVariant, screen.center().x()), Q_ARG(QVariant, screen.center().y())));
        QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
        QMetaObject::invokeMethod(pie, "zoomBy", Q_ARG(int, 7)); // 1.12^7: about 2.21
        const double zoom = pie->property("zoom").toDouble();
        QVERIFY2(zoom > 2.2 && zoom < 2.25, qPrintable(QString::number(zoom)));
        click(sliceCentre(pie, 1)); // Edit: its child ring
        const QVariantMap lv = newest(pie);
        const QVariantList slices = lv.value(QStringLiteral("slices")).toList();
        QCOMPARE(slices.size(), 4);
        const QVariantMap slice = slices.at(2).toMap();
        QCOMPARE(slice.value(QStringLiteral("label")).toString(), QStringLiteral("Delete"));
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const double corner = std::hypot(std::max(c.x(), screen.width() - c.x()), std::max(c.y(), screen.height() - c.y()));
        const QString geometry = QStringLiteral("ring at %1,%2, inner %3, rim %4, zoom %5, farthest corner %6")
                                     .arg(c.x())
                                     .arg(c.y())
                                     .arg(lv.value(QStringLiteral("innerRadius")).toDouble())
                                     .arg(rim())
                                     .arg(zoom)
                                     .arg(corner);
        // The case: a ring outside the pie's rim, whose own rim is on screen,
        // but not the full notch past it.
        QVERIFY2(lv.value(QStringLiteral("innerRadius")).toDouble() > 150 * zoom && rim() < corner && rim() + notch * zoom > corner,
                 qPrintable(geometry));
        const auto around = [&](double angle, double d) {
            const double a = (angle - 90) * M_PI / 180;
            return c + QPointF(d * std::cos(a), d * std::sin(a));
        };
        const auto move = [&](const QPointF &p) {
            QVERIFY2(p.x() >= 0 && p.y() >= 0 && p.x() <= screen.width() - 1 && p.y() <= screen.height() - 1,
                     qPrintable(QStringLiteral("%1,%2 is off screen; %3").arg(p.x()).arg(p.y()).arg(geometry)));
            call("pointerMoved", p);
        };
        // Pressed on Delete and pulled out past the rim.
        const double dir = slice.value(QStringLiteral("center")).toDouble();
        const QPointF press = sliceCentre(pie, 2);
        call("pointerMoved", press);
        call("pointerPressed", press);
        for (double d = (lv.value(QStringLiteral("innerRadius")).toDouble() + rim()) / 2; d <= rim() + 4; d += 6) {
            move(around(dir, d));
        }
        move(around(dir, rim() + 4));
        QVERIFY2(pull() && pull()->property("held").toBool(), qPrintable(geometry));
        // The snap stays where it can be reached, and no nearer than it must.
        const double reached = pull()->property("grab").toDouble() + pull()->property("notch").toDouble();
        QVERIFY2(reached <= corner - 1 && reached >= corner - 3, qPrintable(QStringLiteral("snaps %1 out; %2").arg(reached).arg(geometry)));
        // Round the rim to the nearest screen corner, then out into it.
        double toCorner = 360;
        QPointF into;
        for (const QPointF &k : {screen.topLeft(), screen.topRight(), screen.bottomRight(), screen.bottomLeft()}) {
            const double a = std::remainder(std::atan2(k.x() - c.x(), c.y() - k.y()) * 180 / M_PI - dir, 360);
            if (std::abs(a) < std::abs(toCorner)) {
                toCorner = a;
                into = QPointF(std::min(k.x(), screen.width() - 1), std::min(k.y(), screen.height() - 1)); // the corner's pixel
            }
        }
        for (int i = 1; i <= 12; ++i) {
            move(around(dir + toCorner * i / 12, rim() + 4 + i));
        }
        const double cornerDir = dir + toCorner;
        double d = rim() + 20;
        for (; screen.adjusted(0, 0, -1, -1).contains(around(cornerDir, d + 4)); d += 4) {
            move(around(cornerDir, d));
            QVERIFY(!pull()->property("locked").toBool() || d >= reached - 1e-6);
        }
        // As far as a pointer goes: into the corner.
        move(into);
        QVERIFY2(pull()->property("locked").toBool(), qPrintable(QStringLiteral("not snapped in the corner; %1").arg(geometry)));
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        call("pointerReleased", into);
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList().last(), QStringLiteral("trash"));
        QVERIFY(!pie->property("open").toBool());
    }

    void aTriggerPullFollowsAZoom()
    {
        // A gamepad's right trigger pulls while its left one zooms the pie
        // out (controller row): the pull is measured again on the smaller
        // pie, the trigger as far in as it was, and still confirms.
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        pie->setProperty("rememberZoom", false);
        QMetaObject::invokeMethod(pie, "dismiss");
        summon();
        call("pointerMoved", sliceCentre(pie, 5));
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.5));
        QVERIFY(pull());
        const double rimBefore = rim();
        QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, -1));
        pie->setProperty("rememberZoom", true);
        QVERIFY(rim() < rimBefore);
        QVERIFY(pull() && pull()->property("held").toBool());
        QCOMPARE(pull()->property("rim").toDouble(), rim());
        QVERIFY(std::abs(pull()->property("notch").toDouble() - notch * pie->property("zoom").toDouble()) < 1e-6);
        QVERIFY(std::abs(pull()->property("progress").toDouble() - 0.5) < 1e-6);
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 1));
        QVERIFY(pull()->property("locked").toBool());
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0));
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), QStringList{QStringLiteral("trash")});
    }

    void aTriggerPullDoesNotTurnThePie()
    {
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        click(sliceCentre(pie, 5));
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.6));
        QVERIFY(pull());
        QCOMPARE(newestTurn(pie), 0.0);
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0));
        QTRY_VERIFY(!pull());
    }

    void pullFromAStrokeOutOfTheHub()
    {
        // A press in the hub carried out across the rim grabs the slice at the rim.
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        pullTo(notch + 18, 10);
        QVERIFY(pull() && pull()->property("locked").toBool());
        QCOMPARE(pull()->property("grab").toDouble(), rim());
        call("pointerReleased", alongSlice(pie, 5, rim() + notch + 18));
        QCOMPARE(activated.count(), 1);
    }

    void colorWheelPicksAColor()
    {
        QObject *accent = root->property("accent").value<QObject *>();
        accent->setProperty("currentColor", QColor::fromHsvF(200.0f / 360, 0.5f, 0.8f));
        click(sliceCentre(pie, 6));
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("color-wheel"));
        QObject *wheel = host->property("colorWheel").value<QObject *>();
        QVERIFY(wheel);
        QVERIFY(wheel->property("available").toBool());
        QVERIFY(std::abs(wheel->property("hue").toDouble() - 200) < 0.1);
        // A press straight down at the rim: cyan (hue 180), the softness kept.
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const double rim = lv.value(QStringLiteral("radius")).toDouble();
        call("pointerPressed", c + QPointF(0, rim));
        call("pointerReleased", c + QPointF(0, rim));
        QVERIFY(std::abs(accent->property("currentColor").value<QColor>().hsvSaturationF() - 0.5) < 0.01);
        // Then at the softness disc's edge: full color, the hue kept.
        const QPointF edge = c + QPointF(0, wheel->property("discRadius").toDouble() - 0.01);
        call("pointerPressed", edge);
        call("pointerReleased", edge);
        const QColor picked = accent->property("currentColor").value<QColor>();
        QVERIFY(std::abs(picked.hsvHueF() * 360 - 180) < 0.5);
        QVERIFY(std::abs(picked.hsvSaturationF() - 1) < 0.01);
        QVERIFY(std::abs(picked.valueF() - 0.8) < 0.01); // brightness kept
        QVERIFY(host->property("controlActive").toBool());
        QCOMPARE(wheel->property("code").toString(), QStringLiteral("#00CCCC"));
        // The wheel turns the hue a step a notch.
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 2));
        QVERIFY(std::abs(accent->property("currentColor").value<QColor>().hsvHueF() * 360 - 190) < 0.5);
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!host->property("colorWheel").value<QObject *>());
    }

    // Matrix format version 3 (tick-tock-input): aim, pull and step2, as
    // PieInputArea calls them by name.
    void stickAimsTheColorWheel()
    {
        QObject *accent = root->property("accent").value<QObject *>();
        accent->setProperty("currentColor", QColor::fromHsvF(200.0f / 360, 0.5f, 0.8f));
        click(sliceCentre(pie, 6));
        QVERIFY(QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 91), Q_ARG(qreal, 1)));
        QColor c = accent->property("currentColor").value<QColor>();
        QVERIFY(std::abs(c.hsvHueF() * 360 - 90) < 0.5);
        QVERIFY(std::abs(c.hsvSaturationF() - 0.5) < 0.01); // softness kept
        QVERIFY(std::abs(c.valueF() - 0.8) < 0.01); // brightness stays with the theme
        // Springing back to the middle lets go: nothing changes.
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 270), Q_ARG(qreal, 0.3));
        QVERIFY(std::abs(accent->property("currentColor").value<QColor>().hsvHueF() * 360 - 90) < 0.5);
        // Right and Left step the softness.
        QVERIFY(QMetaObject::invokeMethod(host, "step2", Q_ARG(int, 1)));
        c = accent->property("currentColor").value<QColor>();
        QVERIFY(std::abs(c.hsvSaturationF() - 0.6) < 0.01);
        QVERIFY(std::abs(c.hsvHueF() * 360 - 90) < 0.5);
        QMetaObject::invokeMethod(host, "back");
    }

    void theInputInUseReachesThePie()
    {
        // Input IN-1: PieInputArea writes `input` on its controller, here the
        // host; the pie's hub words follow it.
        QVERIFY(host->setProperty("input", QStringLiteral("keyboard")));
        QCOMPARE(pie->property("input").toString(), QStringLiteral("keyboard"));
        QVERIFY(host->dynamicPropertyNames().isEmpty());
        host->setProperty("input", QStringLiteral("mouse"));
        QCOMPARE(pie->property("input").toString(), QStringLiteral("mouse"));
    }

    void theSticksLastAngleIsNotCarriedOver()
    {
        // Audit CT-32: after the stick turned one dial, a dial opened again
        // does not turn by the difference from the old angle.
        click(sliceCentre(pie, 0));
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 0), Q_ARG(qreal, 1));
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 30), Q_ARG(qreal, 1));
        const double turned = volume->property("current").toDouble();
        QVERIFY(turned > 0.5);
        QMetaObject::invokeMethod(host, "back");
        click(sliceCentre(pie, 0));
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 0), Q_ARG(qreal, 1));
        QCOMPARE(volume->property("current").toDouble(), turned);
        QMetaObject::invokeMethod(host, "back");
    }

    void stickTurnedRoundTurnsTheDial()
    {
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        QSignalSpy ticked(host, SIGNAL(ticked(QString, int)));
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 350), Q_ARG(qreal, 1)); // where it starts: no turn
        QCOMPARE(volume->property("current").toDouble(), 0.5);
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 20), Q_ARG(qreal, 0.9)); // 30 degrees clockwise: five ticks
        QVERIFY(std::abs(volume->property("current").toDouble() - 0.6) < 1e-9);
        QCOMPARE(ticked.count(), 5);
        // Let go, then tilted again elsewhere: a new start, no jump.
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 0), Q_ARG(qreal, 0));
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 200), Q_ARG(qreal, 1));
        QVERIFY(std::abs(volume->property("current").toDouble() - 0.6) < 1e-9);
        // One axis: step2 is a step.
        QMetaObject::invokeMethod(host, "step2", Q_ARG(int, -1));
        QVERIFY(std::abs(volume->property("current").toDouble() - 0.58) < 1e-9);
        QMetaObject::invokeMethod(host, "back");
    }

    void rightAndLeftStepTheHubPadsSecondValue()
    {
        QObject *night = root->property("nightLight").value<QObject *>();
        night->setProperty("current", 0.5);
        night->setProperty("current2", 0.5);
        click(sliceCentre(pie, 7));
        QVERIFY(host->property("hubPad").value<QObject *>());
        QMetaObject::invokeMethod(host, "step2", Q_ARG(int, 1));
        QVERIFY(std::abs(night->property("current2").toDouble() - 0.55) < 1e-9);
        QVERIFY(std::abs(night->property("current").toDouble() - 0.5) < 1e-9);
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QVERIFY(std::abs(night->property("current").toDouble() - 0.55) < 1e-9);
        // The pad takes no stick direction (open point 31).
        QMetaObject::invokeMethod(host, "aim", Q_ARG(qreal, 90), Q_ARG(qreal, 1));
        QVERIFY(std::abs(night->property("current2").toDouble() - 0.55) < 1e-9);
        QMetaObject::invokeMethod(host, "back");
    }

    void pullAimedFollowsTheAim()
    {
        // Read by name by tick-tock-input (matrix format version 4, `when: pull-slice`).
        QSignalSpy changed(host, SIGNAL(changed()));
        QVERIFY(!host->property("pullAimed").toBool());
        call("pointerMoved", sliceCentre(pie, 5)); // aims the pull slice
        QCOMPARE(pie->property("aimedIndex").toInt(), 5);
        QVERIFY(host->property("pullAimed").toBool());
        QVERIFY(changed.count() > 0);
        call("pointerMoved", sliceCentre(pie, 4)); // the timer: not a pull slice
        QVERIFY(!host->property("pullAimed").toBool());
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1)); // keys aim too
        QCOMPARE(pie->property("aimedIndex").toInt(), 5);
        QVERIFY(host->property("pullAimed").toBool());
        // A control open in the pie's place: no pull slice is aimed.
        click(sliceCentre(pie, 0));
        QVERIFY(host->property("controlActive").toBool());
        QVERIFY(!host->property("pullAimed").toBool());
        QMetaObject::invokeMethod(host, "back");
        // The pie closed: nothing aimed.
        QMetaObject::invokeMethod(pie, "dismiss");
        QVERIFY(!host->property("pullAimed").toBool());
    }

    void triggerPullsTheAimedSlice()
    {
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        QSignalSpy ticked(host, SIGNAL(ticked(QString, int)));
        // Nothing aimed: nothing to pull.
        QVERIFY(QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.5)));
        QVERIFY(!pull());
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0));
        click(sliceCentre(pie, 5)); // aims the pull slice
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.5));
        QVERIFY(pull());
        QCOMPARE(pull()->property("grab").toDouble(), rim()); // grabbed at the rim
        QVERIFY(std::abs(pull()->property("progress").toDouble() - 0.5) < 1e-6);
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 1)); // to the notch
        QVERIFY(pull()->property("locked").toBool());
        QCOMPARE(ticked.count(), 1);
        // The pointer waits while the trigger pulls.
        call("pointerMoved", sliceCentre(pie, 0));
        QVERIFY(pull()->property("locked").toBool());
        // Let go at once: the action runs and the pie closes.
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.3));
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0));
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), QStringList{QStringLiteral("trash")});
        QVERIFY(!pie->property("open").toBool());
        QVERIFY(!pull());
    }

    void triggerEasedBackUnlocks()
    {
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        click(sliceCentre(pie, 5));
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 1));
        QVERIFY(pull()->property("locked").toBool());
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.95)); // within the give: no change
        QVERIFY(pull()->property("locked").toBool());
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0.4)); // eased back and held there
        QVERIFY(pull()->property("locked").toBool()); // not yet: it may be on its way to 0
        QTRY_VERIFY(!pull()->property("locked").toBool());
        QVERIFY(std::abs(pull()->property("progress").toDouble() - 0.4) < 1e-6);
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 0));
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
        QTRY_VERIFY(!pull()); // springs back
    }

    void triggerOverAControlDoesNothing()
    {
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        QMetaObject::invokeMethod(host, "pull", Q_ARG(qreal, 1));
        QVERIFY(!pull());
        QCOMPARE(volume->property("current").toDouble(), 0.5);
        QMetaObject::invokeMethod(host, "back");
    }

#ifdef TICKTOCK_INPUT_DATA
    /// tick-tock-input's PieInputArea driving the host, with the release 1
    /// desktop rows and, for the gamepad, the release 2 draft controller row.
    std::unique_ptr<QObject> inputArea()
    {
        QQmlComponent c(&engine);
        c.setData("import org.ticktock.input\nPieInputArea {}", QUrl());
        std::unique_ptr<QObject> area(c.create());
        if (!area) {
            qWarning() << c.errorString();
            return area;
        }
        area->setProperty("matrixPath", QStringLiteral(TICKTOCK_INPUT_DATA "/desktop-release1.json"));
        area->setProperty("extraMatrixPaths", QStringList{QStringLiteral(TICKTOCK_INPUT_DATA "/controller-release2-draft.json")});
        area->setProperty("controller", QVariant::fromValue(host));
        return area;
    }
    static void key(QObject *area, Qt::Key k)
    {
        QKeyEvent press(QEvent::KeyPress, k, Qt::NoModifier);
        QCoreApplication::sendEvent(area, &press);
        QKeyEvent release(QEvent::KeyRelease, k, Qt::NoModifier);
        QCoreApplication::sendEvent(area, &release);
    }
#endif

    void theMatrixRoutesAimAndStep2()
    {
#ifndef TICKTOCK_INPUT_DATA
        QSKIP("needs tick-tock-input's QML module and data in the same build (the integration build)");
#else
        const std::unique_ptr<QObject> area = inputArea();
        QVERIFY(area);
        QCOMPARE(area->property("lastError").toString(), QString());
        // The color wheel: the left stick aims the hue, Right and the D-pad step the softness.
        QObject *accent = root->property("accent").value<QObject *>();
        accent->setProperty("currentColor", QColor::fromHsvF(200.0f / 360, 0.5f, 0.8f));
        click(sliceCentre(pie, 6));
        QVERIFY(host->property("colorWheel").value<QObject *>());
        QVERIFY(QMetaObject::invokeMethod(area.get(), "gamepadStick", Q_ARG(QString, QStringLiteral("left")), Q_ARG(qreal, 1), Q_ARG(qreal, 0)));
        QColor c = accent->property("currentColor").value<QColor>();
        QVERIFY2(std::abs(c.hsvHueF() * 360 - 90) < 0.5, qPrintable(c.name()));
        key(area.get(), Qt::Key_Right);
        QVERIFY(std::abs(accent->property("currentColor").value<QColor>().hsvSaturationF() - 0.6) < 0.01);
        QMetaObject::invokeMethod(area.get(), "gamepadButton", Q_ARG(QString, QStringLiteral("DpadLeft")), Q_ARG(bool, true));
        QMetaObject::invokeMethod(area.get(), "gamepadButton", Q_ARG(QString, QStringLiteral("DpadLeft")), Q_ARG(bool, false));
        QVERIFY(std::abs(accent->property("currentColor").value<QColor>().hsvSaturationF() - 0.5) < 0.01);
        QMetaObject::invokeMethod(area.get(), "gamepadStick", Q_ARG(QString, QStringLiteral("left")), Q_ARG(qreal, 0), Q_ARG(qreal, 0));
        key(area.get(), Qt::Key_Escape);
        QVERIFY(!host->property("controlActive").toBool());

        // The hub pad: Up the first value, Right the second.
        QObject *night = root->property("nightLight").value<QObject *>();
        night->setProperty("current", 0.5);
        night->setProperty("current2", 0.5);
        click(sliceCentre(pie, 7));
        QVERIFY(host->property("hubPad").value<QObject *>());
        key(area.get(), Qt::Key_Right);
        key(area.get(), Qt::Key_Up);
        QVERIFY(std::abs(night->property("current2").toDouble() - 0.55) < 1e-9);
        QVERIFY(std::abs(night->property("current").toDouble() - 0.55) < 1e-9);
        QMetaObject::invokeMethod(area.get(), "gamepadButton", Q_ARG(QString, QStringLiteral("DpadRight")), Q_ARG(bool, true));
        QVERIFY(std::abs(night->property("current2").toDouble() - 0.6) < 1e-9);
        QMetaObject::invokeMethod(area.get(), "gamepadButton", Q_ARG(QString, QStringLiteral("B")), Q_ARG(bool, true));
        QVERIFY(!host->property("controlActive").toBool());

        // The dial has one axis: Right steps it.
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        key(area.get(), Qt::Key_Right);
        QVERIFY(std::abs(volume->property("current").toDouble() - 0.52) < 1e-9);
        QMetaObject::invokeMethod(host, "back");

        // Matrix format version 4 (tick-tock-input#11): on an open pie the
        // right trigger pulls an aimed pull slice (`when: pull-slice`, read
        // from pullAimed). Checked where the draft row has it.
        QFile draft(QStringLiteral(TICKTOCK_INPUT_DATA "/controller-release2-draft.json"));
        if (draft.open(QIODevice::ReadOnly) && draft.readAll().contains("pull-slice")) {
            QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
            call("pointerMoved", sliceCentre(pie, 5));
            QVERIFY(host->property("pullAimed").toBool());
            QMetaObject::invokeMethod(area.get(), "gamepadTrigger", Q_ARG(QString, QStringLiteral("right")), Q_ARG(qreal, 1));
            QVERIFY(pull());
            QVERIFY(pull()->property("locked").toBool());
            QMetaObject::invokeMethod(area.get(), "gamepadTrigger", Q_ARG(QString, QStringLiteral("right")), Q_ARG(qreal, 0));
            QCOMPARE(activated.count(), 1);
            QVERIFY(!pie->property("open").toBool());
        } else {
            qInfo("the draft controller row has no pull-slice binding yet (matrix format version 3)");
        }
        area->setProperty("controller", QVariant::fromValue<QObject *>(nullptr));
#endif
    }

    // The exit check (release plan 7.6): one binding, unchanged, turned by
    // every input row of release 1's desktop matrix, from real Qt events.
    void everyReleaseRowTurnsTheSameBinding_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<double>("expected");
        QTest::newRow("mouse: wheel notch") << "mouse-wheel" << 0.52;
        QTest::newRow("mouse: drag round the rim") << "mouse-rim" << 0.60;
        QTest::newRow("touchpad: two-finger scroll") << "touchpad-scroll" << 0.52;
        QTest::newRow("touchpad: two-finger twist") << "touchpad-twist" << 0.54;
        QTest::newRow("keyboard: Up") << "key-up" << 0.52;
        QTest::newRow("keyboard: Page Up") << "key-pgup" << 0.60;
        QTest::newRow("pen: tip round the rim") << "pen-rim" << 0.60;
        QTest::newRow("touch screen: finger round the rim") << "touch-rim" << 0.60;
        QTest::newRow("touch screen: two-finger twist") << "touch-twist" << 0.54;
    }

    void everyReleaseRowTurnsTheSameBinding()
    {
#ifndef TICKTOCK_INPUT_DATA
        QSKIP("needs tick-tock-input's QML module and data (TICKTOCK_INPUT_QML_DIR and TICKTOCK_INPUT_MATRIX)");
#else
        QFETCH(QString, input);
        QFETCH(double, expected);
        const std::unique_ptr<QObject> object = inputArea();
        auto *area = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(area);
        QQuickWindow window;
        window.resize(2000, 2000);
        area->setSize(QSizeF(2000, 2000));
        area->setParentItem(window.contentItem());
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        const QPointF c = dial()->property("center").toPointF();
        const double r = dial()->property("radius").toDouble() * 0.8;
        const auto at = [&](double degrees) { // clockwise from 12 o'clock
            const double a = (degrees - 90) * M_PI / 180;
            return c + QPointF(r * std::cos(a), r * std::sin(a));
        };
        const std::unique_ptr<QPointingDevice> pad(QTest::createTouchDevice(QInputDevice::DeviceType::TouchPad));
        const std::unique_ptr<QPointingDevice> screen(QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen));
        const QPointingDevice pen(QStringLiteral("pen"), 7, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen,
                                  QInputDevice::Capability::Position, 1, 3);
        const QPointingDevice *mouse = QPointingDevice::primaryPointingDevice();

        const auto wheel = [&](const QPointingDevice *device) {
            QWheelEvent e(c, c, QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false, Qt::MouseEventNotSynthesized, device);
            QCoreApplication::sendEvent(area, &e);
        };
        const auto pointer = [&](QEvent::Type type, QPointF p, const QPointingDevice *device) {
            QMouseEvent e(type, p, p, p, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier, device);
            QCoreApplication::sendEvent(area, &e);
        };
        const auto rim = [&](const QPointingDevice *device) { // 30 degrees, five ticks
            pointer(QEvent::MouseButtonPress, at(0), device);
            for (int i = 1; i <= 15; ++i) {
                pointer(QEvent::MouseMove, at(i * 2.0), device);
            }
            pointer(QEvent::MouseButtonRelease, at(30), device);
        };

        if (input == QLatin1String("mouse-wheel")) {
            wheel(mouse);
        } else if (input == QLatin1String("mouse-rim")) {
            rim(mouse);
        } else if (input == QLatin1String("pen-rim")) {
            rim(&pen);
        } else if (input == QLatin1String("touchpad-scroll")) {
            wheel(pad.get());
        } else if (input == QLatin1String("touchpad-twist")) {
            QNativeGestureEvent e(Qt::RotateNativeGesture, pad.get(), 2, c, c, c, 12, QPointF());
            QCoreApplication::sendEvent(area, &e);
        } else if (input == QLatin1String("key-up")) {
            key(area, Qt::Key_Up);
        } else if (input == QLatin1String("key-pgup")) {
            key(area, Qt::Key_PageUp);
        } else if (input == QLatin1String("touch-rim")) {
            QTest::touchEvent(&window, screen.get()).press(0, at(0).toPoint(), &window);
            for (int i = 1; i <= 15; ++i) {
                QTest::touchEvent(&window, screen.get()).move(0, at(i * 2.0).toPoint(), &window);
            }
            // Whole pixels: end a little past the fifth tick (30 degrees).
            QTest::touchEvent(&window, screen.get()).move(0, at(33).toPoint(), &window);
            QTest::touchEvent(&window, screen.get()).release(0, at(33).toPoint(), &window);
        } else if (input == QLatin1String("touch-twist")) {
            // Two fingers opposite each other, turned 15 degrees: two ticks,
            // with 3 degrees of margin either way. Small moves a frame apart,
            // as a real twist comes (audit CT-15: 13 degrees in three jumps
            // failed about one run in 200).
            QTest::touchEvent(&window, screen.get()).press(0, at(270).toPoint(), &window).press(1, at(90).toPoint(), &window);
            for (double a = 0; a <= 15; a += a < 14 ? 2 : 1) {
                QTest::touchEvent(&window, screen.get()).move(0, at(270 + a).toPoint(), &window).move(1, at(90 + a).toPoint(), &window);
                QTest::qWait(16);
            }
            QTest::touchEvent(&window, screen.get()).release(0, at(285).toPoint(), &window).release(1, at(105).toPoint(), &window);
        }
        QVERIFY2(std::abs(volume->property("current").toDouble() - expected) < 1e-9,
                 qPrintable(QString::number(volume->property("current").toDouble())));
        object->setProperty("controller", QVariant::fromValue<QObject *>(nullptr));
        area->setParentItem(nullptr);
#endif
    }

    void everyReleaseRowPicksHueAndSoftness_data()
    {
        QTest::addColumn<QString>("input");
        for (const char *row : {"mouse", "touchpad", "keyboard", "pen", "touch"}) {
            QTest::newRow(row) << QString::fromLatin1(row);
        }
    }

    // One color binding, turned and softened by every release 1 input row: a
    // pointer taps the ring and the disc, the keys use Up and Right.
    void everyReleaseRowPicksHueAndSoftness()
    {
#ifndef TICKTOCK_INPUT_DATA
        QSKIP("needs tick-tock-input's QML module and data (TICKTOCK_INPUT_QML_DIR and TICKTOCK_INPUT_MATRIX)");
#else
        QFETCH(QString, input);
        const std::unique_ptr<QObject> object = inputArea();
        auto *area = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(area);
        QQuickWindow window;
        window.resize(2000, 2000);
        area->setSize(QSizeF(2000, 2000));
        area->setParentItem(window.contentItem());
        QObject *accent = root->property("accent").value<QObject *>();
        accent->setProperty("currentColor", QColor::fromHsvF(200.0f / 360, 0.5f, 0.8f));
        click(sliceCentre(pie, 6));
        QObject *wheel = host->property("colorWheel").value<QObject *>();
        QVERIFY(wheel);
        const QPointF c = wheel->property("center").toPointF();
        const double hub = wheel->property("hubRadius").toDouble();
        const double disc = wheel->property("discRadius").toDouble();
        const QPointF ring = c + QPointF((disc + wheel->property("radius").toDouble()) / 2, 0); // 3 o'clock: hue 90
        const QPointF soft = c + QPointF(0, hub + 0.8 * (disc - hub)); // softness 0.8
        const std::unique_ptr<QPointingDevice> screen(QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen));
        const std::unique_ptr<QPointingDevice> pad(QTest::createTouchDevice(QInputDevice::DeviceType::TouchPad));
        const QPointingDevice pen(QStringLiteral("pen"), 7, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen,
                                  QInputDevice::Capability::Position, 1, 3);
        for (QPointF p : {ring, soft}) {
            if (input == QLatin1String("keyboard")) {
                break;
            }
            if (input == QLatin1String("touch")) {
                QTest::touchEvent(&window, screen.get()).press(0, p.toPoint(), &window);
                QTest::touchEvent(&window, screen.get()).release(0, p.toPoint(), &window);
                continue;
            }
            // A touchpad's pointer reaches Qt as the pointer does.
            const QPointingDevice *device = input == QLatin1String("pen") ? &pen
                : input == QLatin1String("touchpad")                      ? pad.get()
                                                                          : QPointingDevice::primaryPointingDevice();
            QMouseEvent press(QEvent::MouseButtonPress, p, p, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier, device);
            QCoreApplication::sendEvent(area, &press);
            QMouseEvent release(QEvent::MouseButtonRelease, p, p, p, Qt::LeftButton, Qt::NoButton, Qt::NoModifier, device);
            QCoreApplication::sendEvent(area, &release);
        }
        if (input == QLatin1String("keyboard")) {
            key(area, Qt::Key_Up); // one hue step
            key(area, Qt::Key_Right); // one softness step
        }
        const QColor picked = accent->property("currentColor").value<QColor>();
        const double hue = input == QLatin1String("keyboard") ? 205 : 90;
        const double saturation = input == QLatin1String("keyboard") ? 0.6 : 0.8;
        QVERIFY2(std::abs(picked.hsvHueF() * 360 - hue) < 1, qPrintable(QString::number(picked.hsvHueF() * 360)));
        QVERIFY2(std::abs(picked.hsvSaturationF() - saturation) < 0.03, qPrintable(QString::number(picked.hsvSaturationF())));
        object->setProperty("controller", QVariant::fromValue<QObject *>(nullptr));
        area->setParentItem(nullptr);
#endif
    }

    // The tick sound (maintainer, 2026-12-04): ControlLayer calls tick() once
    // for each step, and not for movement between steps.
    void eachStepTicksTheSoundOnce()
    {
        QQmlComponent c(&engine);
        c.setData("import QtQml\nQtObject { property int count: 0\nfunction tick() { ++count } }", QUrl());
        const std::unique_ptr<QObject> spy(c.create());
        QVERIFY2(spy, qPrintable(c.errorString()));
        QObject *layer = root->property("controlLayer").value<QObject *>();
        const QVariant before = layer->property("tickSound");
        QObject *own = layer->property("sound").value<QObject *>();
        QVERIFY(own);
        QVERIFY(own->metaObject()->indexOfMethod("tick()") >= 0); // the themes' sound
        layer->setProperty("tickSound", QVariant::fromValue(spy.get()));
        const auto heard = [&] {
            const int n = spy->property("count").toInt();
            spy->setProperty("count", 0);
            return n;
        };
        click(sliceCentre(pie, 0)); // the dial
        QCOMPARE(heard(), 0); // opening it is no step
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QCOMPARE(heard(), 1);
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 0.5)); // between notches
        QCOMPARE(heard(), 0);
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 0.5));
        QCOMPARE(heard(), 1);
        QMetaObject::invokeMethod(host, "back");
        for (int slice : {3, 4, 6, 7}) { // reel, detent dial, color wheel, hub pad
            QMetaObject::invokeMethod(pie, "dismiss");
            summon();
            click(sliceCentre(pie, slice));
            heard();
            QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1)); // the reel starts at A
            if (slice == 3) {
                QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
            }
            QVERIFY2(heard() == 1, qPrintable(QString::number(slice)));
            if (slice == 6 || slice == 7) { // softness, and the pad's second value
                QMetaObject::invokeMethod(host, "step2", Q_ARG(int, -1));
                QVERIFY2(heard() == 1, qPrintable(QString::number(slice)));
            }
            QMetaObject::invokeMethod(host, "back");
        }
        QMetaObject::invokeMethod(pie, "dismiss");
        summon();
        pullTo(notch + 18); // past the notch: one click as it locks
        QCOMPARE(heard(), 1);
        call("pointerReleased", alongSlice(pie, 5, rim() + notch + 18));
        layer->setProperty("tickSound", before);
    }

    void detentAndNotchHaveTheirOwnSounds()
    {
        // Themes TH-04: the detent dial plays "detent" and the pull "notch"
        // where the player has play(); everything else ticks.
        QQmlComponent c(&engine);
        c.setData("import QtQml\nQtObject { property var events: []\n"
                  "function tick() { events = events.concat([\"tick\"]) }\n"
                  "function play(e) { events = events.concat([e]); return true } }",
                  QUrl());
        const std::unique_ptr<QObject> spy(c.create());
        QVERIFY2(spy, qPrintable(c.errorString()));
        QObject *layer = root->property("controlLayer").value<QObject *>();
        const QVariant before = layer->property("tickSound");
        layer->setProperty("tickSound", QVariant::fromValue(spy.get()));
        const auto heard = [&] {
            const QStringList e = spy->property("events").toStringList();
            spy->setProperty("events", QVariantList());
            return e;
        };
        click(sliceCentre(pie, 4)); // the detent dial
        heard();
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QCOMPARE(heard(), QStringList{QStringLiteral("detent")});
        QMetaObject::invokeMethod(host, "back");
        click(sliceCentre(pie, 0)); // the dial, bound to the volume
        QTest::qWait(40);
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        // A volume ticks with the volume's own glass tick, as the wheel over
        // the Timepiece's volume does (maintainer, 2026-12-17).
        QCOMPARE(heard(), QStringList{QStringLiteral("detent")});
        QMetaObject::invokeMethod(host, "back");
        QMetaObject::invokeMethod(pie, "dismiss");
        summon();
        pullTo(notch + 18);
        QCOMPARE(heard(), QStringList{QStringLiteral("notch")});
        call("pointerReleased", alongSlice(pie, 5, rim() + notch + 18));
        layer->setProperty("tickSound", before);
    }

    // A slice sounds as it slides (the maintainer, 2026-12-20): the player is
    // told where it is on every move, out and back, and that it is over in the
    // same call as the snap (before the click), the release, a cancel or the
    // pie closing.
    void aPullSlidesWithASound()
    {
        QQmlComponent c(&engine);
        c.setData("import QtQml\nQtObject { property var events: []\n"
                  "function tick() { events = events.concat([\"tick\"]) }\n"
                  "function play(e) { events = events.concat([e]); return true }\n"
                  "function slide(amount, category) { events = events.concat([\"slide \" + amount.toFixed(3) + \" \" + category]); return true }\n"
                  "function endSlide() { events = events.concat([\"end\"]) } }",
                  QUrl());
        const std::unique_ptr<QObject> spy(c.create());
        QVERIFY2(spy, qPrintable(c.errorString()));
        QObject *layer = root->property("controlLayer").value<QObject *>();
        const QVariant before = layer->property("tickSound");
        layer->setProperty("tickSound", QVariant::fromValue(spy.get()));
        const auto heard = [&] {
            const QStringList e = spy->property("events").toStringList();
            spy->setProperty("events", QVariantList());
            return e;
        };
        const auto at = [](double d) {
            return QStringLiteral("slide %1 controls").arg(d / notch, 0, 'f', 3);
        };
        const auto to = [&](double d) {
            call("pointerMoved", alongSlice(pie, 5, rim() + d));
        };
        const QPointF press = sliceCentre(pie, 5);
        call("pointerMoved", press);
        call("pointerPressed", press);
        to(-5); // held, not pulled yet
        QCOMPARE(heard().filter(QStringLiteral("slide")), QStringList());
        to(30);
        to(90);
        to(60);
        QStringList e = heard();
        e.removeDuplicates();
        QCOMPARE(e, (QStringList{at(30), at(90), at(60)}));
        // The hand at rest: nothing more is said.
        QTest::qWait(60);
        QCOMPARE(heard(), QStringList());
        // Snapped: over, and then the click; further out nothing.
        to(notch + 5);
        QCOMPARE(heard(), (QStringList{QStringLiteral("end"), QStringLiteral("notch")}));
        to(notch + 40);
        QCOMPARE(heard(), QStringList());
        // Out of the snap again: it goes on from there.
        to(notch - 15);
        e = heard();
        e.removeDuplicates();
        QCOMPARE(e, QStringList{at(notch - 15)});
        // Back inside the rim: over.
        to(-8);
        QCOMPARE(heard().filter(QRegularExpression(QStringLiteral("^(slide|end)"))), QStringList{QStringLiteral("end")});
        // And out again at once, in the same press.
        to(40);
        QVERIFY(heard().contains(at(40)));
        // Let go early: over.
        call("pointerReleased", alongSlice(pie, 5, rim() + 40));
        QCOMPARE(heard().filter(QRegularExpression(QStringLiteral("^(slide|end)"))), QStringList{QStringLiteral("end")});
        QTRY_VERIFY(!pull());
        // Cancelled (Esc, another gesture): over, though it still springs back.
        pullTo(60);
        heard();
        QVERIFY(QMetaObject::invokeMethod(host, "pointerCancelled"));
        QCOMPARE(heard().filter(QRegularExpression(QStringLiteral("^(slide|end)"))), QStringList{QStringLiteral("end")});
        QVERIFY(!pull() || !pull()->property("held").toBool());
        QTRY_VERIFY(!pull());
        // The pie closing under it: over.
        summon();
        pullTo(60);
        heard();
        QMetaObject::invokeMethod(pie, "dismiss");
        QCOMPARE(heard().filter(QRegularExpression(QStringLiteral("^(slide|end)"))), QStringList{QStringLiteral("end")});
        QTest::qWait(50);
        QCOMPARE(heard(), QStringList());
        // Let go snapped: the slide was over at the snap, and stays so.
        summon();
        pullTo(notch + 18);
        QCOMPARE(heard().last(), QStringLiteral("notch"));
        call("pointerReleased", alongSlice(pie, 5, rim() + notch + 18));
        QCOMPARE(heard().filter(QRegularExpression(QStringLiteral("^(slide|end)"))), QStringList());
        layer->setProperty("tickSound", before);
    }

    void theHostsLookPlaysTheControlsSounds()
    {
        // Audit CT-26: with the host's look, its player (and its mute) is the
        // controls' too, and the controls make none of their own.
        QQmlComponent c(&engine);
        c.setData("import QtQml\nQtObject { property QtObject sounds: QtObject { function tick() {} } }", QUrl());
        const std::unique_ptr<QObject> look(c.create());
        QVERIFY2(look, qPrintable(c.errorString()));
        QObject *layer = root->property("controlLayer").value<QObject *>();
        layer->setProperty("look", QVariant::fromValue(look.get()));
        QCOMPARE(layer->property("sound").value<QObject *>(), look->property("sounds").value<QObject *>());
        layer->setProperty("look", QVariant());
        QObject *own = layer->property("sound").value<QObject *>();
        QVERIFY(own);
        QVERIFY(own->metaObject()->indexOfProperty("muted") >= 0);
        layer->setProperty("soundMuted", true);
        QVERIFY(own->property("muted").toBool()); // the host's gate, without a look
        layer->setProperty("soundMuted", false);
    }

    void theControlsSoundsFollowTheControlsVolume()
    {
        // The All sounds master over a volume per category
        // (tick-tock-themes#116): every control sound asks for the
        // "controls" category, on a host look's player set to the pies'.
        QQmlComponent c(&engine);
        c.setData("import QtQml\nQtObject { property QtObject sounds: QtObject {\n"
                  "property string category: \"pies\"\n"
                  "property var asked: []\n"
                  "function tick(c) { asked = asked.concat([c]) }\n"
                  "function play(e, c) { asked = asked.concat([c]); return true } } }",
                  QUrl());
        const std::unique_ptr<QObject> look(c.create());
        QVERIFY2(look, qPrintable(c.errorString()));
        QObject *layer = root->property("controlLayer").value<QObject *>();
        layer->setProperty("look", QVariant::fromValue(look.get()));
        QObject *player = look->property("sounds").value<QObject *>();
        // A tick (the dial) and a detent (the timer's detent dial).
        click(sliceCentre(pie, 0));
        QVERIFY(dial());
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QMetaObject::invokeMethod(host, "back");
        click(sliceCentre(pie, 4));
        QTest::qWait(40); // past the 28 ms pace
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QMetaObject::invokeMethod(host, "back");
        const QStringList asked = player->property("asked").toStringList();
        QVERIFY(asked.size() >= 2);
        for (const QString &category : asked) {
            QCOMPARE(category, QStringLiteral("controls"));
        }
        layer->setProperty("look", QVariant());
    }

    // The reel's hub: the marked entry's whole name (maintainer, 2026-12-18),
    // with its icon and "Open" (maintainer, 2026-12-04), or without an icon
    // the count; and the hub opens the entry from every input.
    // Icons are files here (a test machine may have no icon theme), except
    // App 3's, a theme icon that does not exist; App 2 has none.
    QString iconPath(int i) const
    {
        return iconDir.filePath(QStringLiteral("icon-%1.png").arg(i));
    }
    QString appsMenu()
    {
        QString items;
        for (int i = 0; i < 10; ++i) {
            if (!QFile::exists(iconPath(i))) {
                QImage image(16, 16, QImage::Format_ARGB32);
                image.fill(Qt::red);
                image.save(iconPath(i));
            }
            const QString icon = i == 2 ? QString()
                : i == 3                ? QStringLiteral("\"icon\":\"no-such-icon-xyz\",")
                                        : QStringLiteral("\"icon\":\"%1\",").arg(iconPath(i));
            items += QStringLiteral("%1{\"id\":\"a%2\",\"label\":\"App %2\",%3\"action\":{\"type\":\"run\"}}")
                         .arg(i ? QStringLiteral(",") : QString())
                         .arg(i)
                         .arg(icon);
        }
        return QStringLiteral("{\"format\":\"org.ticktock.menu\",\"version\":2,\"menu\":{\"id\":\"m\",\"label\":\"M\",\"items\":["
                              "{\"id\":\"all\",\"label\":\"All apps\",\"items\":[")
            + items + QStringLiteral("]},{\"id\":\"x\",\"label\":\"X\",\"action\":{\"type\":\"x\"}}]}}");
    }

    void openApps()
    {
        QMetaObject::invokeMethod(pie, "dismiss");
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, appsMenu())));
        QVERIFY(ok.toBool());
        click(sliceCentre(pie, 0));
        QVERIFY(reel());
    }

    void theReelsHubShowsTheMarkedIconAndOpen()
    {
        QObject *layer = root->property("controlLayer").value<QObject *>();
        std::function<QQuickItem *(QQuickItem *, const QString &)> find = [&](QQuickItem *item, const QString &name) -> QQuickItem * {
            const QList<QQuickItem *> children = item->childItems();
            for (auto i = children.crbegin(); i != children.crend(); ++i) {
                if ((*i)->objectName() == name) {
                    return *i;
                }
                if (QQuickItem *found = find(*i, name)) {
                    return found;
                }
            }
            return nullptr;
        };
        const auto hubItem = [&](const char *name) {
            return find(qobject_cast<QQuickItem *>(layer), QString::fromLatin1(name));
        };
        const auto next = [&] {
            QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
            QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        };
        openApps();
        QVERIFY(hubItem("reelHubIcon"));
        QTRY_VERIFY(hubItem("reelHubIcon")->isVisible()); // once the file has loaded
        QCOMPARE(hubItem("reelHubIcon")->property("name").toString(), iconPath(0));
        QCOMPARE(hubItem("reelHubText")->property("text").toString(), QStringLiteral("App 0"));
        QCOMPARE(hubItem("reelHubLine")->property("text").toString(), QStringLiteral("Open"));
        next();
        QCOMPARE(hubItem("reelHubIcon")->property("name").toString(), iconPath(1));
        next(); // no icon: its name, as before
        QVERIFY(!hubItem("reelHubIcon")->isVisible());
        QCOMPARE(hubItem("reelHubText")->property("text").toString(), QStringLiteral("App 2"));
        next(); // an icon that does not resolve: its name too, not a blank "Open" (audit CT-37)
        QVERIFY(!hubItem("reelHubIcon")->isVisible());
        QCOMPARE(hubItem("reelHubText")->property("text").toString(), QStringLiteral("App 3"));
        QCOMPARE(hubItem("reelHubLine")->property("text").toString(), QStringLiteral("10"));
        QMetaObject::invokeMethod(host, "back");
    }

    // Two names that are cut to the same on the rim are whole in the hub, and
    // inside its circle.
    void theReelsHubHasTheWholeName()
    {
        QStringList names{QStringLiteral("Move to New Folder…"), QStringLiteral("Move to Trash"), QStringLiteral("Upload Publicly to Pastebin.com"), QStringLiteral("Open Terminal Here")};
        QString menu = appsMenu();
        for (int i = 0; i < names.size(); ++i)
            menu.replace(QStringLiteral("\"label\":\"App %1\"").arg(i), QStringLiteral("\"label\":\"%1\"").arg(names.at(i)));
        // Every one with an icon, under which the name has less of the circle.
        menu.replace(QStringLiteral("no-such-icon-xyz"), iconPath(4));
        menu.replace(QStringLiteral("\"%1\",\"action\"").arg(names.at(2)), QStringLiteral("\"%1\",\"icon\":\"%2\",\"action\"").arg(names.at(2), iconPath(4)));
        QMetaObject::invokeMethod(pie, "dismiss");
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, menu)));
        QVERIFY(ok.toBool());
        click(sliceCentre(pie, 0));
        QVERIFY(reel());
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        // The reel of the test before may still be going.
        QTRY_VERIFY(layer->findChildren<QQuickItem *>(QStringLiteral("reelHubText")).size() == 1);
        QStringList left = names;
        for (int i = 0; i < 10; ++i) {
            auto *text = layer->findChild<QQuickItem *>(QStringLiteral("reelHubText"));
            auto *hub = layer->findChild<QQuickItem *>(QStringLiteral("reelHub"));
            QVERIFY(text && hub);
            const QString name = reel()->property("markerLabel").toString();
            QCOMPARE(text->property("text").toString(), name);
            if (left.removeOne(name)) {
                QTRY_VERIFY(layer->findChild<QQuickItem *>(QStringLiteral("reelHubIcon"))->isVisible());
                QTest::qWait(50); // and the text laid out
                QVERIFY2(!text->property("truncated").toBool(), qPrintable(name));
                const QRectF box = text->mapRectToItem(hub, QRectF(0, 0, text->width(), text->height()));
                // Its whole box: so every line, in any font.
                const double half = box.width() / 2, r = hub->width() / 2;
                for (const double y : {box.top(), box.bottom()}) {
                    QVERIFY2(std::hypot(half, y - r) <= r, qPrintable(QStringLiteral("%1: %2 wide at %3 of %4").arg(name).arg(2 * half).arg(y).arg(2 * r)));
                }
                // The line below ("Open") is below it, however many lines it took.
                auto *line = layer->findChild<QQuickItem *>(QStringLiteral("reelHubLine"));
                const double top = line->mapRectToItem(hub, QRectF(0, 0, line->width(), line->height())).top();
                QVERIFY2(top >= box.bottom() - 0.01, qPrintable(QStringLiteral("%1: to %2, the line from %3").arg(name).arg(box.bottom()).arg(top)));
            }
            QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
            QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        }
        QVERIFY2(left.isEmpty(), qPrintable(left.join(u',')));
        QMetaObject::invokeMethod(host, "back");
    }

    void theReelsHubLightsOnHoverAndActivation()
    {
        openApps();
        const QPointF c = reel()->property("center").toPointF();
        const double r = reel()->property("hubRadius").toDouble();
        const auto at = [&](const char *intent, const QPointF &p) {
            QMetaObject::invokeMethod(host, intent, Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y()));
        };
        const auto hovered = [&] {
            return reel()->property("hubLit").toBool();
        };
        QVERIFY(!hovered());
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1)); // a key does not
        QVERIFY(!hovered());
        at("pointerMoved", c);
        QVERIFY(hovered());
        at("pointerMoved", c + QPointF(r + 5, 0));
        QVERIFY(!hovered());
        // A finger moves only while down: dragging onto the hub does not.
        at("pointerPressed", c + QPointF(r + 5, 0));
        at("pointerMoved", c);
        QVERIFY(!hovered());
        at("pointerMoved", c + QPointF(r + 5, 0));
        at("pointerReleased", c + QPointF(r + 5, 0));
        QVERIFY(!hovered());
        // A tap lights it from the touch down; dragging off ends it.
        at("pointerPressed", c);
        QVERIFY(hovered());
        at("pointerMoved", c + QPointF(r + 5, 0));
        QVERIFY(!hovered());
        at("pointerReleased", c + QPointF(r + 5, 0));
        // Enter seen by the process is not the host's to watch: the input
        // layer tells it, below (input IN-11). One held as the reel opened
        // never lights it.
        QKeyEvent down(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(host, &down);
        QVERIFY(!hovered());
        QKeyEvent up(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(host, &up);
        QVERIFY(!hovered());
        // Enter or a gamepad's A, as the input layer tells it.
        QVERIFY(QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, true)));
        QVERIFY(hovered());
        QVERIFY(QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, false)));
        QVERIFY(!hovered());
        // It also tells of a button or finger going down, before the press: one
        // away from the hub does not leave it lit.
        QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, true));
        at("pointerPressed", c + QPointF(r + 5, 0));
        QVERIFY(!hovered());
        QMetaObject::invokeMethod(host, "activationHeld", Q_ARG(bool, false));
        at("pointerReleased", c + QPointF(r + 5, 0));
        QVERIFY(!hovered());
        QMetaObject::invokeMethod(host, "back");
    }

    void theReelsHubOpensTheEntry_data()
    {
        QTest::addColumn<QString>("input");
        for (const char *row : {"click", "tap", "Enter", "A"}) {
            QTest::newRow(row) << QString::fromLatin1(row);
        }
    }

    void theReelsHubOpensTheEntry()
    {
#ifndef TICKTOCK_INPUT_DATA
        QSKIP("needs tick-tock-input's QML module and data (TICKTOCK_INPUT_QML_DIR and TICKTOCK_INPUT_MATRIX)");
#else
        QFETCH(QString, input);
        openApps();
        const std::unique_ptr<QObject> object = inputArea();
        auto *area = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(area);
        QQuickWindow window;
        window.resize(2000, 2000);
        area->setSize(QSizeF(2000, 2000));
        area->setParentItem(window.contentItem());
        const QPointF c = reel()->property("center").toPointF();
        const std::unique_ptr<QPointingDevice> screen(QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen));
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        if (input == QLatin1String("click")) {
            QMouseEvent press(QEvent::MouseButtonPress, c, c, c, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(area, &press);
            QMouseEvent release(QEvent::MouseButtonRelease, c, c, c, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(area, &release);
        } else if (input == QLatin1String("tap")) {
            QTest::touchEvent(&window, screen.get()).press(0, c.toPoint(), &window);
            QTest::touchEvent(&window, screen.get()).release(0, c.toPoint(), &window);
        } else if (input == QLatin1String("Enter")) {
            key(area, Qt::Key_Return);
        } else {
            QMetaObject::invokeMethod(area, "gamepadButton", Q_ARG(QString, QStringLiteral("A")), Q_ARG(bool, true));
            QMetaObject::invokeMethod(area, "gamepadButton", Q_ARG(QString, QStringLiteral("A")), Q_ARG(bool, false));
        }
        QCOMPARE(activated.size(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), (QStringList{QStringLiteral("all"), QStringLiteral("a0")}));
        object->setProperty("controller", QVariant::fromValue<QObject *>(nullptr));
        area->setParentItem(nullptr);
#endif
    }

    void aLetterTypedIntoAReelSpinsToIt()
    {
        // LW-53: a typed letter goes to an open reel, not to a search.
        bool taken = true;
        QVERIFY(QMetaObject::invokeMethod(host, "typeLetter", Q_RETURN_ARG(bool, taken), Q_ARG(QString, QStringLiteral("k"))));
        QVERIFY(!taken); // no reel up: the host may search
        click(sliceCentre(pie, 3));
        QVERIFY(reel());
        QVERIFY(QMetaObject::invokeMethod(host, "typeLetter", Q_RETURN_ARG(bool, taken), Q_ARG(QString, QStringLiteral("k"))));
        QVERIFY(taken);
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 2000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Kim"));
        QVERIFY(QMetaObject::invokeMethod(host, "typeLetter", Q_RETURN_ARG(bool, taken), Q_ARG(QString, QStringLiteral("x"))));
        QVERIFY(!taken); // no name under X
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 2000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Kim"));
    }

    void aKeptReelKeepsItsOrderAndHasNoLetters()
    {
        // The clipboard history (tick-tock-home-search): a root reel in kept
        // order, newest first, opened at once in the pie's place. Made-up
        // entries only: the tests never hold anything copied.
        const char *json = R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"clipboard","label":"Clipboard",
            "control":{"type":"reel","args":{"order":"kept"}},"items":[
            {"id":"e0","label":"Zebra newest","description":"Text, now","action":{"type":"paste"}},
            {"id":"e1","label":"Image 640x480","icon":"%1","description":"640x480, 1 min ago","action":{"type":"paste"}},
            {"id":"e2","label":"apple","action":{"type":"paste"}},
            {"id":"e3","label":"Mango oldest","action":{"type":"paste"}}]}})";
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QString::fromUtf8(json).arg(QStringLiteral("image://test/1")))));
        QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("reel"));
        QVERIFY(reel());
        QVERIFY(reel()->property("keptOrder").toBool());
        QCOMPARE(reel()->property("letterCount").toInt(), 0);
        QCOMPARE(reel()->property("sortedLabels").toStringList(),
                 (QStringList{QStringLiteral("Zebra newest"), QStringLiteral("Image 640x480"), QStringLiteral("apple"), QStringLiteral("Mango oldest")}));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Zebra newest"));
        QCOMPARE(reel()->property("markerDescription").toString(), QStringLiteral("Text, now"));
        QCOMPARE(reel()->property("markerIconUrl").toUrl(), QUrl());
        // The hub asks for the image; this test has no provider for it.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("Invalid image provider: image://test/1")));
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1)); // Down: one older
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerLabel").toString(), QStringLiteral("Image 640x480"));
        // A host's image, such as a thumbnail kept in memory, reaches the hub.
        QCOMPARE(reel()->property("markerIconUrl").toUrl(), QUrl(QStringLiteral("image://test/1")));
        QCOMPARE(reel()->property("markerDescription").toString(), QStringLiteral("640x480, 1 min ago"));
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, -1));
        QMetaObject::invokeMethod(reel(), "advance", Q_ARG(double, 1000));
        QCOMPARE(reel()->property("markerDescription").toString(), QString()); // none: the hub says Open
        // The hub picks the entry at the marker.
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        const QPointF hub = reel()->property("center").toPointF();
        call("pointerPressed", hub);
        call("pointerReleased", hub);
        QCOMPARE(activated.size(), 1);
        QCOMPARE(activated.first().at(0).toStringList(), (QStringList{QStringLiteral("e2")})); // a root reel: the path from it
    }

    void colorWheelOnANumberIsUnavailable()
    {
        // A color-wheel slice bound to a number has nothing to pick.
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summon", Q_RETURN_ARG(QVariant, ok),
                                          Q_ARG(QVariant, QStringLiteral(R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"m","label":"M","items":[
            {"id":"w","label":"W","control":{"type":"color-wheel","binding":"output-volume"}},{"id":"x","label":"X","action":{"type":"x"}}]}})"))));
        QVERIFY(ok.toBool());
        click(sliceCentre(pie, 0));
        QObject *wheel = host->property("colorWheel").value<QObject *>();
        QVERIFY(wheel);
        QVERIFY(!wheel->property("available").toBool());
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 2));
        QCOMPARE(volume->property("current").toDouble(), 0.5);
    }

    void hubPadSetsTwoValues()
    {
        QObject *night = root->property("nightLight").value<QObject *>();
        QVERIFY(QMetaObject::invokeMethod(night, "requestPair", Q_ARG(double, 0.5), Q_ARG(double, 0.5)));
        click(sliceCentre(pie, 7));
        QCOMPARE(host->property("activeType").toString(), QStringLiteral("hub-pad"));
        QObject *pad = host->property("hubPad").value<QObject *>();
        QVERIFY(pad);
        QVERIFY(pad->property("available").toBool());
        QCOMPARE(pad->property("presets").toList().size(), 4);
        QCOMPARE(pad->property("padTop").toString(), QStringLiteral("brighter"));
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const double half = pad->property("padRadius").toDouble();
        // Drag the puck to the top right corner: brightest and warmest.
        call("pointerPressed", c);
        call("pointerMoved", c + QPointF(half, -half));
        call("pointerReleased", c + QPointF(half, -half));
        QCOMPARE(night->property("current").toDouble(), 1.0);
        QCOMPARE(night->property("current2").toDouble(), 1.0);
        // The Evening slice, at 6 o'clock past the pad.
        QSignalSpy applied(pad, SIGNAL(presetApplied(int)));
        const double rim = lv.value(QStringLiteral("radius")).toDouble();
        click(c + QPointF(0, rim - 5));
        QCOMPARE(applied.count(), 1);
        QCOMPARE(applied.first().at(0).toInt(), 2);
        QVERIFY(std::abs(night->property("current").toDouble() - 0.6) < 1e-9);
        QVERIFY(std::abs(night->property("current2").toDouble() - 0.7) < 1e-9);
        QVERIFY(pad->property("presets").toList().at(2).toMap().value(QStringLiteral("current")).toBool());
        // The wheel steps the first value, a twist the second.
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 1));
        QMetaObject::invokeMethod(host, "twist", Q_ARG(qreal, -6));
        QVERIFY(std::abs(night->property("current").toDouble() - 0.65) < 1e-9);
        QVERIFY(std::abs(night->property("current2").toDouble() - 0.65) < 1e-9);
        QVERIFY(host->property("controlActive").toBool());
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!host->property("hubPad").value<QObject *>());
    }

    void aPresetsFlashOutlastsTheBindingsAnswer()
    {
        // Audit CT-14: the binding's answer changes which preset is current;
        // the slices update in place, so the one flashing keeps flashing.
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        QObject *night = root->property("nightLight").value<QObject *>();
        QVERIFY(QMetaObject::invokeMethod(night, "requestPair", Q_ARG(double, 0.5), Q_ARG(double, 0.5)));
        click(sliceCentre(pie, 7));
        QObject *pad = host->property("hubPad").value<QObject *>();
        QVERIFY(pad);
        auto *layer = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        const auto slices = [&] {
            QList<QQuickItem *> out;
            std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
                for (QQuickItem *c : item->childItems()) {
                    if (c->property("flash").isValid() && c->property("labelR").isValid()) {
                        out << c;
                    }
                    walk(c);
                }
            };
            walk(layer);
            return out;
        };
        const QList<QQuickItem *> before = slices();
        QCOMPARE(before.size(), 4);
        // Press and release on the "Day" preset (12 o'clock, out past the pad).
        const QPointF c = pad->property("center").toPointF();
        const double r = (pad->property("padRadius").toDouble() + pad->property("radius").toDouble()) / 2;
        call("pointerPressed", c + QPointF(0, -r));
        call("pointerReleased", c + QPointF(0, -r));
        QCOMPARE(night->property("current").toDouble(), 1.0); // Day applied
        QCOMPARE(slices(), before); // the same slices, not new ones
        QTest::qWait(60);
        QVERIFY(before.first()->property("flash").toDouble() > 0);
        QMetaObject::invokeMethod(host, "back");
    }

private:
#ifdef TICKTOCK_INPUT_DATA
    /// Round 32, item 35: a pie in the middle of a 1366 x 768 screen at zoom
    /// 2.48 (eight notches), with Edit's child ring opened from the keyboard
    /// (the desktop's child rings are the keyboard's, input matrix) and the
    /// real PieInputArea in front. There the ring's rim leaves less than the
    /// notch's least (48 px x zoom) before the farthest corner, so a pull to
    /// that corner cannot snap.
    struct SmallScreenRing {
        const QRectF screen{0, 0, 1366, 768};
        std::unique_ptr<QObject> object;
        QQuickItem *area = nullptr;
        QQuickWindow window;
        std::unique_ptr<QPointingDevice> pad{QTest::createTouchDevice(QInputDevice::DeviceType::TouchPad)};
        QObject *pie = nullptr;
        ~SmallScreenRing()
        {
            if (area) {
                area->setProperty("controller", QVariant::fromValue<QObject *>(nullptr));
                area->setParentItem(nullptr);
            }
            if (pie) {
                QMetaObject::invokeMethod(pie, "dismiss");
                pie->setProperty("screen", QRectF(0, 0, 1280, 800));
                pie->setProperty("rememberZoom", true);
            }
        }
    };

    void openSmallScreenRing(SmallScreenRing &f)
    {
        f.object = inputArea();
        f.area = qobject_cast<QQuickItem *>(f.object.get());
        QVERIFY(f.area);
        f.window.resize(f.screen.size().toSize());
        f.area->setSize(f.screen.size());
        f.area->setParentItem(f.window.contentItem());
        f.pie = pie;
        QMetaObject::invokeMethod(pie, "dismiss");
        pie->setProperty("rememberZoom", false); // starts at 1, and saves nothing
        pie->setProperty("screen", f.screen);
        const char *json = R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"file","label":"File","items":[
          {"id":"open","label":"Open","action":{"type":"open"}},
          {"id":"edit","label":"Edit","items":[
            {"id":"copy","label":"Copy","action":{"type":"copy"}},{"id":"rename","label":"Rename","action":{"type":"rename"}},
            {"id":"trash","label":"Delete","control":{"type":"pull"},"action":{"type":"file.delete"}},
            {"id":"share","label":"Share","action":{"type":"share"}}]},
          {"id":"info","label":"Info","action":{"type":"info"}},
          {"id":"pin","label":"Pin","action":{"type":"pin"}}]}})";
        QVariant ok;
        QVERIFY(QMetaObject::invokeMethod(root.get(), "summonRingsAt", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QString::fromUtf8(json)),
                                          Q_ARG(QVariant, f.screen.center().x()), Q_ARG(QVariant, f.screen.center().y())));
        QVERIFY2(ok.toBool(), qPrintable(pie->property("lastError").toString()));
        QMetaObject::invokeMethod(pie, "zoomBy", Q_ARG(int, 8)); // 1.12^8: about 2.48
        const double zoom = pie->property("zoom").toDouble();
        QVERIFY2(zoom > 2.47 && zoom < 2.5, qPrintable(QString::number(zoom)));
        for (int steps = 0; newest(pie).value(QStringLiteral("aimedIndex")).toInt() != 1 && steps < 8; ++steps) {
            key(f.area, Qt::Key_Down);
        }
        QCOMPARE(newest(pie).value(QStringLiteral("aimedIndex")).toInt(), 1);
        key(f.area, Qt::Key_Return);
        QCOMPARE(pie->property("levels").toList().size(), 2);
        QCOMPARE(int(newest(pie).value(QStringLiteral("form")).toInt()), 6); // an arc of a child ring
        QCOMPARE(newest(pie).value(QStringLiteral("slices")).toList().at(2).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("Delete"));
    }

    QString ringState() const
    {
        const QVariantMap lv = newest(pie);
        return QStringLiteral("zoom %1, level at %2,%3, form %4, inner %5, rim %6")
            .arg(pie->property("zoom").toDouble())
            .arg(lv.value(QStringLiteral("x")).toDouble())
            .arg(lv.value(QStringLiteral("y")).toDouble())
            .arg(lv.value(QStringLiteral("form")).toInt())
            .arg(lv.value(QStringLiteral("innerRadius")).toDouble())
            .arg(rim());
    }

    /// The mouse, through the input area; every point on screen.
    void mouse(SmallScreenRing &f, QEvent::Type type, QPointF p)
    {
        QVERIFY2(p.x() >= 0 && p.y() >= 0 && p.x() <= f.screen.width() - 1 && p.y() <= f.screen.height() - 1,
                 qPrintable(QStringLiteral("%1,%2 is off screen; %3").arg(p.x()).arg(p.y()).arg(ringState())));
        QMouseEvent e(type, p, p, p, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,
                      Qt::NoModifier, QPointingDevice::primaryPointingDevice());
        QCoreApplication::sendEvent(f.area, &e);
    }

    /// The pointer's way into the screen corner nearest Delete's direction:
    /// `to(d)` is the point d from the newest level's centre toward it, and
    /// `pixel` the corner's own pixel, as far as a pointer goes.
    struct CornerWay {
        QPointF centre;
        double direction = 0;
        QPointF pixel;
        QPointF to(double d) const
        {
            const double a = (direction - 90) * M_PI / 180;
            return centre + QPointF(d * std::cos(a), d * std::sin(a));
        }
    };
    /// The way to the screen corner farthest from the newest level's centre
    /// (where several are, within a pixel, the nearest way round from `dir`).
    CornerWay cornerWay(const SmallScreenRing &f, double dir) const
    {
        const QVariantMap lv = newest(pie);
        CornerWay w;
        w.centre = QPointF(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const QList<QPointF> corners{f.screen.topLeft(), f.screen.topRight(), f.screen.bottomRight(), f.screen.bottomLeft()};
        double farthest = 0;
        for (const QPointF &k : corners) {
            farthest = std::max(farthest, QLineF(w.centre, k).length());
        }
        double best = 360;
        for (const QPointF &k : corners) {
            if (QLineF(w.centre, k).length() < farthest - 1) {
                continue;
            }
            const double a = std::remainder(std::atan2(k.x() - w.centre.x(), w.centre.y() - k.y()) * 180 / M_PI - dir, 360);
            if (std::abs(a) < std::abs(best)) {
                best = a;
                w.direction = dir + a;
                w.pixel = QPointF(std::min(k.x(), f.screen.width() - 1), std::min(k.y(), f.screen.height() - 1));
            }
        }
        return w;
    }

    /// Press on Delete and pull it out past the rim, round toward the
    /// farthest screen corner and `out` px past the rim that way. Returns
    /// that way.
    CornerWay pullTowardTheCorner(SmallScreenRing &f, double out)
    {
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const double dir = lv.value(QStringLiteral("slices")).toList().at(2).toMap().value(QStringLiteral("center")).toDouble();
        const double r = rim();
        const auto around = [&](double angle, double d) {
            const double a = (angle - 90) * M_PI / 180;
            return c + QPointF(d * std::cos(a), d * std::sin(a));
        };
        const CornerWay way = cornerWay(f, dir);
        const QPointF press = sliceCentre(pie, 2);
        mouse(f, QEvent::MouseMove, press);
        mouse(f, QEvent::MouseButtonPress, press);
        for (double d = (lv.value(QStringLiteral("innerRadius")).toDouble() + r) / 2; d <= r + 4; d += 6) {
            mouse(f, QEvent::MouseMove, around(dir, d));
        }
        for (int i = 1; i <= 12; ++i) {
            mouse(f, QEvent::MouseMove, around(dir + (way.direction - dir) * i / 12, r + 4 + i));
        }
        for (double d = r + 20; d < r + out; d += 4) {
            mouse(f, QEvent::MouseMove, way.to(d));
        }
        mouse(f, QEvent::MouseMove, way.to(r + out));
        return way;
    }

    /// On from where the pointer is, toward the corner and into its pixel.
    void onIntoTheCorner(SmallScreenRing &f, const CornerWay &way, double from)
    {
        for (double d = from; f.screen.adjusted(0, 0, -1, -1).contains(way.to(d + 4)); d += 4) {
            mouse(f, QEvent::MouseMove, way.to(d));
        }
        mouse(f, QEvent::MouseMove, way.pixel);
    }

    /// One notch out, by `input`, through the input area.
    void zoomOutBy(SmallScreenRing &f, const QString &input, QPointF at)
    {
        const double z = pie->property("zoom").toDouble();
        if (input == QLatin1String("mouse-wheel") || input == QLatin1String("touchpad-scroll")) {
            QWheelEvent e(at, at, QPoint(), QPoint(0, -120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false, Qt::MouseEventNotSynthesized,
                          input == QLatin1String("mouse-wheel") ? QPointingDevice::primaryPointingDevice() : f.pad.get());
            QCoreApplication::sendEvent(f.area, &e);
        } else if (input == QLatin1String("keys")) {
            QKeyEvent press(QEvent::KeyPress, Qt::Key_Minus, Qt::ControlModifier, QStringLiteral("-"));
            QCoreApplication::sendEvent(f.area, &press);
            QKeyEvent release(QEvent::KeyRelease, Qt::Key_Minus, Qt::ControlModifier, QStringLiteral("-"));
            QCoreApplication::sendEvent(f.area, &release);
        } else if (input == QLatin1String("touchpad-pinch")) {
            for (int i = 0; i < 8 && pie->property("zoom").toDouble() == z; ++i) {
                QNativeGestureEvent e(Qt::ZoomNativeGesture, f.pad.get(), 2, at, at, at, -0.03, QPointF());
                QCoreApplication::sendEvent(f.area, &e);
            }
        } else if (input == QLatin1String("touch-pinch")) {
            for (int i = 0; i < 8 && pie->property("zoom").toDouble() == z; ++i) {
                QMetaObject::invokeMethod(f.area, "touchPinch", Q_ARG(qreal, -0.03));
            }
        } else if (input == QLatin1String("gamepad")) {
            QMetaObject::invokeMethod(f.area, "gamepadTrigger", Q_ARG(QString, QStringLiteral("left")), Q_ARG(qreal, 1));
            QMetaObject::invokeMethod(f.area, "gamepadTrigger", Q_ARG(QString, QStringLiteral("left")), Q_ARG(qreal, 0));
        }
        QVERIFY2(pie->property("zoom").toDouble() < z, qPrintable(QStringLiteral("%1 did not zoom out: %2").arg(input, ringState())));
    }

    /// From the held pointer at `from`: in to just past the rim, round to the
    /// screen corner farthest from the centre (of those, the nearest way
    /// round) and into it.
    void swingIntoTheFarthestCorner(SmallScreenRing &f, QPointF from)
    {
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        const double at = rim() + 20;
        const double a0 = std::atan2(from.x() - c.x(), c.y() - from.y()) * 180 / M_PI;
        CornerWay way = cornerWay(f, a0);
        const auto around = [&](double angle, double d) {
            const double a = (angle - 90) * M_PI / 180;
            return c + QPointF(d * std::cos(a), d * std::sin(a));
        };
        for (double d = QLineF(c, from).length(); d > at; d -= 4) {
            mouse(f, QEvent::MouseMove, around(a0, d));
        }
        const double turn = std::remainder(way.direction - a0, 360);
        const int steps = std::max(12, int(std::abs(turn) / 3));
        for (int i = 1; i <= steps; ++i) {
            mouse(f, QEvent::MouseMove, around(a0 + turn * i / steps, at));
        }
        onIntoTheCorner(f, way, at);
    }
#endif

private Q_SLOTS:

    void aChildRingPullWorksAfterZoomingOut_data()
    {
        QTest::addColumn<QString>("input");
        for (const char *row : {"mouse-wheel", "touchpad-scroll", "keys", "touchpad-pinch", "touch-pinch", "gamepad"}) {
            QTest::newRow(row) << QString::fromLatin1(row);
        }
    }

    // Round 32, item 35 (the maintainer, 2026-12-17): where a child ring's
    // pull cannot reach its notch, zooming the pie out resolves it. A pull
    // into the farthest corner at zoom 2.48 does not snap; zoomed out a
    // notch by each input that zooms, the same pull snaps and confirms. The
    // reach and the notch are taken at the zoom the pull starts at.
    //
    // The ring is the keyboard's, and the pull is the mouse's: once the
    // mouse is used, its layout (node chain) applies at the next zoom (audit
    // LW-30), so the ring opens again as a pie of its own, smaller and
    // whole. Only the gamepad's trigger makes the gamepad the input again,
    // and there the ring stays a ring, smaller.
    void aChildRingPullWorksAfterZoomingOut()
    {
#ifndef TICKTOCK_INPUT_DATA
        QSKIP("needs tick-tock-input's QML module and data (TICKTOCK_INPUT_QML_DIR and TICKTOCK_INPUT_MATRIX)");
#else
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        QFETCH(QString, input);
        SmallScreenRing f;
        openSmallScreenRing(f);
        if (QTest::currentTestFailed()) {
            return;
        }
        const double ringBefore = rim();
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        CornerWay way = pullTowardTheCorner(f, 20);
        QVERIFY2(pull() && pull()->property("held").toBool(), qPrintable(ringState()));
        onIntoTheCorner(f, way, rim() + 20);
        QVERIFY2(!pull()->property("locked").toBool(), qPrintable(ringState()));
        mouse(f, QEvent::MouseButtonRelease, way.pixel);
        QCOMPARE(activated.count(), 0);
        QVERIFY(pie->property("open").toBool());
        QTRY_VERIFY(!pull());

        zoomOutBy(f, input, f.screen.center());
        const double zoom = pie->property("zoom").toDouble();
        QVERIFY2(zoom < 2.44, qPrintable(ringState())); // tables in docs/status/2026-12-17-child-ring-zoom-out.md
        QVERIFY2(rim() < ringBefore, qPrintable(ringState()));
        QCOMPARE(int(newest(pie).value(QStringLiteral("form")).toInt()) == 6, input == QLatin1String("gamepad"));
        way = pullTowardTheCorner(f, 20);
        QVERIFY2(pull() && pull()->property("held").toBool(), qPrintable(ringState()));
        QVERIFY2(std::abs(pull()->property("rim").toDouble() - rim()) < 1e-6, qPrintable(ringState()));
        onIntoTheCorner(f, way, rim() + 20);
        QVERIFY2(pull()->property("locked").toBool(), qPrintable(ringState()));
        mouse(f, QEvent::MouseButtonRelease, way.pixel);
        QCOMPARE(activated.count(), 1);
        QCOMPARE(activated.first().at(0).toStringList().last(), QStringLiteral("trash"));
        QVERIFY(!pie->property("open").toBool());
#endif
    }

    void aZoomInTheMiddleOfAPullMeasuresItAgain_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<bool>("toTheCorner");
        QTest::newRow("mouse wheel (the ring becomes a pie), on into the corner") << "mouse-wheel" << true;
        QTest::newRow("mouse wheel (the ring becomes a pie), let go early") << "mouse-wheel" << false;
        QTest::newRow("gamepad (the ring stays), on into the corner") << "gamepad" << true;
        QTest::newRow("gamepad (the ring stays), let go early") << "gamepad" << false;
    }

    // A zoom while a slice is pulled: the pull is measured again at the new
    // zoom, from the new rim, with the pointer where it is, so it goes on
    // with the slice still in hand. Before, it kept the old centre, rim and
    // notch: drawn where the ring no longer was, the pie turned the wrong way
    // on the next move, and where the ring had become a pie elsewhere, the
    // release of a pull let go early chose whatever slice of the new pie lay
    // at the old one's Delete.
    void aZoomInTheMiddleOfAPullMeasuresItAgain()
    {
#ifndef TICKTOCK_INPUT_DATA
        QSKIP("needs tick-tock-input's QML module and data (TICKTOCK_INPUT_QML_DIR and TICKTOCK_INPUT_MATRIX)");
#else
        if (pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
            QSKIP("needs tick-tock-pie-engine#104");
        }
        QFETCH(QString, input);
        QFETCH(bool, toTheCorner);
        SmallScreenRing f;
        openSmallScreenRing(f);
        if (QTest::currentTestFailed()) {
            return;
        }
        QSignalSpy activated(pie, SIGNAL(activated(QStringList, QString, QVariantMap)));
        const QPointF held = pullTowardTheCorner(f, 60).to(rim() + 60);
        QVERIFY2(pull() && pull()->property("held").toBool(), qPrintable(ringState()));
        QVERIFY(pull()->property("stretch").toDouble() > 0);
        zoomOutBy(f, input, held);
        // Still in hand, measured at the new zoom from the new centre and rim.
        QVERIFY2(pull() && pull()->property("held").toBool(), qPrintable(ringState()));
        const QVariantMap lv = newest(pie);
        const QPointF c(lv.value(QStringLiteral("x")).toDouble(), lv.value(QStringLiteral("y")).toDouble());
        QVERIFY2(QLineF(pull()->property("center").toPointF(), c).length() < 1e-6, qPrintable(ringState()));
        QVERIFY2(std::abs(pull()->property("rim").toDouble() - rim()) < 1e-6, qPrintable(ringState()));
        QCOMPARE(pull()->property("grab").toDouble(), rim());
        const double zoom = pie->property("zoom").toDouble();
        QVERIFY(pull()->property("notch").toDouble() <= notch * zoom + 1e-6);
        QVERIFY2(std::abs(pull()->property("stretch").toDouble() - std::max(0.0, QLineF(c, held).length() - rim())) < 1e-6, qPrintable(ringState()));
        // On the next move the pie turns Delete toward the pointer.
        const QPointF next = held + QPointF(1, 1);
        mouse(f, QEvent::MouseMove, next);
        const double toward = std::atan2(next.x() - c.x(), c.y() - next.y()) * 180 / M_PI;
        // As drawn: the level's own turn, plus the engine's turn by a
        // transform where it has one (pie-engine#117; see newestTurn()).
        double drawn = newest(pie).value(QStringLiteral("slices")).toList().at(2).toMap().value(QStringLiteral("center")).toDouble();
        if (pie->property("ringTurnTransform").toBool() && pie->property("ringTurnLevel").toInt() == pie->property("levels").toList().size() - 1) {
            drawn += pie->property("ringTurn").toDouble();
        }
        QVERIFY2(std::abs(std::remainder(drawn - toward, 360)) < 1e-3 || pull()->property("stretch").toDouble() <= 0,
                 qPrintable(QStringLiteral("Delete points %1, the pointer is %2; %3").arg(drawn).arg(toward).arg(ringState())));
        if (toTheCorner) {
            swingIntoTheFarthestCorner(f, next);
            QVERIFY2(pull() && pull()->property("locked").toBool(), qPrintable(ringState()));
            const QPointF in = cornerWay(f, toward).pixel;
            mouse(f, QEvent::MouseButtonRelease, in);
            QCOMPARE(activated.count(), 1);
            QCOMPARE(activated.first().at(0).toStringList().last(), QStringLiteral("trash"));
            QVERIFY(!pie->property("open").toBool());
        } else {
            mouse(f, QEvent::MouseButtonRelease, next);
            QCOMPARE(activated.count(), 0);
            QVERIFY(pie->property("open").toBool());
            QCOMPARE(newest(pie).value(QStringLiteral("aimedIndex")).toInt(), 2);
            QTRY_VERIFY(!pull());
            QCOMPARE(newestTurn(pie), 0.0);
        }
#endif
    }

    void pieInputPassesThrough()
    {
        // No control open: the host passes intents to the pie.
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QCOMPARE(pie->property("aimedIndex").toInt(), 0);
        QMetaObject::invokeMethod(host, "turn", Q_ARG(qreal, 3)); // held: nothing (rule 1.11)
        QCOMPARE(pie->property("aimedIndex").toInt(), 0);
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!pie->property("open").toBool());
    }

    void aBindingGoingAfterTheFoldLeavesItsAdapter_data()
    {
        QTest::addColumn<int>("slice");
        QTest::addColumn<QByteArray>("control");
        QTest::addColumn<QByteArray>("binding");
        QTest::newRow("dial") << 0 << QByteArrayLiteral("dial") << QByteArrayLiteral("volume");
        QTest::newRow("detent dial") << 4 << QByteArrayLiteral("dial") << QByteArrayLiteral("timer");
        QTest::newRow("color wheel") << 6 << QByteArrayLiteral("colorWheel") << QByteArrayLiteral("accent");
        QTest::newRow("hub pad") << 7 << QByteArrayLiteral("hubPad") << QByteArrayLiteral("nightLight");
    }
    void aBindingGoingAfterTheFoldLeavesItsAdapter()
    {
        // Folded away, a control is deleted later: until then it is still
        // subscribed to its binding's adapter. A window with both its bindings
        // and its host in it can go in that moment, the bindings first.
        QFETCH(int, slice);
        QFETCH(QByteArray, control);
        QFETCH(QByteArray, binding);
        QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(HARNESS)));
        std::unique_ptr<QObject> own(c.create());
        QVERIFY2(own, qPrintable(c.errorString()));
        auto *ownPie = own->property("pie").value<QObject *>();
        auto *ownHost = own->property("host").value<QObject *>();
        QVERIFY(QMetaObject::invokeMethod(own.get(), "summon", Q_ARG(QVariant, QString::fromUtf8(menu))));
        const QPointF p = sliceCentre(ownPie, slice);
        for (const char *method : {"pointerMoved", "pointerPressed", "pointerReleased"}) {
            QVERIFY(QMetaObject::invokeMethod(ownHost, method, Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y())));
        }
        const QPointer<QObject> folded = ownHost->property(control.constData()).value<QObject *>();
        QVERIFY(folded && folded->property("available").toBool());
        QMetaObject::invokeMethod(ownHost, "back");
        QMetaObject::invokeMethod(ownHost, "folded");
        QVERIFY(!ownHost->property("closing").value<QObject *>());
        QVERIFY(folded); // no event loop has run
        delete own->property(binding.constData()).value<QObject *>();
        // An adapter freed here is written over, so that its use below fails
        // without a sanitizer too.
        std::vector<std::vector<char>> over;
        for (std::size_t size = 64; size <= 256; size += 8) {
            over.insert(over.end(), 16, std::vector<char>(size, '\xff'));
        }
        QVERIFY(!folded->property("available").toBool());
        own.reset();
        QVERIFY(folded.isNull());
    }

    // Last: these destroy the harness's bindings.
    void aBindingGoingLeavesItsControlUnavailable()
    {
        // Open: the dial stays, its binding shown unavailable, and keeps
        // working (its adapter stays until the host goes).
        click(sliceCentre(pie, 0));
        QPointer<QObject> open = dial();
        QVERIFY(open);
        delete volume;
        volume = nullptr;
        QCOMPARE(dial(), open.data());
        QVERIFY(!open->property("available").toBool());
        QCOMPARE(open->property("valueText").toString(), QStringLiteral("Not available"));
        // The hub: a dash, and the words whole on the line below (audit CT-31).
        QQuickItem *layerItem = qobject_cast<QQuickItem *>(root->property("controlLayer").value<QObject *>());
        QQuickItem *hubValue = findNamed(layerItem, QStringLiteral("dialHubValue"));
        QQuickItem *hubLabel = findNamed(layerItem, QStringLiteral("dialHubLabel"));
        QVERIFY(hubValue && hubLabel);
        QCOMPARE(hubValue->property("text").toString(), QStringLiteral("—"));
        QCOMPARE(hubLabel->property("text").toString(), QStringLiteral("Not available"));
        QVERIFY(!hubLabel->property("truncated").toBool());
        QMetaObject::invokeMethod(host, "step", Q_ARG(int, 1));
        QMetaObject::invokeMethod(host, "back");
        QVERIFY(!host->property("controlActive").toBool());
        // Folding: the fold runs to its end.
        root->property("controlLayer").value<QObject *>()->setProperty("motionScale", 1);
        QMetaObject::invokeMethod(pie, "dismiss");
        summon();
        click(sliceCentre(pie, 4));
        QPointer<QObject> folding = dial();
        QVERIFY(folding);
        QMetaObject::invokeMethod(host, "back");
        QCOMPARE(host->property("closing").value<QObject *>(), folding.data());
        delete root->property("timer").value<QObject *>();
        QCOMPARE(host->property("closing").value<QObject *>(), folding.data());
        QTRY_VERIFY_WITH_TIMEOUT(!host->property("closing").value<QObject *>(), 1000);
        QTRY_VERIFY(folding.isNull());
    }
};

// The pie engine allows one open pie per session, through a name on the
// session bus: another pie in another process (a second test, a live shell)
// closes this test's pie under it, and a pull held then is dropped. This test
// runs with no session bus, so nothing outside it can.
int main(int argc, char **argv)
{
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent/ticktock-test-bus");
    QGuiApplication app(argc, argv);
    QTEST_SET_MAIN_SOURCE_PATH
    ControlHostTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "controlhost_test.moc"
