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

#ifndef FRAMEFITDIALOG_H
#define FRAMEFITDIALOG_H

#include "ui_framefitdialog.h"

#include <memory>

#include <QImage>
#include <QWidget>

class FrameFitDialog : public QWidget {
    Q_OBJECT

public:
    FrameFitDialog(const QImage &image, const QSize &canvas, QWidget *parent);
    ~FrameFitDialog() override;

    Qt::AspectRatioMode mode() const;
    static QImage fitImage(const QImage &image, const QSize &size,
                           Qt::AspectRatioMode mode);

private:
    std::unique_ptr<Ui::FrameFitDialog> _ui;
};

#endif // FRAMEFITDIALOG_H
