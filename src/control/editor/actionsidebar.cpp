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

#include "actionsidebar.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "class/file/giffile.h"
#include "sidebarclosebutton.h"
#include "sidebarheader.h"
#include "sidebarpreview.h"

namespace {
constexpr int MaxGifDimension = 65535;
constexpr int MinSidebarWidth = 280;

QFrame *divider(QWidget *parent) {
    auto line = new QFrame(parent);
    line->setObjectName(QStringLiteral("actionSidebarDivider"));
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("QFrame#actionSidebarDivider { border: "
                                       "0; background: palette(mid); }"));
    return line;
}

QFormLayout *actionForm(QWidget *page) {
    auto form = new QFormLayout(page);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
    return form;
}

QSpinBox *actionSpin(QWidget *page, const QString &name) {
    auto spin = new QSpinBox(page);
    spin->setObjectName(name);
    spin->setMaximumWidth(132);
    return spin;
}
} // namespace

QColor ActionSidebar::headerColor(const QPalette &palette) {
    const auto base = palette.window().color();
    const auto foreground = palette.windowText().color();
    const auto mix = [](int background, int text) {
        return (background * 89 + text * 11) / 100;
    };
    return QColor(mix(base.red(), foreground.red()),
                  mix(base.green(), foreground.green()),
                  mix(base.blue(), foreground.blue()));
}

