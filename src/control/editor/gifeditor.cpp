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

#include "gifeditor.h"

#include <QGuiApplication>
#include <QMenu>
#include <QWheelEvent>

#include "utilities.h"

GifEditor::GifEditor(const QImage &img, QWidget *parent)
    : QGraphicsView(parent) {
    scene = new GifEditorScene(img, this);
    connect(scene, &GifEditorScene::selRectChanged, this,
            &GifEditor::selRectChanged);
    setScene(scene);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                   QPainter::SmoothPixmapTransform);
    connect(scene, &QGraphicsScene::selectionChanged, this,
            &GifEditor::layerSelectionChanged);
    connect(scene, &QGraphicsScene::selectionChanged, this,
            &GifEditor::textFormatChanged);
    connect(scene, &QGraphicsScene::selectionChanged, viewport(),
            qOverload<>(&QWidget::update));
    _textFormat.setProperty(QTextFormat::FontPixelSize, 24);
    _textFormat.setForeground(Qt::red);
}

GifEditor::~GifEditor() {
    disconnect(scene, &QGraphicsScene::selectionChanged, this,
               &GifEditor::textFormatChanged);
    disconnect(scene, &QGraphicsScene::selectionChanged, this,
               &GifEditor::layerSelectionChanged);
}

void GifEditor::setImage(const QImage &img) {
    if (img.isNull() || img.size() != scene->frameImageSize()) {
        stopDrawing();
    }
    scene->setFrameImg(img);
}

void GifEditor::fitOpenSize() {
    auto imgSize = scene->frameImageSize();
    auto wSize = this->size();
    if (imgSize.width() > wSize.width() || imgSize.height() > wSize.height()) {
        fitInEditorView();
    } else {
        auto r = scene->contentBounding();
        setSceneRect(r);
        resetTransform();
    }
}

void GifEditor::fitInEditorView() {
    auto r = scene->contentBounding();
    setSceneRect(r);
    fitInView(r, Qt::KeepAspectRatio);
}

void GifEditor::setCropMode(bool enabled) {
    if (enabled) {
        stopDrawing();
    }
    scene->setCuttingMode(enabled);
}

void GifEditor::zoomIn() { scale(1.1, 1.1); }

void GifEditor::zoomOut() { scale(0.9, 0.9); }

void GifEditor::setZoom(int value) {
    resetTransform();
    qreal v = value / 100.0;
    scale(v, v);
}

QRectF GifEditor::selRect() const { return scene->selRect(); }

bool GifEditor::isCuttingMode() const { return scene->isCuttingMode(); }

void GifEditor::wheelEvent(QWheelEvent *event) {
    auto mod = QGuiApplication::keyboardModifiers();
    if (mod != Qt::KeyboardModifier::ControlModifier) {
        return;
    }

    QPoint numPixels = event->pixelDelta();
    QPoint numDegrees = event->angleDelta();

    if (!numPixels.isNull()) {
        if (numPixels.y() < 0) {
            zoomOut();
        } else {
            zoomIn();
        }
    } else if (!numDegrees.isNull()) {
        if (numDegrees.y() < 0) {
            zoomOut();
        } else {
            zoomIn();
        }
    }

    event->accept();
}

void GifEditor::setSelRect(int x, int y, int w, int h) {
    scene->setSelRect(x, y, w, h);
}

void GifEditor::mouseDoubleClickEvent(QMouseEvent *event) {
    if (drawingActive() && event->button() == Qt::LeftButton) {
        auto item = qgraphicsitem_cast<QGraphicsTextItem *>(
            drawingItemAt(event->position().toPoint()));
        if (item && item != _editingText) {
            editDrawingText(item);
            QGraphicsView::mouseDoubleClickEvent(event);
            return;
        }
    }
    if (scene->isCuttingMode()) {
        if (event->button() == Qt::LeftButton) {
            emit cropFinished(true);
        }
    } else {
        QGraphicsView::mouseDoubleClickEvent(event);
    }
}

bool GifEditor::textFormatShortcut(QKeyEvent *event) const {
    return targetText() && (event->matches(QKeySequence::Bold) ||
                            event->matches(QKeySequence::Italic) ||
                            event->matches(QKeySequence::Underline));
}

