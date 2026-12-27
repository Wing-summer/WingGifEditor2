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

#include "mainwindow.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <optional>

#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QLayout>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QStatusBar>

#include "QWingRibbon/ribbontabcontent.h"

#include "class/application/appmanager.h"
#include "class/file/clipboardhelper.h"
#include "class/file/giffile.h"
#include "class/file/gifwriter.h"
#include "class/settings/languagemanager.h"
#include "class/settings/settingmanager.h"
#include "class/util/qkeysequences.h"
#include "class/util/waitingloop.h"
#include "command/cropimagecommand.h"
#include "command/delayframecommand.h"
#include "command/delframedircommand.h"
#include "command/flipframecommand.h"
#include "command/insertframecommand.h"
#include "command/moveframecommand.h"
#include "command/reduceframecommand.h"
#include "command/removeframecommand.h"
#include "command/replaceframecommand.h"
#include "command/reverseframecommand.h"
#include "command/rotateframecommand.h"
#include "command/scaleframecommand.h"
#include "control/common/toast.h"
#include "control/editor/actionsidebar.h"
#include "control/editor/gifcontentgallery.h"
#include "control/editor/sidebarform.h"
#include "define.h"
#include "dialog/aboutsoftwaredialog.h"
#include "dialog/framefitdialog.h"
#include "dialog/newdialog.h"
#include "model/gifcontentmodel.h"
#include "settings/editorsettingdialog.h"

constexpr auto EMPTY_FUNC = [] {};

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    this->setUpdatesEnabled(false);

    // recent file manager init
    m_recentMenu = new QMenu(this);
    m_recentmanager = new RecentFileManager(m_recentMenu);
    connect(
        m_recentmanager, &RecentFileManager::triggered, this,
        [=](const QString &info) { AppManager::instance()->openFile(info); });
    m_recentmanager->apply(this, SettingManager::instance().recentFiles());

    // build up UI
    buildUpRibbonBar();

    auto cw = new QWidget(this);
    cw->setSizePolicy(
        QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
    auto layout = new QVBoxLayout(cw);
    layout->setContentsMargins(1, 0, 1, 0);
    layout->setSpacing(0);
    layout->addWidget(q_check_ptr(m_ribbon));

    _splitter = new QSplitter(this);
    _splitter->setOrientation(Qt::Vertical);

    _editor = new GifEditor(QImage(NAMEICONRES("icon")), this);
    connect(_editor, &GifEditor::drawingFinishRequested, this,
            &MainWindow::finishDrawing);
    connect(_editor, &GifEditor::drawingStopped, this,
            &MainWindow::onDrawingStopped);
    _splitter->addWidget(_editor);
    _gallery = new GifContentGallery(this);
    _gallery->setContextMenuPolicy(Qt::CustomContextMenu);
    _splitter->addWidget(_gallery);

    _model = new GifContentModel(_gallery);
    connect(_model, &GifContentModel::frameWriteFailed, this, [this] {
        Toast::toast(this, NAMEICONRES("info"),
                     tr("Could not store the edited frames."));
    });
    _model->setLinkedListView(_gallery);
    _model->setLinkedEditor(_editor);
    _editor->bindDocument(_model, &undo);
    connect(_model, &GifContentModel::layersChanged, this,
            &MainWindow::updateLayerPreview);
    connect(_editor, &GifEditor::layerSelectionChanged, this,
            &MainWindow::syncLayerSelection);
    connect(
        _editor, &GifEditor::textEditingStarted, this,
        [this] {
            if (!_layers && !_textFormatPage && _editor->editingText()) {
                showDrawingTextFormat();
            }
        },
        Qt::QueuedConnection);
    connect(_editor, &GifEditor::historyRequested, this,
            &MainWindow::drawingHistory);
    connect(_model, &GifContentModel::sigUpdateUIProcess, this,
            [] { qApp->processEvents(QEventLoop::ExcludeUserInputEvents); });
    _gallery->setSelectionMode(QAbstractItemView::ExtendedSelection);
    _gallery->setMaximumHeight(300);

    auto workspace = new QSplitter(Qt::Horizontal, cw);
    workspace->addWidget(_splitter);
    _actionSidebar = new ActionSidebar(workspace);
    workspace->addWidget(_actionSidebar);
    workspace->setChildrenCollapsible(false);
    workspace->setStretchFactor(0, 1);
    workspace->setStretchFactor(1, 0);
    _actionSidebar->hide();
    connect(_gallery->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this] {
                updateDrawingPreview();
                _actionSidebar->setFrameCounts(getSelectedIndices().size(),
                                               _model->frameCount());
            });
    connect(_model, &QAbstractItemModel::modelAboutToBeReset, this,
            &MainWindow::finishDrawing);
    connect(_model, &QAbstractItemModel::rowsAboutToBeRemoved, this,
            &MainWindow::finishDrawing);
    connect(_model, &QAbstractItemModel::rowsAboutToBeInserted, this,
            &MainWindow::finishDrawing);
    connect(_model, &QAbstractItemModel::rowsAboutToBeMoved, this,
            &MainWindow::finishDrawing);
    connect(_model, &QAbstractItemModel::modelAboutToBeReset, _actionSidebar,
            &ActionSidebar::dismiss);
    connect(&undo, &QUndoStack::indexChanged, this,
            &MainWindow::onHistoryChanged);
    const auto applyDelay = [this](int value, bool allFrames,
                                   bool proportional) {
        if (_model->frameCount() == 0) {
            return;
        }
        auto indices = allFrames ? QVector<int>{} : getSelectedIndices();
        // An empty index list means all frames to the existing commands.
        if (!allFrames && indices.isEmpty()) {
            return;
        }
        if (proportional) {
            undo.push(new DelayScaleCommand(_model, indices, value));
        } else {
            undo.push(new DelayFrameCommand(_model, indices, value));
        }
    };
    connect(_actionSidebar, &ActionSidebar::delayRequested, this,
            [applyDelay](int value, bool allFrames) {
                applyDelay(value, allFrames, false);
            });
    connect(_actionSidebar, &ActionSidebar::delayScaleRequested, this,
            [applyDelay](int value, bool allFrames) {
                applyDelay(value, allFrames, true);
            });
    connect(_actionSidebar, &ActionSidebar::reduceRequested, this,
            [this](int begin, int end, int period) {
                if (begin < 0 || end >= _model->frameCount() || period < 2 ||
                    end - begin + 1 < period) {
                    return;
                }
                undo.push(
                    new ReduceFrameCommand(_model, begin, end, period - 1));
                updateGifMessage();
            });
    connect(_actionSidebar, &ActionSidebar::scaleRequested, this,
            [this](const QSize &size, bool objects) {
                if (_model->frameCount() == 0 || size == _model->frameSize()) {
                    return;
                }
                undo.push(new ScaleFrameCommand(_model, size.width(),
                                                size.height(), objects));
            });
    connect(_gallery->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, &MainWindow::onCurrentFrameChanged);
    connect(_model, &QAbstractListModel::rowsInserted, this,
            &MainWindow::updateGifMessage);
    connect(_model, &QAbstractListModel::rowsRemoved, this,
            &MainWindow::updateGifMessage);
    connect(_model, &QAbstractListModel::rowsMoved, this,
            &MainWindow::updateGifMessage);

    auto ldata = SettingManager::instance().editorLayout();
    if (!ldata.isEmpty()) {
        _splitter->restoreState(ldata);
    }
    layout->addWidget(workspace, 1);

    m_status = new QStatusBar(this);

    _status = new QLabel(this);
    m_status->addPermanentWidget(_status);

    auto separator = new QFrame(this);
    separator->setFrameShape(QFrame::VLine);
    separator->setFrameShadow(QFrame::Sunken);
    m_status->addPermanentWidget(separator);

    // init statusbar
    loadCacheIcon();
    auto disableStyle = QStringLiteral("border:none;background:transparent;");

    m_iBatch = new QToolButton(m_status);
    m_iBatch->setIcon(ICONRES("batch"));
    m_iBatch->setToolTip(tr("Global Actions"));
    m_iBatch->setStyleSheet(disableStyle);
    m_iBatch->setEnabled(false);
    m_status->addPermanentWidget(m_iBatch);

    m_iSaved = new QToolButton(m_status);
    m_iSaved->setIcon(_infoSaved);
    m_iSaved->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_iSaved->setToolTip(tr("Save changes?"));
    m_iSaved->setStyleSheet(disableStyle);

    m_status->addPermanentWidget(m_iSaved);

    layout->addWidget(m_status);

    setCentralWidget(cw);

    _player = new PlayGifManager(this);
    _player->setTickIntervals([this](qsizetype index) -> int {
        if (index < 0 || index >= _model->frameCount()) {
            return -1;
        }
        return _model->delay(index);
    });
    connect(_player, &PlayGifManager::tick, this, [=](int index) {
        if (!_editor->drawingActive()) {
            _gallery->setCurrentIndex(_model->index(index));
        }
    });
    connect(_player, &PlayGifManager::playStateChanged, this,
            &MainWindow::updatePlayState);

    _playShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    _playShortcut->setContext(Qt::ShortcutContext::WindowShortcut);
    connect(_playShortcut, &QShortcut::activated, this, [this] {
        if (_curfilename.isEmpty()) {
            return;
        }
        if (_player->isPlaying()) {
            on_stop();
        } else {
            on_play();
        }
    });

    connect(&undo, &QUndoStack::canUndoChanged, _btnUndoAction,
            &QToolButton::setEnabled);
    connect(&undo, &QUndoStack::canRedoChanged, _btnRedoAction,
            &QToolButton::setEnabled);
    connect(&undo, &QUndoStack::cleanChanged, this,
            [=](bool clean) { this->setSaved(clean && !isNewGif()); });

    connect(_editor, &GifEditor::selRectChanged, this,
            [this](const QRectF &rect) {
                if (_editor->isCuttingMode()) {
                    _actionSidebar->setCropRect(rect.toRect());
                }
            });
    connect(_actionSidebar, &ActionSidebar::cropRectChanged, this,
            [this](const QRect &rect) {
                if (_editor->isCuttingMode()) {
                    _editor->setSelRect(rect.x(), rect.y(), rect.width(),
                                        rect.height());
                }
            });
    connect(_actionSidebar, &ActionSidebar::dismissed, this, [this] {
        _layers = nullptr;
        _textFormatPage = nullptr;
        if (_editor->isCuttingMode()) {
            _editor->setCropMode(false);
        }
    });
    connect(_editor, &GifEditor::cropFinished, this, [this](bool finished) {
        if (finished) {
            _actionSidebar->applyCropSelection();
        } else {
            _actionSidebar->dismiss();
        }
    });
    connect(_actionSidebar, &ActionSidebar::cropRequested, this,
            [this](const QRect &rect) {
                const QRect bounds(QPoint{}, _model->frameSize());
                if (rect.isValid() && bounds.contains(rect) && bounds != rect) {
                    undo.push(new CropImageCommand(_model, rect));
                }
            });

    // note: this signal is customed and the QPoint is global
    connect(
        _editor, &GifEditor::customContextMenuRequested, this,
        [=](const QPoint &gp) {
            if (_model->frameCount() <= 0 || _player->isPlaying()) {
                return;
            }
            auto shortcuts = QKeySequences::instance();
            QMenu menu;
            menu.addAction(ICONRES(QStringLiteral("reverse")), tr("Reverse"),
                           shortcuts.keySequence(QKeySequences::Key::REV_ALL),
                           this, &MainWindow::on_reverse);
            menu.addAction(ICONRES(QStringLiteral("setdelay")), tr("Set Delay"),
                           shortcuts.keySequence(QKeySequences::Key::SET_DELAY),
                           this, &MainWindow::on_setdelay);
            menu.addAction(ICONRES(QStringLiteral("scale")), tr("Scale GIF"),
                           shortcuts.keySequence(QKeySequences::Key::SCALE_PIC),
                           this, &MainWindow::on_scalepic);
            menu.addAction(ICONRES(QStringLiteral("cutpic")), tr("Crop GIF"),
                           shortcuts.keySequence(QKeySequences::Key::CUT_PIC),
                           this, &MainWindow::on_crop);
            menu.addSeparator();
            menu.addAction(
                ICONRES(QStringLiteral("rml")), tr("Delete Frames Before"),
                shortcuts.keySequence(QKeySequences::Key::DEL_BEFORE), this,
                &MainWindow::on_delbefore);
            menu.addAction(ICONRES(QStringLiteral("rmr")),
                           tr("Delete Frames After"),
                           shortcuts.keySequence(QKeySequences::Key::DEL_AFTER),
                           this, &MainWindow::on_delafter);
            menu.addSeparator();
            menu.addAction(ICONRES(QStringLiteral("fliph")),
                           tr("Flip Horizontal"), this, &MainWindow::on_fliph);
            menu.addAction(ICONRES(QStringLiteral("flipv")),
                           tr("Flip Vertical"), this, &MainWindow::on_flipv);
            menu.addAction(ICONRES(QStringLiteral("rotatel")),
                           tr("Rotate Counterclockwise"), this,
                           &MainWindow::on_clockwise);
            menu.addAction(ICONRES(QStringLiteral("rotater")),
                           tr("Rotate Clockwise"), this,
                           &MainWindow::on_anticlockwise);
            menu.exec(gp);
        });

    connect(
        _gallery, &GifContentGallery::customContextMenuRequested, this,
        [=](const QPoint &pos) {
            if (_model->frameCount() <= 0 || _player->isPlaying()) {
                return;
            }
            auto shortcuts = QKeySequences::instance();
            QMenu menu;
            menu.addAction(ICONRES(QStringLiteral("copy")), tr("Copy"),
                           QKeySequence::Copy, this, &MainWindow::on_copy);
            menu.addAction(ICONRES(QStringLiteral("paste")), tr("Paste"),
                           QKeySequence::Paste, this, &MainWindow::on_paste);
            menu.addAction(ICONRES(QStringLiteral("export")), tr("Export"),
                           shortcuts.keySequence(QKeySequences::Key::EXPORT),
                           this, &MainWindow::on_export);
            menu.exec(_gallery->mapToGlobal(pos));
        });

    setEditModeEnabled(false);

    setWindowTitle(tr("WingGifEditor2"));
    setWindowIcon(ICONRES("icon"));

    this->setUpdatesEnabled(true);

    // Don't call without QTimer::singleShot.
    // I don't know why it doesn't work with direct call.
    QTimer::singleShot(0, this, [this] {
        auto &set = SettingManager::instance();
        switch (set.defaultWinState()) {
        case Qt::WindowNoState:
            break;
        case Qt::WindowMinimized:
            this->showMinimized();
            break;
        case Qt::WindowActive:
        case Qt::WindowMaximized:
            this->showMaximized();
            break;
        case Qt::WindowFullScreen:
            this->showFullScreen();
            break;
        }
    });
}

