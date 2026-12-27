// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// reelframes: films one of the A to Z reel's transitions, frame by frame, as
// the GPU draws them, in the theme's real look (MorphHarness.qml). Each frame
// is read back from the swap chain on the render thread, after Qt Quick has
// drawn it: grabWindow() would disturb the render thread's animators.
//
//     controls_reelframes <transition> <folder> [--every N] [--rest]
//                         [--zoom N] [--text qt|native|curve] [--translucent] [--time] [--ring]
//
// Transitions: open, back, close, zoom, jump, type, slide, reduced (open and
// Back with effects off). Run it in a (nested) Wayland session at the scale to
// look at; the frames are in device pixels. `--rest` also keeps the reel at
// rest, before the transition, as rest.png, after N notches of zoom
// (`--zoom`). `--text` sets Qt Quick's default text rendering, for a
// comparison (QSG_DISTANCEFIELD_ANTIALIASING still applies to "qt").
// `--translucent` clears to transparent, as the home's surface does: the
// frames are then premultiplied, to be put over a background. `--time`
// keeps no pictures: it says how long each frame took to draw (render
// thread) and how far apart the frames went out, for a before and after;
// and how many frames built a shape or a text again (rebuildwatch.h), which
// on Qt's null backend (QSG_RHI_BACKEND=null, with TT_PACE=1 for a pace of
// 8 ms a frame) is the same on any machine. `--ring` writes, for every
// frame, who draws the tick ring and where (ringwatch.h), as ring.txt. Needs a GPU renderer (QRhi): on
// the software renderer only rest.png is written.

#include "rebuildwatch.h"
#include "ringwatch.h"
#include "standinplayer.h"

#include <QDir>
#include <QFile>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMutex>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QThread>
#include <QTimer>
#include <rhi/qrhi.h>

#include <algorithm>
#include <cstdio>

using namespace Qt::StringLiterals;

