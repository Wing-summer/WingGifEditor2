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

#include "newdialog.h"
#include "ui_newdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QItemSelectionModel>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabBar>
#include <QToolButton>

#include "class/file/giffile.h"
#include "class/settings/settingmanager.h"
#include "control/common/imagesequencelist.h"
#include "define.h"
#include "framefitdialog.h"

namespace {
constexpr int PathRole = Qt::UserRole;
constexpr int ImageSizeRole = Qt::UserRole + 1;
const QSize DefaultCanvasSize(640, 480);
const QSize RowThumbnailLimit(96, 72);
const QSize PreviewLimit(512, 340);

QSize previewSize(const QSize &size) {
    return size.scaled(PreviewLimit, Qt::KeepAspectRatio)
        .expandedTo(QSize(1, 1));
}

QImage onCheckerboard(const QImage &image) {
    QImage result(image.size(), QImage::Format_RGB32);
    if (result.isNull()) {
        return result;
    }
    result.fill(QColor(218, 218, 218));
    QPainter painter(&result);
    constexpr int tile = 14;
    for (int y = 0; y < result.height(); y += tile) {
        for (int x = (y / tile % 2) * tile; x < result.width(); x += tile * 2) {
            painter.fillRect(x, y, tile, tile, QColor(172, 172, 172));
        }
    }
    painter.drawImage(0, 0, image);
    return result;
}
} // namespace

NewDialog::NewDialog(QWidget *parent)
    : QWidget(parent), _ui(std::make_unique<Ui::NewDialog>()) {
    _ui->setupUi(this);
    setObjectName(QStringLiteral("actionNewPage"));
    _ui->actionNewSource->addTab(tr("Blank canvas"));
    _ui->actionNewSource->addTab(tr("Image sequence"));
    _ui->actionNewPreset->addItem(tr("Custom"));
    for (const auto &size :
         {QSize(640, 480), QSize(480, 480), QSize(1280, 720)}) {
        _ui->actionNewPreset->addItem(
            QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()),
            size);
    }
    _ui->actionNewWidth->setRange(1, FRAME_MAX_SIZE);
    _ui->actionNewHeight->setRange(1, FRAME_MAX_SIZE);
    _ui->actionNewDelay->setRange(GifFile::delayLimitMin(),
                                  GifFile::delayLimitMax());
    _ui->actionNewDelay->setValue(FRAME_DEFAULT_DELAY);
    _ui->actionNewFit->addItem(tr("Fit and pad"), Qt::KeepAspectRatio);
    _ui->actionNewFit->addItem(tr("Fill and crop"),
                               Qt::KeepAspectRatioByExpanding);
    _ui->actionNewFit->addItem(tr("Stretch"), Qt::IgnoreAspectRatio);
    auto titleFont = _ui->previewTitle->font();
    titleFont.setBold(true);
    _ui->previewTitle->setFont(titleFont);

    connect(_ui->actionNewAddImages, &QPushButton::clicked, this, [this] {
        const auto images = _ui->actionNewImages;
        const auto dir = images->count()
                             ? QFileInfo(images->item(images->count() - 1)
                                             ->data(PathRole)
                                             .toString())
                                   .absolutePath()
                             : QString{};
        addImages(QFileDialog::getOpenFileNames(
            this, tr("Add images..."), dir,
            tr("Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp)"),
            nullptr, SettingManager::instance().fileDialogOptions()));
    });
    connect(_ui->actionNewRemoveImages, &QPushButton::clicked, this, [this] {
        for (auto &&item : _ui->actionNewImages->selectedItems()) {
            delete item;
        }
        _ui->importNotice->clear();
        updateDraft();
    });
    const auto updateListButtons = [this] {
        const auto images = _ui->actionNewImages;
        const auto selected = images->selectedItems();
        const auto row =
            selected.size() == 1 ? images->row(selected.first()) : -1;
        _ui->actionNewRemoveImages->setEnabled(!selected.isEmpty());
        _ui->actionNewMoveUp->setEnabled(row > 0);
        _ui->actionNewMoveDown->setEnabled(row >= 0 &&
                                           row < images->count() - 1);
    };
    const auto moveSelected = [this, updateListButtons](int delta) {
        const auto images = _ui->actionNewImages;
        const auto selected = images->selectedItems();
        if (selected.size() != 1) {
            return;
        }
        const auto row = images->row(selected.first());
        const auto target = row + delta;
        if (target < 0 || target >= images->count()) {
            return;
        }
        images->insertItem(target, images->takeItem(row));
        images->setCurrentRow(target, QItemSelectionModel::ClearAndSelect);
        updateDraft();
        updateListButtons();
    };
    connect(_ui->actionNewMoveUp, &QToolButton::clicked, this,
            [moveSelected] { moveSelected(-1); });
    connect(_ui->actionNewMoveDown, &QToolButton::clicked, this,
            [moveSelected] { moveSelected(1); });
    connect(_ui->actionNewImages, &QListWidget::itemSelectionChanged, this,
            updateListButtons);
    connect(_ui->actionNewImages, &QListWidget::currentItemChanged, this,
            [this] { updatePreview(); });
    connect(_ui->actionNewImages, &ImageSequenceList::filesDropped, this,
            &NewDialog::addImages);
    connect(_ui->actionNewImages, &ImageSequenceList::reordered, this,
            &NewDialog::updateDraft);
    connect(this, &NewDialog::draftChanged, this, updateListButtons);

    connect(_ui->actionNewSource, &QTabBar::currentChanged, this,
            &NewDialog::updateDraft);
    connect(_ui->actionNewUseFirstSize, &QCheckBox::toggled, this,
            [this](bool checked) {
                if (!checked && !_customImageSize.isValid() &&
                    firstImageSize().isValid()) {
                    _customImageSize = firstImageSize().boundedTo(
                        QSize(FRAME_MAX_SIZE, FRAME_MAX_SIZE));
                }
                updateDraft();
            });
    connect(_ui->actionNewPreset, &QComboBox::activated, this, [this] {
        const auto size = _ui->actionNewPreset->currentData().toSize();
        if (!size.isValid()) {
            _ui->actionNewWidth->setFocus();
            _ui->actionNewWidth->selectAll();
            return;
        }
        _blankSize = size;
        updateDraft();
    });
    const auto dimensionsChanged = [this] {
        (importsImages() ? _customImageSize : _blankSize) =
            QSize(_ui->actionNewWidth->value(), _ui->actionNewHeight->value());
        updateDraft();
    };
    connect(_ui->actionNewWidth, &QSpinBox::valueChanged, this,
            dimensionsChanged);
    connect(_ui->actionNewHeight, &QSpinBox::valueChanged, this,
            dimensionsChanged);
    connect(_ui->actionNewDelay, &QSpinBox::valueChanged, this,
            &NewDialog::updateDraft);
    connect(_ui->actionNewDelay, &QSpinBox::editingFinished, this,
            [this] { _ui->actionNewDelay->setValue(frameDelay()); });
    connect(_ui->actionNewFit, &QComboBox::currentIndexChanged, this,
            &NewDialog::updatePreview);
    updateDraft();
}