MainWindow::~MainWindow() {}

void MainWindow::buildUpRibbonBar() {
    m_ribbon = new Ribbon(this);
    buildFilePage(m_ribbon->addTab(tr("File")));
    auto a = buildEditPage(m_ribbon->addTab(tr("Edit")));
    m_editStateWidgets << a;
    _playDisWidgets << a;
    _drawingPage = m_ribbon->addTab(tr("Drawing"));
    buildDrawingPage(_drawingPage);
    m_editStateWidgets << _drawingPage;
    _playDisWidgets << _drawingPage;
    connect(m_ribbon, &Ribbon::currentChanged, this,
            &MainWindow::onRibbonTabChanged);
    auto effects = m_ribbon->addTab(tr("Effects"));
    buildEffectsPage(effects);
    m_editStateWidgets << effects;
    _playDisWidgets << effects;
    m_editStateWidgets << buildViewPage(m_ribbon->addTab(tr("View")));
    _playDisWidgets << buildSettingPage(m_ribbon->addTab(tr("Settings")));
    _playDisWidgets << buildAboutPage(m_ribbon->addTab(tr("About")));
    connect(m_ribbon, &Ribbon::sigOnDragDropFiles, this,
            [this](const QStringList &files) {
                if (files.isEmpty()) {
                    return;
                }
                if (files.size() == 1) {
                    if (ensureSafeClose()) {
                        openGif(files.constFirst());
                    }
                    return;
                }
                auto page = new SidebarForm(this);
                auto choice = new QComboBox(page);
                choice->setSizeAdjustPolicy(
                    QComboBox::AdjustToMinimumContentsLengthWithIcon);
                choice->setMinimumContentsLength(18);
                for (const auto &file : files) {
                    choice->addItem(QFileInfo(file).fileName(), file);
                    choice->setItemData(choice->count() - 1, file,
                                        Qt::ToolTipRole);
                }
                page->rows()->addRow(tr("Choose a file to open"), choice);
                _actionSidebar->present(
                    tr("Choose File"), page,
                    [this, choice] {
                        const auto filename = choice->currentData().toString();
                        if (!filename.isEmpty() && ensureSafeClose()) {
                            openGif(filename);
                        }
                    },
                    tr("Open"));
            });
}

void MainWindow::updateTipMessage(const QString &msg) {
    _status->setText(msg);
    m_status->layout()->activate();
    _status->repaint();
}

void MainWindow::clearTipMessage() { _status->clear(); }

