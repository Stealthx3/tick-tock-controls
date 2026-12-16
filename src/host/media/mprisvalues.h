// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Reading what MPRIS players send. The specification fixes every type, and
// players get them wrong: an artist as one string, a track id that is no
// object path (Spotify), a length as a double. These read what can be read
// and drop the rest; nothing here fails.

#pragma once

#include <QString>
#include <QVariantMap>

#include <optional>

namespace ticktock::media
{
struct Track {
    QString id; ///< mpris:trackid, only where it is a valid object path of a real track.
    QString title; ///< xesam:title, else the file's name from xesam:url. One line.
    QString artist; ///< xesam:artist, else xesam:albumArtist, joined with ", ".
    QString album; ///< xesam:album, else the folder of a local file.
    QString artUrl; ///< mpris:artUrl as sent.
    qint64 length = 0; ///< Milliseconds; 0: unknown (missing, zero, or absurd, as live streams send).
    uint browserPid = 0; ///< kde:pid: the browser plasma-browser-integration plays for.
    /// What tells tracks apart: the id, the URL and the title together, since
    /// browser integration and KDE Connect give every track the same id.
    QString key;

    bool operator==(const Track &) const = default;
};

/// A map, sent as a{sv}; empty for anything else.
QVariantMap toMap(const QVariant &value);
/// A string or an object path, in one line and at most 500 characters.
QString toText(const QVariant &value);
/// A finite number of any numeric type (or a string that is one).
std::optional<double> toNumber(const QVariant &value);
/// Microseconds as milliseconds; nullopt when it is no number or negative.
std::optional<qint64> toMilliseconds(const QVariant &value);
Track toTrack(const QVariantMap &metadata);

/// An application id as compared: lower case, without ".desktop".
QString normalizedAppId(const QString &id);
/// org.mpris.MediaPlayer2.<Stem>[.<instance>]: the stem.
QString busStem(const QString &busName);
/// The Flatpak app process `pid` runs in, or empty: from its systemd scope
/// app-flatpak-<app>-<instance>.scope, which holds the app's D-Bus proxy too
/// (the proxy owns the bus name), else from /.flatpak-info. As
/// tick-tock-timepiece's playermatch.h. `procRoot`: /proc (tests give another).
QString flatpakAppOf(uint pid, const QString &procRoot = QStringLiteral("/proc"));
} // namespace ticktock::media
