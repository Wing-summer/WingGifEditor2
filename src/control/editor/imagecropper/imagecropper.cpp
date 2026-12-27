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

#include "imagecropper.h"

#include <cmath>

#include <QGraphicsProxyWidget>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace {
const QSize WIDGET_MINIMUM_SIZE(100, 100);
constexpr qreal EdgeHitRadius = 10;
constexpr qreal HandleSize = 7;
} // namespace

ImageCropper::ImageCropper(QWidget *parent)
    : QWidget(parent), pimpl(new ImageCropperPrivate) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    setMinimumSize(WIDGET_MINIMUM_SIZE);
    setMouseTracking(true);
}

ImageCropper::~ImageCropper() { delete pimpl; }

bool ImageCropper::cropperVisible() const { return pimpl->cropVisible; }

QSizeF ImageCropper::proportion() const { return pimpl->proportion; }

bool ImageCropper::proportionFixed() const { return pimpl->isProportionFixed; }

QRectF ImageCropper::selRect() const { return pimpl->croppingRect; }

QSize ImageCropper::imageSize() const { return pimpl->imageForCropping.size(); }

void ImageCropper::setSelRect(int x, int y, int w, int h) {
    if (pimpl->isProportionFixed) {
        pimpl->croppingRect = QRectF(
            QPointF(x, y), pimpl->proportion.scaled(w, h, Qt::KeepAspectRatio));
    } else {
        pimpl->croppingRect = QRectF(x, y, w, h).intersected(QRectF(rect()));
    }
    update();
}

void ImageCropper::setImage(const QImage &_image) {
    pimpl->imageForCropping = _image;
    setFixedSize(_image.size());
    update();
}

void ImageCropper::setBackgroundColor(const QColor &_backgroundColor) {
    pimpl->backgroundColor = _backgroundColor;
    update();
}

void ImageCropper::setCroppingRectBorderColor(const QColor &_borderColor) {
    pimpl->croppingRectBorderColor = _borderColor;
    update();
}

void ImageCropper::setProportion(const QSizeF &_proportion) {
    if (pimpl->proportion != _proportion) {
        pimpl->proportion = _proportion;

        float heightDelta = (float)_proportion.height() / _proportion.width();
        float widthDelta = (float)_proportion.width() / _proportion.height();

        pimpl->deltas.setHeight(heightDelta);
        pimpl->deltas.setWidth(widthDelta);
    }

    if (pimpl->isProportionFixed) {
        float croppintRectSideRelation =
            (float)pimpl->croppingRect.width() / pimpl->croppingRect.height();
        float proportionSideRelation =
            (float)pimpl->proportion.width() / pimpl->proportion.height();

        if (croppintRectSideRelation != proportionSideRelation) {
            bool widthShotrerThenHeight =
                pimpl->croppingRect.width() < pimpl->croppingRect.height();
            if (widthShotrerThenHeight) {
                pimpl->croppingRect.setHeight(pimpl->croppingRect.width() *
                                              pimpl->deltas.height());
            } else {
                pimpl->croppingRect.setWidth(pimpl->croppingRect.height() *
                                             pimpl->deltas.width());
            }

            update();
        }
    }
}

void ImageCropper::setProportionFixed(const bool _isFixed) {
    if (pimpl->isProportionFixed != _isFixed) {
        pimpl->isProportionFixed = _isFixed;
        setProportion(pimpl->proportion);
    }
}

void ImageCropper::setCropperVisible(bool b) {
    pimpl->cropVisible = b;
    if (!b) {
        pimpl->isMousePressed = false;
        pimpl->cursorPosition = CursorPositionUndefined;
        unsetCursor();
    }
    update();
}

// ********
// Protected section