void MainWindow::on_new() {
    _player->stop();
    finishDrawing();

    struct PreparedGif {
        QSize canvas;
        FrameBatch frames;
    };

    auto prepared = std::make_shared<PreparedGif>();
    auto page = new NewDialog(this);
    connect(page, &NewDialog::draftChanged, page, [this, page] {
        _actionSidebar->setApplyLabel(page, page->createLabel());
        _actionSidebar->refreshApply();
    });
    _actionSidebar->present(
        tr("New GIF"), page,
        [this, prepared] {
            undo.clear();
            setAsNewGif();
            _model->resetDocument(prepared->canvas, prepared->frames);
            _gallery->setCurrentIndex(_model->index(0));
            _editor->fitOpenSize();
            setSaved(false);
            setEditModeEnabled(true);
            updateGifMessage();
        },
        page->createLabel(), [page] { return page->canCreate(); },
        [this, page, prepared] {
            const auto filenames = page->filenames();
            const auto size = page->canvasSize();
            const auto delay = page->frameDelay();
            const auto fit = page->fitMode();
            if (!ensureSafeClose()) {
                return false;
            }

            // An explicit fit mode keeps preparation on this page. Don't
            // replace the existing document until every frame is ready.
            prepared->frames.clear();
            prepareFrames(
                size, qMax(qsizetype(1), filenames.size()),
                [size, delay, filenames](qsizetype index) {
                    if (!filenames.isEmpty()) {
                        QImageReader reader(filenames.at(index));
                        reader.setAutoTransform(true);
                        return qMakePair(delay, reader.read());
                    }
                    QImage image(size, QImage::Format_RGB32);
                    if (!image.isNull()) {
                        image.fill(Qt::white);
                    }
                    return qMakePair(delay, image);
                },
                [prepared, size](FrameBatch frames, Qt::AspectRatioMode) {
                    prepared->canvas = size;
                    prepared->frames = std::move(frames);
                },
                fit);
            return !prepared->frames.isEmpty();
        });
}

void MainWindow::on_open() {
    _player->stop();
    if (!ensureSafeClose()) {
        return;
    }
    auto filename = QFileDialog::getOpenFileName(
        this, tr("Choose File"), _lastusedpath, "gif (*.gif)", nullptr,
        SettingManager::instance().fileDialogOptions());
    if (filename.isEmpty()) {
        return;
    }

    _lastusedpath = QFileInfo(filename).absolutePath();
    updateTipMessage(tr("Opening GIF..."));
    const auto clearStatus = qScopeGuard([this] { clearTipMessage(); });
    openGif(filename);
    updateGifMessage();
}

void MainWindow::on_save() {
    if (_model->frameCount() == 0) {
        return;
    }
    if (isNewGif() || _curfilename.isEmpty()) {
        showSaveOptions(true);
    } else {
        showSaveOptions(false);
    }
}

void MainWindow::on_saveas() {
    if (_model->frameCount() != 0) {
        showSaveOptions(true);
    }
}

void MainWindow::showSaveOptions(bool saveAs) {
    _player->stop();
    auto page = new SidebarForm(this);
    page->setObjectName(QStringLiteral("actionSavePage"));
    auto loop = page->spin(tr("Loop"), QStringLiteral("actionSaveLoop"), 0,
                           std::numeric_limits<quint16>::max(), _saveLoop);
    page->note(tr("A loop value of 0 means infinite playback"));
    auto includeComment = new QCheckBox(tr("Include comment"), page);
    auto comment = new QLineEdit(_model->comment(), page);
    comment->setObjectName(QStringLiteral("actionSaveComment"));
    comment->setPlaceholderText(tr("Comment"));
    includeComment->setChecked(!comment->text().isEmpty());
    comment->setEnabled(includeComment->isChecked());
    connect(includeComment, &QCheckBox::toggled, comment,
            &QLineEdit::setEnabled);
    page->rows()->addRow(includeComment);
    page->rows()->addRow(comment);

    _actionSidebar->present(
        saveAs ? tr("Save GIF As") : tr("Save GIF"), page,
        [this, saveAs, loop, comment, includeComment] {
            auto text =
                includeComment->isChecked() ? comment->text() : QString{};
            const auto loopCount = static_cast<unsigned int>(loop->value());
            auto filename = _curfilename;
            if (saveAs) {
                filename = QFileDialog::getSaveFileName(
                    this, tr("Choose a save path"), _lastusedpath,
                    QStringLiteral("GIF (*.gif)"), nullptr,
                    SettingManager::instance().fileDialogOptions());
                if (filename.isEmpty()) {
                    return;
                }
            }
            if (!writeGif(filename, text, loopCount)) {
                QMessageBox::critical(this, qAppName(), tr("Save failed"));
                return;
            }
            _saveLoop = loopCount;
            _model->setComment(text);
            if (saveAs) {
                _curfilename = filename;
                _lastusedpath = QFileInfo(filename).absolutePath();
                m_recentmanager->addRecentFile(filename);
            }
            undo.setClean();
            setSaved(true);
            updateGifMessage();
            Toast::toast(this, NAMEICONRES("save"), tr("Saved successfully"));
        },
        saveAs ? tr("Choose a save path") : tr("Save"));
}

void MainWindow::on_export() {
    if (_model->frameCount() == 0) {
        return;
    }
    _player->stop();
    auto page = new SidebarForm(this);
    page->setObjectName(QStringLiteral("actionExportPage"));
    auto scope = new QComboBox(page);
    scope->setObjectName(QStringLiteral("actionExportScope"));
    scope->addItems({tr("Selected frames"), tr("All frames")});
    scope->setCurrentIndex(isGLobalOp() ? 1 : 0);
    const auto refreshScope = [this, scope] {
        scope->setItemText(
            0, tr("Selected frames (%1)").arg(getSelectedIndices().size()));
        scope->setItemText(1, tr("All frames (%1)").arg(_model->frameCount()));
        _actionSidebar->refreshApply();
    };
    connect(_gallery->selectionModel(), &QItemSelectionModel::selectionChanged,
            page, refreshScope);
    connect(scope, &QComboBox::currentIndexChanged, page,
            [this] { _actionSidebar->refreshApply(); });
    page->rows()->addRow(tr("Apply to"), scope);

    auto format = new QComboBox(page);
    format->setObjectName(QStringLiteral("actionExportFormat"));
    format->addItems({QStringLiteral("PNG"), QStringLiteral("JPG"),
                      QStringLiteral("TIFF"), QStringLiteral("WEBP")});
    page->rows()->addRow(tr("Format"), format);
    auto folder = new QLineEdit(QDir::homePath(), page);
    folder->setObjectName(QStringLiteral("actionExportFolder"));
    const auto pictures =
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (!_lastusedpath.isEmpty()) {
        folder->setText(_lastusedpath);
    } else if (!pictures.isEmpty() && QDir(pictures).exists()) {
        folder->setText(pictures);
    }
    auto browse = new QPushButton(tr("Choose Folder"), page);
    connect(browse, &QPushButton::clicked, page, [this, folder] {
        const auto path = QFileDialog::getExistingDirectory(
            this, tr("Choose Folder"), folder->text(),
            SettingManager::instance().fileDialogOptions(
                QFileDialog::ShowDirsOnly));
        if (!path.isEmpty()) {
            folder->setText(path);
        }
    });
    connect(folder, &QLineEdit::textChanged, page,
            [this] { _actionSidebar->refreshApply(); });
    page->rows()->addRow(tr("Folder"), folder);
    page->rows()->addRow(browse);
    refreshScope();
    _actionSidebar->present(
        tr("Export Frames"), page,
        [this, scope, format, folder] {
            const auto indices = scope->currentIndex() == 1
                                     ? getAllFrameIndices()
                                     : getSelectedIndices();
            const auto ext = format->currentText().toLower().toLatin1();
            const auto path = folder->text().trimmed();
            QDir dir(path);
            if (indices.isEmpty() || path.isEmpty() || !dir.exists()) {
                return;
            }
            const auto conflicting = std::any_of(
                indices.cbegin(), indices.cend(), [&dir, &ext](int i) {
                    return dir.exists(QStringLiteral("%1.%2").arg(i).arg(
                        QString::fromLatin1(ext)));
                });
            if (conflicting &&
                QMessageBox::question(
                    this, tr("Export Frames"),
                    tr("Replace existing files with the same names?")) !=
                    QMessageBox::Yes) {
                return;
            }
            if (exportGifFrames(path, ext.constData(), indices)) {
                Toast::toast(this, NAMEICONRES("saveas"),
                             tr("Exported successfully"));
            } else {
                Toast::toast(this, NAMEICONRES("saveas"), tr("Export failed"));
            }
        },
        tr("Export"),
        [this, scope, folder] {
            const auto path = folder->text().trimmed();
            return !path.isEmpty() && QDir(path).exists() &&
                   (scope->currentIndex() == 1 ||
                    !getSelectedIndices().isEmpty());
        });
}

