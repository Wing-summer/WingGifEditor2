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

#include "gifeffectdialog.h"
#include "ui_gifeffectdialog.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QMimeData>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QUrl>

#include "class/settings/settingmanager.h"
#include "control/editor/sidebarform.h"
#include "dialog/colorpickerdialog.h"

using GifFrameEffects::Anchor;
using GifFrameEffects::Direction;
using GifFrameEffects::Kind;

GifEffectDialog::GifEffectDialog(Kind kind, const QString &title,
                                 QWidget *parent)
    : QWidget(parent), _ui(std::make_unique<Ui::GifEffectDialog>()),
      _kind(kind) {
    _ui->setupUi(this);
    setObjectName(QStringLiteral("actionEffectPage"));
    setAccessibleName(title);
    _ui->form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    _ui->hint->setTextFormat(Qt::PlainText);
    _ui->preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    _ui->preview->setAccessibleName(tr("Effect preview"));
    _ui->scopeHint->hide();
    configure();
    _ui->composite->setVisible(!_ui->allFrames->isHidden());
    connect(_ui->composite, &QCheckBox::toggled, this,
            &GifEffectDialog::scopeChanged);
    connect(_ui->allFrames, &QCheckBox::toggled, this,
            &GifEffectDialog::updateScopeHint);
    connect(_ui->primary, &QSpinBox::valueChanged, this,
            &GifEffectDialog::updatePreview);
    connect(_ui->secondary, &QSpinBox::valueChanged, this,
            &GifEffectDialog::updatePreview);
    connect(_ui->position, &QComboBox::currentIndexChanged, this,
            &GifEffectDialog::updatePreview);
    connect(_ui->text, &QPlainTextEdit::textChanged, this,
            &GifEffectDialog::updatePreview);
    connect(_ui->color, &QComboBox::currentTextChanged, this,
            &GifEffectDialog::updateColor);
    connect(_ui->pickColor, &QToolButton::clicked, this,
            &GifEffectDialog::chooseColor);
    updateColor(_ui->color->currentText());
}

void GifEffectDialog::chooseColor() {
    const auto ink = ColorPickerDialog::getColor(
        _color, this, tr("Choose color"), QColorDialog::ShowAlphaChannel);
    if (ink.isValid()) {
        _ui->color->setEditText(
            ink.name(ink.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb));
    }
}

void GifEffectDialog::updateColor(const QString &text) {
    const auto color = SidebarForm::hexColor(text);
    if (color.isValid()) {
        _color = color;
        QPixmap sample(20, 20);
        sample.fill(color);
        _ui->pickColor->setIcon(QIcon(sample));
    }
    updatePreview();
}

GifEffectDialog::~GifEffectDialog() = default;

