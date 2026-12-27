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

#ifndef IMAGECROPPER_H
#define IMAGECROPPER_H

#include <QMouseEvent>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QWidget>

#include "imagecropper_e.h"
#include "imagecropper_p.h"

class ImageCropper : public QWidget {
    Q_OBJECT
public:
    static constexpr int RotationDistance = 24;

public:
    ImageCropper(QWidget *parent = nullptr);
    ~ImageCropper();

    bool cropperVisible() const;

    QSizeF proportion() const;
    bool proportionFixed() const;

    QRectF selRect() const;

    QSize imageSize() const;
    void drawSelection(QPainter *painter, const QRectF &crop,
                       bool rotating = false, bool showGuides = true) const;

    void setSelRect(int x, int y, int w, int h);

public slots:
    void setImage(const QImage &_image);
    void setBackgroundColor(const QColor &_backgroundColor);
    void setCroppingRectBorderColor(const QColor &_borderColor);
    void setProportion(const QSizeF &_proportion);
    void setProportionFixed(const bool _isFixed);

    void setCropperVisible(bool b);

signals:
    void selRectChanged(const QRectF &rect);
    void sizeChanged();

protected:
    virtual void paintEvent(QPaintEvent *_event) override;
    virtual void mousePressEvent(QMouseEvent *_event) override;
    virtual void mouseMoveEvent(QMouseEvent *_event) override;
    virtual void mouseReleaseEvent(QMouseEvent *_event) override;
    virtual void resizeEvent(QResizeEvent *event) override;

private:
    QSizeF viewportScale() const;
    CursorPosition hitTest(const QPointF &position) const;
    void updateCursorIcon(CursorPosition position);

    const QRectF calculateGeometry(const QRectF &_sourceGeometry,
                                   const CursorPosition _cursorPosition,
                                   const QPointF &_mouseDelta);

    const QRectF
    calculateGeometryWithCustomProportions(const QRectF &_sourceGeometry,
                                           const CursorPosition _cursorPosition,
                                           const QPointF &_mouseDelta);

    const QRectF calculateGeometryWithFixedProportions(
        const QRectF &_sourceGeometry, const CursorPosition _cursorPosition,
        const QPointF &_mouseDelta, const QSizeF &_deltas);

    QRectF getImageRect(QSize wsize);

private:
    // Private data implementation
    ImageCropperPrivate *pimpl;
};

#endif // IMAGECROPPER_H
