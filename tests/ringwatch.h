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
// Run with QT_QUICK_BACKEND=rhi QSG_RHI_BACKEND=null QSG_RENDER_LOOP=threaded,
// as rebuildwatch.h. Uses Qt Quick's private API for the item's nodes.

#pragma once

#include <QList>
#include <QMatrix4x4>
#include <QMutex>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGNode>

#include <private/qquickitem_p.h>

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
        connect(window, &QQuickWindow::afterSynchronizing, this, &RingWatch::synced, Qt::DirectConnection);
        connect(window, &QQuickWindow::afterRendering, this, &RingWatch::rendered, Qt::DirectConnection);
    }
    void start()
    {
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
    struct Watched {
        QSGNode *node = nullptr;
        QSGOpacityNode *own = nullptr; // its own opacity, under its node
        bool visible = false;
        QPointF centre; // in the item
        double radius = 0;
    };
    QQuickWindow *m_window;
    QMutex m_lock;
    bool m_on = false;
    QList<Frame> m_frames;
    Watched m_reel, m_morph;
    QList<std::pair<QString, Watched>> m_rings;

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
    static Watched watch(QQuickItem *item, QPointF centre, double radius)
    {
        if (!item) {
            return {};
        }
        QQuickItemPrivate *d = QQuickItemPrivate::get(item);
        return {d->itemNode(), d->opacityNode(), item->isVisible(), centre, radius};
    }

    // The GUI thread is held: items can be read, and their nodes are current.
    void synced()
    {
        QMutexLocker locked(&m_lock);
        if (!m_on) {
            return;
        }
        QQuickItem *root = m_window->contentItem();
        QQuickItem *zoomed = find(root, QStringLiteral("reelZoomed"));
        m_reel = {};
        if (zoomed && zoomed->parentItem()) {
            QQuickItem *view = zoomed->parentItem();
            m_reel = watch(zoomed, view->property("c").toPointF(), view->property("rr").toDouble());
        }
        m_rings.clear();
        for (const QString &name : {QStringLiteral("reelTickRing"), QStringLiteral("reelRingShape")}) {
            if (QQuickItem *ring = find(root, name)) {
                m_rings.append({name, watch(ring, QPointF(0, 0), ring->property("r0").toDouble())});
            }
        }
        m_morph = watch(find(root, QStringLiteral("morphRing")), {}, 0);
    }

    /// Where its node draws it now: the transforms and opacities of every
    /// node above it, if it is in the window's scene graph at all.
    static Drawn drawn(const Watched &w)
    {
        Drawn d;
        if (!w.node || !w.visible) {
            return d;
        }
        QMatrix4x4 m;
        double opacity = w.own ? w.own->opacity() : 1;
        const QSGNode *n = w.node;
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
        f.reel = drawn(m_reel);
        f.morphing = drawn(m_morph).shown;
        for (const auto &[name, w] : std::as_const(m_rings)) {
            const Drawn d = drawn(w);
            if (d.shown) {
                f.ring = d;
                f.ringName = name;
                break;
            }
        }
        m_frames.append(f);
    }
};
