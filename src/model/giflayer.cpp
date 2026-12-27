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

#include "giflayer.h"

#include <memory>

#include <QGraphicsTextItem>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QTextDocument>

#include "control/editor/drawingitem.h"

QTransform GifLayer::placement(quint64 frame) const {
    const auto d = offsets.value(frame);
    return transform * QTransform::fromTranslate(d.x(), d.y());
}

QGraphicsItem *GifLayer::createItem(QGraphicsItem *parent) const {
    switch (type) {
    case Type::Text: {
        auto item = new DrawingItem<QGraphicsTextItem>(parent);
        item->document()->setDocumentMargin(1);
        item->document()->setDefaultFont(font);
        item->setDefaultTextColor(color);
        item->setHtml(html);
        item->setTextWidth(width);
        return item;
    }
    case Type::Path: {
        auto item = new QGraphicsPathItem(path, parent);
        item->setPen(pen);
        item->setBrush(brush);
        item->setData(0, fillable);
        return item;
    }
    case Type::Picture: {
        auto item = new DrawingItem<QGraphicsPixmapItem>(
            QPixmap::fromImage(picture), parent);
        item->setTransformationMode(Qt::SmoothTransformation);
        return item;
    }
    case Type::Effect:
        return nullptr;
    }
    return nullptr;
}

void GifLayer::retain(const FrameIds &ids) {
    frames.intersect(ids);
    offsets.removeIf([this](auto it) { return !frames.contains(it.key()); });
    progress.removeIf([this](auto it) { return !frames.contains(it.key()); });
}

int LayerStack::indexOf(const GifLayers &layers, const QUuid &id) {
    for (int i = 0; i < layers.size(); ++i) {
        if (layers[i].id == id) {
            return i;
        }
    }
    return -1;
}

int LayerStack::split(GifLayers &layers, int index, const FrameIds &scope) {
    if (index < 0 || index >= layers.size() ||
        !layers.at(index).frames.intersects(scope)) {
        return -1;
    }
    const auto rest = layers.at(index).frames - scope;
    if (rest.isEmpty()) {
        return index;
    }
    auto part = layers.at(index);
    part.id = QUuid::createUuid();
    part.retain(scope);
    layers[index].retain(rest);
    layers.insert(index + 1, part);
    return index + 1;
}

GifLayers LayerStack::copy(const GifLayers &layers,
                           const QHash<quint64, quint64> &mapping) {
    GifLayers result;
    for (const auto &source : layers) {
        GifLayer layer = source;
        layer.frames.clear();
        layer.offsets.clear();
        layer.progress.clear();
        layer.id = QUuid::createUuid();
        for (auto [from, to] : mapping.asKeyValueRange()) {
            if (!source.frames.contains(from)) {
                continue;
            }
            layer.frames.insert(to);
            if (source.offsets.contains(from)) {
                layer.offsets.insert(to, source.offsets.value(from));
            }
            if (source.progress.contains(from)) {
                layer.progress.insert(to, source.progress.value(from));
            }
        }
        if (!layer.frames.isEmpty()) {
            result.append(layer);
        }
    }
    return result;
}

void LayerStack::transform(GifLayers &layers, const QTransform &matrix,
                           bool scaleObjects, bool resizing) {
    for (auto &layer : layers) {
        if (layer.type == GifLayer::Type::Effect) {
            if (layer.effect.region.isValid()) {
                layer.effect.region = matrix.mapRect(layer.effect.region);
            }
            continue;
        }
        if (resizing && (!scaleObjects || layer.type == GifLayer::Type::Text)) {
            std::unique_ptr<QGraphicsItem> item(layer.createItem());
            const auto center =
                layer.transform.map(item->boundingRect().center());
            const auto target = matrix.map(center);
            const auto factor =
                scaleObjects ? qMin(matrix.m11(), matrix.m22()) : 1.;
            QTransform local;
            local.translate(target.x(), target.y())
                .scale(factor, factor)
                .translate(-center.x(), -center.y());
            layer.transform *= local;
        } else {
            layer.transform *= matrix;
        }
        for (auto &offset : layer.offsets) {
            offset = matrix.map(offset) - matrix.map(QPointF());
        }
    }
}

QImage LayerStack::render(QImage base, const GifLayers &layers, quint64 frame,
                          int limit) {
    if (base.isNull()) {
        return {};
    }
    if (limit < 0) {
        limit = layers.size();
    }
    for (int i = 0; i < limit; ++i) {
        const auto &layer = layers[i];
        if (!layer.visible || !layer.frames.contains(frame)) {
            continue;
        }
        if (layer.type == GifLayer::Type::Effect) {
            const auto kind = layer.effect.kind;
            if ((kind == GifFrameEffects::Kind::Pixelate ||
                 kind == GifFrameEffects::Kind::Blur) &&
                !layer.effect.region.intersects(base.rect())) {
                continue;
            }
            base = GifFrameEffects::apply(base, layer.effect,
                                          layer.progress.value(frame));
            if (base.isNull()) {
                return {};
            }
            continue;
        }
        if (base.format() != QImage::Format_ARGB32_Premultiplied) {
            base = base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        }
        QPainter painter(&base);
        painter.setRenderHints(QPainter::Antialiasing |
                               QPainter::TextAntialiasing |
                               QPainter::SmoothPixmapTransform);
        painter.setWorldTransform(layer.placement(frame));
        if (layer.type == GifLayer::Type::Picture) {
            painter.drawImage(QPointF(), layer.picture);
        } else if (layer.type == GifLayer::Type::Path) {
            painter.setPen(layer.pen);
            painter.setBrush(layer.brush);
            painter.drawPath(layer.path);
        } else {
            std::unique_ptr<QGraphicsItem> item(layer.createItem());
            QStyleOptionGraphicsItem option;
            option.exposedRect = item->boundingRect();
            item->paint(&painter, &option);
        }
    }
    return base;
}
