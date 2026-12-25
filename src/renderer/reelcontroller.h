// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The A to Z reel (core reel.h) for QML: what ReelView draws. ControlHost
// makes one when a level of more than eight items, or a reel slice, opens.
// It runs the reel's spin on the frame clock.

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QHash>
#include <QPointF>
#include <QVariantList>
#include <qqmlregistration.h>

#include "frameclock.h"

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
    /// A new list on every change: ReelView draws from the slots below.
    Q_PROPERTY(QVariantList names READ names NOTIFY changed)
    /// Every name in the reel's A to Z order, and whether each can be picked.
    Q_PROPERTY(QStringList sortedLabels READ sortedLabels CONSTANT)
    Q_PROPERTY(QVariantList sortedEnabled READ sortedEnabled CONSTANT)
    /// The marked name's index in sortedLabels.
    Q_PROPERTY(int markerIndex READ markerIndex NOTIFY changed)
    /// The marked entry's icon as a file URL, encoded, when it is a file.
    Q_PROPERTY(QUrl markerIconUrl READ markerIconUrl NOTIFY changed)
    /// The marked entry's second line for the hub, such as "Text · 2 min
    /// ago" (the item's `description`); empty: the hub says Open or the count.
    Q_PROPERTY(QString markerDescription READ markerDescription NOTIFY changed)
    /// The items keep the order given, with no letters (the menu's
    /// `control.args.order` is "kept"): the clipboard history.
    Q_PROPERTY(bool keptOrder READ keptOrder CONSTANT)
    /// Name slots enough for every name that can show at once (namesSpan
    /// either side of the marker, degreesPerItem apart).
    Q_PROPERTY(int nameSlots READ nameSlots CONSTANT)
    Q_PROPERTY(double namesSpan READ namesSpan CONSTANT)
    Q_PROPERTY(double degreesPerItem READ degreesPerItem CONSTANT)
    /// The inner ring: letter, present, x, y.
    Q_PROPERTY(QVariantList letters READ letters NOTIFY changed)
    /// The same letters' letter, present and angle, which never change while
    /// the reel is up: a view reads them once, not on every spin or zoom.
    Q_PROPERTY(QVariantList letterFaces READ letterFaces CONSTANT)
    /// How many letters the band has (# and A to Z): a model that never
    /// rebuilds its delegates, which read `letters` by index.
    Q_PROPERTY(int letterCount READ letterCount CONSTANT)
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double hubRadius READ hubRadius NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(double letterBandInner READ letterBandInner NOTIFY changed)
    Q_PROPERTY(double letterBandOuter READ letterBandOuter NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    /// The More orbit (ControlHost::moreEnabled): the marker item's context pie.
    Q_PROPERTY(bool hasMore READ hasMore NOTIFY changed)
    /// Picking a name chooses it rather than opens it (the players behind the
    /// music control's More): the hub then says "Choose".
    Q_PROPERTY(bool chooses READ chooses CONSTANT)
    Q_PROPERTY(QPointF moreCenter READ moreCenter NOTIFY changed)
    Q_PROPERTY(double moreRadius READ moreRadius NOTIFY changed)
    /// The pie's zoom: the view draws at zoom 1 and scales by it.
    Q_PROPERTY(double zoom READ zoom NOTIFY changed)
    /// The orbits' highlight: aimed (hovered, or held pressed on it), pressed.
    Q_PROPERTY(bool backAimed READ backAimed NOTIFY changed)
    Q_PROPERTY(bool backPressed READ backPressed NOTIFY changed)
    Q_PROPERTY(bool moreAimed READ moreAimed NOTIFY changed)
    Q_PROPERTY(bool morePressed READ morePressed NOTIFY changed)
    // The letters' band (maintainer, 2026-12-10, the approved mock-up).
    /// The aimed letter's index in `letters` (hovered, pressed or scrubbed), or -1.
    Q_PROPERTY(int aimedLetter READ aimedLetter NOTIFY changed)
    Q_PROPERTY(QString aimedLetterText READ aimedLetterText NOTIFY changed)
    /// Sliding round the band, from the first move after a press to its release.
    Q_PROPERTY(bool scrubbing READ scrubbing NOTIFY changed)

public:
    struct Entry {
        QString label;
        QString icon;
        bool enabled = true;
        int menuIndex = 0;
        QString description; ///< The hub's second line, or empty.
    };
    ReelController(const QList<Entry> &entries, const QString &title, QObject *parent = nullptr,
                   ticktock::controls::ReelOrder order = ticktock::controls::ReelOrder::AToZ);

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
    QStringList sortedLabels() const
    {
        return m_sortedLabels;
    }
    QVariantList sortedEnabled() const
    {
        return m_sortedEnabled;
    }
    int markerIndex() const;
    QUrl markerIconUrl() const;
    QString markerDescription() const;
    bool keptOrder() const
    {
        return m_model->order() == ticktock::controls::ReelOrder::Kept;
    }
    int nameSlots() const;
    double namesSpan() const;
    double degreesPerItem() const;
    QVariantList letters() const;
    QPointF center() const;
    double hubRadius() const;
    double radius() const;
    int letterCount() const
    {
        return int(m_model->letters().size());
    }
    int aimedLetter() const;
    QString aimedLetterText() const;
    bool scrubbing() const;
    double letterBandInner() const
    {
        return m_model->letterBandInner();
    }
    double letterBandOuter() const
    {
        return m_model->letterBandOuter();
    }
    QVariantList letterFaces() const
    {
        return m_letterFaces;
    }
    QPointF backCenter() const;
    double backRadius() const;
    bool chooses() const
    {
        return m_chooses;
    }
    /// Before its view is made.
    void setChooses(bool chooses)
    {
        m_chooses = chooses;
    }
    bool hasMore() const
    {
        return m_model->hasMore();
    }
    void setHasMore(bool shown)
    {
        m_model->setMore(shown);
    }
    QPointF moreCenter() const;
    double moreRadius() const;
    double zoom() const
    {
        return m_model->zoom();
    }
    bool backAimed() const
    {
        return m_model->aimedOrbit() == ticktock::controls::ReelModel::Orbit::Back;
    }
    bool backPressed() const
    {
        return m_model->pressedOrbit() == ticktock::controls::ReelModel::Orbit::Back;
    }
    bool moreAimed() const
    {
        return m_model->aimedOrbit() == ticktock::controls::ReelModel::Orbit::More;
    }
    bool morePressed() const
    {
        return m_model->pressedOrbit() == ticktock::controls::ReelModel::Orbit::More;
    }
    /// The theme's tick ring reach from the centre (controlRingOuter), or a
    /// negative value: the orbits sit a gap outside it (ReelMetrics::orbitGap).
    Q_INVOKABLE void setRingOuter(double ringOuter)
    {
        m_model->setRingOuter(ringOuter);
    }

Q_SIGNALS:
    /// The reel landed on a letter: tapped (pulse and sweep), or let go
    /// after a slide. Screen readers announce it.
    void letterLanded(int letter, const QString &text, bool tapped);
    void changed();
    void ticked(int direction);
    void hubLitChanged();

protected:
    /// One frame of a motion the model works out (FrameClock).
    void frame(double ms);

private:
    bool m_chooses = false;
    QList<Entry> m_entries; ///< By menu index.
    QHash<int, QString> m_icons; ///< Icon by menu index (audit CT-07: no search per name per frame).
    QHash<int, QString> m_descriptions; ///< The hub's second line by menu index.
    QStringList m_sortedLabels;
    QVariantList m_sortedEnabled;
    std::unique_ptr<ticktock::controls::ReelModel> m_model;
    QString m_title;
    QElapsedTimer m_clock;
    FrameClock m_frames{[this](double ms) {
        frame(ms);
    }};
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
    QVariantList m_letterFaces;
};
