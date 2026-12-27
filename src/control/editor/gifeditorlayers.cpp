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

#include <algorithm>
#include <utility>

#include <QKeyEvent>
#include <QScopedValueRollback>
#include <QTextCursor>
#include <QTextDocument>
#include <QUndoStack>

#include "command/layercommand.h"
#include "gifeditor.h"

namespace {
constexpr int LayerIdRole = 1;
constexpr int TextDirtyRole = 2;

QUuid layerId(QGraphicsItem *item) { return item->data(LayerIdRole).toUuid(); }
} // namespace

void GifEditor::bindDocument(GifContentModel *model, QUndoStack *history) {
    Q_ASSERT(model && history);
    _document = model;
    _history = history;
    connect(model, &GifContentModel::layersChanged, this,
            &GifEditor::reloadLayers);
}

FrameIds GifEditor::targets() const {
    return _single ? FrameIds{_frameId} : _scope;
}

void GifEditor::setSingleFrame(bool single) {
    if (single == _single) {
        return;
    }
    endTextEditing();
    _single = single;
}

void GifEditor::preview(int row, const FrameIds &scope) {
    if (!drawingActive() || row < 0 || row >= _document->frameCount()) {
        return;
    }
    const auto id = _document->frame(row)->id();
    if (_frameId == id && _scope == scope && row == _row) {
        return;
    }
    endTextEditing();
    _scope = scope;
    _row = row;
    _frameId = id;
    reloadLayers();
}

void GifEditor::reloadLayers() {
    if (_saving || !drawingActive() || !_frameId) {
        return;
    }
    QScopedValueRollback guard(_saving, true);
    const auto selected = selectedLayers();
    clearGesture();
    const bool wasEditing = editingText();
    const auto editingId = _editingText ? layerId(_editingText) : QUuid();
    const auto cursor =
        _editingText ? _editingText->textCursor() : QTextCursor();
    const int anchor = cursor.isNull() ? 0 : cursor.anchor();
    const int position = cursor.isNull() ? 0 : cursor.position();
    QGraphicsTextItem *restore = nullptr;
    _editingText = nullptr;
    _preeditSelection = {};
    _typing = {};
    _activePath = nullptr;
    qDeleteAll(_drawingLayer->childItems());
    _nextDrawingZ = 0;
    for (const auto &layer : _document->layers()) {
        if (!layer.visible || !layer.frames.contains(_frameId)) {
            continue;
        }
        auto item = createDrawingItem(layer);
        if (!item) {
            continue;
        }
        item->setTransform(layer.placement(_frameId));
        item->setData(LayerIdRole, layer.id);
        item->setZValue(++_nextDrawingZ);
        if (!layer.locked) {
            item->setFlags(QGraphicsItem::ItemIsSelectable |
                           QGraphicsItem::ItemIsMovable);
            item->setCursor(Qt::OpenHandCursor);
            item->setSelected(selected.contains(layer.id));
        } else {
            item->setAcceptedMouseButtons(Qt::NoButton);
        }
        if (auto text = qgraphicsitem_cast<QGraphicsTextItem *>(item)) {
            watchText(text);
            if (!layer.locked && layer.id == editingId) {
                restore = text;
            }
        }
    }
    if (restore) {
        auto current = restore->textCursor();
        const int end = restore->document()->characterCount() - 1;
        current.setPosition(qMin(anchor, end));
        current.setPosition(qMin(position, end), QTextCursor::KeepAnchor);
        restore->setTextCursor(current);
        editDrawingText(restore);
    } else {
        updateComposite();
        viewport()->update();
        if (wasEditing) {
            refreshTextFocus();
        }
    }
}