void ImageCropper::paintEvent(QPaintEvent *_event) {
    QWidget::paintEvent(_event);

    QPainter widgetPainter(this);

    widgetPainter.fillRect(_event->rect(), pimpl->backgroundColor);

    widgetPainter.drawImage(this->rect(), pimpl->imageForCropping);

    if (pimpl->cropVisible) {
        if (pimpl->croppingRect.isNull()) {
            const int width = WIDGET_MINIMUM_SIZE.width() / 2;
            const int height = WIDGET_MINIMUM_SIZE.height() / 2;

            pimpl->croppingRect.setSize(pimpl->proportion.scaled(
                width, height, Qt::KeepAspectRatioByExpanding));
            float x = (this->width() - pimpl->croppingRect.width()) / 2;
            float y = (this->height() - pimpl->croppingRect.height()) / 2;
            pimpl->croppingRect.moveTo(x, y);
            emit selRectChanged(pimpl->croppingRect);
        }

        const QRectF canvas(rect());
        if (pimpl->croppingRect.isValid() && !canvas.isEmpty()) {
            QPainterPath mask;
            mask.addRect(canvas);
            mask.addRect(pimpl->croppingRect.intersected(canvas));
            widgetPainter.fillPath(mask, QColor(0, 0, 0, 120));
            drawSelection(&widgetPainter, pimpl->croppingRect);
        }
    }
}

void ImageCropper::drawSelection(QPainter *painter, const QRectF &crop,
                                 bool rotating, bool showGuides) const {
    const QRectF canvas(rect());
    if (!crop.isValid() || canvas.isEmpty()) {
        return;
    }

    const auto scale = viewportScale();
    const auto xInset = qMin(0.5 / scale.width(), canvas.width() / 2);
    const auto yInset = qMin(0.5 / scale.height(), canvas.height() / 2);
    const auto inner = canvas.adjusted(xInset, yInset, -xInset, -yInset);
    const auto outline = rotating ? crop : crop.intersected(inner);
    QPen border(pimpl->croppingRectBorderColor);
    border.setCosmetic(true);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(border);
    painter->drawRect(outline);
    if (rotating) {
        const QPointF top(crop.center().x(), crop.top());
        const auto knob = top - QPointF(0, RotationDistance / scale.height());
        painter->drawLine(top, knob);
        painter->setBrush(pimpl->croppingRectBorderColor);
        painter->drawEllipse(knob, HandleSize / (2 * scale.width()),
                             HandleSize / (2 * scale.height()));
    }

    if (showGuides) {
        border.setStyle(Qt::DashLine);
        painter->setPen(border);
        painter->drawLine(QPointF(crop.center().x(), outline.top()),
                          QPointF(crop.center().x(), outline.bottom()));
        painter->drawLine(QPointF(outline.left(), crop.center().y()),
                          QPointF(outline.right(), crop.center().y()));
    }

    // Keep handles fully visible when an edge coincides with the widget
    // border. The crop itself still uses the exact image coordinates.
    const auto handleWidth = qMin(HandleSize / scale.width(),
                                  qMin(crop.width() / 3, canvas.width()));
    const auto handleHeight = qMin(HandleSize / scale.height(),
                                   qMin(crop.height() / 3, canvas.height()));
    painter->setPen(Qt::NoPen);
    painter->setBrush(pimpl->croppingRectBorderColor);
    const auto limits = rotating ? canvas.united(crop) : canvas;
    for (auto y : {crop.top(), crop.center().y(), crop.bottom()}) {
        for (auto x : {crop.left(), crop.center().x(), crop.right()}) {
            painter->drawRect(QRectF(qBound(limits.left(), x - handleWidth / 2,
                                            limits.right() - handleWidth),
                                     qBound(limits.top(), y - handleHeight / 2,
                                            limits.bottom() - handleHeight),
                                     handleWidth, handleHeight));
        }
    }
}

void ImageCropper::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    // Hover may not have run before a click, for example after opening crop.
    const auto hit = hitTest(event->position());
    if (hit == CursorPositionUndefined) {
        QWidget::mousePressEvent(event);
        return;
    }
    pimpl->cursorPosition = hit;
    pimpl->isMousePressed = true;
    pimpl->startMousePos = event->position();
    pimpl->lastStaticCroppingRect = pimpl->croppingRect;
    updateCursorIcon(hit);
    event->accept();
}

