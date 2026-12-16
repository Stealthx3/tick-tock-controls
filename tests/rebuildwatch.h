// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// RebuildWatch counts, in each frame of a window, the shapes and texts whose
// geometry is not what it was the frame before. An animation that only moves,
// turns, scales or fades what is there counts 0 in every frame; one that
// builds a path or lays out a text again on every step counts it on every
// frame. No clock is involved, so a slow machine counts the same as a fast one.
//
// Run the test with QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=rhi
// QSG_RHI_BACKEND=null: Qt Quick then builds its real scene graph and draws
// nothing, with no GPU. (Its software renderer builds a different one.) Only
// public Qt is used, so any component's test can include this file.

#pragma once

#include <QHash>
#include <QList>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGGeometryNode>

class RebuildWatch : public QQuickItem
{
public:
    explicit RebuildWatch(QQuickWindow *window)
        : QQuickItem(window->contentItem())
    {
        setFlag(ItemHasContents);
        setSize({1, 1});
        // The GUI thread stands still while this runs, so the nodes do too.
        connect(window, &QQuickWindow::afterSynchronizing, this, [this] { count(); }, Qt::DirectConnection);
    }

    /// Forgets the frames so far: what follows is one animation.
    void start()
    {
        m_frames.clear();
    }
    /// Per frame since start(): how many shapes and texts were built (again).
    QList<int> frames() const
    {
        return m_frames;
    }
    /// The share of those frames, 0 to 1, in which anything was.
    double share() const
    {
        return m_frames.isEmpty() ? 0 : double(std::count_if(m_frames.begin(), m_frames.end(), [](int n) { return n > 0; })) / m_frames.size();
    }

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        return m_node = old ? old : new QSGNode;
    }

private:
    static size_t hashOf(const QSGGeometry *g)
    {
        if (!g) {
            return 0;
        }
        const size_t vertices = qHashBits(g->vertexData(), size_t(g->vertexCount()) * g->sizeOfVertex(), 17);
        return g->indexCount() ? vertices ^ qHashBits(g->indexData(), size_t(g->indexCount()) * g->sizeOfIndex(), 31) : vertices;
    }
    void walk(const QSGNode *node, QHash<const QSGNode *, size_t> &now, int &built) const
    {
        if (node->type() == QSGNode::GeometryNodeType) {
            const size_t hash = hashOf(static_cast<const QSGGeometryNode *>(node)->geometry());
            const auto before = m_before.constFind(node);
            built += before == m_before.constEnd() || *before != hash ? 1 : 0;
            now.insert(node, hash);
        }
        for (const QSGNode *child = node->firstChild(); child; child = child->nextSibling()) {
            walk(child, now, built);
        }
    }
    void count()
    {
        const QSGNode *root = m_node;
        while (root && root->parent()) {
            root = root->parent();
        }
        if (!root) {
            return;
        }
        QHash<const QSGNode *, size_t> now;
        int built = 0;
        walk(root, now, built);
        m_before = std::move(now);
        m_frames << built;
    }

    QSGNode *m_node = nullptr;
    QHash<const QSGNode *, size_t> m_before;
    QList<int> m_frames;
};