// Only the prefix ending at the last visible effect needs rasterization.
// Keep the corresponding items available for picking and handle geometry.
void GifEditor::updateComposite() {
    if (!_frameId || !_drawingLayer || _row >= _document->frameCount()) {
        return;
    }
    auto layers = _document->layers();
    int limit = 0;
    for (int i = 0; i < layers.size(); ++i) {
        const auto &layer = layers.at(i);
        if (layer.visible && layer.type == GifLayer::Type::Effect &&
            layer.frames.contains(_frameId)) {
            limit = i + 1;
        }
    }
    QHash<QUuid, int> bakedLayers;
    for (int i = 0; i < limit; ++i) {
        bakedLayers.insert(layers.at(i).id, i);
    }
    for (auto &&item : _drawingLayer->childItems()) {
        const int i = bakedLayers.value(layerId(item), -1);
        const bool baked = i >= 0 && i < limit;
        if (baked && item == _editingText) {
            layers[i].visible = false;
        }
        item->setFlag(QGraphicsItem::ItemHasNoContents,
                      baked && item != _editingText);
    }
    if (limit > 0 || _hasComposite || _baseFrame != _frameId) {
        scene->setFrameImg(LayerStack::render(_document->baseImage(_row),
                                              layers, _frameId, limit));
        _hasComposite = limit > 0;
        _baseFrame = _frameId;
    }
}

void GifEditor::watchText(QGraphicsTextItem *text) {
    text->document()->setUndoRedoEnabled(false);
    connect(text->document(), &QTextDocument::contentsChanged, text,
            [this, text] { storeText(text); });
}

void GifEditor::storeText(QGraphicsTextItem *text) {
    if (_saving || !_drawingLayer) {
        return;
    }
    text->setData(TextDirtyRole, true);
    storeItems();
}

bool GifEditor::storeItem(GifLayers &layers, QGraphicsItem *item) {
    auto id = layerId(item);
    const int index = LayerStack::indexOf(layers, id);
    const bool fresh = index < 0;
    const auto matrix = item->sceneTransform();
    auto text = qgraphicsitem_cast<QGraphicsTextItem *>(item);
    auto path = qgraphicsitem_cast<QGraphicsPathItem *>(item);
    if (!text && !path && fresh) {
        return false;
    }
    const bool empty = text && text->toPlainText().trimmed().isEmpty();
    if (fresh && empty) {
        return false;
    }
    const auto scope = targets();
    if (!fresh) {
        const auto &old = layers.at(index);
        const auto initial = old.placement(_frameId);
        const bool styleChanged =
            (text && (item->data(TextDirtyRole).toBool() ||
                      text->textWidth() != old.width)) ||
            (path && (path->pen() != old.pen || path->brush() != old.brush));
        if (!styleChanged && initial == matrix) {
            return false;
        }
        if (!styleChanged && scope.size() == 1 && old.frames.size() > 1 &&
            initial.m11() == matrix.m11() && initial.m12() == matrix.m12() &&
            initial.m21() == matrix.m21() && initial.m22() == matrix.m22()) {
            layers[index].offsets[_frameId] +=
                matrix.map(QPointF()) - initial.map(QPointF());
            return true;
        }
    }
    const int part =
        fresh ? int(layers.size()) : LayerStack::split(layers, index, scope);
    if (part < 0) {
        return false;
    }
    if (empty) {
        layers.removeAt(part);
        item->setData(LayerIdRole, {});
        return true;
    }
    if (fresh) {
        GifLayer layer;
        layer.frames = scope;
        layers.append(layer);
    }
    auto &layer = layers[part];
    const auto offset = layer.offsets.value(_frameId);
    layer.transform =
        matrix * QTransform::fromTranslate(-offset.x(), -offset.y());
    if (text) {
        layer.type = GifLayer::Type::Text;
        layer.html = text->toHtml();
        layer.font = text->document()->defaultFont();
        layer.color = text->defaultTextColor();
        layer.width = text->textWidth();
        const auto name = text->toPlainText().simplified();
        layer.name = name.first(qMin<qsizetype>(name.size(), 40));
        item->setData(TextDirtyRole, false);
    } else if (path) {
        if (fresh) {
            switch (_tool) {
            case DrawingTool::Brush:
                layer.name = tr("Brush");
                break;
            case DrawingTool::Line:
                layer.name = tr("Line");
                break;
            case DrawingTool::Arrow:
                layer.name = tr("Arrow");
                break;
            case DrawingTool::Rectangle:
                layer.name = tr("Rectangle");
                break;
            case DrawingTool::Ellipse:
                layer.name = tr("Ellipse");
                break;
            default:
                layer.name = tr("Shape");
                break;
            }
        }
        layer.path = path->path();
        layer.pen = path->pen();
        layer.brush = path->brush();
        layer.fillable = path->data(0).toBool();
    }
    item->setData(LayerIdRole, layer.id);
    return true;
}

