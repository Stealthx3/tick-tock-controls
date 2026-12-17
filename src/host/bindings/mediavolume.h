// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The current media player's volume (MediaPlayerSource), for the volume dial
// that the music control's Volume slice opens: 0 to 100%, 2% a tick, as the
// output volume (rule 2.10). The label is the player's name.
//
// The player's own MPRIS volume where it has one that works. Where it has
// none, or ignores the one it is given (Firefox, Chromium), the volume of its
// sound streams in PipeWire (StreamVolume, built with WirePlumber). Not
// available when neither is there: a browser that has no stream open, for
// one.
//
// Binding id: "media-volume".

#pragma once

#include <QPointer>
#include <qqmlregistration.h>

#include <mediaplayersource.h>
#include <valuebinding.h>

#include <optional>

class StreamVolume;

class MediaVolumeBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MediaVolume)

    Q_PROPERTY(MediaPlayerSource *source READ source WRITE setSource NOTIFY sourceChanged)
    /// "player" (MPRIS), "stream" (PipeWire) or "" (none): where the volume
    /// is set now.
    Q_PROPERTY(QString route READ route NOTIFY changed)

public:
    explicit MediaVolumeBinding(QObject *parent = nullptr);
    ~MediaVolumeBinding() override;

    MediaPlayerSource *source() const;
    void setSource(MediaPlayerSource *source);
    QString route() const;

Q_SIGNALS:
    void sourceChanged();

protected:
    void doRequestValue(double value) override;

private:
    void update();
    bool streamUsable() const;
    bool setStream(double value);

    QPointer<MediaPlayerSource> m_source;
    StreamVolume *m_stream = nullptr; ///< Null where built without WirePlumber.
    /// A volume sent to the player, until it has taken it or ignored it.
    std::optional<double> m_sentToPlayer;
};