ActionSidebar::ActionSidebar(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("actionSidebar"));
    setMinimumWidth(MinSidebarWidth);
    setMaximumWidth(420);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto banner = new SidebarHeader(this);
    banner->setObjectName(QStringLiteral("actionSidebarHeader"));
    banner->setStyleSheet(QStringLiteral(
        "QFrame#actionSidebarHeader QLabel { background: transparent; }"));
    auto header = new QHBoxLayout(banner);
    header->setContentsMargins(12, 9, 10, 9);
    header->setSpacing(8);
    _title = new QLabel(banner);
    _title->setWordWrap(true);
    header->addWidget(_title, 1);
    auto close = new SidebarCloseButton(banner);
    close->setAccessibleName(tr("Close panel"));
    close->setToolTip(close->accessibleName());
    header->addWidget(close, 0, Qt::AlignVCenter);
    layout->addWidget(banner);

    auto scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("actionSidebarScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    _pages = new QStackedWidget(scroll);
    _pages->setContentsMargins(6, 5, 6, 5);
    scroll->setWidget(_pages);
    layout->addWidget(scroll, 1);

    auto delayPage = new QWidget(_pages);
    auto delayForm = actionForm(delayPage);
    _scope = new QComboBox(delayPage);
    _scope->setObjectName(QStringLiteral("actionDelayScope"));
    _scope->addItems({tr("Selected frames"), tr("All frames")});
    delayForm->addRow(tr("Apply to"), _scope);
    _delay = actionSpin(delayPage, QStringLiteral("actionDelay"));
    _delayLabel = new QLabel(delayPage);
    _delayLabel->setBuddy(_delay);
    delayForm->addRow(_delayLabel, _delay);
    _pages->addWidget(delayPage);

    auto scalePage = new QWidget(_pages);
    auto scaleLayout = new QVBoxLayout(scalePage);
    scaleLayout->setSpacing(6);
    auto fields = new QWidget(scalePage);
    auto scaleForm = actionForm(fields);
    scaleForm->setContentsMargins(0, 0, 0, 0);
    scaleForm->addRow(tr("Apply to"), new QLabel(tr("All frames"), scalePage));
    _width = actionSpin(scalePage, QStringLiteral("actionScaleWidth"));
    _height = actionSpin(scalePage, QStringLiteral("actionScaleHeight"));
    for (auto spin : {_width, _height}) {
        spin->setRange(1, MaxGifDimension);
        spin->setSuffix(QStringLiteral(" px"));
    }
    scaleForm->addRow(tr("Width"), _width);
    scaleForm->addRow(tr("Height"), _height);
    _lockAspect = new QCheckBox(tr("Lock aspect ratio"), scalePage);
    scaleForm->addRow(_lockAspect);
    _scaleObjects = new QCheckBox(tr("Scale editing objects"), scalePage);
    scaleForm->addRow(_scaleObjects);
    scaleLayout->addWidget(fields);
    auto previewTitle = new QLabel(tr("Current frame preview"), scalePage);
    auto captionFont = previewTitle->font();
    captionFont.setBold(true);
    previewTitle->setFont(captionFont);
    scaleLayout->addSpacing(4);
    scaleLayout->addWidget(previewTitle);
    _preview = new SidebarPreview(scalePage);
    _preview->setAccessibleName(previewTitle->text());
    scaleLayout->addWidget(_preview, 1);
    scaleLayout->addStretch();
    _pages->addWidget(scalePage);

    auto cropPage = new QWidget(_pages);
    auto cropForm = actionForm(cropPage);
    cropForm->addRow(tr("Apply to"), new QLabel(tr("All frames"), cropPage));
    _cropX = actionSpin(cropPage, QStringLiteral("actionCropX"));
    _cropY = actionSpin(cropPage, QStringLiteral("actionCropY"));
    _cropWidth = actionSpin(cropPage, QStringLiteral("actionCropWidth"));
    _cropHeight = actionSpin(cropPage, QStringLiteral("actionCropHeight"));
    cropForm->addRow(QStringLiteral("X"), _cropX);
    cropForm->addRow(QStringLiteral("Y"), _cropY);
    cropForm->addRow(tr("Width"), _cropWidth);
    cropForm->addRow(tr("Height"), _cropHeight);
    for (auto spin : {_cropX, _cropY, _cropWidth, _cropHeight}) {
        spin->setSuffix(QStringLiteral(" px"));
        connect(spin, &QSpinBox::valueChanged, this,
                &ActionSidebar::editCropRect);
    }
    _pages->addWidget(cropPage);

    auto reducePage = new QWidget(_pages);
    auto reduceForm = actionForm(reducePage);
    _reduceFirst = actionSpin(reducePage, QStringLiteral("actionReduceFirst"));
    _reduceLast = actionSpin(reducePage, QStringLiteral("actionReduceLast"));
    _reducePeriod =
        actionSpin(reducePage, QStringLiteral("actionReducePeriod"));
    _reducePeriod->setMinimum(2);
    reduceForm->addRow(tr("First frame"), _reduceFirst);
    reduceForm->addRow(tr("Last frame"), _reduceLast);
    reduceForm->addRow(tr("Remove 1 frame every"), _reducePeriod);
    _reduceSummary = new QLabel(reducePage);
    _reduceSummary->setObjectName(QStringLiteral("actionReduceSummary"));
    _reduceSummary->setWordWrap(true);
    reduceForm->addRow(_reduceSummary);
    for (auto spin : {_reduceFirst, _reduceLast, _reducePeriod}) {
        connect(spin, &QSpinBox::valueChanged, this,
                &ActionSidebar::updateApply);
    }
    _pages->addWidget(reducePage);

    layout->addWidget(divider(this));
    auto footer = new QHBoxLayout;
    footer->setContentsMargins(12, 8, 12, 10);
    footer->setSpacing(8);
    footer->addStretch();
    _cancel = new QPushButton(tr("Cancel"), this);
    _cancel->setObjectName(QStringLiteral("actionCancel"));
    _apply = new QPushButton(tr("Apply"), this);
    _apply->setObjectName(QStringLiteral("actionApply"));
    footer->addWidget(_cancel);
    footer->addWidget(_apply);
    layout->addLayout(footer);

    connect(_cancel, &QPushButton::clicked, this, &ActionSidebar::dismiss);
    connect(close, &QToolButton::clicked, this, &ActionSidebar::dismiss);
    connect(_apply, &QPushButton::clicked, this, &ActionSidebar::apply);
    auto escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escape, &QShortcut::activated, this, &ActionSidebar::dismiss);
    connect(_scope, &QComboBox::currentIndexChanged, this,
            &ActionSidebar::updateApply);
    connect(_delay, &QSpinBox::valueChanged, this, &ActionSidebar::updateApply);
    connect(_width, &QSpinBox::valueChanged, this,
            [this] { keepAspect(true); });
    connect(_height, &QSpinBox::valueChanged, this,
            [this] { keepAspect(false); });
    connect(_lockAspect, &QCheckBox::toggled, this, [this](bool lock) {
        if (lock) {
            keepAspect(true);
        }
    });
    hide();
}

void ActionSidebar::showDelay(int value, bool allFrames, bool proportional) {
    _preview->setImage({});
    _proportionalDelay = proportional;
    _scope->setCurrentIndex(allFrames ? 1 : 0);
    _delayLabel->setText(proportional ? tr("Percentage") : tr("Delay"));
    _delay->setRange(proportional ? 1 : GifFile::delayLimitMin(),
                     proportional ? 100 : GifFile::delayLimitMax());
    _delay->setSingleStep(proportional ? 1 : 10);
    _delay->setSuffix(proportional ? QStringLiteral(" %")
                                   : QStringLiteral(" ms"));
    _delay->setValue(value);
    open(DelayPage, proportional ? tr("Scale frame delay") : tr("Frame delay"),
         _delay);
    _delay->selectAll();
}