void GifEditor::storeItems() {
    if (_saving || !_frameId || !_drawingLayer) {
        return;
    }
    QScopedValueRollback guard(_saving, true);
    auto layers = _document->layers();
    bool changed = false;
    for (auto &&item : _drawingLayer->childItems()) {
        if (item != _activePath &&
            (item->isSelected() || item == _editingText ||
             item->data(TextDirtyRole).toBool())) {
            changed |= storeItem(layers, item);
        }
    }
    if (!changed) {
        return;
    }
    _history->push(new LayerCommand(_document, layers, targets(), _typing));
    if (!_editingText) {
        updateComposite();
    }
    viewport()->update();
}

void GifEditor::insertPicture(const QImage &image) {
    if (!_frameId || image.isNull()) {
        return;
    }
    endTextEditing();
    GifLayer layer;
    layer.frames = targets();
    layer.type = GifLayer::Type::Picture;
    layer.picture = image;
    layer.name = tr("Picture");
    const auto size = scene->frameImageSize();
    const auto scale = std::min({1., double(size.width()) / image.width(),
                                 double(size.height()) / image.height()});
    layer.transform
        .translate((size.width() - scale * image.width()) / 2,
                   (size.height() - scale * image.height()) / 2)
        .scale(scale, scale);
    auto layers = _document->layers();
    layers.append(layer);
    _history->push(new LayerCommand(_document, layers, layer.frames));
    selectLayer(layer.id);
}

QList<QUuid> GifEditor::selectedLayers() const {
    QList<QUuid> ids;
    for (auto &&item : scene->selectedItems()) {
        if (item->parentItem() == _drawingLayer && !layerId(item).isNull()) {
            ids.append(layerId(item));
        }
    }
    return ids;
}

bool GifEditor::outside(const QUuid &id) const {
    if (_drawingLayer) {
        for (auto &&item : _drawingLayer->childItems()) {
            if (layerId(item) == id) {
                return !_drawingLayer->rect().intersects(
                    item->sceneBoundingRect());
            }
        }
    }
    return false;
}

void GifEditor::selectLayer(const QUuid &id) {
    if (!_drawingLayer) {
        return;
    }
    endTextEditing();
    scene->clearSelection();
    for (auto &&item : _drawingLayer->childItems()) {
        if (layerId(item) == id) {
            item->setSelected(true);
        }
    }
}

void GifEditor::groupLayers(const QList<QUuid> &ids, const QString &group) {
    if (!_frameId || ids.isEmpty()) {
        return;
    }
    endTextEditing();
    auto layers = _document->layers();
    const auto scope = targets();
    FrameIds affected;
    for (const auto &id : ids) {
        int i = LayerStack::indexOf(layers, id);
        if (i < 0 || layers.at(i).group == group) {
            continue;
        }
        i = LayerStack::split(layers, i, scope);
        if (i >= 0) {
            layers[i].group = group;
            affected.unite(layers.at(i).frames);
        }
    }
    if (!affected.isEmpty()) {
        _history->push(new LayerCommand(_document, layers, affected));
    }
}

