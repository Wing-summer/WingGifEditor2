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

#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QMessageBox>
#include <QPainter>

#include "QWingRibbon/ribbontabcontent.h"

#include "class/settings/settingmanager.h"
#include "control/editor/sidebarform.h"
#include "define.h"
#include "dialog/colorpickerdialog.h"
#include "mainwindow.h"
#include "textformatform.h"

bool MainWindow::canDrawOnCurrentFrame() const {
    return _editModeEnabled && _player && !_player->isPlaying() &&
           _gallery->currentIndex().isValid();
}

void MainWindow::selectDrawingTool() {
    if (!canDrawOnCurrentFrame() || m_ribbon->currentWidget() != _drawingPage) {
        return;
    }
    const bool text =
        _drawingTools->checkedId() == int(GifEditor::DrawingTool::Text);
    if (!_layers && !(_textFormatPage && text)) {
        _actionSidebar->dismiss();
    }
    startDrawingTool();
    if (text && !_layers) {
        showDrawingTextFormat();
    }
}

void MainWindow::startDrawingTool() {
    if (!canDrawOnCurrentFrame() || m_ribbon->currentWidget() != _drawingPage) {
        return;
    }
    if (!_drawingTools->checkedButton()) {
        _drawingTools->button(int(GifEditor::DrawingTool::Select))
            ->setChecked(true);
    }
    _gallery->setDrawingActive(true);
    _editor->startDrawing(GifEditor::DrawingTool(_drawingTools->checkedId()),
                          _drawingColor, _strokeWidth,
                          _drawingFillButton->isChecked());
    updateDrawingPreview();
    updatePlayState();
    updateDrawingControls();
}

void MainWindow::updateDrawingPreview() {
    if (!_editor->drawingActive()) {
        return;
    }
    auto rows = getSelectedIndices();
    auto row = _gallery->currentIndex().row();
    if (rows.isEmpty() && row >= 0) {
        rows.append(row);
    }
    if (rows.isEmpty()) {
        return;
    }
    if (!rows.contains(row)) {
        row = rows.first();
    }
    _editor->preview(row, _model->frameIds(rows));
    updateTipMessage(
        tr("Frame %1 · %2 selected").arg(row + 1).arg(rows.size()));
    refreshLayers();
}

void MainWindow::updateLayerPreview() {
    if (_editor->drawingActive()) {
        refreshLayers();
    } else {
        onCurrentFrameChanged(_gallery->currentIndex());
    }
}

void MainWindow::drawingHistory(bool redo) {
    if (redo) {
        on_redo();
    } else {
        on_undo();
    }
}

void MainWindow::setDrawingScope(bool single) {
    _editor->setSingleFrame(single);
}

void MainWindow::insertDrawingPicture() {
    startDrawingTool();
    if (!_editor->drawingActive()) {
        return;
    }
    const auto path = QFileDialog::getOpenFileName(
        this, tr("Insert picture"), _lastusedpath,
        tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.gif)"), nullptr,
        SettingManager::instance().fileDialogOptions());
    if (path.isEmpty()) {
        return;
    }
    QImageReader reader(path);
    reader.setAutoTransform(true);
    auto image = reader.read();
    if (image.isNull()) {
        QMessageBox::warning(this, qAppName(), reader.errorString());
        return;
    }
    _lastusedpath = QFileInfo(path).absolutePath();
    _editor->insertPicture(image);
}

void MainWindow::chooseDrawingColor() {
    if (_editor->editingText() ||
        _drawingTools->checkedId() == int(GifEditor::DrawingTool::Text)) {
        TextFormatForm::chooseTextColor(_editor, this);
        return;
    }
    const auto ink =
        ColorPickerDialog::getColor(_drawingColor, this, tr("Choose color"),
                                    QColorDialog::ShowAlphaChannel);
    if (ink.isValid() && ink != _drawingColor) {
        _drawingColor = ink;
        updateDrawingSwatch();
        _editor->changeDrawingPen(ink, _strokeWidth,
                                  _drawingFillButton->isChecked());
    }
}

void MainWindow::updateDrawingSwatch() {
    // Keep the full Ribbon icon height for the text below the swatch.
    QPixmap swatch(_drawingColorButton->iconSize());
    swatch.fill(Qt::transparent);
    QPainter painter(&swatch);
    painter.fillRect(swatch.rect().adjusted(4, 4, -4, -4), _drawingColor);
    painter.end();
    _drawingColorButton->setIcon(QIcon(swatch));
}

void MainWindow::chooseDrawingWidth() {
    auto page = new SidebarForm(this);
    auto size =
        page->spin(tr("Size in pixels"), QStringLiteral("actionDrawingSize"), 1,
                   200, _strokeWidth);
    size->setSuffix(QStringLiteral(" px"));
    _actionSidebar->present(tr("Stroke width"), page, [this, size] {
        _strokeWidth = size->value();
        updateDrawingControls();
        _editor->changeDrawingPen(_drawingColor, _strokeWidth,
                                  _drawingFillButton->isChecked());
    });
}

