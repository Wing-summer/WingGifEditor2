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

#ifndef TEXTFORMATFORM_H
#define TEXTFORMATFORM_H

#include <memory>

#include <QFont>
#include <QKeySequence>
#include <QTextCharFormat>
#include <QToolButton>
#include <QWidget>

#include "control/editor/gifeditor.h"

namespace Ui {
class TextFormatForm;
}

class TextFormatForm final : public QWidget {
    Q_OBJECT

public:
    explicit TextFormatForm(GifEditor *editor, QWidget *parent = nullptr);
    ~TextFormatForm() override;

    static void chooseTextColor(GifEditor *editor, QWidget *parent);

private:
    void configureStyleButton(QToolButton *button,
                              QKeySequence::StandardKey shortcut);
    void refresh();
    void resumeTyping();
    void changeFont(const QFont &font);
    void changeSize(int pixels);
    void changeAlignment();
    void pickColor();
    void changeColor();
    void changeBold(bool enabled);
    void changeItalic(bool enabled);
    void changeUnderline(bool enabled);

    std::unique_ptr<Ui::TextFormatForm> _ui;
    GifEditor *_editor;
    QTextCharFormat _lastFormat;
    Qt::Alignment _lastAlignment;
    int _lastWidth = 0;
    bool _lastEditing = false;
};

#endif // TEXTFORMATFORM_H
