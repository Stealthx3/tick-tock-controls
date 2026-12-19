// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control (core music.h) for QML: what MusicView draws. It reads a
// media player source by name, as ControlHost reads bindings: any QObject
// with the properties, calls and signals of MediaPlayerSource
// (org.ticktock.controls.desktop, docs/media-player.md), so this module needs
// no link to it. ControlHost makes one when the Music slice opens and feeds
// it the input.

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QRectF>
#include <QTimer>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <qqmlregistration.h>

#include "frameclock.h"

#include <music.h>

#include "musicpills.h"

#include <memory>

class MusicController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /// The media player source.
    Q_PROPERTY(QObject *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString title READ title CONSTANT)

    // What plays.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(QString song READ song NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QUrl cover READ cover NOTIFY changed)
    Q_PROPERTY(QString playerName READ playerName NOTIFY changed)
    Q_PROPERTY(QString playerIcon READ playerIcon NOTIFY changed)
    Q_PROPERTY(double volume READ volume NOTIFY changed)
    Q_PROPERTY(bool shuffle READ shuffle NOTIFY changed)
    /// "off", "list" or "track".
    Q_PROPERTY(QString loop READ loop NOTIFY changed)

    // The song's place, the ring's own while it is moved.
    Q_PROPERTY(double position READ position NOTIFY moved)
    Q_PROPERTY(double fraction READ fraction NOTIFY moved)
    Q_PROPERTY(double length READ length NOTIFY changed)
    Q_PROPERTY(bool seekable READ seekable NOTIFY changed)
    /// "1:11 / 3:47"; "1:11" without a length; empty without a position.
    Q_PROPERTY(QString timeText READ timeText NOTIFY moved)
    Q_PROPERTY(bool dragging READ dragging NOTIFY changed)
    Q_PROPERTY(bool coasting READ coasting NOTIFY changed)

    /// The part under the pointer or the stick, and the one held: "cover",
    /// "volume", "next", "shuffle", "repeat", "previous", "ring", "back",
    /// "open", "pill" or empty. Never one that can do nothing.
    Q_PROPERTY(QString aimed READ aimed NOTIFY changed)
    Q_PROPERTY(QString pressed READ pressed NOTIFY changed)

    /// The players to choose from, as curved pills on Back's orbit: rows with
    /// `pillId`, `name`, `shortName`, `iconName`, `from`, `to` (degrees from
    /// 12), `grown`, `more`, `automatic`, `chosen`, `playing`, `leaving`,
    /// `through` (the app a phone's player comes through, else empty).
    Q_PROPERTY(QAbstractItemModel *pills READ pills CONSTANT)
    Q_PROPERTY(double orbitRadius READ orbitRadius NOTIFY changed)
    /// The ids of the pill aimed at and the one held ("" is automatic's):
    /// mean something while `aimed` or `pressed` is "pill".
    Q_PROPERTY(QString aimedPill READ aimedPill NOTIFY changed)
    Q_PROPERTY(QString pressedPill READ pressedPill NOTIFY changed)
    /// What the hub says in the song's place, or empty. A pill aimed at: its
    /// full name, what it plays (or whom automatic follows), and whether it
    /// does. The bead aimed at: openLabel. For a while after the player did
    /// not open: that it did not.
    Q_PROPERTY(QString hubTitle READ hubTitle NOTIFY changed)
    Q_PROPERTY(QString hubLine READ hubLine NOTIFY changed)
    Q_PROPERTY(QString hubStatus READ hubStatus NOTIFY changed)
    /// The bead that opens the player, opposite Back and as large: its place,
    /// and "Open Elisa" (for a phone's player "Open KDE Connect": the source's `openName`).
    Q_PROPERTY(QPointF openCenter READ openCenter NOTIFY changed)
    Q_PROPERTY(QString openLabel READ openLabel NOTIFY changed)
    /// The stop Tab aims at, in words for a screen reader; empty without one.
    Q_PROPERTY(QString stopText READ stopText NOTIFY changed)
    /// "Elisa did not open", for a while after it did not; else empty.
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    /// How long the pills take to find new places, in ms; set by the view
    /// from the theme. 0: at once.
    Q_PROPERTY(double pillsEase READ pillsEase WRITE setPillsEase NOTIFY pillsEaseChanged)
    /// What the control covers round its centre, orbits included: a rect
    /// about (0, 0). For keeping it on screen.
    Q_PROPERTY(QRectF room READ room NOTIFY roomChanged)

    // Where it is.
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(double hubRadius READ coverRadius NOTIFY changed) ///< As every control: ControlStage folds it into this.
    Q_PROPERTY(double zoom READ zoom NOTIFY changed)
    Q_PROPERTY(double ringOuter READ ringOuter NOTIFY changed)
    Q_PROPERTY(QPointF backCenter READ backCenter NOTIFY changed)
    Q_PROPERTY(double backRadius READ backRadius NOTIFY changed)
    /// The slices, clockwise from the top: maps with `part`, `from` and `to`
    /// (degrees clockwise from 12).
    Q_PROPERTY(QVariantList slices READ slices CONSTANT)

    /// Counts changed(): for bindings that call enabled().
    Q_PROPERTY(int changes READ changes NOTIFY changed)

    /// Set by the view: false under reduced motion, then a flung ring stops
    /// where it is let go.
    Q_PROPERTY(bool coasts READ coasts WRITE setCoasts NOTIFY coastsChanged)

