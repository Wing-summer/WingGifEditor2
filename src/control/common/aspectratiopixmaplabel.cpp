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

#include "aspectratiopixmaplabel.h"

#include <QPainter>

AspectRatioPixmapLabel::AspectRatioPixmapLabel(QWidget *parent)
    : QLabel(parent) {
    setAlignment(Qt::AlignCenter);
}

void AspectRatioPixmapLabel::setPixmap(const QPixmap &pm) {
    _pixmap = pm;
    _placeholder = false;
    update();
}

void AspectRatioPixmapLabel::setPlaceholder(const QPixmap &pm) {
    _pixmap = pm;
    _placeholder = true;
    update();
}

void AspectRatioPixmapLabel::paintEvent(QPaintEvent *event) {
    QFrame::paintEvent(event);
    const QRectF area(contentsRect());
    if (area.isEmpty() || _pixmap.isNull()) {
        return;
    }

    const auto source = _pixmap.deviceIndependentSize();
    const auto available =
        _placeholder ? area.size().boundedTo(source) : area.size();
    const auto fitted = source.scaled(available, Qt::KeepAspectRatio);
    const QRectF target(area.center() -
                            QPointF(fitted.width() / 2, fitted.height() / 2),
                        fitted);
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(target, _pixmap, QRectF(_pixmap.rect()));
}
