// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A song's cover as a disc (MusicView): the middle of the image, round, with
// its foot darkened for the words on it. Painted rather than masked, so it is
// the same with and without a GPU (Qt's software renderer has neither masks
// nor images in shapes). The file is read and scaled off the GUI thread: a
// file on a share that hangs leaves no cover, and nothing waits for it.

#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QUrl>
#include <qqmlregistration.h>

class CoverImage : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT

    /// A local file; anything else is no cover.
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    /// There is an image to show.
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)

public:
    explicit CoverImage(QQuickItem *parent = nullptr);

    static constexpr int loadedSize = 512; ///< PLACEHOLDER: the shorter side, enough for the largest zoom at scale 1.25.

    QUrl source() const { return m_source; }
    void setSource(const QUrl &source);
    bool ready() const { return !m_image.isNull(); }

    void paint(QPainter *painter) override;

Q_SIGNALS:
    void sourceChanged();
    void readyChanged();

private:
    void show(const QImage &image);

    QUrl m_source;
    QImage m_image;
    int m_load = 0; ///< Only the last one's image counts.
};
