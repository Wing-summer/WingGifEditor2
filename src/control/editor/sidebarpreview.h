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

#ifndef SIDEBARPREVIEW_H
#define SIDEBARPREVIEW_H

#include <QImage>
#include <QPaintEvent>
#include <QSize>
#include <QWidget>

class SidebarPreview final : public QWidget {
    Q_OBJECT

public:
    explicit SidebarPreview(QWidget *parent = nullptr);
    void setImage(const QImage &image);
    void setTargetSize(const QSize &size);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QImage _image;
    QSize _targetSize;
};

#endif // SIDEBARPREVIEW_H
