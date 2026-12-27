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

#include "textformatform.h"
#include "ui_textformatform.h"

#include <QColorDialog>
#include <QFontComboBox>
#include <QFontInfo>
#include <QIcon>
#include <QLineEdit>
#include <QPixmap>
#include <QSignalBlocker>
#include <QSpinBox>

#include "control/editor/sidebarform.h"
#include "define.h"
#include "dialog/colorpickerdialog.h"

TextFormatForm::TextFormatForm(GifEditor *editor, QWidget *parent)
    : QWidget(parent), _ui(std::make_unique<Ui::TextFormatForm>()),
      _editor(editor) {
    _ui->setupUi(this);
    setObjectName(QStringLiteral("actionDrawingTextFormat"));
    SidebarForm::configureColors(_ui->actionTextColor, Qt::red);
    _ui->actionTextSize->setRange(1, 300);
    _ui->actionTextSize->setValue(24);
    _ui->actionTextBoxWidth->setRange(16, FRAME_MAX_SIZE);
    _ui->actionTextBoxWidth->setValue(16);
    configureStyleButton(_ui->actionTextBold, QKeySequence::Bold);
    configureStyleButton(_ui->actionTextItalic, QKeySequence::Italic);
    configureStyleButton(_ui->actionTextUnderline, QKeySequence::Underline);
    _ui->actionTextAlignment->addItem(tr("Align left"), int(Qt::AlignLeft));
    _ui->actionTextAlignment->addItem(tr("Align center"),
                                      int(Qt::AlignHCenter));
    _ui->actionTextAlignment->addItem(tr("Align right"), int(Qt::AlignRight));
    refresh();

    connect(editor, &GifEditor::textFormatChanged, this,
            &TextFormatForm::refresh);
    connect(_ui->actionTextFont, &QFontComboBox::currentFontChanged, this,
            &TextFormatForm::changeFont);
    connect(_ui->actionTextSize, &QSpinBox::valueChanged, this,
            &TextFormatForm::changeSize);
    connect(_ui->actionTextBoxWidth, &QSpinBox::valueChanged, editor,
            &GifEditor::resizeDrawingText);
    connect(_ui->actionTextAlignment, &QComboBox::activated, this,
            &TextFormatForm::changeAlignment);
    connect(_ui->pickColor, &QToolButton::clicked, this,
            &TextFormatForm::pickColor);
    connect(_ui->actionTextColor, &QComboBox::activated, this,
            &TextFormatForm::changeColor);
    connect(_ui->actionTextColor->lineEdit(), &QLineEdit::editingFinished, this,
            &TextFormatForm::changeColor);
    connect(_ui->actionTextBold, &QToolButton::clicked, this,
            &TextFormatForm::changeBold);
    connect(_ui->actionTextItalic, &QToolButton::clicked, this,
            &TextFormatForm::changeItalic);
    connect(_ui->actionTextUnderline, &QToolButton::clicked, this,
            &TextFormatForm::changeUnderline);
    connect(_ui->actionTextFont, &QComboBox::activated, this,
            &TextFormatForm::resumeTyping);
    for (auto spin : {_ui->actionTextSize, _ui->actionTextBoxWidth}) {
        connect(spin, &QSpinBox::returnPressed, this,
                &TextFormatForm::resumeTyping);
    }
    connect(_ui->actionTextColor->lineEdit(), &QLineEdit::returnPressed, this,
            &TextFormatForm::resumeTyping);
}

TextFormatForm::~TextFormatForm() = default;

void TextFormatForm::configureStyleButton(QToolButton *button,
                                          QKeySequence::StandardKey shortcut) {
    button->setToolTip(
        button->text() + QStringLiteral(" (") +
        QKeySequence(shortcut).toString(QKeySequence::NativeText) +
        QLatin1Char(')'));
    auto font = button->font();
    font.setBold(shortcut == QKeySequence::Bold);
    font.setItalic(shortcut == QKeySequence::Italic);
    font.setUnderline(shortcut == QKeySequence::Underline);
    button->setFont(font);
}

