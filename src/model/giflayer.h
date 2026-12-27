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

#ifndef GIFLAYER_H
#define GIFLAYER_H

#include <QFont>
#include <QHash>
#include <QPainterPath>
#include <QPen>
#include <QSet>
#include <QTransform>
#include <QUuid>
#include <QVector>

#include "class/file/gifframeeffects.h"

class QGraphicsItem;
using FrameIds = QSet<quint64>;

struct GifLayer {
    enum class Type { Path, Text, Picture, Effect };

public:
    QUuid id = QUuid::createUuid();
    Type type = Type::Path;
    FrameIds frames;
    QHash<quint64, QPointF> offsets;
    QTransform transform;
    bool visible = true;
    bool locked = false;
    QPainterPath path;
    QPen pen;
    QBrush brush;
    bool fillable = false;
    QString html;
    QFont font;
    QColor color;
    qreal width = -1;
    QImage picture;
    GifFrameEffects::Settings effect{};
    QHash<quint64, double> progress;
    QString name;
    QString group;

public:
    QTransform placement(quint64 frame) const;
    QGraphicsItem *createItem(QGraphicsItem *parent = nullptr) const;
    void retain(const FrameIds &ids);
};

using GifLayers = QVector<GifLayer>;

namespace LayerStack {
int indexOf(const GifLayers &layers, const QUuid &id);
int split(GifLayers &layers, int index, const FrameIds &scope);
GifLayers copy(const GifLayers &layers, const QHash<quint64, quint64> &mapping);
void transform(GifLayers &layers, const QTransform &matrix,
               bool scaleObjects = true, bool resizing = false);
QImage render(QImage base, const GifLayers &layers, quint64 frame,
              int limit = -1);
} // namespace LayerStack

#endif // GIFLAYER_H