void ImageCropper::mouseMoveEvent(QMouseEvent *event) {
    const auto mouse = event->position();
    if (!pimpl->isMousePressed || !event->buttons().testFlag(Qt::LeftButton)) {
        pimpl->isMousePressed = false;
        const auto hit = hitTest(mouse);
        updateCursorIcon(hit);
        if (hit == CursorPositionUndefined) {
            QWidget::mouseMoveEvent(event);
        } else {
            event->accept();
        }
        return;
    }

    const auto source = pimpl->lastStaticCroppingRect;
    const auto delta = mouse - pimpl->startMousePos;
    auto next = source;
    if (pimpl->cursorPosition == CursorPositionMiddle) {
        const QRectF canvas(rect());
        const auto desired = source.topLeft() + delta;
        next.moveTo(
            qBound(canvas.left(), desired.x(),
                   qMax(canvas.left(), canvas.right() - source.width())),
            qBound(canvas.top(), desired.y(),
                   qMax(canvas.top(), canvas.bottom() - source.height())));
    } else {
        next = calculateGeometry(source, pimpl->cursorPosition, delta);
    }
    if (next.isValid() && next != pimpl->croppingRect) {
        pimpl->croppingRect = next;
        emit selRectChanged(next);
        update();
    }
    event->accept();
}

void ImageCropper::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || !pimpl->isMousePressed) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    pimpl->isMousePressed = false;
    updateCursorIcon(hitTest(event->position()));
    event->accept();
}

void ImageCropper::resizeEvent(QResizeEvent *event) {
    auto s = event->oldSize();
    auto ns = this->size();

    auto oldRect = getImageRect(s);
    auto newRect = getImageRect(ns);

    auto xscale = double(newRect.width()) / oldRect.width();
    auto yscale = double(newRect.height()) / oldRect.height();

    auto lt = pimpl->croppingRect.topLeft() - this->rect().topLeft();
    lt.setX(lt.x() * xscale);
    lt.setY(lt.y() * yscale);
    lt += newRect.topLeft();
    pimpl->croppingRect.moveTo(lt);

    auto rs = pimpl->croppingRect.size();
    rs.setWidth(rs.width() * xscale);
    rs.setHeight(rs.height() * yscale);
    pimpl->croppingRect.setSize(rs);

    emit selRectChanged(pimpl->croppingRect);
    emit sizeChanged();
    update();
}

// ********
// Private section

QSizeF ImageCropper::viewportScale() const {
    const auto proxy = graphicsProxyWidget();
    if (proxy && proxy->scene()) {
        const auto views = proxy->scene()->views();
        if (!views.isEmpty()) {
            const auto transform =
                proxy->deviceTransform(views.constFirst()->viewportTransform());
            const auto x = std::hypot(transform.m11(), transform.m12());
            const auto y = std::hypot(transform.m21(), transform.m22());
            if (std::isfinite(x) && std::isfinite(y) && x > 0 && y > 0) {
                return QSizeF(x, y);
            }
        }
    }
    return QSizeF(1, 1);
}