void GifEditor::keyPressEvent(QKeyEvent *event) {
    if (textFormatShortcut(event)) {
        const auto current = drawingTextFormat();
        QTextCharFormat change;
        if (event->matches(QKeySequence::Bold)) {
            change.setFontWeight(current.fontWeight() >= QFont::Bold
                                     ? QFont::Normal
                                     : QFont::Bold);
        } else if (event->matches(QKeySequence::Italic)) {
            change.setFontItalic(!current.fontItalic());
        } else {
            change.setFontUnderline(!current.fontUnderline());
        }
        formatDrawingText(change);
        event->accept();
        return;
    }
    if (drawingActive() && (event->matches(QKeySequence::Undo) ||
                            event->matches(QKeySequence::Redo))) {
        emit historyRequested(event->matches(QKeySequence::Redo));
        return;
    }
    if (drawingActive()) {
        if (event->key() == Qt::Key_Escape) {
            if (_editingText) {
                endTextEditing();
            } else {
                stopDrawing();
            }
            event->accept();
            return;
        }
        if (event->modifiers().testFlag(Qt::ControlModifier) &&
            (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
            emit drawingFinishRequested();
            event->accept();
            return;
        }
        if (!_editingText) {
            if (event->key() == Qt::Key_Delete) {
                editLayers(LayerAction::Remove);
                event->accept();
                return;
            }
            const auto step =
                event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
            QPoint delta;
            switch (event->key()) {
            case Qt::Key_Left:
                delta.setX(-step);
                break;
            case Qt::Key_Right:
                delta.setX(step);
                break;
            case Qt::Key_Up:
                delta.setY(-step);
                break;
            case Qt::Key_Down:
                delta.setY(step);
                break;
            default:
                break;
            }
            const auto selection = scene->selectedItems();
            if (!delta.isNull() && !selection.isEmpty()) {
                for (auto item : selection) {
                    if (item->parentItem() == _drawingLayer) {
                        item->moveBy(delta.x(), delta.y());
                    }
                }
                storeItems();
                event->accept();
                return;
            }
        }
    }

    if (scene->isCuttingMode()) {
        auto mod = event->modifiers();
        if (mod == Qt::NoModifier) {
            scene->setSelMovement(1);
            auto key = event->key();
            if (key == Qt::Key_Escape) {
                emit cropFinished(false);
                return;
            } else if (key == Qt::Key_Enter || key == Qt::Key_Return) {
                emit cropFinished(true);
                return;
            }
        } else if (mod == Qt::ShiftModifier) {
            scene->setSelMovement(10);
        } else if (mod == Qt::AltModifier) {
            scene->setSelMovement(5);
        }
    }
    QGraphicsView::keyPressEvent(event);
    if (_editingText) {
        updateTextInput();
    }
}

void GifEditor::contextMenuEvent(QContextMenuEvent *event) {
    if (drawingActive()) {
        if (_editingText && drawingItemAt(event->pos()) == _editingText) {
            QGraphicsView::contextMenuEvent(event);
            return;
        }
        endTextEditing();
        QMenu menu;
        auto item = drawingItemAt(event->pos());
        if (item && !item->isSelected()) {
            scene->clearSelection();
            item->setSelected(true);
        }
        if (auto text = qgraphicsitem_cast<QGraphicsTextItem *>(item)) {
            menu.addAction(tr("Edit Text"), this,
                           [this, text] { editDrawingText(text); });
        }
        if (!selectedLayers().isEmpty()) {
            menu.addAction(tr("Duplicate"), this,
                           [this] { editLayers(LayerAction::Duplicate); });
            menu.addAction(tr("Raise"), this,
                           [this] { editLayers(LayerAction::Raise); });
            menu.addAction(tr("Lower"), this,
                           [this] { editLayers(LayerAction::Lower); });
            menu.addAction(tr("Lock"), this,
                           [this] { editLayers(LayerAction::Lock); });
            menu.addAction(tr("Delete"), this,
                           [this] { editLayers(LayerAction::Remove); });
            menu.addSeparator();
        }
        menu.addAction(tr("Finish Drawing"), this,
                       &GifEditor::drawingFinishRequested);
        menu.exec(event->globalPos());
        return;
    }
    if (scene->isCuttingMode()) {
        QMenu menu;
        menu.addAction(ICONRES(QStringLiteral("undo")), tr("Reset"), this,
                       [this]() {
                           auto rect = scene->sceneRect();
                           scene->setSelRect(rect.x(), rect.y(), rect.width(),
                                             rect.height());
                       });
        menu.addSeparator();
        menu.addAction(ICONRES(QStringLiteral("cutpic")), tr("Apply Selection"),
                       this, [this]() { emit cropFinished(true); });
        menu.addAction(tr("Cancel"), this,
                       [this]() { emit cropFinished(false); });
        menu.exec(event->globalPos());
    } else {
        emit customContextMenuRequested(event->globalPos());
    }
}
