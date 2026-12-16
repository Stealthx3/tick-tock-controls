// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A track's cover as a local file. A player names it by a URL
// (mpris:artUrl): a file is used as it is, a data URL is written to the
// cache, and one on the web is fetched into the cache in the background;
// until it is there, there is no cover.
//
// What a player names may come from a web page, so a fetch sends no cookies
// and follows no redirect from https to http, stops at maxBytes and
// fetchTimeoutMs, and keeps only a raster image. Cover URLs can carry a
// media server's token: they are never logged, and the cache names its files
// by a hash.

#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QUrl>

class CoverCache : public QObject
{
    Q_OBJECT

public:
    explicit CoverCache(QObject *parent = nullptr);

    static constexpr qint64 maxBytes = 10 * 1024 * 1024; ///< PLACEHOLDER
    static constexpr int maxFiles = 100; ///< PLACEHOLDER: the least recently used go first.
    static constexpr int fetchTimeoutMs = 15000; ///< PLACEHOLDER

    /// The cover for `artUrl` if it is at hand, else empty: then either
    /// nothing comes (no usable cover), or fetched() does. `album` sets apart
    /// the covers of a player that names every one by the same URL.
    QUrl cover(const QString &artUrl, const QString &album);

Q_SIGNALS:
    void fetched(const QString &artUrl, const QUrl &file);

private:
    void fetch(const QString &artUrl, const QString &file);
    void cancel();
    /// Writes an image to `file`; false when it is none.
    bool keep(const QByteArray &image, const QString &file);
    void prune();

    QString m_dir;
    QNetworkAccessManager *m_network = nullptr; ///< Made for the first cover from the web.
    QPointer<QNetworkReply> m_fetching; ///< One at a time: only the current track's cover counts.
    QString m_fetchingFile;
    QHash<QString, qint64> m_failed; ///< Files not to be had, and since when: not asked for at every change.
};
