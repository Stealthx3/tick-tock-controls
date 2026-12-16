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

#include <QBasicTimer>
#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <qqmlregistration.h>

#include <music.h>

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
    /// "volume", "next", "shuffle", "players", "repeat", "previous", "ring",
    /// "back" or empty. Never one that can do nothing.
    Q_PROPERTY(QString aimed READ aimed NOTIFY changed)
    Q_PROPERTY(QString pressed READ pressed NOTIFY changed)

    // Where it is.
    Q_PROPERTY(QPointF center READ center NOTIFY changed)
    Q_PROPERTY(double radius READ radius NOTIFY changed)
    Q_PROPERTY(double hubRadius READ coverRadius NOTIFY changed) ///< For ControlFold.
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
    Q_INVOKABLE void select(); ///< Space, Enter, A.
    /// A part pressed by a screen reader, or its number key.
    Q_INVOKABLE void activate(const QString &part);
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
    /// Back was pressed, or the last player went away: the control is only
    /// for a player (integration, 2026-12-16).
    void backRequested();
    void volumeRequested(); ///< Open the volume dial in its place.
    void playersRequested(); ///< The Players slice: how one is chosen is the host's.
    /// A part was pressed, by any input: for the press's flash.
    void activated(const QString &part);

protected:
    void timerEvent(QTimerEvent *event) override;

private Q_SLOTS:
    void sourceMoved();
    void sourceStateChanged();
    void requestFailed(const QString &action);

private:
    class Player;
    double now() const;
    void animate();
    void act(ticktock::controls::MusicModel::Outcome outcome);

    std::unique_ptr<Player> m_player;
    std::unique_ptr<ticktock::controls::MusicModel> m_model;
    QString m_title;
    QString m_input;
    bool m_coasts = true;
    int m_changes = 0;
    QElapsedTimer m_clock;
    double m_ahead = 0; ///< By advance().
    QBasicTimer m_frames;
};
