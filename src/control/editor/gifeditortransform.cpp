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

#include <cmath>

#include <QPainter>
#include <QRubberBand>

#include "gifeditor.h"

namespace {
constexpr int HandleRadius = 4;
constexpr int RotationDistance = ImageCropper::RotationDistance;
} // namespace

QRectF GifEditor::selectionBounds() const {
    if (_editingText) {
        return _editingText->sceneBoundingRect();
    }
    QRectF rect;
    for (auto item : scene->selectedItems()) {
        if (item->parentItem() == _drawingLayer) {
            rect |= item->sceneBoundingRect();
        }
    }
    return rect;
}

QRect GifEditor::selectionUpdateRect() const {
    const auto bounds = selectionBounds();
    if (bounds.isEmpty()) {
        return {};
    }
    // The foreground extends beyond the item damage tracked by the scene.
    // Include the cosmetic outline and antialiasing in viewport pixels.
    constexpr int margin = HandleRadius + 2;
    return viewportTransform().mapRect(bounds).toAlignedRect().adjusted(
        -margin, -margin - RotationDistance, margin, margin);
}

QVector<QPointF> GifEditor::handles() const {
    if (!drawingActive()) {
        return {};
    }
    const auto rect = selectionBounds();
    if (rect.isEmpty()) {
        return {};
    }
    QVector<QPointF> points{
        rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft(),
        QPointF(rect.center().x(),
                rect.top() - RotationDistance / transform().m11())};
    points << QPointF(rect.left(), rect.center().y())
           << QPointF(rect.right(), rect.center().y())
           << QPointF(rect.center().x(), rect.top())
           << QPointF(rect.center().x(), rect.bottom());
    return points;
}

void GifEditor::drawForeground(QPainter *painter, const QRectF &rect) {
    QGraphicsView::drawForeground(painter, rect);
    if (!drawingActive()) {
        return;
    }
    const auto bounds = selectionBounds();
    if (bounds.isEmpty()) {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    scene->drawSelection(painter, bounds, !_editingText);
    painter->restore();
}

void GifEditor::clearGesture() {
    _handle = -1;
    _original.clear();
    if (_rubber) {
        _rubber->hide();
    }
}

bool GifEditor::beginTransform(const QPoint &point) {
    const auto points = handles();
    if (points.isEmpty()) {
        return false;
    }
    const auto bounds = QRectF(points[0], points[2]);
    const auto size = viewportTransform().mapRect(bounds).size();
    // Reserve the middle for moving small objects, as in ImageCropper.
    const auto dx = qMin(7., size.width() / 3);
    const auto dy = qMin(7., size.height() / 3);
    for (int i = 0; i < points.size(); ++i) {
        const auto delta = mapFromScene(points[i]) - point;
        if (qAbs(delta.x()) > (i == 4 ? 7 : dx) ||
            qAbs(delta.y()) > (i == 4 ? 7 : dy)) {
            continue;
        }
        _handle = i;
        _bounds = bounds;
        _anchor = point;
        if (_editingText) {
            _original.insert(_editingText, _editingText->sceneTransform());
        } else {
            for (auto item : scene->selectedItems()) {
                _original.insert(item, item->sceneTransform());
            }
        }
        if ((i == 5 || i == 6) && _original.size() == 1) {
            if (auto text = targetText()) {
                _originalWidth = text->textWidth();
            }
        }
        return true;
    }
    return false;
}

void GifEditor::dragTransform(const QPointF &point, bool constrain) {
    const auto movement = point - mapToScene(_anchor);
    auto text = _original.size() == 1 ? targetText() : nullptr;
    if ((_handle == 5 || _handle == 6) && text) {
        const auto start = _original.value(text);
        // The handles follow the scene bounds even when the text is rotated.
        const auto dx = movement.x() / std::hypot(start.m11(), start.m12());
        const auto width =
            qMax(16., _originalWidth + (_handle == 5 ? -dx : dx));
        text->setTextWidth(width);
        text->setPos(0, 0);
        text->setTransform(QTransform::fromTranslate(
                               _handle == 5 ? _originalWidth - width : 0, 0) *
                           start);
    } else {
        QTransform change;
        if (_handle == 4) {
            auto center = _bounds.center();
            auto angle = QLineF(center, point)
                             .angleTo(QLineF(center, mapToScene(_anchor)));
            if (constrain) {
                angle = std::round(angle / 15) * 15;
            }
            change.translate(center.x(), center.y())
                .rotate(angle)
                .translate(-center.x(), -center.y());
        } else if (_handle >= 5) {
            const bool horizontal = _handle <= 6;
            const bool first = _handle == 5 || _handle == 7;
            auto fixed = _bounds.center();
            if (horizontal) {
                fixed.setX(first ? _bounds.right() : _bounds.left());
            } else {
                fixed.setY(first ? _bounds.bottom() : _bounds.top());
            }
            const auto ratio = horizontal ? movement.x() / _bounds.width()
                                          : movement.y() / _bounds.height();
            const auto factor = qMax(0.01, 1 + (first ? -ratio : ratio));
            change.translate(fixed.x(), fixed.y())
                .scale(horizontal || constrain ? factor : 1,
                       !horizontal || constrain ? factor : 1)
                .translate(-fixed.x(), -fixed.y());
        } else {
            const QPointF corners[] = {_bounds.topLeft(), _bounds.topRight(),
                                       _bounds.bottomRight(),
                                       _bounds.bottomLeft()};
            const auto fixed = corners[(_handle + 2) % 4];
            const auto original = corners[_handle] - fixed;
            const auto delta = original + movement;
            auto sx = qMax(0.01, delta.x() / original.x());
            auto sy = qMax(0.01, delta.y() / original.y());
            if (constrain) {
                sx = sy = qMax(sx, sy);
            }
            change.translate(fixed.x(), fixed.y())
                .scale(sx, sy)
                .translate(-fixed.x(), -fixed.y());
        }
        for (auto [item, start] : _original.asKeyValueRange()) {
            item->setPos(0, 0);
            item->setTransform(start * change);
        }
    }
}
