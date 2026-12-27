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

#include "framefitdialog.h"
#include "ui_framefitdialog.h"

#include <QPainter>

FrameFitDialog::FrameFitDialog(const QImage &image, const QSize &canvas,
                               QWidget *parent)
    : QWidget(parent), _ui(std::make_unique<Ui::FrameFitDialog>()) {
    _ui->setupUi(this);
    setObjectName(QStringLiteral("actionFitPage"));
    _ui->preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    _ui->sizes->setText(tr("Frame: %1 × %2 pixels. GIF canvas: %3 × %4 pixels.")
                            .arg(image.width())
                            .arg(image.height())
                            .arg(canvas.width())
                            .arg(canvas.height()));
    _ui->mode->addItem(tr("Fit and pad"), Qt::KeepAspectRatio);
    _ui->mode->addItem(tr("Fill and crop"), Qt::KeepAspectRatioByExpanding);
    _ui->mode->addItem(tr("Stretch"), Qt::IgnoreAspectRatio);
    const auto updatePreview = [this, image, canvas] {
        const auto size = canvas.scaled(QSize(220, 144), Qt::KeepAspectRatio)
                              .expandedTo(QSize(1, 1));
        _ui->preview->setPixmap(
            QPixmap::fromImage(fitImage(image, size, mode())));
    };
    connect(_ui->mode, &QComboBox::currentIndexChanged, this, updatePreview);
    updatePreview();
}

FrameFitDialog::~FrameFitDialog() = default;

Qt::AspectRatioMode FrameFitDialog::mode() const {
    return Qt::AspectRatioMode(_ui->mode->currentData().toInt());
}

QImage FrameFitDialog::fitImage(const QImage &image, const QSize &size,
                                Qt::AspectRatioMode mode) {
    if (image.size() == size) {
        return image;
    }
    if (mode == Qt::KeepAspectRatioByExpanding) {
        const auto sourceSize =
            QSizeF(size).scaled(image.size(), Qt::KeepAspectRatio);
        const QRectF source(QPointF((image.width() - sourceSize.width()) / 2,
                                    (image.height() - sourceSize.height()) / 2),
                            sourceSize);
        QImage result(size, QImage::Format_ARGB32_Premultiplied);
        if (!result.isNull()) {
            result.fill(Qt::transparent);
            QPainter painter(&result);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(QRectF(result.rect()), image, source);
        }
        return result;
    }
    const auto scaledSize =
        mode == Qt::KeepAspectRatio
            ? image.size().scaled(size, mode).expandedTo(QSize(1, 1))
            : size;
    auto scaled = image.scaled(scaledSize, Qt::IgnoreAspectRatio,
                               Qt::SmoothTransformation);
    if (scaled.isNull() || scaled.size() == size) {
        return scaled;
    }
    QImage fitted(size, QImage::Format_ARGB32_Premultiplied);
    if (!fitted.isNull()) {
        fitted.fill(Qt::transparent);
        QPainter painter(&fitted);
        painter.drawImage((size.width() - scaled.width()) / 2,
                          (size.height() - scaled.height()) / 2, scaled);
    }
    return fitted;
}