CursorPosition ImageCropper::hitTest(const QPointF &position) const {
    const auto crop = pimpl->croppingRect;
    if (!pimpl->cropVisible || !crop.isValid()) {
        return CursorPositionUndefined;
    }

    const auto scale = viewportScale();
    // Reserve room for the middle even when the selection is very small.
    const auto dx = qMin(EdgeHitRadius / scale.width(), crop.width() / 3);
    const auto dy = qMin(EdgeHitRadius / scale.height(), crop.height() / 3);
    if (!crop.adjusted(-dx, -dy, dx, dy).contains(position)) {
        return CursorPositionUndefined;
    }

    const bool left = qAbs(position.x() - crop.left()) <= dx;
    const bool right = qAbs(position.x() - crop.right()) <= dx;
    const bool top = qAbs(position.y() - crop.top()) <= dy;
    const bool bottom = qAbs(position.y() - crop.bottom()) <= dy;
    if (top) {
        return left    ? CursorPositionTopLeft
               : right ? CursorPositionTopRight
                       : CursorPositionTop;
    }
    if (bottom) {
        return left    ? CursorPositionBottomLeft
               : right ? CursorPositionBottomRight
                       : CursorPositionBottom;
    }
    if (left) {
        return CursorPositionLeft;
    }
    if (right) {
        return CursorPositionRight;
    }
    return CursorPositionMiddle;
}

void ImageCropper::updateCursorIcon(CursorPosition position) {
    auto shape = Qt::ArrowCursor;
    switch (position) {
    case CursorPositionTopRight:
    case CursorPositionBottomLeft:
        shape = Qt::SizeBDiagCursor;
        break;
    case CursorPositionTopLeft:
    case CursorPositionBottomRight:
        shape = Qt::SizeFDiagCursor;
        break;
    case CursorPositionTop:
    case CursorPositionBottom:
        shape = Qt::SizeVerCursor;
        break;
    case CursorPositionLeft:
    case CursorPositionRight:
        shape = Qt::SizeHorCursor;
        break;
    case CursorPositionMiddle:
        shape =
            pimpl->isMousePressed ? Qt::ClosedHandCursor : Qt::OpenHandCursor;
        break;
    case CursorPositionUndefined:
        if (testAttribute(Qt::WA_SetCursor)) {
            unsetCursor();
        }
        return;
    }
    if (!testAttribute(Qt::WA_SetCursor) || cursor().shape() != shape) {
        setCursor(shape);
    }
}

const QRectF
ImageCropper::calculateGeometry(const QRectF &_sourceGeometry,
                                const CursorPosition _cursorPosition,
                                const QPointF &_mouseDelta) {
    QRectF resultGeometry;
    const QRectF canvas(rect());

    if (pimpl->isProportionFixed) {
        resultGeometry = calculateGeometryWithFixedProportions(
            _sourceGeometry, _cursorPosition, _mouseDelta, pimpl->deltas);
    } else {
        resultGeometry = calculateGeometryWithCustomProportions(
            _sourceGeometry, _cursorPosition, _mouseDelta);
    }
    if ((resultGeometry.left() >= resultGeometry.right()) ||
        (resultGeometry.top() >= resultGeometry.bottom())) {
        resultGeometry = QRect();
    } else {
        if (pimpl->isProportionFixed) {
            qreal tldiv = 0;
            qreal brdiv = 0;
            qreal trdiv = 0;
            qreal bldiv = 0;

            auto tl = resultGeometry.topLeft();
            if (!canvas.contains(tl)) {
                auto xdiv =
                    (canvas.left() - tl.x()) / pimpl->proportion.width();
                auto ydiv =
                    (canvas.top() - tl.y()) / pimpl->proportion.height();
                tldiv = qMax(xdiv, ydiv);
            }

            auto tr = resultGeometry.topRight();
            if (!canvas.contains(tr)) {
                auto xdiv =
                    (tr.x() - canvas.right()) / pimpl->proportion.width();
                auto ydiv =
                    (canvas.top() - tr.y()) / pimpl->proportion.height();
                trdiv = qMax(xdiv, ydiv);
            }

            auto br = resultGeometry.bottomRight();
            if (!canvas.contains(br)) {
                auto xdiv =
                    (br.x() - canvas.right()) / pimpl->proportion.width();
                auto ydiv =
                    (br.y() - canvas.bottom()) / pimpl->proportion.height();
                brdiv = qMax(xdiv, ydiv);
            }

            auto bl = resultGeometry.bottomLeft();
            if (!canvas.contains(bl)) {
                auto xdiv =
                    (canvas.left() - bl.x()) / pimpl->proportion.width();
                auto ydiv =
                    (bl.y() - canvas.bottom()) / pimpl->proportion.height();
                bldiv = qMax(xdiv, ydiv);
            }

            switch (_cursorPosition) {
            case CursorPositionLeft:
            case CursorPositionTopLeft:
                if (tldiv > 0) {
                    tl.setX(tl.x() + tldiv * pimpl->proportion.width());
                    tl.setY(tl.y() + tldiv * pimpl->proportion.height());
                    resultGeometry.setTopLeft(tl);
                }
                break;
            case CursorPositionTopRight:
            case CursorPositionRight:
            case CursorPositionTop:
                if (trdiv > 0) {
                    tr.setX(tr.x() - trdiv * pimpl->proportion.width());
                    tr.setY(tr.y() + trdiv * pimpl->proportion.height());
                    resultGeometry.setTopRight(tr);
                }
                break;
            case CursorPositionBottomRight:
            case CursorPositionBottom:
                if (brdiv > 0) {
                    br.setX(br.x() - brdiv * pimpl->proportion.width());
                    br.setY(br.y() - brdiv * pimpl->proportion.height());
                    resultGeometry.setBottomRight(br);
                }
                break;
            case CursorPositionBottomLeft:
                if (bldiv > 0) {
                    bl.setX(bl.x() + bldiv * pimpl->proportion.width());
                    bl.setY(bl.y() - bldiv * pimpl->proportion.height());
                    resultGeometry.setBottomLeft(bl);
                }
                break;
            default:
                break;
            }

        } else {
            resultGeometry = resultGeometry.intersected(canvas);
        }
    }

    return resultGeometry;
}