void GifEffectDialog::configure() {
    _ui->form->setRowVisible(_ui->secondary, false);
    _ui->form->setRowVisible(_ui->position, false);
    _ui->form->setRowVisible(_ui->colorRow, false);
    _ui->form->setRowVisible(_ui->text, false);
    _ui->hint->hide();
    _ui->preview->hide();

    _ui->primary->setRange(1, 200);
    _ui->primary->setValue(8);
    _ui->primary->setSuffix(tr(" px"));

    switch (_kind) {
    case Kind::Pixelate:
        _ui->primaryLabel->setText(tr("Block size"));
        break;
    case Kind::Blur:
        _ui->primaryLabel->setText(tr("Blur radius"));
        break;
    case Kind::Watermark:
        configureWatermark();
        _ui->primaryLabel->setText(tr("Maximum canvas coverage"));
        _ui->primary->setRange(1, 100);
        _ui->primary->setValue(30);
        _ui->primary->setSuffix(QStringLiteral("%"));
        _ui->secondaryLabel->setText(tr("Opacity"));
        _ui->secondary->setRange(1, 100);
        _ui->secondary->setValue(75);
        _ui->secondary->setSuffix(QStringLiteral("%"));
        _ui->form->setRowVisible(_ui->secondary, true);
        _ui->form->setRowVisible(_ui->position, true);
        _ui->position->addItem(tr("Top left"), int(Anchor::TopLeft));
        _ui->position->addItem(tr("Top right"), int(Anchor::TopRight));
        _ui->position->addItem(tr("Bottom left"), int(Anchor::BottomLeft));
        _ui->position->addItem(tr("Bottom right"), int(Anchor::BottomRight));
        _ui->position->addItem(tr("Center"), int(Anchor::Center));
        _ui->position->setCurrentIndex(3);
        break;
    case Kind::Title:
        _ui->primaryLabel->setText(tr("Text size"));
        _ui->primary->setValue(48);
        _ui->secondaryLabel->setText(tr("Frame duration"));
        _ui->secondary->setRange(10, 10000);
        _ui->secondary->setSingleStep(10);
        _ui->secondary->setValue(1000);
        _ui->secondary->setSuffix(tr(" ms"));
        _ui->colorLabel->setText(tr("Background"));
        _ui->form->setRowVisible(_ui->secondary, true);
        _ui->form->setRowVisible(_ui->text, true);
        _ui->form->setRowVisible(_ui->colorRow, true);
        _ui->allFrames->hide();
        break;
    case Kind::Border:
        _ui->primaryLabel->setText(tr("Border width"));
        _ui->form->setRowVisible(_ui->colorRow, true);
        break;
    case Kind::Shadow:
        _ui->primaryLabel->setText(tr("Shadow size"));
        _ui->form->setRowVisible(_ui->colorRow, true);
        break;
    case Kind::Progress:
        _ui->primaryLabel->setText(tr("Bar height"));
        _ui->form->setRowVisible(_ui->colorRow, true);
        _ui->form->setRowVisible(_ui->position, true);
        _ui->position->addItem(tr("Top"), int(Anchor::TopLeft));
        _ui->position->addItem(tr("Bottom"), int(Anchor::BottomLeft));
        _ui->position->setCurrentIndex(1);
        _ui->allFrames->setChecked(true);
        _color = QColor(47, 121, 192);
        break;
    case Kind::Fade:
    case Kind::Slide:
        _ui->primaryLabel->setText(tr("Transition frames"));
        _ui->primary->setRange(1, 60);
        _ui->primary->setValue(5);
        _ui->primary->setSuffix({});
        _ui->secondaryLabel->setText(tr("Delay per frame"));
        _ui->secondary->setRange(10, 2000);
        _ui->secondary->setSingleStep(10);
        _ui->secondary->setValue(40);
        _ui->secondary->setSuffix(tr(" ms"));
        _ui->form->setRowVisible(_ui->secondary, true);
        _ui->allFrames->hide();
        if (_kind == Kind::Slide) {
            _ui->positionLabel->setText(tr("Direction"));
            _ui->form->setRowVisible(_ui->position, true);
            _ui->position->addItem(tr("Left"), int(Direction::Left));
            _ui->position->addItem(tr("Right"), int(Direction::Right));
            _ui->position->addItem(tr("Up"), int(Direction::Up));
            _ui->position->addItem(tr("Down"), int(Direction::Down));
        }
        break;
    case Kind::SmoothLoop:
        _ui->primaryLabel->setText(tr("Minimum retained frames"));
        _ui->primary->setRange(2, 400);
        _ui->primary->setValue(2);
        _ui->primary->setSuffix({});
        _ui->secondaryLabel->setText(tr("Required similarity"));
        _ui->secondary->setRange(1, 100);
        _ui->secondary->setValue(95);
        _ui->secondary->setSuffix(QStringLiteral("%"));
        _ui->form->setRowVisible(_ui->secondary, true);
        _ui->allFrames->hide();
        break;
    }
    SidebarForm::configureColors(_ui->color, _color);
}

void GifEffectDialog::setFrameLimit(int count) {
    _ui->primary->setMaximum(count);
}

void GifEffectDialog::setPreviewCaption(const QString &text) {
    _ui->hint->setText(_regionEditor ? text + QLatin1Char('\n') +
                                           tr("Select the area to obscure.")
                                     : text);
    _ui->hint->setVisible(!_ui->hint->text().isEmpty());
}

void GifEffectDialog::setFrameScope(qsizetype selected, qsizetype total,
                                    bool hasCurrent) {
    _scopeSet = true;
    _selectedFrames = selected;
    _totalFrames = total;
    _hasCurrentFrame = hasCurrent;
    updateScopeHint();
}

void GifEffectDialog::updateScopeHint() {
    if (!_scopeSet) {
        return;
    }
    QString hint;
    if (_ui->allFrames->isChecked()) {
        hint = tr("All frames: %1").arg(_totalFrames);
    } else if (_selectedFrames) {
        hint = tr("Selected frames: %1").arg(_selectedFrames);
    } else if (_hasCurrentFrame) {
        hint = tr("Applies to the current frame.");
    } else {
        hint = tr("Select a frame to apply the effect.");
    }
    _ui->scopeHint->setText(hint);
    _ui->scopeHint->show();
    emit configurationChanged();
}