void TextFormatForm::refresh() {
    const auto format = _editor->drawingTextFormat();
    const auto alignment = _editor->drawingTextAlignment();
    const auto widthValue = _editor->drawingTextWidth();
    const bool editing = _editor->editingText();
    if (format == _lastFormat && alignment == _lastAlignment &&
        widthValue == _lastWidth && editing == _lastEditing &&
        SidebarForm::hexColor(_ui->actionTextColor->currentText()).isValid()) {
        return;
    }
    _lastFormat = format;
    _lastAlignment = alignment;
    _lastWidth = widthValue;
    _lastEditing = editing;
    const QSignalBlocker family(_ui->actionTextFont);
    const QSignalBlocker size(_ui->actionTextSize);
    const QSignalBlocker width(_ui->actionTextBoxWidth);
    const QSignalBlocker color(_ui->actionTextColor);
    _ui->actionTextFont->setCurrentFont(format.font());
    const auto pixels = format.intProperty(QTextFormat::FontPixelSize);
    _ui->actionTextSize->setValue(
        pixels > 0 ? pixels : QFontInfo(format.font()).pixelSize());
    _ui->actionTextBoxWidth->setValue(widthValue);
    _ui->actionTextBold->setChecked(format.fontWeight() >= QFont::Bold);
    _ui->actionTextItalic->setChecked(format.fontItalic());
    _ui->actionTextUnderline->setChecked(format.fontUnderline());
    _ui->actionTextAlignment->setCurrentIndex(
        qMax(0, _ui->actionTextAlignment->findData(
                    int(alignment & Qt::AlignHorizontal_Mask))));
    const auto ink = format.foreground().color();
    if (SidebarForm::hexColor(_ui->actionTextColor->currentText()) != ink) {
        _ui->actionTextColor->setEditText(
            ink.name(ink.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb));
    }
    QPixmap sample(20, 20);
    sample.fill(ink);
    _ui->pickColor->setIcon(QIcon(sample));
    _ui->hint->setText(
        _editor->editingText()
            ? tr("Formatting applies to selected text or the next characters "
                 "you type.")
            : tr("Select a text box to format it, or double-click to edit its "
                 "text."));
}

void TextFormatForm::resumeTyping() {
    if (_editor->editingText()) {
        _editor->setFocus(Qt::OtherFocusReason);
    }
}

void TextFormatForm::changeFont(const QFont &font) {
    QTextCharFormat change;
    change.setFontFamilies(font.families());
    _editor->formatDrawingText(change);
}

void TextFormatForm::changeSize(int pixels) {
    QTextCharFormat change;
    change.setProperty(QTextFormat::FontPixelSize, pixels);
    _editor->formatDrawingText(change);
}

void TextFormatForm::changeAlignment() {
    _editor->alignDrawingText(
        Qt::Alignment(_ui->actionTextAlignment->currentData().toInt()));
    resumeTyping();
}

void TextFormatForm::pickColor() { chooseTextColor(_editor, this); }

void TextFormatForm::changeColor() {
    const auto ink = SidebarForm::hexColor(_ui->actionTextColor->currentText());
    if (!ink.isValid()) {
        refresh();
        return;
    }
    if (ink != _editor->drawingTextFormat().foreground().color()) {
        QTextCharFormat change;
        change.setForeground(ink);
        _editor->formatDrawingText(change);
    }
}

void TextFormatForm::changeBold(bool enabled) {
    QTextCharFormat change;
    change.setFontWeight(enabled ? QFont::Bold : QFont::Normal);
    _editor->formatDrawingText(change);
    resumeTyping();
}

void TextFormatForm::changeItalic(bool enabled) {
    QTextCharFormat change;
    change.setFontItalic(enabled);
    _editor->formatDrawingText(change);
    resumeTyping();
}

void TextFormatForm::changeUnderline(bool enabled) {
    QTextCharFormat change;
    change.setFontUnderline(enabled);
    _editor->formatDrawingText(change);
    resumeTyping();
}

void TextFormatForm::chooseTextColor(GifEditor *editor, QWidget *parent) {
    const auto current = editor->drawingTextFormat().foreground().color();
    const auto ink = ColorPickerDialog::getColor(
        current, parent, tr("Choose color"), QColorDialog::ShowAlphaChannel);
    if (ink.isValid() && ink != current) {
        QTextCharFormat change;
        change.setForeground(ink);
        editor->formatDrawingText(change);
    }
    if (editor->editingText()) {
        editor->setFocus(Qt::OtherFocusReason);
    }
}
