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

#include "aboutsoftwaredialog.h"
#include "ui_aboutsoftwaredialog.h"

#include "utilities.h"

AboutSoftwareDialog::AboutSoftwareDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::AboutSoftwareDialog) {
    ui->setupUi(this);

    ui->lblVersion->setText(WINGGIF_VERSION);

    setWindowTitle(tr("About"));
    setWindowIcon(ICONRES(QStringLiteral("soft")));

    adjustSize();
    Utilities::moveToCenter(this);
}

AboutSoftwareDialog::~AboutSoftwareDialog() { delete ui; }