void MainWindow::showFileInfo() {
    if (_model->frameCount() == 0) {
        return;
    }
    auto page = new SidebarForm(this);
    auto row = [page](const QString &label, const QString &value) {
        auto text = new QLabel(page);
        text->setTextFormat(Qt::PlainText);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->setWordWrap(true);
        text->setText(value);
        page->rows()->addRow(label, text);
    };
    const QFileInfo file(_curfilename);
    const auto size = _model->frameSize();
    row(tr("File Name:"), isNewGif() ? tr("Untitled") : file.fileName());
    row(tr("Size:"),
        QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()));
    row(tr("Comment:"), _model->comment());
    if (!isNewGif() && file.isFile()) {
        row(tr("File Path:"), file.absoluteFilePath());
        row(tr("File Size:"), Utilities::processBytesCount(file.size()));
        row(tr("Creation Time:"),
            QLocale().toString(file.birthTime(), QLocale::ShortFormat));
        row(tr("Access Time:"),
            QLocale().toString(file.lastRead(), QLocale::ShortFormat));
        row(tr("Modification Time:"),
            QLocale().toString(file.lastModified(), QLocale::ShortFormat));
    }
    _actionSidebar->present(tr("File Info"), page);
}

void MainWindow::on_close() {
    _player->stop();
    if (ensureSafeClose()) {
        _editor->stopDrawing();
        _editor->setImage(QImage(NAMEICONRES(QStringLiteral("icon"))));
        _model->clearData();
        _curfilename.clear();
        undo.clear();
        updateGifMessage();
        _editor->fitOpenSize();
        setEditModeEnabled(false);
    }
}

void MainWindow::onHistoryChanged() {
    if (!_editor->drawingActive()) {
        _actionSidebar->dismiss();
    }
}

void MainWindow::on_undo() {
    _player->stop();
    undo.undo();
}

void MainWindow::on_redo() {
    _player->stop();
    undo.redo();
}

void MainWindow::on_copy() {
    _player->stop();
    auto sels = _gallery->selectionModel()->selectedRows();
    QVector<QSharedPointer<GifFrame>> sel;
    for (auto &i : sels) {
        auto index = i.row();
        sel.append(_model->frame(index));
    }
    if (ClipBoardHelper::setImageFrames(sel, _model->layers())) {
        Toast::toast(this, NAMEICONRES(QStringLiteral("copy")),
                     tr("Data copied to clipboard!"));
    } else {
        Toast::toast(this, NAMEICONRES(QStringLiteral("copy")),
                     tr("Copy to clipboard failed due to size limits!"));
    }
}

void MainWindow::on_cut() {
    _player->stop();
    auto sels = getSelectedIndices();
    if (sels.size() == _model->frameCount()) {
        Toast::toast(this, NAMEICONRES(QStringLiteral("cut")),
                     tr("At least one frame must be kept"));
        return;
    }
    QVector<int> indices;
    QVector<QSharedPointer<GifFrame>> sel;
    for (auto &index : sels) {
        indices.append(index);
        sel.append(_model->frame(index));
    }
    if (!ClipBoardHelper::setImageFrames(sel, _model->layers())) {
        Toast::toast(this, NAMEICONRES(QStringLiteral("cut")),
                     tr("Cut to clipboard failed due to size limits!"));
        return;
    }
    undo.push(new RemoveFrameCommand(_model, indices));
    Toast::toast(this, NAMEICONRES(QStringLiteral("cut")),
                 tr("Data cut to clipboard!"));
}

void MainWindow::on_paste() {
    _player->stop();
    auto pos = _gallery->currentIndex().row() + 1;
    QVector<QSharedPointer<GifFrame>> imgs;
    GifLayers layers;
    ClipBoardHelper::getImageFrames(imgs, layers);
    insertFrames(pos, imgs, {}, layers);
}

void MainWindow::on_del() {
    _player->stop();
    auto sels = getSelectedIndices();
    if (sels.size() == _model->frameCount()) {
        Toast::toast(this, NAMEICONRES(QStringLiteral("cut")),
                     tr("At least one frame must be kept"));
        return;
    }
    undo.push(new RemoveFrameCommand(_model, sels));
}

void MainWindow::on_selall() {
    _player->stop();
    _gallery->selectAll();
}

void MainWindow::on_selreverse() {
    _player->stop();
    auto len = _model->frameCount();
    for (auto i = 0; i < len; i++) {
        auto sel = _gallery->selectionModel();
        auto index = _model->index(i);
        sel->select(index, QItemSelectionModel::Toggle);
    }
}

void MainWindow::on_desel() {
    _player->stop();
    _gallery->clearSelection();
}

void MainWindow::on_goto() {
    const auto count = _model->frameCount();
    if (count == 0) {
        return;
    }
    _player->stop();
    auto page = new SidebarForm(this);
    auto target =
        page->spin(tr("Frame"), QStringLiteral("actionGotoFrame"), 1,
                   static_cast<int>(count), _gallery->currentIndex().row() + 1);
    _actionSidebar->present(
        tr("Go To"), page,
        [this, target] {
            const auto targetIndex = _model->index(target->value() - 1);
            if (targetIndex.isValid()) {
                _gallery->clearSelection();
                _gallery->setCurrentIndex(targetIndex);
            }
        },
        tr("Go To"));
}

void MainWindow::on_beginframe() {
    _player->stop();
    _gallery->clearSelection();
    _gallery->setCurrentIndex(_model->index(0));
}

void MainWindow::on_last() {
    _player->stop();
    auto index = _gallery->currentIndex();
    if (index.row() == 0) {
        index = _model->index(_model->frameCount() - 1);
    } else {
        index = _model->index(index.row() - 1);
    }
    _gallery->clearSelection();
    _gallery->setCurrentIndex(index);
}

void MainWindow::on_play() {
    _actionSidebar->dismiss();
    _editor->stopDrawing();
    _player->play(_gallery->currentIndex().row());
}

void MainWindow::on_stop() { _player->stop(); }

void MainWindow::on_next() {
    _player->stop();
    auto index = _gallery->currentIndex();
    if (index.row() >= _model->frameCount() - 1) {
        index = _model->index(0);
    } else {
        index = _model->index(index.row() + 1);
    }
    _gallery->setCurrentIndex(index);
}

void MainWindow::on_endframe() {
    _player->stop();
    _gallery->setCurrentIndex(_model->index(_model->frameCount() - 1));
}

void MainWindow::on_decreaseframe() {
    const auto count = _model->frameCount();
    if (count < 2 || !_editModeEnabled) {
        return;
    }
    _player->stop();
    finishDrawing();
    _actionSidebar->dismiss();
    _actionSidebar->showReduce(static_cast<int>(count));
}

void MainWindow::on_delbefore() {
    _player->stop();
    auto pos = _gallery->currentIndex().row();
    undo.push(new DelFrameDirCommand(_model, pos, DelDirection::Before));
}

void MainWindow::on_delafter() {
    _player->stop();
    auto pos = _gallery->currentIndex().row();
    undo.push(new DelFrameDirCommand(_model, pos, DelDirection::After));
}

void MainWindow::on_reverse() {
    _player->stop();

    int start, end;
    if (isGLobalOp()) {
        start = 0;
        end = -1;
    } else {
        auto rs = getSelectedIndices();
        if (rs.isEmpty()) {
            return;
        }
        std::sort(rs.begin(), rs.end());

        start = rs.first();
        end = start;
        if (rs.size() == 1) {
            start = 0;
            end = -1;
        } else {
            auto total = rs.size();
            for (qsizetype i = 1; i < total; ++i) {
                auto l = rs.at(i - 1);
                auto r = rs.at(i);
                if (l + 1 != r) {
                    return;
                }
                end = r;
            }
            end++;
        }
    }

    undo.push(new ReverseFrameCommand(_model, start, end));
}

void MainWindow::on_moveleft() {
    _player->stop();

    auto sels = _gallery->selectionModel()->selectedRows();
    QVector<int> indices;
    for (auto &item : sels) {
        auto index = item.row();
        if (index == 0) {
            return;
        }
        indices.append(index);
    }

    undo.push(new MoveFrameCommand(
        _model, GifContentModel::MoveFrameDirection::Left, indices));
}

void MainWindow::on_moveright() {
    _player->stop();

    auto sels = _gallery->selectionModel()->selectedRows();
    QVector<int> indices;
    for (auto &item : sels) {
        auto index = item.row();
        if (index == _model->frameCount() - 1) {
            return;
        }
        indices.append(index);
    }

    undo.push(new MoveFrameCommand(
        _model, GifContentModel::MoveFrameDirection::Right, indices));
}

