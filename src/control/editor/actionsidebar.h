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

#ifndef ACTIONSIDEBAR_H
#define ACTIONSIDEBAR_H

#include <functional>

#include <QCheckBox>
#include <QComboBox>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QWidget>

#include "sidebarpreview.h"

class ActionSidebar final : public QWidget {
    Q_OBJECT

public:
    explicit ActionSidebar(QWidget *parent = nullptr);

    static QColor headerColor(const QPalette &palette);
    void showDelay(int value, bool allFrames, bool proportional = false);
    void showReduce(int frames);
    void showCrop(const QSize &size, const QRect &rect);
    void setCropRect(const QRect &rect);
    void applyCropSelection();
    void setFrameCounts(qsizetype selected, qsizetype total);
    void showScale(const QSize &size, const QImage &image);
    bool isScaleActive() const;
    void setScalePreview(const QImage &image);
    void dismiss();
    void present(const QString &title, QWidget *page,
                 std::function<void()> onApply = {},
                 const QString &applyLabel = {},
                 std::function<bool()> canApply = {},
                 std::function<bool()> prepareApply = {});
    void setApplyLabel(const QWidget *page, const QString &label);
    void applyCurrent();
    void refreshApply();

signals:
    void delayRequested(int milliseconds, bool allFrames);
    void scaleRequested(const QSize &size, bool objects);
    void delayScaleRequested(int percent, bool allFrames);
    void cropRectChanged(const QRect &rect);
    void cropRequested(const QRect &rect);
    void reduceRequested(int begin, int end, int period);
    void dismissed();

private:
    enum Page {
        NoPage = -1,
        DelayPage,
        ScalePage,
        CropPage,
        ReducePage,
        CustomPage
    };

    void open(Page page, const QString &title, QWidget *focus);
    void updateApply();
    void updatePreview();
    void apply();
    void keepAspect(bool widthChanged);
    void editCropRect();
    QRect cropRect() const;
    int removedFrameCount() const;

    QLabel *_title;
    QStackedWidget *_pages;
    Page _activePage = NoPage;
    QPushButton *_apply;
    QPushButton *_cancel;
    QWidget *_customPage = nullptr;
    std::function<void()> _customApply;
    std::function<bool()> _customValid;
    std::function<bool()> _customPrepare;
    bool _preparingApply = false;
    QComboBox *_scope;
    QSpinBox *_delay;
    QLabel *_delayLabel;
    bool _proportionalDelay = false;
    QSpinBox *_width;
    QSpinBox *_height;
    QCheckBox *_lockAspect;
    QCheckBox *_scaleObjects;

    SidebarPreview *_preview;
    QSpinBox *_cropX;
    QSpinBox *_cropY;
    QSpinBox *_cropWidth;
    QSpinBox *_cropHeight;
    QSpinBox *_reduceFirst;
    QSpinBox *_reduceLast;
    QSpinBox *_reducePeriod;
    QLabel *_reduceSummary;
    int _reduceFrameCount = 0;
    QSize _cropSize;
    QSize _sourceSize;
    qsizetype _selected = 0;
    qsizetype _total = 0;
};

#endif // ACTIONSIDEBAR_H
