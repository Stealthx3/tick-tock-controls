// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mprisvalues.h"

#include <QDBusArgument>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QFile>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace ticktock::media
{
namespace
{
constexpr qsizetype maxText = 500;
/// Longer than this is no length: live streams send the largest number.
constexpr qint64 maxLengthMs = qint64(30) * 24 * 60 * 60 * 1000;

QVariant unwrapped(const QVariant &value)
{
    return value.metaType() == QMetaType::fromType<QDBusVariant>() ? value.value<QDBusVariant>().variant() : value;
}

QStringList toTexts(const QVariant &value)
{
    const QVariant v = unwrapped(value);
    QStringList out;
    if (v.metaType() == QMetaType::fromType<QStringList>()) {
        for (const QString &s : v.toStringList()) {
            out << toText(s);
        }
    } else {
        out << toText(v);
    }
    out.removeAll(QString());
    return out;
}
} // namespace

QVariantMap toMap(const QVariant &value)
{
    const QVariant v = unwrapped(value);
    if (v.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const auto arg = v.value<QDBusArgument>();
        if (arg.currentType() != QDBusArgument::MapType || arg.currentSignature() != "a{sv}"_L1) {
            return {};
        }
        return qdbus_cast<QVariantMap>(arg);
    }
    return v.metaType() == QMetaType::fromType<QVariantMap>() ? v.toMap() : QVariantMap();
}

QString toText(const QVariant &value)
{
    const QVariant v = unwrapped(value);
    QString s;
    if (v.metaType() == QMetaType::fromType<QDBusObjectPath>()) {
        s = v.value<QDBusObjectPath>().path();
    } else if (v.metaType() == QMetaType::fromType<QString>()) {
        s = v.toString();
    }
    return s.left(maxText * 4).simplified().left(maxText);
}

std::optional<double> toNumber(const QVariant &value)
{
    const QVariant v = unwrapped(value);
    bool ok = false;
    const double d = v.metaType() == QMetaType::fromType<bool>() ? 0 : v.toDouble(&ok);
    if (!ok || !std::isfinite(d)) {
        return std::nullopt;
    }
    return d;
}

std::optional<qint64> toMilliseconds(const QVariant &value)
{
    const std::optional<double> us = toNumber(value);
    if (!us || *us < 0) {
        return std::nullopt;
    }
    return qint64(std::min(*us / 1000, 9e15));
}

Track toTrack(const QVariantMap &metadata)
{
    Track t;
    const QString id = toText(metadata.value(u"mpris:trackid"_s));
    // An object path, or SetPosition cannot name the track; and NoTrack is none.
    static const QRegularExpression path(u"^/([A-Za-z0-9_]+(/[A-Za-z0-9_]+)*)?$"_s);
    if (path.match(id).hasMatch() && id != "/"_L1 && !id.endsWith("/TrackList/NoTrack"_L1)) {
        t.id = id;
    }
    const QUrl url(toText(metadata.value(u"xesam:url"_s)), QUrl::StrictMode);
    t.title = toText(metadata.value(u"xesam:title"_s));
    if (t.title.isEmpty()) {
        t.title = toText(url.fileName(QUrl::FullyDecoded));
    }
    QStringList artists = toTexts(metadata.value(u"xesam:artist"_s));
    if (artists.isEmpty()) {
        artists = toTexts(metadata.value(u"xesam:albumArtist"_s));
    }
    t.artist = artists.join(", "_L1).left(maxText);
    t.album = toText(metadata.value(u"xesam:album"_s));
    if (t.album.isEmpty() && url.isLocalFile()) {
        t.album = toText(url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash).fileName(QUrl::FullyDecoded));
    }
    // Whole: a data URL is long.
    t.artUrl = unwrapped(metadata.value(u"mpris:artUrl"_s)).toString().trimmed();
    const qint64 length = toMilliseconds(metadata.value(u"mpris:length"_s)).value_or(0);
    t.length = length > maxLengthMs ? 0 : length;
    t.browserPid = uint(std::clamp(toNumber(metadata.value(u"kde:pid"_s)).value_or(0), 0.0, 4e9));
    t.key = !t.id.isEmpty() ? t.id : url.toString() + u'\n' + t.title;
    return t;
}

QString normalizedAppId(const QString &id)
{
    QString s = id.trimmed().toLower();
    if (s.endsWith(".desktop"_L1)) {
        s.chop(8);
    }
    return s;
}

QString busStem(const QString &busName)
{
    return busName.section(u'.', 3, 3);
}

QString flatpakAppOf(uint pid, const QString &procRoot)
{
    if (pid == 0) {
        return {};
    }
    const QString dir = procRoot + u'/' + QString::number(pid);
    QFile cgroup(dir + "/cgroup"_L1);
    if (cgroup.open(QIODevice::ReadOnly)) {
        static const QRegularExpression scope(u"app-flatpak-(.+)-([0-9]+)\\.scope"_s);
        const QRegularExpressionMatch m = scope.match(QString::fromUtf8(cgroup.readAll()));
        if (m.hasMatch()) {
            return m.captured(1);
        }
    }
    QFile info(dir + "/root/.flatpak-info"_L1);
    if (info.open(QIODevice::ReadOnly)) {
        static const QRegularExpression name(u"^name=(.+)$"_s, QRegularExpression::MultilineOption);
        const QRegularExpressionMatch m = name.match(QString::fromUtf8(info.readAll()));
        if (m.hasMatch()) {
            return m.captured(1).trimmed();
        }
    }
    return {};
}
} // namespace ticktock::media