public:
    explicit MusicController(QObject *parent = nullptr);
    explicit MusicController(QObject *source, const QString &title, QObject *parent = nullptr);
    ~MusicController() override;

    QObject *source() const;
    void setSource(QObject *source);
    ticktock::controls::MusicModel &model() { return *m_model; }

    QString title() const { return m_title; }
    bool available() const;
    bool playing() const;
    QString song() const;
    QString artist() const;
    QUrl cover() const;
    QString playerName() const;
    QString playerIcon() const;
    double volume() const;
    bool shuffle() const;
    QString loop() const;
    double position() const;
    double fraction() const;
    double length() const;
    bool seekable() const;
    QString timeText() const;
    bool dragging() const;
    bool coasting() const;
    QString aimed() const;
    QString pressed() const;
    QPointF center() const;
    double radius() const;
    double coverRadius() const;
    double zoom() const;
    double ringOuter() const;
    QPointF backCenter() const;
    double backRadius() const;
    QVariantList slices() const;
    QAbstractItemModel *pills() { return &m_pills; }
    double orbitRadius() const;
    QString aimedPill() const;
    QString pressedPill() const;
    QString hubTitle() const;
    QString hubLine() const;
    QString hubStatus() const;
    QPointF openCenter() const;
    QString openLabel() const;
    QString stopText() const;
    QString notice() const { return m_notice; }
    double pillsEase() const { return m_pillsEase; }
    void setPillsEase(double ms);
    QRectF room() const;
    /// The players behind More, as the source lists them.
    Q_INVOKABLE QVariantList morePlayers() const;
    /// A name's pieces for the arc (MusicPills::pieces()).
    Q_INVOKABLE QStringList pieces(const QString &text) const { return MusicPills::pieces(text); }
    int changes() const { return m_changes; }
    bool coasts() const { return m_coasts; }
    void setCoasts(bool coasts);

    Q_INVOKABLE bool enabled(const QString &part) const;
    Q_INVOKABLE void setGeometry(const QPointF &center, double radius, double zoom);
    Q_INVOKABLE void setRingOuter(double radius);

    // The input, by ControlHost's names; `input` as tick-tock-input reports it.
    Q_INVOKABLE void setInput(const QString &input);
    Q_INVOKABLE void pointerMoved(qreal x, qreal y);
    Q_INVOKABLE void pointerPressed(qreal x, qreal y);
    Q_INVOKABLE void pointerReleased(qreal x, qreal y);
    Q_INVOKABLE void pointerCancelled();
    Q_INVOKABLE void turn(qreal notches);
    Q_INVOKABLE void twist(qreal degrees);
    Q_INVOKABLE void aim(qreal angle, qreal tilt);
    Q_INVOKABLE void step(int delta); ///< Up and Down: volume.
    Q_INVOKABLE void step2(int delta); ///< Right and Left: the next and previous song.
    Q_INVOKABLE void jump(int delta); ///< Page Up and Page Down: the place in the song.
    /// Brings the player the control shows to the front (the bead). Then
    /// closeRequested(), or `notice` if it did not open.
    Q_INVOKABLE void openPlayer();
    /// Tab and Shift+Tab: aims at the next stop, the pills, then the bead that
    /// opens the player, then Back.
    Q_INVOKABLE void stepStop(int delta);
    Q_INVOKABLE void select(); ///< Enter, A: what is aimed at; nothing: play or pause. (Space is activate("cover").)
    Q_INVOKABLE void choose(const QString &id); ///< A player by its id, as from More's reel.
    /// A part pressed by a screen reader, or its number key.
    Q_INVOKABLE void activate(const QString &part);
    Q_INVOKABLE void activatePill(const QString &id);
    /// It closes: finishes a seek on its way.
    Q_INVOKABLE void finish();
    /// Runs its clock on by hand (tests); stops the frame timer.
    Q_INVOKABLE void advance(double ms);

Q_SIGNALS:
    void sourceChanged();
    void changed();
    void moved(); ///< The place in the song.
    void coastsChanged();
    void ticked(int direction);
    /// The volume moved a step (the volume's own tick sound).
    void volumeTicked(int direction);
    /// Shuffle or Repeat switched: on, or off.
    void flipped(bool on);
    /// Back was pressed, or the last player went away: the control is only
    /// for a player (integration, 2026-12-16).
    void backRequested();
    void volumeRequested(); ///< Open the volume dial in its place.
    /// The More pill: open morePlayers() as a reel; the choice goes to the
    /// source's choose(id).
    void morePlayersRequested();
    /// The player has been asked to come forward: close the control and its pie.
    void closeRequested();
    void noticeChanged();
    void pillsEaseChanged();
    void roomChanged();
    void pillActivated(const QString &id);
    /// A part was pressed, by any input: for the press's flash.
    void activated(const QString &part);

protected:
    /// One frame of a motion the model works out (FrameClock).
    void frame(double ms);

private Q_SLOTS:
    void sourceMoved();
    void sourceStateChanged();
    void requestFailed(const QString &action);
    void playerOpened();

private:
    class Player;
    double now() const;
    void animate();
    void act(ticktock::controls::MusicModel::Outcome outcome);
    void updatePills();
    void setNotice(const QString &notice);
    QVariantMap sourceOf(const QString &id) const;
    /// What the bead opens, by name.
    QString openName() const;

    std::unique_ptr<Player> m_player;
    std::unique_ptr<ticktock::controls::MusicModel> m_model;
    QString m_title;
    QString m_input;
    bool m_coasts = true;
    int m_changes = 0;
    QElapsedTimer m_clock;
    double m_ahead = 0; ///< By advance().
    FrameClock m_frames{[this](double ms) {
        frame(ms);
    }};
    MusicPills m_pills;
    double m_pillsEase = ticktock::controls::MusicMetrics().pillsEase;
    QRectF m_room;
    QString m_opening; ///< The player asked to come forward, its answer not here yet.
    QString m_notice;
    QTimer m_noticeTime;
};
