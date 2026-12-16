// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mediavolume.h"

#include <algorithm>

MediaVolumeBinding::MediaVolumeBinding(QObject *parent)
    : ValueBinding(parent)
{
    ticktock::controls::BindingDescription desc;
    desc.id = "media-volume";
    desc.minimum = 0;
    desc.maximum = 1;
    desc.step = 0.02; // rule 2.10
    desc.page = 0.1; // PLACEHOLDER: as the output volume's
    desc.unit = "%";
    setDescription(desc);
    setCurrentAvailable(false);
}

MediaPlayerSource *MediaVolumeBinding::source() const
{
    return m_source;
}

void MediaVolumeBinding::setSource(MediaPlayerSource *source)
{
    if (source == m_source) {
        return;
    }
    if (m_source) {
        m_source->disconnect(this);
    }
    m_source = source;
    if (source) {
        connect(source, &MediaPlayerSource::changed, this, &MediaVolumeBinding::update);
        connect(source, &QObject::destroyed, this, &MediaVolumeBinding::update);
        connect(source, &MediaPlayerSource::requestFailed, this, [this](const QString &action) {
            if (action == QLatin1String("volume")) {
                rejectRequest();
            }
        });
    }
    update();
    Q_EMIT sourceChanged();
}

void MediaVolumeBinding::update()
{
    setCurrentAvailable(m_source && m_source->canSetVolume());
    setCurrentLabel(m_source ? m_source->playerName() : QString());
    // A player louder than 100% shows as 100%: turning it down takes it from there.
    setCurrentValue(m_source ? std::min(1.0, m_source->volume()) : 0);
    Q_EMIT changed();
}

void MediaVolumeBinding::doRequestValue(double value)
{
    if (!m_source || !m_source->setVolume(value)) {
        rejectRequest();
    }
}
