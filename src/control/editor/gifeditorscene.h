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

#ifndef GIFEDITORSCENE_H
#define GIFEDITORSCENE_H

#include <QGraphicsScene>

#include "imagecropper/imagecropper.h"

class GifEditorScene : public QGraphicsScene {
    Q_OBJECT
public:
    GifEditorScene(const QImage &img, QObject *parent = nullptr);
    virtual ~GifEditorScene();

    bool isCuttingMode() const;
    void setCuttingMode(bool value);

    void setFrameImg(const QImage &img);

    QRectF contentBounding() const;
    void drawSelection(QPainter *painter, const QRectF &bounds,
                       bool showGuides) const;

    QSize frameImageSize() const;

    QImage renderedImage() const;

    QRectF selRect() const;
    int selMovement() const;

public slots:
    void setSelRect(int x, int y, int w, int h);
    void setSelMovement(int newSelMovement);

signals:
    void selRectChanged(const QRectF &rect);

private:
    // Function to calculate luminance of a color
    double getLuminance(const QColor &color);

    // Function to get the contrasting color (white or black)
    QColor getContrastingColor(const QColor &color);

    // Function to get the main theme color from the image
    QColor getMainThemeColor(const QImage &image);

private:
    ImageCropper *sel;
    QPointF oldpos;
    QGraphicsProxyWidget *gw;

    int _selMovement = 1;

    // QGraphicsScene interface
protected:
    virtual void keyPressEvent(QKeyEvent *event) override;
};

#endif // GIFEDITORSCENE_H
