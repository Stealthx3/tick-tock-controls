// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mediavolume.h"

#include <algorithm>

#ifdef TICKTOCK_CONTROLS_STREAM_VOLUME
#include "streamvolume.h"
#endif

using namespace Qt::StringLiterals;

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
#ifdef TICKTOCK_CONTROLS_STREAM_VOLUME
    m_stream = new StreamVolume(this);
    connect(m_stream, &StreamVolume::changed, this, &MediaVolumeBinding::update);
#endif
}

MediaVolumeBinding::~MediaVolumeBinding() = default;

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
            if (action != "volume"_L1) {
                return;
            }
            const std::optional<double> sent = std::exchange(m_sentToPlayer, std::nullopt);
            // Chromium says yes and keeps its own: its streams take it instead.
            if (sent && route() == "stream"_L1 && setStream(*sent)) {
                update();
                return;
            }
            rejectRequest();
        });
    }
    update();
    Q_EMIT sourceChanged();
}

bool MediaVolumeBinding::streamUsable() const
{
#ifdef TICKTOCK_CONTROLS_STREAM_VOLUME
    return m_stream && m_stream->available();
#else
    return false;
#endif
}

bool MediaVolumeBinding::setStream(double value)
{
#ifdef TICKTOCK_CONTROLS_STREAM_VOLUME
    return m_stream && m_stream->setVolume(value);
#else
    Q_UNUSED(value)
    return false;
#endif
}

QString MediaVolumeBinding::route() const
{
    if (m_source && m_source->canSetVolume()) {
        return u"player"_s;
    }
    return m_source && m_source->available() && streamUsable() ? u"stream"_s : QString();
}

void MediaVolumeBinding::update()
{
#ifdef TICKTOCK_CONTROLS_STREAM_VOLUME
    // Its streams are looked for whatever its MPRIS volume does: Chromium's
    // shows as working until it has ignored a request.
    m_stream->setPlayer(m_source ? m_source->playerPid() : 0, m_source ? m_source->playerFlatpakApp() : QString());
#endif
    const QString r = route();
    double value = 0;
    if (r == "player"_L1) {
        // A player louder than 100% shows as 100%: turning it down takes it from there.
        value = std::min(1.0, m_source->volume());
    }
#ifdef TICKTOCK_CONTROLS_STREAM_VOLUME
    else if (r == "stream"_L1) {
        value = std::min(1.0, m_stream->volume());
    }
#endif
    setCurrentAvailable(!r.isEmpty());
    setCurrentLabel(m_source ? m_source->playerName() : QString());
    setCurrentValue(value);
    Q_EMIT changed();
}

void MediaVolumeBinding::doRequestValue(double value)
{
    const QString r = route();
    if (r == "player"_L1 && m_source->setVolume(value)) {
        m_sentToPlayer = value;
        return;
    }
    if (r == "stream"_L1 && setStream(value)) {
        return;
    }
    rejectRequest();
}