const QRectF ImageCropper::calculateGeometryWithCustomProportions(
    const QRectF &_sourceGeometry, const CursorPosition _cursorPosition,
    const QPointF &_mouseDelta) {
    QRectF resultGeometry = _sourceGeometry;
    //
    switch (_cursorPosition) {
    case CursorPositionTopLeft:
        resultGeometry.setLeft(_sourceGeometry.left() + _mouseDelta.x());
        resultGeometry.setTop(_sourceGeometry.top() + _mouseDelta.y());
        break;
    case CursorPositionTopRight:
        resultGeometry.setTop(_sourceGeometry.top() + _mouseDelta.y());
        resultGeometry.setRight(_sourceGeometry.right() + _mouseDelta.x());
        break;
    case CursorPositionBottomLeft:
        resultGeometry.setBottom(_sourceGeometry.bottom() + _mouseDelta.y());
        resultGeometry.setLeft(_sourceGeometry.left() + _mouseDelta.x());
        break;
    case CursorPositionBottomRight:
        resultGeometry.setBottom(_sourceGeometry.bottom() + _mouseDelta.y());
        resultGeometry.setRight(_sourceGeometry.right() + _mouseDelta.x());
        break;
    case CursorPositionTop:
        resultGeometry.setTop(_sourceGeometry.top() + _mouseDelta.y());
        break;
    case CursorPositionBottom:
        resultGeometry.setBottom(_sourceGeometry.bottom() + _mouseDelta.y());
        break;
    case CursorPositionLeft:
        resultGeometry.setLeft(_sourceGeometry.left() + _mouseDelta.x());
        break;
    case CursorPositionRight:
        resultGeometry.setRight(_sourceGeometry.right() + _mouseDelta.x());
        break;
    default:
        break;
    }
    //
    return resultGeometry;
}

