// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The A to Z reel (core reel.h) for QML: what ReelView draws. ControlHost
// makes one when a level of more than eight items, or a reel slice, opens.
// It runs the reel's spin on a frame timer.

#pragma once

#include <QBasicTimer>
#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QVariantList>
#include <qqmlregistration.h>

#include <reel.h>

#include <memory>

class ReelController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlHost makes the reel")

    Q_PROPERTY(int count READ count CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)
    /// The item at the marker: its name for the hub (rule 1.3).
    Q_PROPERTY(QString markerLabel READ markerLabel NOTIFY changed)
    Q_PROPERTY(QString markerIcon READ markerIcon NOTIFY changed)
    Q_PROPERTY(bool markerEnabled READ markerEnabled NOTIFY changed)
    Q_PROPERTY(int markerMenuIndex READ markerMenuIndex NOTIFY changed)
    Q_PROPERTY(double position READ position NOTIFY changed)
    Q_PROPERTY(double markerAngle READ markerAngle CONSTANT)
    Q_PROPERTY(bool moving READ moving NOTIFY changed)
    /// The animation speed setting, as ControlLayer's motionScale (ReelView
    /// sets it): it scales a letter's spin and settling, not momentum.
    Q_PROPERTY(double motionScale READ motionScale WRITE setMotionScale NOTIFY changed)
    /// The hub, which a click picks, is highlighted: a mouse over it, or an
    /// activation held (a finger or button down on it, or Enter). ControlHost
    /// sets both.
    Q_PROPERTY(bool hubLit READ hubLit NOTIFY hubLitChanged)
    /// The names showing along the rim: label, icon, angle, enabled, atMarker.
    Q_PROPERTY(QVariantList names READ names NOTIFY changed)
    /// The inner ring: letter, present, x, y.
    Q_PROPERTY(QVariantList letters READ letters NOTIFY changed)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double hubRadius READ hubRadius NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(double letterBandInner READ letterBandInner NOTIFY changed)
    Q_PROPERTY(double letterBandOuter READ letterBandOuter NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)

public:
    struct Entry {
        QString label;
        QString icon;
        bool enabled = true;
        int menuIndex = 0;
    };
    ReelController(const QList<Entry> &entries, const QString &title, QObject *parent = nullptr);

    ticktock::controls::ReelModel &model()
    {
        return *m_model;
    }
    /// Milliseconds on the reel's clock, for its press, move and release.
    double now() const;
    /// Start the frame timer if the reel is spinning.
    void animate();
    /// Run the spin forward by hand (tests); stops the frame timer.
    Q_INVOKABLE void advance(double ms);

    bool hubLit() const
    {
        return m_hubHovered || m_hubHeld;
    }
    bool hubHovered() const
    {
        return m_hubHovered;
    }
    void setHubHovered(bool hovered)
    {
        setHub(hovered, m_hubHeld);
    }
    void setHubHeld(bool held)
    {
        setHub(m_hubHovered, held);
    }

    int count() const;
    QString title() const;
    QString markerLabel() const;
    QString markerIcon() const;
    bool markerEnabled() const;
    int markerMenuIndex() const;
    double position() const;
    double markerAngle() const;
    bool moving() const;
    double motionScale() const;
    void setMotionScale(double scale);
    QVariantList names() const;
    QVariantList letters() const;
    QPointF center() const;
    double hubRadius() const;
    double radius() const;
    double letterBandInner() const
    {
        return m_model->letterBandInner();
    }
    double letterBandOuter() const
    {
        return m_model->letterBandOuter();
    }
    QPointF backCenter() const;
    double backRadius() const;

Q_SIGNALS:
    void changed();
    void ticked(int direction);
    void hubLitChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    QList<Entry> m_entries; ///< By menu index.
    std::unique_ptr<ticktock::controls::ReelModel> m_model;
    QString m_title;
    QElapsedTimer m_clock;
    QBasicTimer m_frames;
    qint64 m_lastFrame = 0;
    bool m_hubHovered = false;
    bool m_hubHeld = false;

    void setHub(bool hovered, bool held)
    {
        const bool was = hubLit();
        m_hubHovered = hovered;
        m_hubHeld = held;
        if (was != hubLit()) {
            Q_EMIT hubLitChanged();
        }
    }
};