void ActionSidebar::showCrop(const QSize &size, const QRect &rect) {
    _preview->setImage({});
    _cropSize = size;
    setCropRect(rect);
    open(CropPage, tr("Crop canvas"), _cropX);
}

void ActionSidebar::setCropRect(const QRect &rect) {
    if (_cropSize.isEmpty()) {
        return;
    }
    const QSignalBlocker x(_cropX), y(_cropY), width(_cropWidth),
        height(_cropHeight);
    _cropX->setRange(0, _cropSize.width() - 1);
    _cropY->setRange(0, _cropSize.height() - 1);
    _cropX->setValue(rect.x());
    _cropY->setValue(rect.y());
    _cropWidth->setRange(1, _cropSize.width());
    _cropHeight->setRange(1, _cropSize.height());
    _cropWidth->setValue(
        qMin(rect.width(), _cropSize.width() - _cropX->value()));
    _cropHeight->setValue(
        qMin(rect.height(), _cropSize.height() - _cropY->value()));
    updateApply();
}

QRect ActionSidebar::cropRect() const {
    return {_cropX->value(), _cropY->value(), _cropWidth->value(),
            _cropHeight->value()};
}

void ActionSidebar::editCropRect() {
    auto rect = cropRect();
    setCropRect(rect);
    emit cropRectChanged(cropRect());
}

void ActionSidebar::applyCropSelection() {
    if (_activePage == CropPage) {
        apply();
    }
}

void ActionSidebar::showReduce(int frames) {
    _preview->setImage({});
    _reduceFrameCount = frames;
    {
        const QSignalBlocker first(_reduceFirst), last(_reduceLast),
            period(_reducePeriod);
        for (auto spin : {_reduceFirst, _reduceLast}) {
            spin->setRange(1, frames);
        }
        _reducePeriod->setRange(2, qMax(2, frames));
        _reduceFirst->setValue(1);
        _reduceLast->setValue(frames);
        _reducePeriod->setValue(2);
    }
    open(ReducePage, tr("Reduce frame count"), _reducePeriod);
    _reducePeriod->selectAll();
}

int ActionSidebar::removedFrameCount() const {
    const auto span = _reduceLast->value() - _reduceFirst->value() + 1;
    return qMax(0, span) / _reducePeriod->value();
}

void ActionSidebar::setFrameCounts(qsizetype selected, qsizetype total) {
    _selected = selected;
    _total = total;
    _scope->setItemText(0, tr("Selected frames (%1)").arg(selected));
    _scope->setItemText(1, tr("All frames (%1)").arg(total));
    updateApply();
}

void ActionSidebar::showScale(const QSize &size, const QImage &image) {
    _sourceSize = size;
    {
        const QSignalBlocker widthBlock(_width), heightBlock(_height),
            lockBlock(_lockAspect);
        _width->setValue(size.width());
        _height->setValue(size.height());
        _lockAspect->setChecked(true);
    }
    _scaleObjects->setChecked(true);
    setScalePreview(image);
    open(ScalePage, tr("Resize canvas"), _width);
    _width->selectAll();
}

bool ActionSidebar::isScaleActive() const {
    return isVisible() && _activePage == ScalePage;
}

void ActionSidebar::setScalePreview(const QImage &image) {
    _preview->setImage(image);
    updatePreview();
}

void ActionSidebar::dismiss() {
    if (_activePage == NoPage) {
        return;
    }
    // Removing a custom widget makes the stack select a built-in page.
    // Frame selection signals must not treat that hidden page as active.
    _activePage = NoPage;
    hide();
    _apply->setEnabled(false);
    _preview->setImage({});
    _customApply = {};
    _customValid = {};
    _customPrepare = {};
    if (_customPage) {
        auto page = _customPage;
        _customPage = nullptr;
        _pages->removeWidget(page);
        page->hide();
        page->deleteLater();
    }
    emit dismissed();
}

void ActionSidebar::present(const QString &title, QWidget *page,
                            std::function<void()> onApply,
                            const QString &applyLabel,
                            std::function<bool()> canApply,
                            std::function<bool()> prepareApply) {
    dismiss();
    _customPage = page;
    _customApply = std::move(onApply);
    _customValid = std::move(canApply);
    _customPrepare = std::move(prepareApply);
    const auto index = _pages->addWidget(page);
    Q_ASSERT(index == CustomPage);
    Q_UNUSED(index);
    open(CustomPage, title, page);
    _apply->setText(applyLabel.isEmpty() ? tr("Apply") : applyLabel);
    _apply->setVisible(bool(_customApply));
    _cancel->setText(_customApply ? tr("Cancel") : tr("Close"));
}