void GifEffectDialog::configureWatermark() {
    setAcceptDrops(true);
    auto choose = new QPushButton(tr("Choose watermark image..."), this);
    choose->setObjectName(QStringLiteral("actionWatermarkChoose"));
    _watermarkStatus = new QLabel(tr("Choose an image or drop it here."), this);
    _watermarkStatus->setObjectName(QStringLiteral("actionWatermarkStatus"));
    _watermarkStatus->setTextFormat(Qt::PlainText);
    _watermarkStatus->setWordWrap(true);
    _ui->layout->insertWidget(1, choose);
    _ui->layout->insertWidget(2, _watermarkStatus);
    connect(choose, &QPushButton::clicked, this, [this] {
        const QPointer<GifEffectDialog> page(this);
        const auto path = QFileDialog::getOpenFileName(
            this, tr("Choose watermark image..."), _watermarkDirectory,
            tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.svg)"), nullptr,
            SettingManager::instance().fileDialogOptions());
        if (page && page->isVisible() && !path.isEmpty()) {
            page->loadWatermark(path);
        }
    });
}

void GifEffectDialog::setWatermarkDirectory(const QString &directory) {
    _watermarkDirectory = directory;
}

void GifEffectDialog::loadWatermark(const QString &path) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    auto image = reader.read();
    if (image.isNull()) {
        _watermarkStatus->setText(
            _watermark.isNull() ? tr("Could not read the watermark image.")
                                : tr("Could not read the new image. The "
                                     "current watermark is unchanged."));
        return;
    }
    _watermark = std::move(image);
    const QFileInfo file(path);
    _watermarkDirectory = file.absolutePath();
    _watermarkStatus->setText(tr("Watermark: %1").arg(file.fileName()));
    _watermarkStatus->setToolTip(file.absoluteFilePath());
    updatePreview();
}

namespace {
QString droppedLocalImage(const QDropEvent *event) {
    if (!event->mimeData()->hasUrls() ||
        !event->possibleActions().testFlag(Qt::CopyAction)) {
        return {};
    }
    const auto urls = event->mimeData()->urls();
    if (urls.size() != 1 || !urls.constFirst().isLocalFile()) {
        return {};
    }
    return urls.constFirst().toLocalFile();
}
} // namespace

