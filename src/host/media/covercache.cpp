// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "covercache.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QImageReader>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Q_LOGGING_CATEGORY(lcCovers, "org.ticktock.controls.covers", QtWarningMsg)

namespace
{
constexpr qint64 retryMs = 60000; // PLACEHOLDER
}

CoverCache::CoverCache(QObject *parent)
    : QObject(parent)
    , m_dir(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/tick-tock/covers"_L1)
{
}

QUrl CoverCache::cover(const QString &artUrl, const QString &album)
{
    // Parsed only where it is no data URL: those are long.
    const bool data = artUrl.startsWith("data:"_L1, Qt::CaseInsensitive);
    const QUrl url = data ? QUrl() : QUrl(artUrl.startsWith(u'/') ? "file://"_L1 + artUrl : artUrl);
    const bool web = url.scheme() == "https"_L1 || url.scheme() == "http"_L1;
    if (!web) {
        cancel();
    }
    if (url.isLocalFile()) {
        // Not looked at: a file on a share that hangs must not hold us up.
        // Whoever draws it loads it in the background and sees if it fails.
        return url.host().isEmpty() ? url : QUrl();
    }
    if (!data && (!web || url.host().isEmpty())) {
        return {};
    }
    const QByteArray key = QCryptographicHash::hash((web ? artUrl + u'\n' + album : artUrl).toUtf8(), QCryptographicHash::Sha256).toHex();
    const QString file = m_dir + u'/' + QString::fromLatin1(key);
    if (QFile f(file); f.exists()) {
        if (f.open(QIODevice::ReadWrite)) {
            f.setFileTime(QDateTime::currentDateTimeUtc(), QFileDevice::FileModificationTime); // used now: pruned last
        }
        cancel();
        return QUrl::fromLocalFile(file);
    }
    if (const auto it = m_failed.constFind(file); it != m_failed.cend() && QDateTime::currentMSecsSinceEpoch() - *it < retryMs) {
        return {};
    }
    if (data) {
        const qsizetype comma = artUrl.indexOf(u',');
        if (comma < 0 || artUrl.size() > maxBytes * 4 / 3 + comma + 4) {
            return {};
        }
        const QByteArray body = QByteArray::fromPercentEncoding(artUrl.sliced(comma + 1).toLatin1());
        const bool base64 = QStringView(artUrl).first(comma).endsWith(";base64"_L1, Qt::CaseInsensitive);
        if (keep(base64 ? QByteArray::fromBase64(body) : body, file)) {
            return QUrl::fromLocalFile(file);
        }
        m_failed.insert(file, QDateTime::currentMSecsSinceEpoch());
        return {};
    }
    fetch(artUrl, file);
    return {};
}

void CoverCache::cancel()
{
    // Let go of first: abort() finishes it at once, and it has not failed.
    if (const QPointer<QNetworkReply> reply = std::exchange(m_fetching, nullptr)) {
        reply->abort();
    }
}

void CoverCache::fetch(const QString &artUrl, const QString &file)
{
    if (m_fetching && m_fetchingFile == file) {
        return;
    }
    cancel();
    if (!m_network) {
        m_network = new QNetworkAccessManager(this);
    }
    QNetworkRequest request{QUrl(artUrl)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setMaximumRedirectsAllowed(5);
    request.setTransferTimeout(fetchTimeoutMs);
    QNetworkReply *reply = m_network->get(request);
    m_fetching = reply;
    m_fetchingFile = file;
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64 total) {
        if (got > maxBytes || total > maxBytes) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, artUrl, file] {
        reply->deleteLater();
        const bool current = m_fetching == reply;
        if (current) {
            m_fetching.clear();
        }
        if (reply->error() == QNetworkReply::NoError && keep(reply->readAll(), file)) {
            if (current) {
                Q_EMIT fetched(artUrl, QUrl::fromLocalFile(file));
            }
            return;
        }
        if (reply->error() != QNetworkReply::OperationCanceledError || current) {
            m_failed.insert(file, QDateTime::currentMSecsSinceEpoch());
        }
        qCDebug(lcCovers) << "no cover from the web:" << reply->error();
    });
}

bool CoverCache::keep(const QByteArray &image, const QString &file)
{
    QBuffer buffer;
    buffer.setData(image);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QByteArray format = reader.format();
    if (image.size() > maxBytes || !reader.canRead() || format.startsWith("svg")) {
        return false;
    }
    // What was played is nobody else's business: readable by the user only.
    if (!QDir().mkpath(m_dir)) {
        return false;
    }
    QFile::setPermissions(m_dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly) || out.write(image) != image.size() || !out.commit()) {
        return false;
    }
    m_failed.remove(file);
    prune();
    return true;
}

void CoverCache::prune()
{
    const QFileInfoList files = QDir(m_dir).entryInfoList(QDir::Files, QDir::Time); // newest first
    for (qsizetype i = maxFiles; i < files.size(); ++i) {
        QFile::remove(files.at(i).filePath());
    }
}
