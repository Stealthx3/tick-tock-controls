// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "framegate.h"

#include <QQuickWindow>

FrameGate::FrameGate(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(timeoutMs);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        m_at = m_clock.elapsed();
        finish(m_wait);
    });
}

void FrameGate::wait()
{
    cancel();
    const int wait = ++m_wait;
    // From the end of this step on, however long it takes: an overdue timer
    // would come before the frame.
    QMetaObject::invokeMethod(
        this,
        [this, wait] {
            if (wait == m_wait && m_done != wait) {
                m_timeout.start();
            }
        },
        Qt::QueuedConnection);
    if (QQuickWindow *window = m_item ? m_item->window() : nullptr) {
        // On the render thread, this one waiting: the time is the frame's own,
        // however long this thread is busy afterwards.
        m_connection = connect(
            window, &QQuickWindow::afterSynchronizing, this,
            [this, wait, seen = false]() mutable {
                if (!seen) {
                    seen = true;
                    m_at = m_clock.elapsed();
                    QMetaObject::invokeMethod(
                        this,
                        [this, wait] {
                            finish(wait);
                        },
                        Qt::QueuedConnection);
                }
            },
            Qt::DirectConnection);
        window->update();
    }
}

void FrameGate::cancel()
{
    disconnect(m_connection);
    m_timeout.stop();
    m_done = m_wait;
}

qreal FrameGate::since() const
{
    return qreal(m_clock.elapsed() - m_at);
}

void FrameGate::finish(int wait)
{
    if (wait != m_wait || m_done == wait) {
        return;
    }
    cancel();
    Q_EMIT passed();
}
