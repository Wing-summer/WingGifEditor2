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

#ifndef NEWDIALOG_H
#define NEWDIALOG_H

#include <memory>

#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>

namespace Ui {
class NewDialog;
}

class NewDialog final : public QWidget {
    Q_OBJECT

public:
    explicit NewDialog(QWidget *parent = nullptr);
    ~NewDialog() override;

    QStringList filenames() const;
    QSize canvasSize() const;
    int frameDelay() const;
    Qt::AspectRatioMode fitMode() const;
    bool canCreate() const;
    QString createLabel() const;

signals:
    void draftChanged();

private:
    bool importsImages() const;
    QSize firstImageSize() const;
    void addImages(const QStringList &files);
    void updateDraft();
    void updatePreview();

private:
    std::unique_ptr<Ui::NewDialog> _ui;
    QString _previewPath;
    QImage _previewSource;
    QSize _blankSize{640, 480};
    QSize _customImageSize;
};

#endif // NEWDIALOG_H