void GifEffectDialog::dragEnterEvent(QDragEnterEvent *event) {
    if (_kind != Kind::Watermark || droppedLocalImage(event).isEmpty()) {
        QWidget::dragEnterEvent(event);
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
}

void GifEffectDialog::dragMoveEvent(QDragMoveEvent *event) {
    if (_kind != Kind::Watermark || droppedLocalImage(event).isEmpty()) {
        QWidget::dragMoveEvent(event);
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
}

void GifEffectDialog::dropEvent(QDropEvent *event) {
    const auto path = droppedLocalImage(event);
    if (_kind != Kind::Watermark || path.isEmpty()) {
        QWidget::dropEvent(event);
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    loadWatermark(path);
}

void GifEffectDialog::setPreview(const QImage &before, const QImage &other,
                                 double progress) {
    const auto oldSize = _sourceSize;
    _sourceSize = before.size();
    _preview = {};
    _other = {};
    _progress = progress;
    _ui->preview->setVisible(!before.isNull());
    if (before.isNull()) {
        if (_regionEditor) {
            _regionEditor->hide();
        }
        updatePreview();
        return;
    }

    if (_kind == Kind::Pixelate || _kind == Kind::Blur) {
        const QRect canvas(QPoint{}, before.size());
        if (!_regionEditor) {
            _regionEditor = new GifEditor(before, this);
            _regionEditor->setMinimumSize(160, 150);
            _regionEditor->setMaximumHeight(220);
            _regionEditor->setSizePolicy(QSizePolicy::Expanding,
                                         QSizePolicy::Expanding);
            _regionEditor->setSelRect(0, 0, canvas.width(), canvas.height());
            _regionEditor->setCropMode(true);
            connect(_regionEditor, &GifEditor::cropFinished, this,
                    &GifEffectDialog::finishRegionSelection);
            connect(_regionEditor, &GifEditor::selRectChanged, this,
                    &GifEffectDialog::updatePreview);
            _ui->layout->insertWidget(1, _regionEditor, 1);
        } else {
            const QSignalBlocker block(_regionEditor);
            const auto retained = _regionEditor->selRect().toAlignedRect();
            auto region = retained.intersected(canvas);
            if (region.isEmpty()) {
                region = canvas;
            }
            _regionEditor->setImage(before);
            // A frame change does not reset the region or the editor zoom.
            if (_sourceSize != oldSize || region != retained) {
                _regionEditor->setSelRect(region.x(), region.y(),
                                          region.width(), region.height());
            }
            _regionEditor->show();
        }
    }

    const auto size = before.size()
                          .scaled(QSize(360, 210), Qt::KeepAspectRatio)
                          .expandedTo(QSize(1, 1));
    _preview =
        before.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    _previewScale = qMin(double(size.width()) / before.width(),
                         double(size.height()) / before.height());
    if (!other.isNull()) {
        _other =
            other.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    updatePreview();
}

void GifEffectDialog::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (_regionEditor) {
        QTimer::singleShot(0, _regionEditor,
                           [this] { _regionEditor->fitInEditorView(); });
    }
}

void GifEffectDialog::finishRegionSelection(bool accepted) {
    if (accepted) {
        emit applyRequested();
    } else {
        emit cancelRequested();
    }
}

GifFrameEffects::Settings GifEffectDialog::settings() const {
    GifFrameEffects::Settings result{_kind};
    result.color = _color;
    result.composite = _ui->composite->isChecked();
    result.allFrames = _ui->allFrames->isChecked();
    const int primary = _ui->primary->value();
    const int secondary = _ui->secondary->value();
    result.pixels = primary;
    switch (_kind) {
    case Kind::Pixelate:
    case Kind::Blur:
        if (_regionEditor) {
            result.region = _regionEditor->selRect().toRect();
        }
        break;
    case Kind::Watermark:
        result.watermark = _watermark;
        result.sizePercent = primary;
        result.opacity = secondary;
        result.anchor = Anchor(_ui->position->currentData().toInt());
        break;
    case Kind::Title:
        result.title = _ui->text->toPlainText().trimmed();
        result.delayMs = secondary;
        break;
    case Kind::Progress:
        result.anchor = Anchor(_ui->position->currentData().toInt());
        break;
    case Kind::Fade:
    case Kind::Slide:
        result.steps = primary;
        result.delayMs = secondary;
        result.direction = Direction(_ui->position->currentData().toInt());
        break;
    case Kind::SmoothLoop:
        result.minimumFrames = primary;
        result.similarityPercent = secondary;
        break;
    case Kind::Border:
    case Kind::Shadow:
        break;
    }
    return result;
}

bool GifEffectDialog::hasValidSettings() const {
    if (_scopeSet && (_preview.isNull() ||
                      (_ui->allFrames->isChecked()
                           ? _totalFrames == 0
                           : _selectedFrames == 0 && !_hasCurrentFrame))) {
        return false;
    }
    if (_kind == Kind::Watermark && _watermark.isNull()) {
        return false;
    }
    if (_kind == Kind::Title && _ui->text->toPlainText().trimmed().isEmpty()) {
        return false;
    }
    if (_regionEditor && _regionEditor->selRect().isEmpty()) {
        return false;
    }
    return !_ui->form->isRowVisible(_ui->colorRow) ||
           SidebarForm::hexColor(_ui->color->currentText()).isValid();
}

void GifEffectDialog::updatePreview() {
    emit configurationChanged();
    if (_preview.isNull()) {
        return;
    }

    auto options = settings();
    options.pixels = qMax(1, qRound(options.pixels * _previewScale));
    if (_regionEditor) {
        const auto sx = double(_preview.width()) / _sourceSize.width();
        const auto sy = double(_preview.height()) / _sourceSize.height();
        const auto region = _regionEditor->selRect();
        options.region = QRectF(region.x() * sx, region.y() * sy,
                                region.width() * sx, region.height() * sy)
                             .toAlignedRect();
    }
    const auto preview =
        _kind == Kind::Slide || _kind == Kind::Fade
            ? GifFrameEffects::transition(_preview, _other, options, 0.5)
            : GifFrameEffects::apply(_preview, options, _progress);
    _ui->preview->setPixmap(QPixmap::fromImage(preview));
}