NewDialog::~NewDialog() = default;

bool NewDialog::importsImages() const {
    return _ui->actionNewSource->currentIndex() == 1;
}

QStringList NewDialog::filenames() const {
    QStringList paths;
    if (importsImages()) {
        const auto images = _ui->actionNewImages;
        paths.reserve(images->count());
        for (int i = 0; i < images->count(); ++i) {
            paths.append(images->item(i)->data(PathRole).toString());
        }
    }
    return paths;
}

QSize NewDialog::firstImageSize() const {
    const auto images = _ui->actionNewImages;
    return images->count() ? images->item(0)->data(ImageSizeRole).toSize()
                           : QSize{};
}

QSize NewDialog::canvasSize() const {
    if (!importsImages()) {
        return _blankSize;
    }
    const auto first = firstImageSize();
    if (_ui->actionNewUseFirstSize->isChecked() && first.isValid()) {
        return first;
    }
    return _customImageSize.isValid() ? _customImageSize : DefaultCanvasSize;
}

int NewDialog::frameDelay() const {
    return (_ui->actionNewDelay->value() + 5) / 10 * 10;
}

Qt::AspectRatioMode NewDialog::fitMode() const {
    return Qt::AspectRatioMode(_ui->actionNewFit->currentData().toInt());
}

bool NewDialog::canCreate() const {
    return (!importsImages() || _ui->actionNewImages->count() > 0) &&
           isSupportedGifCanvas(canvasSize());
}

QString NewDialog::createLabel() const {
    return importsImages() ? tr("Create GIF") : tr("Create blank GIF");
}