void MainWindow::on_createreverse() {
    const auto count = _model->frameCount();
    if (count == 0) {
        return;
    }
    _player->stop();
    auto page = new SidebarForm(this);
    auto first =
        page->spin(tr("First frame"), QStringLiteral("actionReverseFirst"), 1,
                   static_cast<int>(count), 1);
    auto last =
        page->spin(tr("Last frame"), QStringLiteral("actionReverseLast"), 1,
                   static_cast<int>(count), static_cast<int>(count));
    auto status = page->note({});
    const auto update = [this, first, last, status] {
        const int total = last->value() - first->value() + 1;
        if (total < 1) {
            status->setText(
                tr("The end frame must not precede the start frame."));
        } else if (total > FRAME_COUNT_LIMIT - _model->frameCount()) {
            status->setText(tr("Too many GIF frames."));
        } else {
            status->clear();
        }
        _actionSidebar->refreshApply();
    };
    connect(first, &QSpinBox::valueChanged, page, update);
    connect(last, &QSpinBox::valueChanged, page, update);
    update();
    _actionSidebar->present(
        tr("Create Reverse Animation"), page,
        [this, first, last] {
            const auto begin = first->value() - 1;
            const auto end = last->value() - 1;
            FrameBatch frames;
            frames.reserve(end - begin + 1);
            QHash<quint64, quint64> mapping;
            for (int i = end; i >= begin; --i) {
                auto source = _model->frame(i);
                auto copy = source->duplicate();
                mapping.insert(source->id(), copy->id());
                frames.append(copy);
            }
            insertFrames(end + 1, frames, {},
                         LayerStack::copy(_model->layers(), mapping));
        },
        {},
        [this, first, last] {
            const int total = last->value() - first->value() + 1;
            return total > 0 &&
                   total <= FRAME_COUNT_LIMIT - _model->frameCount();
        });
}

void MainWindow::on_setdelay() {
    const auto count = _model->frameCount();
    if (count == 0 || !_editModeEnabled) {
        return;
    }

    _player->stop();
    finishDrawing();
    _actionSidebar->dismiss();
    const auto indices = getSelectedIndices();
    const bool allFrames = isGLobalOp();
    const auto first =
        allFrames || indices.isEmpty() ? 0 : indices.constFirst();
    const auto current = _gallery->currentIndex().row();
    const auto initial =
        !allFrames && indices.contains(current) ? current : first;
    _actionSidebar->setFrameCounts(indices.size(), count);
    _actionSidebar->showDelay(_model->delay(initial), allFrames);
}

void MainWindow::on_scaledelay() {
    const auto count = _model->frameCount();
    if (count == 0 || !_editModeEnabled) {
        return;
    }
    _player->stop();
    finishDrawing();
    _actionSidebar->dismiss();
    _actionSidebar->setFrameCounts(getSelectedIndices().size(), count);
    _actionSidebar->showDelay(100, isGLobalOp(), true);
}

void MainWindow::on_insertblank() {
    _player->stop();
    const auto size = _model->frameSize();
    if (size.isEmpty()) {
        return;
    }
    if (_model->frameCount() >= FRAME_COUNT_LIMIT) {
        QMessageBox::warning(this, qAppName(), tr("Too many GIF frames."));
        return;
    }
    const auto pos = _gallery->currentIndex().row() + 1;
    showFrameDelay(tr("Insert Blank Frame"), [this, size, pos](int delay) {
        QImage image(size, QImage::Format_RGB32);
        if (!image.isNull()) {
            image.fill(Qt::white);
        }
        auto frame = _model->generateFrame(image, delay);
        if (!frame) {
            QMessageBox::warning(this, qAppName(),
                                 tr("Could not store the edited frames."));
            return;
        }
        insertFrames(pos, {frame});
    });
}

void MainWindow::on_insertpic() {
    _player->stop();
    const auto filenames = QFileDialog::getOpenFileNames(
        this, tr("Choose File"), _lastusedpath,
        tr("Images (*.jpg *.tiff *.png)"), nullptr,
        SettingManager::instance().fileDialogOptions());
    if (filenames.isEmpty()) {
        return;
    }
    _lastusedpath = QFileInfo(filenames.first()).absolutePath();
    if (filenames.size() > FRAME_COUNT_LIMIT - _model->frameCount()) {
        QMessageBox::warning(this, qAppName(), tr("Too many GIF frames."));
        return;
    }
    const auto pos = _gallery->currentIndex().row() + 1;
    showFrameDelay(tr("Insert Images"), [this, filenames, pos](int delay) {
        prepareFrames(
            _model->frameSize(), filenames.size(),
            [filenames, delay](qsizetype i) {
                return qMakePair(delay, QImage(filenames.at(i)));
            },
            [this, pos](FrameBatch frames, Qt::AspectRatioMode) {
                undo.push(new InsertFrameCommand(_model, pos, frames));
                Toast::toast(this, NAMEICONRES("picture"),
                             tr("Image sequence inserted successfully"));
            });
    });
}

void MainWindow::on_merge() {
    _player->stop();
    const auto filenames = QFileDialog::getOpenFileNames(
        this, tr("Choose File"), _lastusedpath, "gif (*.gif)", nullptr,
        SettingManager::instance().fileDialogOptions());
    if (filenames.isEmpty()) {
        return;
    }
    _lastusedpath = QFileInfo(filenames.first()).absolutePath();

    FrameBatch frames;
    for (const auto &filename : filenames) {
        GifFile reader;
        if (reader.load(filename) != GifFile::ErrorCode::SUCCEEDED ||
            reader.frameCount() == 0) {
            QMessageBox::warning(this, qAppName(),
                                 tr("Could not read %1.").arg(filename));
            return;
        }
        if (reader.frameCount() >
            FRAME_COUNT_LIMIT - _model->frameCount() - frames.size()) {
            QMessageBox::warning(this, qAppName(), tr("Too many GIF frames."));
            return;
        }
        frames.append(reader.cbegin(), reader.cend());
    }

    insertFrames(_gallery->currentIndex().row() + 1, std::move(frames), [this] {
        Toast::toast(this, NAMEICONRES("gifs"),
                     tr("GIFs inserted successfully"));
    });
}

void MainWindow::on_scalepic() {
    if (_model->frameCount() == 0 || !_editModeEnabled) {
        return;
    }
    _player->stop();
    finishDrawing();
    _actionSidebar->dismiss();
    const auto current = _gallery->currentIndex();
    _actionSidebar->showScale(
        _model->frameSize(),
        _model->image(current.isValid() ? current.row() : 0));
}

void MainWindow::onCurrentFrameChanged(const QModelIndex &current) {
    if (_editor->drawingActive()) {
        updateDrawingPreview();
        return;
    }
    const auto image = _model->image(current.row());
    _editor->setImage(image);
    if (_actionSidebar->isScaleActive()) {
        _actionSidebar->setScalePreview(image);
    }
    updateEditStateWidgets();
    updateGifMessage();
}

void MainWindow::onRibbonTabChanged(int) {
    if (_editor && m_ribbon->currentWidget() != _drawingPage) {
        finishDrawing();
    }
    if (_actionSidebar) {
        _actionSidebar->dismiss();
    }
}

void MainWindow::on_crop() {
    const auto size = _model->frameSize();
    if (size.isEmpty() || !_editModeEnabled || _editor->isCuttingMode()) {
        return;
    }
    _player->stop();
    finishDrawing();
    _actionSidebar->dismiss();
    _editor->setSelRect(0, 0, size.width(), size.height());
    _editor->setCropMode(true);
    _actionSidebar->showCrop(size, _editor->selRect().toRect());
    _editor->setFocus();
}

void MainWindow::on_fliph() {
    _player->stop();
    undo.push(new FlipFrameCommand(
        _model, isGLobalOp() ? getAllFrameIndices() : getSelectedIndices(),
        Qt::Horizontal));
}

void MainWindow::on_flipv() {
    _player->stop();
    undo.push(new FlipFrameCommand(
        _model, isGLobalOp() ? getAllFrameIndices() : getSelectedIndices(),
        Qt::Vertical));
}

void MainWindow::on_clockwise() {
    _player->stop();
    undo.push(new RotateFrameCommand(_model, true));
}

void MainWindow::on_anticlockwise() {
    _player->stop();
    undo.push(new RotateFrameCommand(_model, false));
}

void MainWindow::on_fullscreen() { this->showFullScreen(); }

void MainWindow::on_about() { AboutSoftwareDialog(this).exec(); }

