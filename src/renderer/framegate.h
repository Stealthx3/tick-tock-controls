// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Says when the window's next frame has been handed to the render thread. An
// animation that the render thread plays (Animator types) goes on while this
// thread is busy only once such a frame has passed with it in, so ControlStage
// waits for one between the choice of a slice and making the control's view.

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>
#include <qqmlregistration.h>

#include <atomic>

class FrameGate : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /// The frame is that of this item's window.
    Q_PROPERTY(QQuickItem *item MEMBER m_item)

public:
    explicit FrameGate(QObject *parent = nullptr);

    /// Asks for a frame; passed() follows once, after it or after `timeoutMs`
    /// in a window that draws none (hidden, or none at all).
    Q_INVOKABLE void wait();
    /// No passed() for the last wait().
    Q_INVOKABLE void cancel();
    /// Milliseconds since the last frame waited for was handed over.
    Q_INVOKABLE qreal since() const;

    static constexpr int timeoutMs = 250; ///< PLACEHOLDER

Q_SIGNALS:
    void passed();

private:
    void finish(int wait);

    QPointer<QQuickItem> m_item;
    QTimer m_timeout;
    QElapsedTimer m_clock;
    QMetaObject::Connection m_connection;
    std::atomic<qint64> m_at{0}; ///< When the frame was handed over, by m_clock.
    std::atomic<int> m_wait{0}; ///< Which wait() is on; its frame counts once.
    int m_done = 0;
};
