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

#ifndef DRAWINGITEM_H
#define DRAWINGITEM_H

#include <QStyleOptionGraphicsItem>

// GifEditor paints one selection for all objects in the foreground.
template <typename Item>
class DrawingItem : public Item {
public:
    using Item::Item;

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override {
        auto style = *option;
        style.state &= ~QStyle::State_Selected;
        Item::paint(painter, &style, widget);
    }
};

#endif // DRAWINGITEM_H
