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

#include "gifsavedialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

GifSaveDialog::GifSaveDialog(const QString &comment, QWidget *parent)
    : QDialog(parent) {
    auto layout = new QVBoxLayout(this);

    auto clayout = new QFormLayout;
    clayout->setSpacing(5);

    _loop = new QSpinBox(this);
    _loop->setRange(0, std::numeric_limits<quint16>::max());
    _loop->setValue(0);
    clayout->addRow(tr("Loop"), _loop);

    auto cmtLayout = new QHBoxLayout;
    _comment = new QLineEdit(this);
    _comment->setMinimumWidth(200);
    cmtLayout->addWidget(_comment);
    auto cb = new QCheckBox(this);
    cmtLayout->addWidget(cb);
    connect(cb, &QCheckBox::toggled, _comment, &QLineEdit::setEnabled);
    clayout->addRow(tr("Comment"), cmtLayout);

    if (comment.isEmpty()) {
        _comment->setText(QLatin1String("Made by WingGifEditor2"));
        _comment->setEnabled(false);
        cb->setChecked(false);
    } else {
        cb->setChecked(true);
    }

    layout->addLayout(clayout);
    layout->addWidget(
        new QLabel(tr("A loop value of 0 means infinite playback"), this));
    layout->addSpacing(20);

    auto dbbox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(dbbox, &QDialogButtonBox::accepted, this,
            &GifSaveDialog::on_accept);
    connect(dbbox, &QDialogButtonBox::rejected, this,
            &GifSaveDialog::on_reject);

    layout->addWidget(dbbox);

    adjustSize();
    setWindowTitle(tr("Save GIF"));
}

GifSaveDialog::~GifSaveDialog() {}

GifSaveResult GifSaveDialog::getResult() const { return _res; }

void GifSaveDialog::on_accept() {
    _res.loop = _loop->value();
    _res.comment = _comment->isEnabled() ? _comment->text() : QString{};
    done(1);
}

void GifSaveDialog::on_reject() { done(0); }