namespace
{
struct Frame {
    qint64 ms;
    QImage image;
};

void wait(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
}

bool waitFor(const std::function<bool()> &done, int ms = 3000)
{
    QElapsedTimer t;
    t.start();
    while (!done()) {
        if (t.elapsed() > ms) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    return true;
}
}

int main(int argc, char **argv)
{
    for (int i = 1; i + 1 < argc; ++i) {
        const QByteArrayView a(argv[i]), v(argv[i + 1]);
        if (a == "--translucent" || v == "--translucent") {
            QQuickWindow::setDefaultAlphaBuffer(true); // as the home's layer surface
        }
        if (a == "--text") {
            QQuickWindow::setTextRenderType(v == "native" ? QQuickWindow::NativeTextRendering
                                                : v == "curve" ? QQuickWindow::CurveTextRendering
                                                               : QQuickWindow::QtTextRendering);
        }
    }
    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    const int zoomNotches = args.contains(u"--zoom"_s) ? args.at(args.indexOf(u"--zoom"_s) + 1).toInt() : 0;
    if (args.size() < 3) {
        std::fprintf(stderr, "usage: controls_reelframes <rest|open|back|close|zoom|jump|type|slide|reduced> <folder> [--every N] [--rest]\n");
        return 2;
    }
    const QString what = args.at(1);
    const QString dir = args.at(2);
    const QString &out = dir;
    const int every = args.contains(u"--every"_s) ? args.at(args.indexOf(u"--every"_s) + 1).toInt() : 1;
    const bool keepRest = args.contains(u"--rest"_s) || what == u"rest"_s;
    const bool timing = args.contains(u"--time"_s);
    QDir().mkpath(out);

    QQmlEngine engine;
    for (const QString &dir : QStringLiteral(EXTRA_QML_DIRS).split(u':', Qt::SkipEmptyParts)) {
        engine.addImportPath(dir);
    }
    engine.addImportPath(QStringLiteral(QML_IMPORT_DIR));
    QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(MORPH_HARNESS)));
    const double speed = what == u"reduced"_s ? 0 : 1;
    std::unique_ptr<QQuickWindow> window(qobject_cast<QQuickWindow *>(c.createWithInitialProperties({{u"speed"_s, speed}})));
    if (!window) {
        std::fprintf(stderr, "%s\n", qPrintable(c.errorString()));
        return 1;
    }
    if (args.contains(u"--translucent"_s)) {
        window->setColor(Qt::transparent);
    }
    QObject *pie = window->property("pie").value<QObject *>();
    QObject *host = window->property("host").value<QObject *>();
    StandIn player;
    player.open(8);
    host->setProperty("mediaSource", QVariant::fromValue<QObject *>(&player));

    QMutex lock;
    QList<Frame> frames;
    QElapsedTimer clock;
    clock.start();
    std::atomic_bool filming = false;
    int counted = 0;
    // --time: when each frame began and ended drawing, and went out (µs).
    QList<qint64> drawStart, drawn, swapped;
    QElapsedTimer us;
    us.start();
    std::unique_ptr<RingWatch> rings;
    if (args.contains(u"--ring"_s)) {
        rings = std::make_unique<RingWatch>(window.get());
    }
    std::unique_ptr<RebuildWatch> rebuilt;
    if (timing) {
        rebuilt = std::make_unique<RebuildWatch>(window.get());
        if (qEnvironmentVariableIntValue("TT_PACE")) {
            QObject::connect(window.get(), &QQuickWindow::afterRendering, window.get(), [] { QThread::msleep(8); }, Qt::DirectConnection);
        }
        QObject::connect(window.get(), &QQuickWindow::beforeRendering, window.get(), [&] {
            if (filming) {
                QMutexLocker locked(&lock);
                if (drawStart.isEmpty()) {
                    rebuilt->start(); // the frames before were not this transition's
                }
                drawStart.append(us.nsecsElapsed() / 1000);
            }
        }, Qt::DirectConnection);
        QObject::connect(window.get(), &QQuickWindow::afterRendering, window.get(), [&] {
            if (filming) {
                QMutexLocker locked(&lock);
                drawn.append(us.nsecsElapsed() / 1000);
            }
        }, Qt::DirectConnection);
        QObject::connect(window.get(), &QQuickWindow::frameSwapped, window.get(), [&] {
            if (filming) {
                QMutexLocker locked(&lock);
                swapped.append(us.nsecsElapsed() / 1000);
            }
        }, Qt::DirectConnection);
    }
    QObject::connect(
        window.get(),
        &QQuickWindow::afterRendering,
        window.get(),
        [&] {
            if (!filming || timing) {
                return;
            }
            if (counted++ % every != 0) {
                return;
            }
            QRhi *rhi = window->rhi();
            QRhiSwapChain *sc = window->swapChain();
            if (!rhi || !sc) {
                return;
            }
            const qint64 at = clock.elapsed();
            auto *result = new QRhiReadbackResult;
            result->completed = [&, result, at, rhi] {
                QImage image(reinterpret_cast<const uchar *>(result->data.constData()),
                             result->pixelSize.width(),
                             result->pixelSize.height(),
                             result->format == QRhiTexture::BGRA8 ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGBA8888_Premultiplied);
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
                QImage copy = rhi->isYUpInFramebuffer() ? image.flipped() : image.copy();
#else
                // Qt 6.8 (Debian 13) has no flipped().
                QImage copy = rhi->isYUpInFramebuffer() ? image.mirrored() : image.copy();
#endif
                QMutexLocker locked(&lock);
                frames.append({at, copy});
                delete result;
            };
            QRhiResourceUpdateBatch *batch = rhi->nextResourceUpdateBatch();
            batch->readBackTexture(QRhiReadbackDescription(), result);
            sc->currentFrameCommandBuffer()->resourceUpdate(batch);
        },
        Qt::DirectConnection);

    if (!waitFor([&] { return window->isExposed(); })) {
        std::fprintf(stderr, "the window was never shown\n");
        return 1;
    }
    const auto call = [](QObject *o, const char *m) {
        QMetaObject::invokeMethod(o, m);
    };
    const auto summon = [&] {
        QVariant ok;
        QMetaObject::invokeMethod(window.get(), "summon", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, 450.0), Q_ARG(QVariant, 400.0));
        wait(speed > 0 ? 600 : 100);
    };
    const auto settled = [&] {
        return pie->property("controlState").toInt() == 3; // PieController.ControlState: Settled
    };
    // The ring's record follows `filming`: started with the first frame.
    QObject::connect(window.get(), &QQuickWindow::afterAnimating, window.get(), [&] {
        static bool was = false;
        if (rings && filming && !was) {
            rings->start();
        }
        was = filming;
    });
    const auto film = [&](int ms) {
        filming = true;
        window->update();
        wait(ms);
        filming = false;
    };
    const auto openReel = [&] {
        summon();
        QMetaObject::invokeMethod(pie, "chooseItem", Q_ARG(int, 4));
    };

    if (what == u"open"_s || what == u"reduced"_s) {
        summon();
        filming = true;
        QMetaObject::invokeMethod(pie, "chooseItem", Q_ARG(int, 4));
        waitFor(settled);
        wait(250);
        filming = false;
        if (what == u"reduced"_s) {
            wait(300);
            filming = true;
            call(host, "back");
            wait(600);
            filming = false;
        }
    } else {
        openReel();
        waitFor(settled);
        wait(700);
        if (zoomNotches != 0) {
            QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, zoomNotches));
            wait(900);
        }
        if (keepRest) {
            filming = true;
            window->update();
            wait(100);
            filming = false;
            wait(100);
            QMutexLocker locked(&lock);
            if (!frames.isEmpty()) {
                frames.constLast().image.save(out + u"/rest.png"_s);
            } else {
                window->grabWindow().save(out + u"/rest.png"_s); // the software renderer
            }
            frames.clear();
        }
        if (what == u"back"_s) {
            filming = true;
            call(host, "back");
            wait(900);
            filming = false;
        } else if (what == u"close"_s) {
            filming = true;
            call(host, "dismiss");
            wait(900);
            filming = false;
        } else if (what == u"zoom"_s) {
            filming = true;
            QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, 2));
            wait(500);
            QMetaObject::invokeMethod(host, "zoomBy", Q_ARG(int, -2));
            wait(500);
            filming = false;
        } else if (what == u"jump"_s) {
            filming = true;
            QMetaObject::invokeMethod(host, "jump", Q_ARG(int, 1));
            wait(700);
            filming = false;
        } else if (what == u"type"_s) {
            filming = true;
            QMetaObject::invokeMethod(host, "typeLetter", Q_ARG(QString, u"k"_s));
            wait(700);
            filming = false;
        } else if (what == u"slide"_s) {
            // A press on the letters' band and a slide round it.
            QObject *reel = host->property("reel").value<QObject *>();
            const QPointF c = reel->property("center").toPointF();
            const double r = (reel->property("letterBandInner").toDouble() + reel->property("letterBandOuter").toDouble()) / 2;
            filming = true;
            QMetaObject::invokeMethod(host, "pointerPressed", Q_ARG(qreal, c.x()), Q_ARG(qreal, c.y() - r));
            for (int i = 0; i <= 40; ++i) {
                const double a = i * 4 * M_PI / 180;
                QMetaObject::invokeMethod(host, "pointerMoved", Q_ARG(qreal, c.x() + r * std::sin(a)), Q_ARG(qreal, c.y() - r * std::cos(a)));
                wait(16);
            }
            QMetaObject::invokeMethod(host, "pointerReleased", Q_ARG(qreal, c.x() + r * std::sin(160 * M_PI / 180)), Q_ARG(qreal, c.y() - r * std::cos(160 * M_PI / 180)));
            wait(500);
            filming = false;
        } else if (what == u"rest"_s) {
            // rest.png only
        } else {
            std::fprintf(stderr, "no such transition: %s\n", qPrintable(what));
            return 2;
        }
    }
    wait(200);
    if (rings) {
        QFile out(u"%1/ring.txt"_s.arg(dir));
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            const QList<RingWatch::Frame> fs = rings->stop();
            for (int i = 0; i < fs.size(); ++i) {
                const RingWatch::Frame &f = fs.at(i);
                out.write(u"%1 reel %2 %3 r %4 morph %5 ring %6 %7 r %8 apart %9\n"_s.arg(i).arg(f.reel.shown).arg(f.reel.opacity, 0, 'f', 3).arg(f.reel.radius, 0, 'f', 2)
                              .arg(f.morphing).arg(f.ringName.isEmpty() ? u"-"_s : f.ringName).arg(f.ring.opacity, 0, 'f', 3).arg(f.ring.radius, 0, 'f', 2)
                              .arg(QLineF(f.reel.centre, f.ring.centre).length(), 0, 'f', 2).toUtf8());
            }
        }
    }
    QMutexLocker locked(&lock);
    if (timing) {
        // Frames out; the longest gap between two; gaps past 1.5 frames at
        // 120 Hz, as frames missed; drawing time per frame, median and most.
        QList<qint64> gaps, draws;
        for (int i = 1; i < swapped.size(); ++i) {
            gaps.append(swapped.at(i) - swapped.at(i - 1));
        }
        for (int i = 0; i < std::min(drawStart.size(), drawn.size()); ++i) {
            draws.append(drawn.at(i) - drawStart.at(i));
        }
        std::sort(draws.begin(), draws.end());
        qint64 missed = 0;
        for (const qint64 g : gaps) {
            missed += g > 12500 ? (g + 4166) / 8333 - 1 : 0;
        }
        std::printf("%s timing: %lld frames, longest gap %.1f ms, missed at 120 Hz %lld, draw median %.2f ms, most %.2f ms\n",
                    qPrintable(what),
                    qlonglong(swapped.size()),
                    gaps.isEmpty() ? 0.0 : *std::max_element(gaps.begin(), gaps.end()) / 1000.0,
                    qlonglong(missed),
                    draws.isEmpty() ? 0.0 : draws.at(draws.size() / 2) / 1000.0,
                    draws.isEmpty() ? 0.0 : draws.constLast() / 1000.0);
        const QList<int> built = rebuilt->frames();
        std::printf("%s rebuilt: %lld of %lld frames built a shape or text again, most %d in a frame\n",
                    qPrintable(what),
                    qlonglong(std::count_if(built.begin(), built.end(), [](int n) { return n > 0; })),
                    qlonglong(built.size()),
                    built.isEmpty() ? 0 : *std::max_element(built.begin(), built.end()));
        return 0;
    }
    for (int i = 0; i < frames.size(); ++i) {
        frames.at(i).image.save(u"%1/%2-%3.png"_s.arg(out).arg(i, 3, 10, QChar(u'0')).arg(frames.at(i).ms - frames.constFirst().ms, 4, 10, QChar(u'0')));
    }
    std::printf("%s: %lld frames, dpr %.2f, %s\n",
                qPrintable(what),
                qlonglong(frames.size()),
                window->devicePixelRatio(),
                window->rhi() ? window->rhi()->backendName() : "no QRhi");
    return 0;
}
