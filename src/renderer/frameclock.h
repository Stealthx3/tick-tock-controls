// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Calls back once for every frame the screen shows, for a motion the core
// works out itself (a reel's spin, a fling's momentum). It ticks with Qt
// Quick's own animations, so each step is drawn: a 16 ms timer drifted against
// a 120 Hz screen and moved the reel on every second or third frame.

#pragma once

#include <QAbstractAnimation>
#include <QElapsedTimer>

#include <functional>

class FrameClock : public QAbstractAnimation
{
public:
    /// `tick` gets the milliseconds since the last one.
    explicit FrameClock(std::function<void(double ms)> tick)
        : m_tick(std::move(tick))
    {
    }
    ~FrameClock() override
    {
        halt(); // while this is still whole
    }
    bool isActive() const
    {
        return state() == Running;
    }
    void run()
    {
        if (!isActive()) {
            start(); // ticks at once: not a frame yet (updateCurrentTime)
            m_since.start();
        }
    }
    void halt()
    {
        stop();
        m_since.invalidate();
    }
    int duration() const override
    {
        return -1; // until stopped
    }

protected:
    void updateCurrentTime(int) override
    {
        if (isActive() && m_since.isValid()) {
            const double ms = double(m_since.nsecsElapsed()) / 1e6;
            m_since.restart();
            m_tick(ms);
        }
    }

private:
    std::function<void(double)> m_tick;
    QElapsedTimer m_since;
};