void GifEditor::editLayers(LayerAction action, QList<QUuid> ids, QUuid before) {
    if (!_frameId) {
        return;
    }
    clearGesture();
    endTextEditing();
    if (ids.isEmpty()) {
        ids = selectedLayers();
    }
    if (ids.isEmpty()) {
        return;
    }
    auto layers = _document->layers();
    const auto scope = targets();
    FrameIds affected;
    QList<QUuid> result;
    if (action == LayerAction::Raise || action == LayerAction::Lower) {
        std::sort(ids.begin(), ids.end(),
                  [&layers, action](const QUuid &left, const QUuid &right) {
                      const auto a = LayerStack::indexOf(layers, left);
                      const auto b = LayerStack::indexOf(layers, right);
                      return action == LayerAction::Raise ? a > b : a < b;
                  });
    }
    for (const auto &id : std::as_const(ids)) {
        int i = LayerStack::indexOf(layers, id);
        if (i < 0 || (layers.at(i).locked && action != LayerAction::Lock &&
                      action != LayerAction::Visibility)) {
            continue;
        }
        if (action == LayerAction::Duplicate) {
            auto copy = layers.at(i);
            copy.retain(scope);
            if (copy.frames.isEmpty()) {
                continue;
            }
            copy.id = QUuid::createUuid();
            copy.transform *= QTransform::fromTranslate(8, 8);
            affected.unite(copy.frames);
            result.append(copy.id);
            layers.insert(i + 1, copy);
            continue;
        }
        i = LayerStack::split(layers, i, scope);
        if (i < 0) {
            continue;
        }
        auto &layer = layers[i];
        affected.unite(layer.frames);
        result.append(layer.id);
        switch (action) {
        case LayerAction::Visibility:
            layer.visible = !layer.visible;
            break;
        case LayerAction::Lock:
            layer.locked = !layer.locked;
            break;
        case LayerAction::Remove:
            layers.removeAt(i);
            break;
        case LayerAction::Center: {
            std::unique_ptr<QGraphicsItem> item(layer.createItem());
            if (!item) {
                return;
            }
            const auto delta =
                _drawingLayer->rect().center() -
                layer.placement(_frameId).map(item->boundingRect().center());
            layer.transform *= QTransform::fromTranslate(delta.x(), delta.y());
            break;
        }
        case LayerAction::Reorder: {
            auto moving = layers.takeAt(i);
            int target = LayerStack::indexOf(layers, before);
            layers.insert(target + 1, moving);
            break;
        }
        case LayerAction::Raise:
        case LayerAction::Lower: {
            const int step = action == LayerAction::Raise ? 1 : -1;
            int dest = i + step;
            while (dest >= 0 && dest < layers.size() &&
                   !layers.at(dest).frames.intersects(scope)) {
                dest += step;
            }
            if (dest >= 0 && dest < layers.size()) {
                layers.move(i, dest);
            }
            break;
        }
        case LayerAction::Duplicate:
            break;
        }
    }
    if (affected.isEmpty()) {
        return;
    }
    _history->push(new LayerCommand(_document, layers, affected));
    scene->clearSelection();
    for (auto &&item : _drawingLayer->childItems()) {
        if (result.contains(layerId(item))) {
            item->setSelected(true);
        }
    }
}

bool GifEditor::event(QEvent *event) {
    if (drawingActive() && event->type() == QEvent::ShortcutOverride) {
        auto key = static_cast<QKeyEvent *>(event);
        if (textFormatShortcut(key) || key->matches(QKeySequence::Undo) ||
            key->matches(QKeySequence::Redo) || key->key() == Qt::Key_Escape ||
            key->key() == Qt::Key_Delete ||
            (_editingText && (key->matches(QKeySequence::Copy) ||
                              key->matches(QKeySequence::Cut) ||
                              key->matches(QKeySequence::Paste) ||
                              key->matches(QKeySequence::SelectAll)))) {
            key->accept();
            return true;
        }
    }
    return QGraphicsView::event(event);
}