void MainWindow::showDrawingTextFormat() {
    if (!_textFormatPage) {
        auto page = new TextFormatForm(_editor, this);
        _actionSidebar->present(tr("Text Format"), page);
        _textFormatPage = page;
    }
    _editor->setFocus(Qt::OtherFocusReason);
}

void MainWindow::finishDrawing() { _editor->stopDrawing(); }

void MainWindow::onDrawingStopped() {
    _gallery->setDrawingActive(false);
    _singleFrameButton->setChecked(false);
    const auto current = _gallery->currentIndex();
    if (current.isValid()) {
        _editor->setImage(_model->image(current.row()));
    }
    for (int i = 0; i < m_ribbon->count(); ++i) {
        auto page = qobject_cast<RibbonTabContent *>(m_ribbon->widget(i));
        if (page && page != _drawingPage) {
            page->setToolGroupsEnabled(true);
        }
    }
    _actionSidebar->dismiss();
    clearDrawingTool();
    clearTipMessage();
    updatePlayState();
    updateGifMessage();
}

void MainWindow::clearDrawingTool() {
    if (auto button = _drawingTools->checkedButton()) {
        _drawingTools->setExclusive(false);
        button->setChecked(false);
        _drawingTools->setExclusive(true);
    }
    updateDrawingControls();
}

void MainWindow::updateDrawingControls() {
    _drawingWidthButton->setText(tr("%1 px").arg(_strokeWidth));
    _drawingWidthButton->setToolTip(tr("Stroke width"));
    using Tool = GifEditor::DrawingTool;
    const auto id = _drawingTools->checkedId();
    _drawingFillButton->setEnabled(id == int(Tool::Rectangle) ||
                                   id == int(Tool::Ellipse) ||
                                   id == int(Tool::Select));
    _finishDrawingButton->setEnabled(_editor && _editor->drawingActive());
}

void MainWindow::buildDrawingPage(RibbonTabContent *tab) {
    using Tool = GifEditor::DrawingTool;
    _drawingTools = new QButtonGroup(tab);
    auto session = tab->addGroup(tr("Drawing Session"));
    _finishDrawingButton =
        addPannelAction(session, QStringLiteral("draw-finish"), tr("Finish"),
                        &MainWindow::finishDrawing);
    addPannelAction(session, QStringLiteral("draw-layers"), tr("Layers"),
                    &MainWindow::showLayers);
    _singleFrameButton = addCheckablePannelAction(
        session, QStringLiteral("draw-frame"), tr("This frame"),
        &MainWindow::setDrawingScope);
    auto undoButton = addPannelAction(session, QStringLiteral("undo"),
                                      tr("Undo"), &MainWindow::on_undo);
    auto redoButton = addPannelAction(session, QStringLiteral("redo"),
                                      tr("Redo"), &MainWindow::on_redo);
    undoButton->setEnabled(false);
    redoButton->setEnabled(false);
    connect(&undo, &QUndoStack::canUndoChanged, undoButton,
            &QToolButton::setEnabled);
    connect(&undo, &QUndoStack::canRedoChanged, redoButton,
            &QToolButton::setEnabled);

    auto tools = tab->addGroup(tr("Tools"));
    addDrawingTool(tools, Tool::Select, QStringLiteral("draw-select"),
                   tr("Select"));
    addDrawingTool(tools, Tool::Brush, QStringLiteral("draw-brush"),
                   tr("Brush"));
    addDrawingTool(tools, Tool::Line, QStringLiteral("draw-line"), tr("Line"));
    addDrawingTool(tools, Tool::Arrow, QStringLiteral("draw-arrow"),
                   tr("Arrow"));
    addDrawingTool(tools, Tool::Rectangle, QStringLiteral("draw-rectangle"),
                   tr("Rectangle"));
    addDrawingTool(tools, Tool::Ellipse, QStringLiteral("draw-ellipse"),
                   tr("Ellipse"));
    addDrawingTool(tools, Tool::Text, QStringLiteral("draw-text"), tr("Text"));

    addPannelAction(tools, QStringLiteral("draw-picture"), tr("Picture"),
                    &MainWindow::insertDrawingPicture);
    auto options = tab->addGroup(tr("Style"));
    addPannelAction(options, QStringLiteral("draw-text"), tr("Format"),
                    &MainWindow::showDrawingTextFormat);
    _drawingColorButton =
        addPannelAction(options, QStringLiteral("draw-brush"), tr("Color"),
                        &MainWindow::chooseDrawingColor);
    updateDrawingSwatch();
    _drawingWidthButton =
        addPannelAction(options, QStringLiteral("draw-line"),
                        tr("Stroke width"), &MainWindow::chooseDrawingWidth);
    _drawingFillButton = addCheckablePannelAction(
        options, QStringLiteral("draw-fill"), tr("Fill"), [this] {
            _editor->changeDrawingPen(_drawingColor, _strokeWidth,
                                      _drawingFillButton->isChecked());
        });
    updateDrawingControls();
}

void MainWindow::addDrawingTool(RibbonButtonGroup *pannel,
                                GifEditor::DrawingTool tool,
                                const QString &icon, const QString &title) {
    auto button =
        addPannelAction(pannel, icon, title, &MainWindow::selectDrawingTool);
    button->setCheckable(true);
    _drawingTools->addButton(button, int(tool));
}
