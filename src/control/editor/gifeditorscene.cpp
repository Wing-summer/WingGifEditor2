/*==============================================================================
** Copyright (C) 2026-2029 WingSummer
**
** This program is free software: you can redistribute it and/or modify it under
** the terms of the GNU Affero General Public License as published by the Free
** Software Foundation, version 3.
**
** This program is distributed in the hope that it will be useful, but WITHOUT
** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
** FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more
** details.
**
** You should have received a copy of the GNU Affero General Public License
** along with this program. If not, see <https://www.gnu.org/licenses/>.
** =============================================================================
*/

#include "gifeditorscene.h"

#include <QAtomicInt>
#include <QColor>
#include <QGraphicsProxyWidget>
#include <QGraphicsSceneMouseEvent>
#include <QHash>
#include <QPainter>

size_t qHash(const QColor &color, size_t seed = 0) noexcept {
    return qHash(qMakePair(color.rgba(), color.spec()), seed);
}

GifEditorScene::GifEditorScene(const QImage &img, QObject *parent)
    : QGraphicsScene(parent) {
    sel = new ImageCropper();
    sel->setAttribute(Qt::WA_TranslucentBackground);
    sel->setBackgroundColor(Qt::transparent);
    sel->setCropperVisible(false);
    sel->setCroppingRectBorderColor(Qt::gray);
    setFrameImg(img);
    gw = addWidget(sel);
    connect(sel, &ImageCropper::sizeChanged, gw, [=] {
        // call the internal updateProxyGeometryFromWidget
        gw->resetTransform();
        gw->setWidget(nullptr);
        gw->setWidget(sel);
        // center the image
        setSceneRect(QRectF(QPointF(), gw->size()));
    });
    connect(sel, &ImageCropper::selRectChanged, this,
            &GifEditorScene::selRectChanged);
}

GifEditorScene::~GifEditorScene() { sel->deleteLater(); }

bool GifEditorScene::isCuttingMode() const { return sel->cropperVisible(); }

void GifEditorScene::setCuttingMode(bool value) {
    sel->setCropperVisible(value);
    if (value) {
        emit selRectChanged(sel->selRect());
    }
}

void GifEditorScene::setFrameImg(const QImage &img) {
    sel->setImage(img);
    auto mainColor = getMainThemeColor(img);
    if (!img.isNull()) {
        sel->setCroppingRectBorderColor(getContrastingColor(mainColor));
    }
}

QRectF GifEditorScene::contentBounding() const { return gw->boundingRect(); }

void GifEditorScene::drawSelection(QPainter *painter, const QRectF &bounds,
                                   bool showGuides) const {
    sel->drawSelection(painter, bounds, true, showGuides);
}

QSize GifEditorScene::frameImageSize() const { return sel->imageSize(); }

QRectF GifEditorScene::selRect() const { return sel->selRect(); }

QImage GifEditorScene::renderedImage() const {
    auto imageSize = frameImageSize();
    if (imageSize.isEmpty()) {
        return {};
    }

    QImage rendered(imageSize, QImage::Format_ARGB32);
    rendered.fill(Qt::transparent);

    QPainter painter(&rendered);
    const_cast<GifEditorScene *>(this)->render(&painter);
    return rendered;
}

void GifEditorScene::setSelRect(int x, int y, int w, int h) {
    sel->setSelRect(x, y, w, h);
    emit selRectChanged(selRect());
}

double GifEditorScene::getLuminance(const QColor &color) {
    return 0.299 * color.red() + 0.587 * color.green() + 0.114 * color.blue();
}

QColor GifEditorScene::getContrastingColor(const QColor &color) {
    double luminance = getLuminance(color);
    return (luminance > 128) ? QColor(Qt::black) : QColor(Qt::white);
}

QColor GifEditorScene::getMainThemeColor(const QImage &image) {
    QHash<QColor, quint64> colorCount;

    // Reduce the image size to speed up the process
    QImage scaledImage = image.scaled(50, 50);

    // Count each pixel's color
    for (int y = 0; y < scaledImage.height(); ++y) {
        for (int x = 0; x < scaledImage.width(); ++x) {
            QColor color = scaledImage.pixelColor(x, y);
            colorCount[color]++;
        }
    }

    // Find the most frequent color
    QColor dominantColor;
    int maxCount = 0;
    for (auto it = colorCount.constBegin(); it != colorCount.constEnd(); ++it) {
        if (it.value() > maxCount) {
            maxCount = it.value();
            dominantColor = it.key();
        }
    }

    return dominantColor;
}

int GifEditorScene::selMovement() const { return _selMovement; }

void GifEditorScene::setSelMovement(int newSelMovement) {
    Q_ASSERT(newSelMovement > 0);
    _selMovement = newSelMovement;
}

void GifEditorScene::keyPressEvent(QKeyEvent *event) {
    if (isCuttingMode()) {
        auto sel = this->selRect();
        switch (event->key()) {
        case Qt::Key_Up:
            sel.moveTo(sel.x(), sel.y() - _selMovement);
            break;
        case Qt::Key_Down:
            sel.moveTo(sel.x(), sel.y() + _selMovement);
            break;
        case Qt::Key_Left:
            sel.moveTo(sel.x() - _selMovement, sel.y());
            break;
        case Qt::Key_Right:
            sel.moveTo(sel.x() + _selMovement, sel.y());
            break;
        default:
            QGraphicsScene::keyPressEvent(event);
            return;
        }
        this->setSelRect(sel.x(), sel.y(), sel.width(), sel.height());
    }
    QGraphicsScene::keyPressEvent(event);
}