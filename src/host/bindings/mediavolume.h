// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The current media player's own volume (MediaPlayerSource), for the volume
// dial that the music control's Volume slice opens: 0 to 100%, 2% a tick, as
// the output volume (rule 2.10). Not available while the player has none, or
// ignores the one it is given. The label is the player's name.
//
// Binding id: "media-volume".

#pragma once

#include <QPointer>
#include <qqmlregistration.h>

#include <mediaplayersource.h>
#include <valuebinding.h>

class MediaVolumeBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MediaVolume)

    Q_PROPERTY(MediaPlayerSource *source READ source WRITE setSource NOTIFY sourceChanged)

public:
    explicit MediaVolumeBinding(QObject *parent = nullptr);

    MediaPlayerSource *source() const;
    void setSource(MediaPlayerSource *source);

Q_SIGNALS:
    void sourceChanged();

protected:
    void doRequestValue(double value) override;

private:
    void update();

    QPointer<MediaPlayerSource> m_source;
};