void NewDialog::addImages(const QStringList &files) {
    if (files.isEmpty()) {
        return;
    }
    int unreadable = 0;
    const auto images = _ui->actionNewImages;
    const QSignalBlocker blocker(images);
    for (const auto &path : files) {
        if (images->count() >= FRAME_COUNT_LIMIT) {
            break;
        }
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const auto image = reader.read();
        if (image.isNull()) {
            ++unreadable;
            continue;
        }
        const auto thumbnail = image.scaled(
            RowThumbnailLimit, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const QFileInfo file(path);
        auto item = new QListWidgetItem(QIcon(QPixmap::fromImage(thumbnail)),
                                        file.fileName(), images);
        item->setData(PathRole, file.absoluteFilePath());
        item->setData(ImageSizeRole, image.size());
        item->setToolTip(QDir::toNativeSeparators(file.absoluteFilePath()));
    }
    if (images->count() && !images->currentItem()) {
        images->setCurrentRow(0);
    }
    QStringList notices;
    if (unreadable) {
        notices << tr("Unreadable images: %n.", nullptr, unreadable);
    }
    if (images->count() == FRAME_COUNT_LIMIT) {
        notices << tr("The %1-frame limit has been reached.")
                       .arg(FRAME_COUNT_LIMIT);
    }
    _ui->importNotice->setText(notices.join(QLatin1Char('\n')));
    _previewPath.clear();
    updateDraft();
}

void NewDialog::updateDraft() {
    const auto import = importsImages();
    _ui->imports->setVisible(import);
    _ui->importNotice->setVisible(!_ui->importNotice->text().isEmpty());
    _ui->settings->setRowVisible(_ui->actionNewPreset, !import);
    _ui->settings->setRowVisible(_ui->actionNewUseFirstSize, import);
    const auto canvas = canvasSize();
    {
        const QSignalBlocker preset(_ui->actionNewPreset),
            width(_ui->actionNewWidth), height(_ui->actionNewHeight);
        if (!import) {
            _ui->actionNewPreset->setCurrentIndex(
                qMax(0, _ui->actionNewPreset->findData(canvas)));
        }
        _ui->actionNewWidth->setValue(canvas.width());
        _ui->actionNewHeight->setValue(canvas.height());
        const auto editable =
            !import || !_ui->actionNewUseFirstSize->isChecked();
        _ui->actionNewWidth->setEnabled(editable);
        _ui->actionNewHeight->setEnabled(editable);
    }
    bool needsFit = false;
    const auto images = _ui->actionNewImages;
    for (int i = 0; import && i < images->count(); ++i) {
        auto item = images->item(i);
        item->setText(QStringLiteral("%1. %2").arg(i + 1).arg(
            QFileInfo(item->data(PathRole).toString()).fileName()));
        needsFit |= item->data(ImageSizeRole).toSize() != canvas;
    }
    _ui->settings->setRowVisible(_ui->actionNewFit, needsFit);
    QString validation;
    if (import && !images->count()) {
        validation = tr("Add at least one image to create the GIF.");
    } else if (!isSupportedGifCanvas(canvasSize())) {
        validation = tr("This canvas is too large. Choose smaller dimensions.");
    }
    _ui->actionNewValidation->setText(validation);
    _ui->actionNewValidation->setVisible(!validation.isEmpty());
    const auto count = import ? images->count() : 1;
    const auto seconds =
        QLocale().toString(count * qint64(frameDelay()) / 1000.0, 'f', 2);
    _ui->actionNewSummary->setText(
        tr("Frames: %n · %1 × %2 px · %3 s", nullptr, count)
            .arg(canvas.width())
            .arg(canvas.height())
            .arg(seconds));
    _ui->actionNewSummary->setVisible(count > 0);
    updatePreview();
    emit draftChanged();
}

void NewDialog::updatePreview() {
    QImage output;
    if (canCreate()) {
        const auto size = previewSize(canvasSize());
        if (importsImages()) {
            const auto images = _ui->actionNewImages;
            const auto item =
                images->currentItem() ? images->currentItem() : images->item(0);
            const auto path = item->data(PathRole).toString();
            if (_previewPath != path) {
                _previewPath = path;
                QImageReader reader(path);
                reader.setAutoTransform(true);
                const auto image = reader.read();
                _previewSource = image.isNull()
                                     ? QImage{}
                                     : image.scaled(previewSize(image.size()),
                                                    Qt::IgnoreAspectRatio,
                                                    Qt::SmoothTransformation);
            }
            if (!_previewSource.isNull()) {
                output = onCheckerboard(
                    FrameFitDialog::fitImage(_previewSource, size, fitMode()));
            }
        } else {
            output = QImage(size, QImage::Format_RGB32);
            output.fill(Qt::white);
        }
    }
    _ui->actionNewPreview->setPixmap(QPixmap::fromImage(output));
    _ui->actionNewPreview->setVisible(!output.isNull());
}
