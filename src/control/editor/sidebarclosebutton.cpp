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

#include "sidebarclosebutton.h"

#include <QPainter>

SidebarCloseButton::SidebarCloseButton(QWidget *parent) : QToolButton(parent) {
    setObjectName(QStringLiteral("actionSidebarClose"));
    setFixedSize(30, 30);
    setFocusPolicy(Qt::StrongFocus);
    setAutoRaise(true);
    setAttribute(Qt::WA_Hover);
}

void SidebarCloseButton::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto box = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
    const auto ink = palette().windowText().color();
    if (underMouse() || isDown()) {
        auto tint = ink;
        tint.setAlpha(isDown() ? 48 : 28);
        painter.setPen(Qt::NoPen);
        painter.setBrush(tint);
        painter.drawRoundedRect(box, 5, 5);
    }
    if (hasFocus()) {
        painter.setPen(QPen(palette().highlight().color(), 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(box, 5, 5);
    }
    painter.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap));
    const auto center = box.center();
    constexpr qreal half = 4.5;
    painter.drawLine(center + QPointF(-half, -half),
                     center + QPointF(half, half));
    painter.drawLine(center + QPointF(-half, half),
                     center + QPointF(half, -half));
}