const QRectF ImageCropper::calculateGeometryWithFixedProportions(
    const QRectF &_sourceGeometry, const CursorPosition _cursorPosition,
    const QPointF &_mouseDelta, const QSizeF &_deltas) {
    QRectF resultGeometry = _sourceGeometry;
    //
    switch (_cursorPosition) {
    case CursorPositionLeft:
        resultGeometry.setTop(_sourceGeometry.top() +
                              _mouseDelta.x() * _deltas.height());
        resultGeometry.setLeft(_sourceGeometry.left() + _mouseDelta.x());
        break;
    case CursorPositionRight:
        resultGeometry.setTop(_sourceGeometry.top() -
                              _mouseDelta.x() * _deltas.height());
        resultGeometry.setRight(_sourceGeometry.right() + _mouseDelta.x());
        break;
    case CursorPositionTop:
        resultGeometry.setTop(_sourceGeometry.top() + _mouseDelta.y());
        resultGeometry.setRight(_sourceGeometry.right() -
                                _mouseDelta.y() * _deltas.width());
        break;
    case CursorPositionBottom:
        resultGeometry.setBottom(_sourceGeometry.bottom() + _mouseDelta.y());
        resultGeometry.setRight(_sourceGeometry.right() +
                                _mouseDelta.y() * _deltas.width());
        break;
    case CursorPositionTopLeft:
        if ((_mouseDelta.x() * _deltas.height()) < (_mouseDelta.y())) {
            resultGeometry.setTop(_sourceGeometry.top() +
                                  _mouseDelta.x() * _deltas.height());
            resultGeometry.setLeft(_sourceGeometry.left() + _mouseDelta.x());
        } else {
            resultGeometry.setTop(_sourceGeometry.top() + _mouseDelta.y());
            resultGeometry.setLeft(_sourceGeometry.left() +
                                   _mouseDelta.y() * _deltas.width());
        }
        break;
    case CursorPositionTopRight:
        if ((_mouseDelta.x() * _deltas.height() * -1) < (_mouseDelta.y())) {
            resultGeometry.setTop(_sourceGeometry.top() -
                                  _mouseDelta.x() * _deltas.height());
            resultGeometry.setRight(_sourceGeometry.right() + _mouseDelta.x());
        } else {
            resultGeometry.setTop(_sourceGeometry.top() + _mouseDelta.y());
            resultGeometry.setRight(_sourceGeometry.right() -
                                    _mouseDelta.y() * _deltas.width());
        }
        break;
    case CursorPositionBottomLeft:
        if ((_mouseDelta.x() * _deltas.height()) < (_mouseDelta.y() * -1)) {
            resultGeometry.setBottom(_sourceGeometry.bottom() -
                                     _mouseDelta.x() * _deltas.height());
            resultGeometry.setLeft(_sourceGeometry.left() + _mouseDelta.x());
        } else {
            resultGeometry.setBottom(_sourceGeometry.bottom() +
                                     _mouseDelta.y());
            resultGeometry.setLeft(_sourceGeometry.left() -
                                   _mouseDelta.y() * _deltas.width());
        }
        break;
    case CursorPositionBottomRight:
        if ((_mouseDelta.x() * _deltas.height()) > (_mouseDelta.y())) {
            resultGeometry.setBottom(_sourceGeometry.bottom() +
                                     _mouseDelta.x() * _deltas.height());
            resultGeometry.setRight(_sourceGeometry.right() + _mouseDelta.x());
        } else {
            resultGeometry.setBottom(_sourceGeometry.bottom() +
                                     _mouseDelta.y());
            resultGeometry.setRight(_sourceGeometry.right() +
                                    _mouseDelta.y() * _deltas.width());
        }
        break;
    default:
        break;
    }
    //
    return resultGeometry;
}

QRectF ImageCropper::getImageRect(QSize wsize) {
    QRectF rect;

    auto scaledImageSize =
        pimpl->imageForCropping.size().scaled(wsize, Qt::KeepAspectRatio);

    rect.setSize(scaledImageSize);
    if (this->size().height() == scaledImageSize.height()) {
        auto p = QPoint((this->width() - scaledImageSize.width()) / 2, 0);
        rect.moveTo(p);
    } else {
        auto p = QPoint(0, (this->height() - scaledImageSize.height()) / 2);
        rect.moveTo(p);
    }

    return rect;
}
