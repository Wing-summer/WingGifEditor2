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

#include "sidebarpreview.h"

#include <QPainter>

namespace {
const QSize ThumbnailLimit(840, 600);
}

SidebarPreview::SidebarPreview(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("actionScalePreview"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumHeight(56);
    setMaximumHeight(280);
}

void SidebarPreview::setImage(const QImage &image) {
    _image = image.isNull() ? QImage{}
                            : image.scaled(ThumbnailLimit, Qt::KeepAspectRatio,
                                           Qt::SmoothTransformation);
    update();
}

void SidebarPreview::setTargetSize(const QSize &size) {
    _targetSize = size;
    update();
}

void SidebarPreview::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    const auto box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(palette().mid().color());
    painter.setBrush(palette().base());
    painter.drawRoundedRect(box, 5, 5);
    const auto area = box.adjusted(8, 8, -8, -8);
    if (area.isEmpty() || _image.isNull() || _targetSize.isEmpty()) {
        return;
    }

    // Fit the proposed canvas (not the widget) so unlocking its ratio
    // previews the actual resize without stretching the preview viewport.
    const auto target =
        QSizeF(_targetSize).scaled(area.size(), Qt::KeepAspectRatio);
    const QRectF imageRect(area.center() -
                               QPointF(target.width() / 2, target.height() / 2),
                           target);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(imageRect, _image);
}