void MainWindow::on_sponsor() {
    // Github is not easy to access for Chinese people,
    // Gitee mirror instead
#if QT_VERSION > QT_VERSION_CHECK(6, 0, 0)
    if (LanguageManager::instance().defaultLocale().territory() ==
#else
    if (LanguageManager::instance().defaultLocale().country() ==
#endif
        QLocale::China) {
        QDesktopServices::openUrl(QUrl(QStringLiteral(
            "https://gitee.com/wing-cloud/WingGifEditor2#%E6%8D%90%E5%8A%A9")));
    } else {
        QDesktopServices::openUrl(
            QUrl(QStringLiteral("https://github.com/Wing-summer/"
                                "WingGifEditor2#%E6%8D%90%E5%8A%A9")));
    }
}

void MainWindow::on_wiki() {
    QDesktopServices::openUrl(QUrl(
        QStringLiteral("https://github.com/Wing-summer/WingGifEditor2/wiki")));
}

RibbonTabContent *MainWindow::buildFilePage(RibbonTabContent *tab) {
    auto shortcuts = QKeySequences::instance();

    {
        auto pannel = tab->addGroup(tr("Basic"));
        addPannelAction(pannel, QStringLiteral("new"), tr("New"),
                        &MainWindow::on_new);

        addPannelAction(pannel, QStringLiteral("open"), tr("Open"),
                        &MainWindow::on_open, QKeySequence::Open);

        addPannelAction(pannel, QStringLiteral("recent"), tr("Recent Files"),
                        EMPTY_FUNC, {}, m_recentMenu);
    }

    {
        auto pannel = tab->addGroup(tr("Save"));

        m_editStateWidgets << addPannelAction(pannel, QStringLiteral("save"),
                                              tr("Save"), &MainWindow::on_save,
                                              QKeySequence::Save);
        m_editStateWidgets << addPannelAction(
            pannel, QStringLiteral("saveas"), tr("Save As"),
            &MainWindow::on_saveas,
            shortcuts.keySequence(QKeySequences::Key::SAVE_AS));

        auto a =
            addPannelAction(pannel, QStringLiteral("export"), tr("Export"),
                            &MainWindow::on_export,
                            shortcuts.keySequence(QKeySequences::Key::EXPORT));
        m_editStateWidgets.append(a);
        _gTools.append(a);
        m_editStateWidgets << addPannelAction(pannel, QStringLiteral("info"),
                                              tr("File Info"),
                                              &MainWindow::showFileInfo);
        m_editStateWidgets << addPannelAction(pannel, QStringLiteral("close"),
                                              tr("Close"),
                                              &MainWindow::on_close);
    }

    return tab;
}

RibbonTabContent *MainWindow::buildEditPage(RibbonTabContent *tab) {
    auto shortcuts = QKeySequences::instance();
    {
        auto pannel = tab->addGroup(tr("General"));
        auto a = addPannelAction(pannel, QStringLiteral("undo"), tr("Undo"),
                                 &MainWindow::on_undo, QKeySequence::Undo);
        a->setEnabled(false);
        _btnUndoAction = a;

        a = addPannelAction(pannel, QStringLiteral("redo"), tr("Redo"),
                            &MainWindow::on_redo,
                            shortcuts.keySequence(QKeySequences::Key::REDO));
        a->setEnabled(false);
        _btnRedoAction = a;

        addPannelAction(pannel, QStringLiteral("cut"), tr("Cut"),
                        &MainWindow::on_cut, QKeySequence::Cut);
        addPannelAction(pannel, QStringLiteral("copy"), tr("Copy"),
                        &MainWindow::on_copy, QKeySequence::Copy);
        addPannelAction(pannel, QStringLiteral("paste"), tr("Paste"),
                        &MainWindow::on_paste, QKeySequence::Paste);
        addPannelAction(pannel, QStringLiteral("del"), tr("Delete"),
                        &MainWindow::on_del, QKeySequence::Delete);
    }

    {
        auto pannel = tab->addGroup(tr("Frame"));
        addPannelAction(
            pannel, QStringLiteral("rmframe"), tr("Reduce Frame Count"),
            &MainWindow::on_decreaseframe,
            shortcuts.keySequence(QKeySequences::Key::REDUCE_FRAME));
        addPannelAction(pannel, QStringLiteral("rml"),
                        tr("Delete Frames Before"), &MainWindow::on_delbefore,
                        shortcuts.keySequence(QKeySequences::Key::DEL_BEFORE));
        addPannelAction(pannel, QStringLiteral("rmr"),
                        tr("Delete Frames After"), &MainWindow::on_delafter,
                        shortcuts.keySequence(QKeySequences::Key::DEL_AFTER));
        addPannelAction(pannel, QStringLiteral("mvf"), tr("Move Left"),
                        &MainWindow::on_moveleft,
                        shortcuts.keySequence(QKeySequences::Key::MOV_LEFT));
        addPannelAction(pannel, QStringLiteral("mvb"), tr("Move Right"),
                        &MainWindow::on_moveright,
                        shortcuts.keySequence(QKeySequences::Key::MOV_RIGHT));
        _gTools << addPannelAction(
            pannel, QStringLiteral("reverse"), tr("Reverse"),
            &MainWindow::on_reverse,
            shortcuts.keySequence(QKeySequences::Key::REV_ALL));
        _gTools << addPannelAction(
            pannel, QStringLiteral("setdelay"), tr("Set Delay"),
            &MainWindow::on_setdelay,
            shortcuts.keySequence(QKeySequences::Key::SET_DELAY));
    }

    {
        auto pannel = tab->addGroup(tr("Image"));
        addPannelAction(pannel, QStringLiteral("scale"), tr("Scale GIF"),
                        &MainWindow::on_scalepic,
                        shortcuts.keySequence(QKeySequences::Key::SCALE_PIC));
        addPannelAction(pannel, QStringLiteral("cutpic"), tr("Crop GIF"),
                        &MainWindow::on_crop,
                        shortcuts.keySequence(QKeySequences::Key::CUT_PIC));
        _gTools << addPannelAction(pannel, QStringLiteral("fliph"),
                                   tr("Flip Horizontal"),
                                   &MainWindow::on_fliph);
        _gTools << addPannelAction(pannel, QStringLiteral("flipv"),
                                   tr("Flip Vertical"), &MainWindow::on_flipv);
        addPannelAction(pannel, QStringLiteral("rotatel"),
                        tr("Rotate Counterclockwise"),
                        &MainWindow::on_clockwise);
        addPannelAction(pannel, QStringLiteral("rotater"),
                        tr("Rotate Clockwise"), &MainWindow::on_anticlockwise);
    }

    {
        auto pannel = tab->addGroup(tr("Animation"));
        addPannelAction(pannel, QStringLiteral("reverseplus"),
                        tr("Create Reverse Animation"),
                        &MainWindow::on_createreverse);
        addPannelAction(pannel, QStringLiteral("scaledelay"), tr("Scale Delay"),
                        &MainWindow::on_scaledelay,
                        shortcuts.keySequence(QKeySequences::Key::SCALE_DELAY));
    }

    {
        auto pannel = tab->addGroup(tr("Insert"));
        addPannelAction(pannel, QStringLiteral("blank-frame"),
                        tr("Insert Blank Frame"), &MainWindow::on_insertblank);
        addPannelAction(pannel, QStringLiteral("picture"),
                        tr("Insert Image Sequence"), &MainWindow::on_insertpic);
        addPannelAction(pannel, QStringLiteral("gifs"), tr("Merge GIFs"),
                        &MainWindow::on_merge);
    }

    return tab;
}

RibbonTabContent *MainWindow::buildViewPage(RibbonTabContent *tab) {
    auto shortcuts = QKeySequences::instance();

    {
        auto pannel = tab->addGroup(tr("Playback"));
        _playDisWidgets << addPannelAction(
            pannel, QStringLiteral("first"), tr("First Frame"),
            &MainWindow::on_beginframe, QKeySequence(Qt::Key_Home));
        _playDisWidgets << addPannelAction(
            pannel, QStringLiteral("back"), tr("Previous Frame"),
            &MainWindow::on_last, QKeySequence(Qt::Key_Left));

        _playDisWidgets << addPannelAction(pannel, QStringLiteral("gifplay"),
                                           tr("Play"), &MainWindow::on_play);
        _btnPlayerStop = addPannelAction(pannel, QStringLiteral("pause"),
                                         tr("Stop"), &MainWindow::on_stop);

        _playDisWidgets << addPannelAction(
            pannel, QStringLiteral("foreword"), tr("Next Frame"),
            &MainWindow::on_next, QKeySequence(Qt::Key_Right));
        _playDisWidgets << addPannelAction(
            pannel, QStringLiteral("last"), tr("Last Frame"),
            &MainWindow::on_endframe, QKeySequence(Qt::Key_End));
    }

    {
        auto pannel = tab->addGroup(tr("Find"));

        auto menu = new QMenu(this);

        menu->addAction(newAction(tr("Fit to View"),
                                  [this] { _editor->fitInEditorView(); }));
        menu->addAction(newAction(QStringLiteral("100%"),
                                  [this] { _editor->setZoom(100); }));
        menu->addSeparator();
        menu->addAction(
            newAction(QStringLiteral("80%"), [this] { _editor->setZoom(80); }));
        menu->addAction(
            newAction(QStringLiteral("90%"), [this] { _editor->setZoom(90); }));
        menu->addSeparator();
        menu->addAction(newAction(QStringLiteral("120%"),
                                  [this] { _editor->setZoom(120); }));
        menu->addAction(newAction(QStringLiteral("150%"),
                                  [this] { _editor->setZoom(150); }));
        menu->addAction(newAction(QStringLiteral("200%"),
                                  [this] { _editor->setZoom(200); }));
        menu->addAction(newAction(QStringLiteral("250%"),
                                  [this] { _editor->setZoom(250); }));
        menu->addAction(newAction(QStringLiteral("300%"),
                                  [this] { _editor->setZoom(300); }));

        addPannelAction(pannel, QStringLiteral("scaleview"), tr("Scale"),
                        EMPTY_FUNC, {}, menu);

        addPannelAction(pannel, QStringLiteral("selall"), tr("Select All"),
                        &MainWindow::on_selall, QKeySequence::SelectAll);
        addPannelAction(pannel, QStringLiteral("desel"), tr("Deselect"),
                        &MainWindow::on_desel, QKeySequence::Deselect);
        addPannelAction(pannel, QStringLiteral("selrev"),
                        tr("Invert Selection"), &MainWindow::on_selreverse,
                        shortcuts.keySequence(QKeySequences::Key::SEL_REV));
        addPannelAction(pannel, QStringLiteral("jmp"), tr("Go To"),
                        &MainWindow::on_goto,
                        shortcuts.keySequence(QKeySequences::Key::SEL_REV));
        _playDisWidgets << pannel;
    }

    return tab;
}

RibbonTabContent *MainWindow::buildSettingPage(RibbonTabContent *tab) {
    auto pannel = tab->addGroup(tr("General"));
    addPannelAction(pannel, QStringLiteral("setting"), tr("Settings"),
                    [=] { EditorSettingDialog().exec(); });
    return tab;
}

RibbonTabContent *MainWindow::buildAboutPage(RibbonTabContent *tab) {
    auto pannel = tab->addGroup(tr("Info"));

    addPannelAction(pannel, QStringLiteral("soft"), tr("Software"),
                    &MainWindow::on_about);

    addPannelAction(pannel, QStringLiteral("sponsor"), tr("Sponsor"),
                    &MainWindow::on_sponsor);

    addPannelAction(pannel, QStringLiteral("wiki"), tr("Wiki"),
                    &MainWindow::on_wiki);

    addPannelAction(pannel, QStringLiteral("qt"), tr("About Qt"),
                    [this] { QMessageBox::aboutQt(this); });

    return tab;
}

void MainWindow::openGif(const QString &filename) {
    finishDrawing();
    if (filename == _curfilename) {
        Toast::toast(this, NAMEICONRES("file"),
                     tr("This GIF file is already open"));
        return;
    }

    if (checkIsGif(filename)) {
        auto r = readGif(filename);
        if (r == GifFile::ErrorCode::SUCCEEDED) {
            _curfilename = filename;
            _saveLoop = 0;
            undo.clear();
            setSaved(true);
            updateGifMessage();
            setEditModeEnabled(true);
            m_recentmanager->addRecentFile(filename);
        } else {
            QString err;
            switch (r) {
            case GifFile::ErrorCode::ERR_OPEN_FAILED:
                err = tr("Failed to open the specified file");
                break;
            case GifFile::ErrorCode::ERR_NO_SCRN_DSCR:
                err = tr("Screen descriptor has already been set");
                break;
            case GifFile::ErrorCode::ERR_NO_COLOR_MAP:
                err = tr("Neither global nor local color map");
                break;
            case GifFile::ErrorCode::ERR_DATA_TOO_BIG:
                err = tr("Number of pixels exceeds width * height");
                break;
            case GifFile::ErrorCode::ERR_NOT_ENOUGH_MEM:
                err = tr("Failed to allocate required memory");
                break;
            case GifFile::ErrorCode::ERR_CLOSE_FAILED:
                err = tr("Failed to close the specified file");
                break;
            case GifFile::ErrorCode::ERR_READ_FAILED:
                err = tr("Failed to read the specified file");
                break;
            case GifFile::ErrorCode::ERR_NOT_GIF_FILE:
                err = tr("Data is not in GIF format");
                break;
            case GifFile::ErrorCode::ERR_NO_IMAG_DSCR:
                err = tr("No image descriptor detected");
                break;
            case GifFile::ErrorCode::ERR_WRONG_RECORD:
                err = tr("Wrong record type detected");
                break;
            case GifFile::ErrorCode::ERR_NOT_READABLE:
                err = tr("The specified file was not opened for reading");
                break;
            case GifFile::ErrorCode::ERR_IMAGE_DEFECT:
                err = tr("The image is corrupted, decoding aborted");
                break;
            case GifFile::ErrorCode::ERR_EOF_TOO_SOON:
                err = tr("Image EOF detected before the image was complete");
                break;
            case GifFile::ErrorCode::SUCCEEDED:
                break;
            }
            QMessageBox::critical(this, qAppName(),
                                  tr("Could not open the GIF. %1").arg(err));
        }
    } else {
        Toast::toast(this, QStringLiteral("open"), tr("Invalid GIF file"));
    }
}

GifFile::ErrorCode MainWindow::readGif(const QString &gif) {
    WaitingLoop dw(tr("Reading GIF..."), this);
    auto r = _model->readGifFile(gif);

    switch (r) {
    case GifFile::ErrorCode::SUCCEEDED:
        break;
    default:
        return r;
    }

    _editor->stopDrawing();
    if (_gallery->currentIndex().row() == 0) {
        auto index = _model->index(0);
        emit _gallery->selectionModel()->currentRowChanged(index, index);
    } else {
        _gallery->setCurrentIndex(_model->index(0));
    }
    _editor->fitOpenSize();
    return r;
}

bool MainWindow::writeGif(const QString &gif, QString &comment,
                          unsigned int loopCount) {
    GifWriter writer;
    connect(&writer, &GifWriter::sigUpdateUIProcess, this,
            [] { qApp->processEvents(QEventLoop::ExcludeUserInputEvents); });

    WaitingLoop dw(tr("Writing GIF..."), this);
    writer.setExtString(comment);
    comment = writer.extString();
    auto ret = writer.save(gif, loopCount, _model->frameCount(),
                           [this](qsizetype i) -> QPair<int, QImage> {
                               auto delay = _model->delay(i);
                               auto image = _model->image(i);
                               return qMakePair(delay, image);
                           });
    return ret;
}

bool MainWindow::exportGifFrames(const QString &dirPath, const char *ext,
                                 const QVector<int> &indices) {
    if (_model->frameCount() == 0) {
        return false;
    }

    QDir dir(dirPath);
    if (!dir.exists()) {
        return false;
    }

    WaitingLoop dw(tr("Exporting GIF..."), this);
    for (int i : indices) {
        const auto filename =
            QStringLiteral("%1.%2").arg(i).arg(QString::fromLatin1(ext));
        if (!_model->image(i).save(dir.absoluteFilePath(filename), ext)) {
            return false;
        }
    }
    return !indices.isEmpty();
}

void MainWindow::prepareFrames(const QSize &size, qsizetype count,
                               FrameSource source, FrameBatchReady ready,
                               std::optional<Qt::AspectRatioMode> mode,
                               FrameBatch frames) {
    if (!isSupportedGifCanvas(size) || count < 1 || count > FRAME_COUNT_LIMIT) {
        QMessageBox::warning(this, qAppName(),
                             tr("The GIF canvas or frame count is too large."));
        return;
    }

    frames.reserve(count);
    for (qsizetype i = frames.size(); i < count; ++i) {
        auto [delay, image] = source(i);
        if (image.isNull()) {
            QMessageBox::warning(this, qAppName(),
                                 tr("Could not read frame %1.").arg(i + 1));
            return;
        }
        if (image.size() != size && !mode) {
            auto page = new FrameFitDialog(image, size, this);
            _actionSidebar->present(
                tr("Fit Frames to GIF Canvas"), page,
                [this, page, size, count, source = std::move(source),
                 ready = std::move(ready),
                 frames = std::move(frames)]() mutable {
                    const auto fitting = page->mode();
                    prepareFrames(size, count, std::move(source),
                                  std::move(ready), fitting, std::move(frames));
                });
            return;
        }
        if (image.size() != size) {
            image = FrameFitDialog::fitImage(image, size, *mode);
        }
        auto frame = _model->generateFrame(image, delay);
        if (!frame) {
            QMessageBox::warning(this, qAppName(),
                                 tr("Could not store frame %1.").arg(i + 1));
            return;
        }
        frames.append(frame);
    }
    ready(std::move(frames), mode.value_or(Qt::IgnoreAspectRatio));
}

GifLayers MainWindow::fittedLayers(GifLayers layers, const FrameBatch &source,
                                   const FrameBatch &batch,
                                   Qt::AspectRatioMode mode) {
    Q_ASSERT(!source.isEmpty() && source.size() == batch.size());
    const auto from = source.first()->size();
    const auto size = batch.first()->size();
    if (from == size) {
        return layers;
    }
    QSizeF fitted = QSizeF(from).scaled(size, mode);
    if (mode == Qt::KeepAspectRatio) {
        fitted = from.scaled(size, mode).expandedTo(QSize(1, 1));
    }
    auto dx = (size.width() - fitted.width()) / 2;
    auto dy = (size.height() - fitted.height()) / 2;
    QTransform matrix;
    matrix.translate(mode == Qt::KeepAspectRatio ? int(dx) : dx,
                     mode == Qt::KeepAspectRatio ? int(dy) : dy);
    matrix.scale(fitted.width() / from.width(),
                 fitted.height() / from.height());
    LayerStack::transform(layers, matrix, true, true);
    QHash<quint64, quint64> ids;
    for (int i = 0; i < source.size(); ++i) {
        ids.insert(source.at(i)->id(), batch.at(i)->id());
    }
    return LayerStack::copy(layers, ids);
}

void MainWindow::insertFrames(qsizetype index, FrameBatch frames,
                              std::function<void()> onInserted,
                              GifLayers layers) {
    if (frames.isEmpty()) {
        return;
    }
    if (frames.size() > FRAME_COUNT_LIMIT - _model->frameCount()) {
        QMessageBox::warning(this, qAppName(), tr("Too many GIF frames."));
        return;
    }
    const auto size = _model->frameSize();
    const auto ready = [this, index, layers, frames,
                        onInserted = std::move(onInserted)](
                           FrameBatch batch, Qt::AspectRatioMode mode) {
        auto command = new InsertFrameCommand(_model, index, batch);
        if (!layers.isEmpty()) {
            command->setLayers(fittedLayers(layers, frames, batch, mode));
        }
        undo.push(command);
        if (onInserted) {
            onInserted();
        }
    };
    if (std::all_of(frames.cbegin(), frames.cend(), [size](const auto &frame) {
            return frame->size() == size;
        })) {
        ready(std::move(frames), Qt::IgnoreAspectRatio);
        return;
    }
    const auto count = frames.size();
    prepareFrames(
        size, count,
        [frames = std::move(frames)](qsizetype i) {
            const auto &frame = frames.at(i);
            return qMakePair(frame->delay(), frame->image());
        },
        std::move(ready));
}

void MainWindow::setSaved(bool b) {
    m_iSaved->setIcon(b ? _infoSaved : _infoUnsaved);
}

bool MainWindow::ensureSafeClose() {
    finishDrawing();
    if (isNewGif() || !undo.isClean()) {
        if (QMessageBox::question(
                this, tr("Unsaved Changes"),
                tr("Close %1 without saving changes?")
                    .arg(isNewGif() ? tr("Untitled") : _curfilename)) ==
            QMessageBox::No) {
            return false;
        }
    }
    return true;
}

bool MainWindow::checkIsGif(QString filename) {
    QFile f(filename);
    if (f.open(QFile::ReadOnly)) {
        char bu[GIF_STAMP_LEN] = {0};
        f.read(bu, GIF_STAMP_LEN);
        f.close();
        return !memcmp(GIF_STAMP, bu, GIF_STAMP_LEN) ||
               !memcmp(GIF87_STAMP, bu, GIF_STAMP_LEN) ||
               !memcmp(GIF89_STAMP, bu, GIF_STAMP_LEN);
    }
    return false;
}

void MainWindow::setEditModeEnabled(bool b) {
    if (!b) {
        finishDrawing();
        _actionSidebar->dismiss();
    }
    _editModeEnabled = b;
    updateGifMessage();

    m_iBatch->setEnabled(isGLobalOp());
    updateGlobalMark();
    m_iSaved->setEnabled(b);
    updatePlayState();
}

void MainWindow::updatePlayState() {
    const bool playing = _player->isPlaying();
    _btnPlayerStop->setEnabled(playing);
    for (auto item : _playDisWidgets) {
        if (!m_editStateWidgets.contains(item)) {
            item->setEnabled(!playing);
        }
    }
    updateEditStateWidgets();
    const auto locked = _editor->drawingActive();
    for (int i = 0; i < m_ribbon->count(); ++i) {
        auto page = qobject_cast<RibbonTabContent *>(m_ribbon->widget(i));
        if (page && page != _drawingPage && locked) {
            page->setToolGroupsEnabled(false);
        }
    }
    _playShortcut->setEnabled(!locked);
}

void MainWindow::updateEditStateWidgets() {
    const bool playing = _player && _player->isPlaying();
    for (auto item : m_editStateWidgets) {
        bool enabled =
            _editModeEnabled && (!playing || !_playDisWidgets.contains(item));
        if (item == _drawingPage) {
            enabled = canDrawOnCurrentFrame();
        } else if (_editor->drawingActive()) {
            enabled = false;
        }
        if (auto page = qobject_cast<RibbonTabContent *>(item)) {
            page->setToolGroupsEnabled(enabled);
        } else {
            item->setEnabled(enabled);
        }
    }
}

QVector<int> MainWindow::getSelectedIndices() const {
    QVector<int> indices;
    for (auto &item : _gallery->selectionModel()->selectedIndexes()) {
        indices.append(item.row());
    }
    return indices;
}

QVector<int> MainWindow::getAllFrameIndices() const {
    QVector<int> indices;
    indices.resize(_model->frameCount());
    std::iota(indices.begin(), indices.end(), 0);
    return indices;
}

bool MainWindow::isGLobalOp() const { return m_iBatch->isEnabled(); }

void MainWindow::updateGlobalMark() {
    static bool gcache = false;
    auto n = isGLobalOp();
    if (gcache == n) {
        return;
    }
    gcache = n;
    if (n) {
        for (auto &w : _gTools) {
            auto font = w->font();
            font.setUnderline(true);
            font.setBold(true);
            w->setFont(font);
        }
    } else {
        for (auto &w : _gTools) {
            auto font = w->font();
            font.setUnderline(false);
            font.setBold(false);
            w->setFont(font);
        }
    }
}

void MainWindow::loadCacheIcon() {
    _infoSaved = ICONRES(QStringLiteral("saved"));
    _infoUnsaved = ICONRES(QStringLiteral("unsaved"));
}

void MainWindow::updateGifMessage() {
    if (_curfilename.isEmpty()) {
        m_status->showMessage({});
    } else {
        m_status->showMessage(tr("Frame: %1/%2")
                                  .arg(_gallery->currentIndex().row() + 1)
                                  .arg(_model->frameCount()));
    }
}

void MainWindow::showFrameDelay(const QString &title,
                                std::function<void(int)> apply) {
    auto page = new SidebarForm(this);
    auto delay =
        page->spin(tr("Frame delay"), QStringLiteral("actionInsertDelay"),
                   GifFile::delayLimitMin(), GifFile::delayLimitMax(), 60);
    delay->setSingleStep(10);
    delay->setSuffix(QStringLiteral(" ms"));
    page->note(tr("Delay is rounded to 10 ms."));
    _actionSidebar->present(title, page, [delay, apply = std::move(apply)] {
        apply(delay->value());
    });
}

void MainWindow::setAsNewGif() {
    _saveLoop = 0;
    _curfilename = QStringLiteral(":");
}

bool MainWindow::isNewGif() const {
    return _curfilename == QStringLiteral(":");
}

bool MainWindow::checkGlobalModifiers(const Qt::KeyboardModifiers &mods) {
    if (mods == Qt::ControlModifier) {
        return true;
    } else {
        if (mods.testFlag(Qt::ControlModifier) &&
            mods.testFlag(Qt::AltModifier)) {
            return true;
        }
    }
    return false;
}

void MainWindow::closeEvent(QCloseEvent *event) {
    _player->stop();
    if (_editor->isCuttingMode()) {
        auto ret = QMessageBox::question(
            this, qAppName(),
            tr("The current crop operation is not finished. Exit anyway?"));
        if (ret == QMessageBox::No) {
            event->ignore();
            return;
        }
    }
    if (ensureSafeClose()) {
        _model->clearData();
        _curfilename.clear();
        auto &set = SettingManager::instance();
        set.setRecentFiles(m_recentmanager->saveRecent());
        set.setEditorLayout(_splitter->saveState());
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event) {
    if (_model->frameCount() > 0 && !_editor->drawingActive()) {
        m_iBatch->setEnabled(checkGlobalModifiers(event->modifiers()));
        updateGlobalMark();

        if (isGLobalOp()) {
            // check other shortcut
            auto mods = event->modifiers();
            if (mods.testFlag(Qt::AltModifier)) {
                mods.setFlag(Qt::AltModifier, false);
                for (auto &t : _gTools) {
                    auto s = _scs.value(t);
                    if (s) {
                        if (s->key() == QKeySequence(mods | event->key())) {
                            emit s->activated();
                        }
                    }
                }
            }
        }
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::keyReleaseEvent(QKeyEvent *event) {
    if (_model->frameCount() > 0) {
        m_iBatch->setEnabled(false);
        updateGlobalMark();
    }
    QMainWindow::keyReleaseEvent(event);
}

void MainWindow::focusInEvent(QFocusEvent *event) {
    m_iBatch->setEnabled(
        checkGlobalModifiers(QGuiApplication::keyboardModifiers()));
    updateGlobalMark();
    QMainWindow::focusInEvent(event);
}

void MainWindow::enterEvent(QEnterEvent *event) {
    m_iBatch->setEnabled(checkGlobalModifiers(event->modifiers()));
    updateGlobalMark();
    QMainWindow::enterEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::EnabledChange) {
        auto w = qobject_cast<QWidget *>(watched);
        if (w) {
            auto v = _scs.value(w, nullptr);
            if (v) {
                v->setEnabled(w->isEnabled());
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}