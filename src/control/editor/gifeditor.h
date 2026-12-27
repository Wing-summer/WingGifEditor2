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

#ifndef GIFEDITOR_H
#define GIFEDITOR_H

#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QPainterPath>
#include <QRubberBand>
#include <QTextCharFormat>
#include <QTextDocumentFragment>
#include <QUndoStack>

#include "gifeditorscene.h"
#include "model/giflayer.h"

class GifContentModel;

class GifEditor : public QGraphicsView {
    Q_OBJECT

public:
    enum class DrawingTool {
        Brush,
        Line,
        Arrow,
        Rectangle,
        Ellipse,
        Text,
        Select
    };

    enum class LayerAction {
        Duplicate,
        Remove,
        Raise,
        Lower,
        Lock,
        Visibility,
        Center,
        Reorder
    };

public:
    explicit GifEditor(const QImage &img, QWidget *parent = nullptr);
    virtual ~GifEditor() override;

public:
    void setImage(const QImage &img);

    QRectF selRect() const;
    bool isCuttingMode() const;

    void startDrawing(DrawingTool tool, const QColor &color, int width,
                      bool fillShape);
    void stopDrawing();
    bool drawingActive() const;

    void bindDocument(GifContentModel *model, QUndoStack *history);
    void preview(int row, const FrameIds &scope);
    void reloadLayers();
    void setSingleFrame(bool single);
    void groupLayers(const QList<QUuid> &ids, const QString &group);
    void selectLayer(const QUuid &id);
    void editLayers(LayerAction action, QList<QUuid> ids = {},
                    QUuid before = {});
    void insertPicture(const QImage &image);
    QList<QUuid> selectedLayers() const;
    bool outside(const QUuid &id) const;

    inline const FrameIds &scope() const { return _scope; }

    inline quint64 previewId() const { return _frameId; }

    void changeDrawingPen(const QColor &color, int width, bool fillShape);

    bool editingText() const { return _editingText != nullptr; }

    QTextCharFormat drawingTextFormat() const;
    Qt::Alignment drawingTextAlignment() const;
    int drawingTextWidth() const;
    void formatDrawingText(const QTextCharFormat &format);
    void alignDrawingText(Qt::Alignment alignment);
    void resizeDrawingText(int width);

public slots:
    void setSelRect(int x, int y, int w, int h);
    void fitOpenSize();

    void fitInEditorView();
    void setCropMode(bool b);

    void zoomIn();
    void zoomOut();
    void setZoom(int value);

signals:
    void selRectChanged(QRectF rect);
    void cropFinished(bool crop);
    void drawingFinishRequested();
    void drawingStopped();
    void layerSelectionChanged();
    void textEditingStarted();
    void textFormatChanged();
    void historyRequested(bool redo);

protected:
    bool event(QEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    virtual void mouseDoubleClickEvent(QMouseEvent *event) override;
    virtual void keyPressEvent(QKeyEvent *event) override;
    virtual void contextMenuEvent(QContextMenuEvent *event) override;
    virtual void wheelEvent(QWheelEvent *event) override;

private:
    void updateAnnotation(const QPointF &position, bool constrain = false);
    QGraphicsItem *drawingItemAt(const QPoint &position) const;
    QGraphicsTextItem *targetText() const;
    void editDrawingText(QGraphicsTextItem *item);
    void endTextEditing();
    void refreshTextFocus();
    void updateTextInput();
    void restorePreeditSelection();
    void finishTextFormat();
    bool textFormatShortcut(QKeyEvent *event) const;
    QGraphicsItem *createDrawingItem(const GifLayer &layer);
    void applyPathStyle(QGraphicsPathItem *item);

    void storeItems();
    void storeText(QGraphicsTextItem *text);
    void updateComposite();
    bool storeItem(GifLayers &layers, QGraphicsItem *item);
    void watchText(QGraphicsTextItem *text);
    FrameIds targets() const;
    QRectF selectionBounds() const;
    QRect selectionUpdateRect() const;
    QVector<QPointF> handles() const;
    bool beginTransform(const QPoint &point);
    void dragTransform(const QPointF &point, bool constrain);
    void clearGesture();

private:
    GifContentModel *_document = nullptr;
    QUndoStack *_history = nullptr;
    FrameIds _scope;
    int _row = -1;
    quint64 _frameId = 0;
    quint64 _baseFrame = 0;
    bool _hasComposite = false;
    bool _single = false;
    bool _saving = false;
    QUuid _typing;
    QRubberBand *_rubber = nullptr;
    QPoint _anchor;
    int _handle = -1;
    QRectF _bounds;
    QHash<QGraphicsItem *, QTransform> _original;
    qreal _originalWidth = 0;
    GifEditorScene *scene;
    DrawingTool _tool = DrawingTool::Brush;
    QColor _color;
    int _strokeWidth = 1;
    QPainterPath _stroke;
    QPointF _start;
    QPointF _end;
    bool _fillShape = false;
    QGraphicsRectItem *_drawingLayer = nullptr;
    QGraphicsPathItem *_activePath = nullptr;
    QGraphicsTextItem *_editingText = nullptr;
    QTextDocumentFragment _preeditSelection;
    QTextCharFormat _textFormat;
    Qt::Alignment _textAlignment = Qt::AlignLeft;
    int _textWidth = 220;
    qreal _nextDrawingZ = 0;
};

#endif // GIFEDITOR_H
