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

#include <QCursor>
#include <QGraphicsItem>
#include <QGuiApplication>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPen>
#include <QRubberBand>
#include <QScopedValueRollback>
#include <QStyleOptionGraphicsItem>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>

#include "drawingitem.h"
#include "gifeditor.h"

namespace {
constexpr int FilledShapeRole = 0;

class DrawingPathItem final : public DrawingItem<QGraphicsPathItem> {
public:
    using DrawingItem<QGraphicsPathItem>::DrawingItem;

    QRectF boundingRect() const override {
        return QGraphicsPathItem::boundingRect().adjusted(-4, -4, 4, 4);
    }

    QPainterPath shape() const override {
        QPainterPathStroker grabArea;
        grabArea.setWidth(qMax(8.0, pen().widthF()));
        grabArea.setCapStyle(Qt::RoundCap);
        grabArea.setJoinStyle(Qt::RoundJoin);
        auto target = grabArea.createStroke(path());
        if (data(FilledShapeRole).toBool()) {
            target = target.united(path());
        }
        return target;
    }
};
} // namespace

bool GifEditor::drawingActive() const { return _drawingLayer != nullptr; }

void GifEditor::startDrawing(DrawingTool tool, const QColor &color, int width,
                             bool fillShape) {
    if (!_drawingLayer) {
        _drawingLayer =
            scene->addRect(QRectF(QPointF(), scene->frameImageSize()),
                           QPen(Qt::NoPen), QBrush(Qt::NoBrush));
        _drawingLayer->setFlag(QGraphicsItem::ItemClipsChildrenToShape);
        _drawingLayer->setAcceptedMouseButtons(Qt::NoButton);
        _drawingLayer->setZValue(20);
        _nextDrawingZ = 0;
    }
    if (_tool != tool) {
        endTextEditing();
    }
    _tool = tool;
    _color = color;
    _strokeWidth = width;
    _fillShape = fillShape;
    viewport()->setCursor(tool == DrawingTool::Select ? Qt::ArrowCursor
                                                      : Qt::CrossCursor);
    setFocus();
}

void GifEditor::stopDrawing() {
    if (!_drawingLayer) {
        return;
    }
    endTextEditing();
    clearGesture();
    _activePath = nullptr;
    _row = -1;
    _scope.clear();
    _frameId = 0;
    _baseFrame = 0;
    delete _drawingLayer;
    _drawingLayer = nullptr;
    viewport()->unsetCursor();
    emit drawingStopped();
}

QGraphicsItem *GifEditor::createDrawingItem(const GifLayer &layer) {
    if (layer.type != GifLayer::Type::Path) {
        return layer.createItem(_drawingLayer);
    }
    auto item = new DrawingPathItem(layer.path, _drawingLayer);
    item->setPen(layer.pen);
    item->setBrush(layer.brush);
    item->setData(FilledShapeRole, layer.fillable);
    return item;
}

