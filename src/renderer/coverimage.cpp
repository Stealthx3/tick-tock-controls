// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "coverimage.h"

#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QThreadPool>

#include <algorithm>

namespace
{
/// Carries an image from the thread that read it; outlives either end.
class Carrier : public QObject
{
    Q_OBJECT
Q_SIGNALS:
    void read(const QImage &image);
};

QImage load(const QString &file)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);
    reader.setDecideFormatFromContent(true); // the cache's files have no ending
    const QSize size = reader.size();
    if (size.isValid()) {
        const double by = double(CoverImage::loadedSize) / std::max(1, std::min(size.width(), size.height()));
        if (by < 1) {
            reader.setScaledSize(size * by);
        }
    }
    return reader.read();
}
} // namespace

CoverImage::CoverImage(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setOpaquePainting(false);
}

void CoverImage::setSource(const QUrl &source)
{
    if (source == m_source) {
        return;
    }
    m_source = source;
    const int load = ++m_load;
    Q_EMIT sourceChanged();
    if (!source.isLocalFile()) {
        show(QImage());
        return;
    }
    // The old one stays until the new one is read: no blink between two
    // tracks of an album.
    auto *carrier = new Carrier;
    connect(carrier, &Carrier::read, this, [this, load](const QImage &image) {
        if (load == m_load) {
            show(image);
        }
    });
    connect(carrier, &Carrier::read, carrier, &QObject::deleteLater);
    QThreadPool::globalInstance()->start([carrier, file = source.toLocalFile()] {
        Q_EMIT carrier->read(::load(file)); // to the GUI thread: queued
    });
}

void CoverImage::show(const QImage &image)
{
    const bool was = ready();
    m_image = image;
    update();
    if (was != ready()) {
        Q_EMIT readyChanged();
    }
}

void CoverImage::paint(QPainter *painter)
{
    const double d = std::min(width(), height());
    if (m_image.isNull() || d <= 0) {
        return;
    }
    const QRectF disc((width() - d) / 2, (height() - d) / 2, d, d);
    const double by = d / std::min(m_image.width(), m_image.height());
    QBrush cover(m_image);
    QTransform fit;
    fit.translate(disc.center().x() - m_image.width() * by / 2, disc.center().y() - m_image.height() * by / 2);
    fit.scale(by, by);
    cover.setTransform(fit);
    QLinearGradient foot(disc.topLeft(), disc.bottomLeft()); // the approved drawing's
    foot.setColorAt(0.45, QColor(0, 0, 0, 0));
    foot.setColorAt(0.7525, QColor(0, 0, 0, 158));
    foot.setColorAt(1, QColor(0, 0, 0, 204));
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter->setPen(Qt::NoPen);
    painter->setBrush(cover);
    painter->drawEllipse(disc);
    painter->setBrush(foot);
    painter->drawEllipse(disc);
}

#include "coverimage.moc"
