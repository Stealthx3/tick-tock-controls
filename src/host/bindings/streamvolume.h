// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A media player's sound by its PipeWire streams, for a player whose MPRIS
// volume is missing or does nothing: Firefox has none, and Chromium ignores
// the one it is given. MediaVolume uses it then (docs/media-player.md,
// "Volume without MPRIS").
//
// A stream (media.class Stream/Output/Audio) is the player's when
//   - the process that plays it is the player's (the owner of its bus name),
//     or one of that process's children, at any depth: Chromium plays from a
//     helper process, Firefox from its own or a child; or
//   - for a Flatpak player, whose bus name is owned by its D-Bus proxy: the
//     stream comes from the same Flatpak app (the portal's app id PipeWire
//     records, or the app the playing process runs in).
// A stream's processes are its application.process.id (what the app says,
// through PulseAudio too) and its client's pipewire.sec.pid (what the socket
// says). Nothing is matched by name.
//
// The volume is on WirePlumber's cubic scale, the one Plasma's applications
// sliders and wpctl show. With several streams it is the loudest, and a set
// gives each the same volume. One browser process plays for every tab, so
// this is the browser's volume, not the tab's.

#pragma once

#include <QBasicTimer>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>

namespace ticktock::media
{
/// What a stream says about who plays it.
struct StreamOwner {
    QList<uint> pids; ///< application.process.id, pipewire.sec.pid: 0 left out.
    QString appId; ///< pipewire.access.portal.app_id, or empty.
};
/// The parent of process `pid`, 0 when there is none or it is unknown.
uint parentOf(uint pid, const QString &procRoot = QStringLiteral("/proc"));
/// Whether a stream is the player's (see above). `parent` and `flatpakApp`
/// are parentOf() and flatpakAppOf(), unless a test gives others.
bool streamOfPlayer(const StreamOwner &stream, uint playerPid, const QString &playerFlatpakApp,
                    const std::function<uint(uint)> &parent, const std::function<QString(uint)> &flatpakApp);
} // namespace ticktock::media

class StreamVolume : public QObject
{
    Q_OBJECT

public:
    explicit StreamVolume(QObject *parent = nullptr);
    ~StreamVolume() override;

    /// The player whose streams count: the owner of its bus name and the
    /// Flatpak app it runs in. 0 and empty: none.
    void setPlayer(uint pid, const QString &flatpakApp);

    /// It has at least one stream, and its volume can be set.
    bool available() const
    {
        return !m_streams.isEmpty();
    }
    /// 0 to 1 (cubic); the loudest stream. 0 without one.
    double volume() const
    {
        return m_volume;
    }
    /// Sets every stream of the player; false when it has none, or PipeWire
    /// refused it.
    bool setVolume(double volume);

    struct Private;

Q_SIGNALS:
    void changed();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    friend struct Private;
    void refresh();
    void connectToPipeWire();
    void disconnectFromPipeWire();

    uint m_pid = 0;
    QString m_flatpakApp;
    QList<uint> m_streams; ///< The player's stream nodes, by bound id.
    double m_volume = 0;
    std::shared_ptr<Private> d; // shared: pending loads hold weak references, as OutputVolume's
    QBasicTimer m_retry; ///< Reconnects when PipeWire goes away and comes back.
};
