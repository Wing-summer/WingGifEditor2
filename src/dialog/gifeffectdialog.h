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

#ifndef GIFEFFECTDIALOG_H
#define GIFEFFECTDIALOG_H

#include <memory>

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QImage>
#include <QLabel>
#include <QShowEvent>
#include <QWidget>

#include "class/file/gifframeeffects.h"
#include "control/editor/gifeditor.h"

namespace Ui {
class GifEffectDialog;
}

class GifEffectDialog : public QWidget {
    Q_OBJECT

public:
    GifEffectDialog(GifFrameEffects::Kind kind, const QString &title,
                    QWidget *parent);
    ~GifEffectDialog() override;

    void setPreview(const QImage &before, const QImage &other = {},
                    double progress = 0.5);
    void setFrameLimit(int count);
    void setPreviewCaption(const QString &text);
    void setFrameScope(qsizetype selected, qsizetype total, bool hasCurrent);
    void setWatermarkDirectory(const QString &directory);
    GifFrameEffects::Settings settings() const;
    bool hasValidSettings() const;

signals:
    void scopeChanged();
    void configurationChanged();
    void applyRequested();
    void cancelRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void configure();
    void chooseColor();
    void updateColor(const QString &text);
    void updatePreview();
    void updateScopeHint();
    void configureWatermark();
    void loadWatermark(const QString &path);
    void finishRegionSelection(bool accepted);

    std::unique_ptr<Ui::GifEffectDialog> _ui;
    GifFrameEffects::Kind _kind;
    QColor _color{Qt::black};
    GifEditor *_regionEditor = nullptr;
    QImage _preview;
    QImage _other;
    QImage _watermark;
    QString _watermarkDirectory;
    QLabel *_watermarkStatus = nullptr;
    QSize _sourceSize;
    bool _scopeSet = false;
    bool _hasCurrentFrame = false;
    qsizetype _selectedFrames = 0;
    qsizetype _totalFrames = 0;
    qreal _previewScale = 1;
    double _progress = 0.5;
};

#endif // GIFEFFECTDIALOG_H