void GifEditor::applyPathStyle(QGraphicsPathItem *item) {
    item->setPen(
        QPen(_color, _strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    item->setBrush(item->data(FilledShapeRole).toBool() && _fillShape
                       ? QBrush(_color)
                       : QBrush(Qt::NoBrush));
}

void GifEditor::changeDrawingPen(const QColor &color, int width,
                                 bool fillShape) {
    _color = color;
    _strokeWidth = width;
    _fillShape = fillShape;
    if (!drawingActive()) {
        return;
    }
    for (auto &&item : scene->selectedItems()) {
        if (item->parentItem() != _drawingLayer) {
            continue;
        }
        if (auto path = qgraphicsitem_cast<QGraphicsPathItem *>(item)) {
            applyPathStyle(path);
        }
    }
    storeItems();
}

QGraphicsItem *GifEditor::drawingItemAt(const QPoint &position) const {
    if (_drawingLayer) {
        for (auto &&item : items(position)) {
            if (item->parentItem() == _drawingLayer &&
                item->flags().testFlag(QGraphicsItem::ItemIsSelectable)) {
                return item;
            }
        }
    }
    return nullptr;
}

QGraphicsTextItem *GifEditor::targetText() const {
    if (_editingText) {
        return _editingText;
    }
    if (_drawingLayer) {
        for (auto &&item : scene->selectedItems()) {
            if (item->parentItem() == _drawingLayer) {
                if (auto text = qgraphicsitem_cast<QGraphicsTextItem *>(item)) {
                    return text;
                }
            }
        }
    }
    return nullptr;
}

void GifEditor::editDrawingText(QGraphicsTextItem *item) {
    if (_editingText && _editingText != item) {
        endTextEditing();
    }
    _editingText = item;
    _typing = QUuid::createUuid();
    updateComposite();
    viewport()->update();
    scene->clearSelection();
    item->setSelected(true);
    item->setTextInteractionFlags(Qt::TextEditorInteraction);
    item->setFlag(QGraphicsItem::ItemAcceptsInputMethod);
    item->setFlag(QGraphicsItem::ItemIsMovable, false);
    item->setCursor(Qt::IBeamCursor);
    refreshTextFocus();
    emit textEditingStarted();
}

void GifEditor::endTextEditing() {
    if (!_editingText) {
        return;
    }
    if (hasFocus()) {
        QGuiApplication::inputMethod()->commit();
    }
    restorePreeditSelection();
    auto text = _editingText;
    _editingText = nullptr;
    _typing = {};
    text->clearFocus();
    text->setTextInteractionFlags(Qt::NoTextInteraction);
    text->setFlag(QGraphicsItem::ItemAcceptsInputMethod, false);
    text->setFlag(QGraphicsItem::ItemIsMovable);
    text->setCursor(Qt::OpenHandCursor);
    if (text->toPlainText().trimmed().isEmpty()) {
        delete text;
    }
    updateComposite();
    viewport()->update();
    refreshTextFocus();
}

void GifEditor::refreshTextFocus() {
    // Wayland checks ImEnabled when the widget gains focus, before the
    // graphics view forwards focus to the text item. A scene-only focus
    // change does not start or end the platform text input session.
    const bool focused = hasFocus();
    if (focused) {
        clearFocus();
    }
    setAttribute(Qt::WA_InputMethodEnabled, editingText());
    if (focused || editingText()) {
        setFocus(editingText() ? Qt::MouseFocusReason : Qt::OtherFocusReason);
    }
    updateTextInput();
}

void GifEditor::updateTextInput() {
    if (hasFocus()) {
        QGuiApplication::inputMethod()->update(Qt::ImEnabled |
                                               Qt::ImQueryInput);
    }
    emit textFormatChanged();
}

void GifEditor::focusInEvent(QFocusEvent *event) {
    QGraphicsView::focusInEvent(event);
    if (_editingText) {
        _editingText->setFocus(event->reason());
        updateTextInput();
    }
}

void GifEditor::restorePreeditSelection() {
    if (_preeditSelection.isEmpty()) {
        return;
    }
    QScopedValueRollback guard(_saving, true);
    auto cursor = _editingText->textCursor();
    const int start = cursor.position();
    cursor.insertFragment(_preeditSelection);
    cursor.setPosition(start, QTextCursor::KeepAnchor);
    _editingText->setTextCursor(cursor);
    _preeditSelection = {};
}

void GifEditor::inputMethodEvent(QInputMethodEvent *event) {
    if (!_editingText) {
        QGraphicsView::inputMethodEvent(event);
        return;
    }
    // Qt removes selected text on the first preedit. Keep the rich selection
    // until commit so cancelling composition cannot delete the layer.
    const bool commit =
        !event->commitString().isEmpty() || event->replacementLength() != 0;
    const auto cursor = _editingText->textCursor();
    if (!commit && !event->preeditString().isEmpty() && cursor.hasSelection() &&
        _preeditSelection.isEmpty()) {
        _preeditSelection = cursor.selection();
    }
    {
        QScopedValueRollback guard(_saving, true);
        QGraphicsView::inputMethodEvent(event);
    }
    if (commit) {
        _preeditSelection = {};
        storeText(_editingText);
    } else if (event->preeditString().isEmpty()) {
        restorePreeditSelection();
    }
    updateTextInput();
}

QTextCharFormat GifEditor::drawingTextFormat() const {
    const auto item = targetText();
    if (!item) {
        return _textFormat;
    }
    QTextCharFormat format;
    format.setFont(item->document()->defaultFont());
    format.setForeground(item->defaultTextColor());
    auto cursor = item->textCursor();
    if (cursor.hasSelection()) {
        // A backwards selection places the cursor before the selected run.
        cursor.setPosition(cursor.selectionStart());
        cursor.movePosition(QTextCursor::NextCharacter);
    }
    format.merge(cursor.charFormat());
    return format;
}

Qt::Alignment GifEditor::drawingTextAlignment() const {
    if (auto item = targetText()) {
        return item->textCursor().blockFormat().alignment();
    }
    return _textAlignment;
}

int GifEditor::drawingTextWidth() const {
    if (auto item = targetText()) {
        return qRound(item->textWidth());
    }
    return _textWidth;
}

void GifEditor::finishTextFormat() {
    // The next typing run must not merge with the formatting command.
    if (_editingText) {
        _typing = QUuid::createUuid();
    }
    updateTextInput();
}

void GifEditor::formatDrawingText(const QTextCharFormat &format) {
    _typing = {};
    if (auto item = targetText()) {
        auto cursor = item->textCursor();
        if (!_editingText) {
            cursor.select(QTextCursor::Document);
        }
        cursor.mergeCharFormat(format);
        if (_editingText) {
            item->setTextCursor(cursor);
        }
    } else {
        _textFormat.merge(format);
    }
    finishTextFormat();
}

void GifEditor::alignDrawingText(Qt::Alignment alignment) {
    _typing = {};
    if (auto item = targetText()) {
        auto cursor = item->textCursor();
        if (!_editingText) {
            cursor.select(QTextCursor::Document);
        }
        QTextBlockFormat format;
        format.setAlignment(alignment);
        cursor.mergeBlockFormat(format);
    } else {
        _textAlignment = alignment;
    }
    finishTextFormat();
}

void GifEditor::resizeDrawingText(int width) {
    _typing = {};
    if (auto item = targetText()) {
        item->setTextWidth(width);
        storeItems();
    } else {
        _textWidth = width;
    }
    finishTextFormat();
}

void GifEditor::mousePressEvent(QMouseEvent *event) {
    if (!drawingActive() || event->button() != Qt::LeftButton) {
        QGraphicsView::mousePressEvent(event);
        return;
    }
    const auto viewPoint = event->position().toPoint();
    const auto point = mapToScene(viewPoint);
    if (beginTransform(viewPoint)) {
        event->accept();
        return;
    }
    auto existing = drawingItemAt(viewPoint);
    if (_editingText && existing != _editingText) {
        endTextEditing();
    }
    if (existing && !_editingText && _tool == DrawingTool::Text &&
        event->modifiers() == Qt::NoModifier) {
        if (auto text = qgraphicsitem_cast<QGraphicsTextItem *>(existing)) {
            editDrawingText(text);
        }
    }
    if (!existing && _tool == DrawingTool::Select) {
        if (!event->modifiers().testFlag(Qt::ControlModifier)) {
            scene->clearSelection();
        }
        _anchor = viewPoint;
        if (!_rubber) {
            _rubber = new QRubberBand(QRubberBand::Rectangle, viewport());
        }
        _rubber->setGeometry(QRect(_anchor, QSize()));
        _rubber->show();
        event->accept();
        return;
    }
    if (existing && !_editingText &&
        event->modifiers().testFlag(Qt::ShiftModifier)) {
        if (!existing->isSelected()) {
            scene->clearSelection();
            existing->setSelected(true);
        }
        _anchor = viewPoint;
        for (auto &&item : scene->selectedItems()) {
            _original.insert(item, item->sceneTransform());
        }
        return;
    }
    if (existing || _tool == DrawingTool::Select ||
        !_drawingLayer->rect().contains(point)) {
        QGraphicsView::mousePressEvent(event);
        return;
    }

    scene->clearSelection();
    if (_tool == DrawingTool::Text) {
        auto text = new DrawingItem<QGraphicsTextItem>(_drawingLayer);
        text->setFlags(QGraphicsItem::ItemIsSelectable |
                       QGraphicsItem::ItemIsMovable);
        text->setZValue(++_nextDrawingZ);
        text->setPos(point);
        text->document()->setDocumentMargin(1);
        text->document()->setDefaultFont(_textFormat.font());
        text->setDefaultTextColor(_textFormat.foreground().color());
        text->setTextWidth(
            qMin(qreal(_textWidth),
                 qMax(16.0, _drawingLayer->rect().right() - point.x())));
        auto cursor = text->textCursor();
        cursor.mergeCharFormat(_textFormat);
        QTextBlockFormat block;
        block.setAlignment(_textAlignment);
        cursor.mergeBlockFormat(block);
        text->setTextCursor(cursor);
        watchText(text);
        editDrawingText(text);
    } else {
        _start = _end = point;
        _stroke = QPainterPath(point);
        _activePath = new DrawingPathItem(_drawingLayer);
        _activePath->setFlags(QGraphicsItem::ItemIsSelectable |
                              QGraphicsItem::ItemIsMovable);
        _activePath->setZValue(++_nextDrawingZ);
        _activePath->setCursor(Qt::OpenHandCursor);
        _activePath->setData(FilledShapeRole,
                             _tool == DrawingTool::Rectangle ||
                                 _tool == DrawingTool::Ellipse);
        applyPathStyle(_activePath);
        updateAnnotation(point);
    }
    event->accept();
}

void GifEditor::updateAnnotation(const QPointF &position, bool constrain) {
    const auto size = scene->frameImageSize();
    _end = QPointF(qBound(0.0, position.x(), qreal(size.width() - 1)),
                   qBound(0.0, position.y(), qreal(size.height() - 1)));
    if (constrain) {
        auto delta = _end - _start;
        if (_tool == DrawingTool::Rectangle || _tool == DrawingTool::Ellipse) {
            const auto extent = qMin(qAbs(delta.x()), qAbs(delta.y()));
            _end = _start + QPointF(std::copysign(extent, delta.x()),
                                    std::copysign(extent, delta.y()));
        } else if (_tool == DrawingTool::Line || _tool == DrawingTool::Arrow) {
            QLineF line(_start, _end);
            line.setAngle(qRound(line.angle() / 45.) * 45.);
            _end = line.p2();
        }
    }
    QPainterPath path(_start);
    switch (_tool) {
    case DrawingTool::Brush:
        _stroke.lineTo(_end);
        path = _stroke;
        if (path.elementCount() == 1) {
            path.lineTo(_start + QPointF(0.01, 0));
        }
        break;
    case DrawingTool::Line:
    case DrawingTool::Arrow: {
        path.lineTo(_end);
        const auto vector = _end - _start;
        const auto length = std::hypot(vector.x(), vector.y());
        if (_tool == DrawingTool::Arrow && length > 0) {
            const auto unit = vector / length;
            const QPointF normal(-unit.y(), unit.x());
            const auto head = qMin(length, qreal(qMax(8, 4 * _strokeWidth)));
            const auto base = _end - unit * head;
            path.moveTo(base + normal * (head / 2));
            path.lineTo(_end);
            path.lineTo(base - normal * (head / 2));
        }
        break;
    }
    case DrawingTool::Rectangle:
        path.addRect(QRectF(_start, _end).normalized());
        break;
    case DrawingTool::Ellipse:
        path.addEllipse(QRectF(_start, _end).normalized());
        break;
    case DrawingTool::Text:
    case DrawingTool::Select:
        break;
    }
    _activePath->setPath(path);
}

void GifEditor::mouseMoveEvent(QMouseEvent *event) {
    if (_rubber && _rubber->isVisible()) {
        _rubber->setGeometry(QRect(_anchor, event->pos()).normalized());
        return;
    }
    const bool dragging = drawingActive() && (!_editingText || _handle >= 0) &&
                          !_activePath &&
                          event->buttons().testFlag(Qt::LeftButton);
    const auto previous = dragging ? selectionUpdateRect() : QRect();
    if (_handle >= 0) {
        dragTransform(mapToScene(event->pos()),
                      event->modifiers().testFlag(Qt::ShiftModifier));
    } else if (!_original.isEmpty()) {
        auto delta = mapToScene(event->pos()) - mapToScene(_anchor);
        if (qAbs(delta.x()) > qAbs(delta.y())) {
            delta.setY(0);
        } else {
            delta.setX(0);
        }
        for (auto [item, start] : _original.asKeyValueRange()) {
            item->setPos(0, 0);
            item->setTransform(start *
                               QTransform::fromTranslate(delta.x(), delta.y()));
        }
    } else if (_activePath) {
        updateAnnotation(mapToScene(event->position().toPoint()),
                         event->modifiers().testFlag(Qt::ShiftModifier));
        event->accept();
    } else {
        QGraphicsView::mouseMoveEvent(event);
    }
    if (dragging) {
        viewport()->update(QRegion(previous) | selectionUpdateRect());
    }
}

void GifEditor::mouseReleaseEvent(QMouseEvent *event) {
    if (_rubber && _rubber->isVisible()) {
        _rubber->hide();
        if ((_anchor - event->pos()).manhattanLength() > 3) {
            for (auto &&item : items(_rubber->geometry())) {
                if (item->parentItem() == _drawingLayer) {
                    item->setSelected(true);
                }
            }
        }
        return;
    }
    if (_handle >= 0 || !_original.isEmpty()) {
        clearGesture();
        if (_editingText) {
            _typing = {};
            storeItems();
            finishTextFormat();
            return;
        }
        storeItems();
        emit textFormatChanged();
        return;
    }
    if (_activePath && event->button() == Qt::LeftButton) {
        updateAnnotation(mapToScene(event->position().toPoint()),
                         event->modifiers().testFlag(Qt::ShiftModifier));
        auto path = _activePath;
        _activePath = nullptr;
        if (path->path().isEmpty()) {
            delete path;
        } else {
            path->setSelected(true);
            storeItems();
        }
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
    if (_editingText) {
        updateTextInput();
        event->accept();
    } else if (drawingActive()) {
        storeItems();
    }
}
