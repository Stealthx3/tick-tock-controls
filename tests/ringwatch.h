// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// RingWatch writes down, for every frame a window draws, where the reel and
// the tick ring round it are drawn and how see-through each is, as the scene
// graph has them when the frame is drawn: animators (render thread) included,
// which an item's own properties show only when they end. The reel is
// ReelView's `reelZoomed` (its centre `c` and rim `rr`); the ring is whichever
// draws it: ReelView's `reelTickRing`, the look's `reelRingShape` (both round
// their (0, 0), inner edge `r0`), or the look's `morphRing` while the pie's
// ring turns into the reel's or back.
//
// Each of them gets an empty child item, a probe: Qt Quick hands it its
// transform node, and the nodes above it are the item's own and its parents'
// transforms and opacities. Public API only, as rebuildwatch.h; run it the
// same way (QT_QUICK_BACKEND=rhi QSG_RHI_BACKEND=null QSG_RENDER_LOOP=threaded).

#pragma once

#include <QHash>
#include <QList>
#include <QMatrix4x4>
#include <QMutex>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGNode>

class RingWatch : public QObject
{
public:
    struct Drawn {
        bool shown = false; // in the scene graph, and not wholly see-through
        QPointF centre;
        double radius = 0;
        double opacity = 0;
    };
    struct Frame {
        Drawn reel;
        Drawn ring;
        bool morphing = false; // the look's MorphRing draws the ring
        QString ringName;
    };

    explicit RingWatch(QQuickWindow *window)
        : m_window(window)
    {
        // GUI thread, once a frame before it is synchronised: probes for new items.
        connect(window, &QQuickWindow::afterAnimating, this, &RingWatch::attach);
        connect(window, &QQuickWindow::afterRendering, this, &RingWatch::rendered, Qt::DirectConnection);
    }
    ~RingWatch() override
    {
        for (const auto &probe : std::as_const(m_probes)) {
            delete probe.data();
        }
    }
    void start()
    {
        attach();
        QMutexLocker locked(&m_lock);
        m_frames.clear();
        m_on = true;
    }
    QList<Frame> stop()
    {
        QMutexLocker locked(&m_lock);
        m_on = false;
        return m_frames;
    }

private:
    class Probe : public QQuickItem
    {
    public:
        explicit Probe(QQuickItem *on)
            : QQuickItem(on)
        {
            setFlag(ItemHasContents);
            update();
        }
        std::atomic<QSGNode *> node = nullptr;
        // Render thread, the GUI thread held.
        QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override
        {
            node = data->transformNode;
            return old;
        }
    };
    struct Watched {
        QPointer<Probe> probe;
        QPointF centre; // in the item
        double radius = 0;
    };

    QQuickWindow *m_window;
    QMutex m_lock;
    bool m_on = false;
    QList<Frame> m_frames;
    QHash<QString, Watched> m_watched; // by objectName
    QList<QPointer<Probe>> m_probes;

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

    void attach()
    {
        QQuickItem *root = m_window->contentItem();
        QMutexLocker locked(&m_lock);
        for (const QString &name : {QStringLiteral("reelZoomed"), QStringLiteral("reelTickRing"), QStringLiteral("reelRingShape"), QStringLiteral("morphRing")}) {
            QQuickItem *item = find(root, name);
            Watched &w = m_watched[name];
            if (!item) {
                w = {};
                continue;
            }
            if (!w.probe || w.probe->parentItem() != item) {
                w.probe = new Probe(item);
                m_probes.append(w.probe);
            }
            if (name == QStringLiteral("reelZoomed")) {
                w.centre = item->parentItem()->property("c").toPointF();
                w.radius = item->parentItem()->property("rr").toDouble();
            } else {
                w.centre = QPointF(0, 0);
                w.radius = item->property("r0").toDouble();
            }
        }
    }

    /// Where it is drawn now: the transforms and opacities of every node
    /// above its probe, if that is in the window's scene graph at all. An
    /// item that is not visible has an opacity of 0 there: its visibility as
    /// the GUI thread has it can be a frame apart from what is drawn.
    static Drawn drawn(const Watched &w)
    {
        Drawn d;
        QSGNode *n = w.probe ? w.probe->node.load() : nullptr;
        if (!n) {
            return d;
        }
        QMatrix4x4 m;
        double opacity = 1;
        for (; n->parent(); n = n->parent()) {
            if (n->type() == QSGNode::TransformNodeType) {
                m = static_cast<const QSGTransformNode *>(n)->matrix() * m;
            } else if (n->type() == QSGNode::OpacityNodeType) {
                opacity *= static_cast<const QSGOpacityNode *>(n)->opacity();
            }
        }
        if (n->type() != QSGNode::RootNodeType) {
            return d; // taken out of the scene: not drawn
        }
        d.centre = m.map(w.centre);
        d.radius = QLineF(d.centre, m.map(w.centre + QPointF(w.radius, 0))).length();
        d.opacity = opacity;
        d.shown = opacity > 0.004;
        return d;
    }

    // Render thread: animators have moved the nodes for this frame.
    void rendered()
    {
        QMutexLocker locked(&m_lock);
        if (!m_on) {
            return;
        }
        Frame f;
        f.reel = drawn(m_watched.value(QStringLiteral("reelZoomed")));
        f.morphing = drawn(m_watched.value(QStringLiteral("morphRing"))).shown;
        for (const QString &name : {QStringLiteral("reelTickRing"), QStringLiteral("reelRingShape")}) {
            const Drawn d = drawn(m_watched.value(name));
            if (d.shown) {
                f.ring = d;
                f.ringName = name;
                break;
            }
        }
        m_frames.append(f);
    }
};