void ActionSidebar::setApplyLabel(const QWidget *page, const QString &label) {
    if (_activePage == CustomPage && page == _customPage) {
        _apply->setText(label);
    }
}

void ActionSidebar::applyCurrent() { apply(); }

void ActionSidebar::refreshApply() { updateApply(); }

void ActionSidebar::open(Page page, const QString &title, QWidget *focus) {
    _activePage = page;
    _title->setText(title);
    _pages->setCurrentIndex(page);
    if (auto scroll =
            findChild<QScrollArea *>(QStringLiteral("actionSidebarScroll"))) {
        scroll->verticalScrollBar()->setValue(0);
    }
    _apply->setText(tr("Apply"));
    _apply->show();
    _cancel->setText(tr("Cancel"));
    updateApply();
    show();
    focus->setFocus(Qt::ShortcutFocusReason);
}

void ActionSidebar::updateApply() {
    bool valid = false;
    switch (_activePage) {
    case NoPage:
        return;
    case DelayPage:
        valid = (_scope->currentIndex() == 1 ? _total > 0 : _selected > 0) &&
                (!_proportionalDelay || _delay->value() != 100);
        break;
    case ScalePage:
        valid = !_sourceSize.isEmpty() &&
                QSize(_width->value(), _height->value()) != _sourceSize;
        break;
    case CropPage: {
        const QRect bounds(QPoint{}, _cropSize);
        const auto rect = cropRect();
        valid = rect.isValid() && bounds.contains(rect) && bounds != rect;
        break;
    }
    case ReducePage: {
        const auto removed = removedFrameCount();
        valid = removed > 0;
        _reduceSummary->setText(tr("Remove %1 · %2 frames remaining")
                                    .arg(removed)
                                    .arg(_reduceFrameCount - removed));
        break;
    }
    case CustomPage:
        valid = bool(_customApply) && (!_customValid || _customValid());
        break;
    }
    _apply->setEnabled(valid);
}

void ActionSidebar::updatePreview() {
    _preview->setTargetSize(QSize(_width->value(), _height->value()));
}

void ActionSidebar::apply() {
    const auto page = _activePage;
    if (page == NoPage || _preparingApply || !_apply->isEnabled()) {
        return;
    }
    if (page == CustomPage && _customPrepare) {
        const QPointer<QWidget> current(_customPage);
        const auto prepare = _customPrepare;
        const QScopedValueRollback preparing(_preparingApply, true);
        // A confirmation or error dialog can run a nested event loop.
        if (!prepare() || !current || current.data() != _customPage) {
            return;
        }
    }
    auto callback = std::move(_customApply);
    dismiss();
    switch (page) {
    case NoPage:
        break;
    case CustomPage:
        if (callback) {
            callback();
        }
        break;
    case DelayPage:
        if (_proportionalDelay) {
            emit delayScaleRequested(_delay->value(),
                                     _scope->currentIndex() == 1);
        } else {
            emit delayRequested(_delay->value(), _scope->currentIndex() == 1);
        }
        break;
    case ScalePage:
        emit scaleRequested(QSize(_width->value(), _height->value()),
                            _scaleObjects->isChecked());
        break;
    case CropPage:
        emit cropRequested(cropRect());
        break;
    case ReducePage:
        emit reduceRequested(_reduceFirst->value() - 1,
                             _reduceLast->value() - 1, _reducePeriod->value());
        break;
    }
}

void ActionSidebar::keepAspect(bool widthChanged) {
    if (_lockAspect->isChecked() && !_sourceSize.isEmpty()) {
        auto primary = widthChanged ? _width : _height;
        auto other = widthChanged ? _height : _width;
        const qint64 from =
            widthChanged ? _sourceSize.width() : _sourceSize.height();
        const qint64 to =
            widthChanged ? _sourceSize.height() : _sourceSize.width();
        const auto limiting =
            qMin<qint64>(MaxGifDimension, MaxGifDimension * from / to);
        const QSignalBlocker primaryBlock(primary), otherBlock(other);
        primary->setValue(
            static_cast<int>(qMin<qint64>(primary->value(), limiting)));
        other->setValue(
            static_cast<int>((primary->value() * to + from / 2) / from));
    }
    updateApply();
    updatePreview();
}
