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

#include "editorsettingdialog.h"
#include "ui_editorsettingdialog.h"

#include <QMetaEnum>
#include <QPushButton>

#include "class/settings/languagemanager.h"
#include "class/settings/settingmanager.h"
#include "class/settings/thememanager.h"
#include "utilities.h"

EditorSettingDialog::EditorSettingDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::EditorSettingDialog) {
    setMinimumSize(400, 400);
    ui->setupUi(this);

    auto set = &SettingManager::instance();
    ui->cbLanguage->addItem(tr("System default"));

    auto &lang = LanguageManager::instance();
    const auto langs = lang.langs();
    for (const auto &l : langs) {
        ui->cbLanguage->addItem(lang.langDisplay(l), l);
    }
    connect(ui->cbLanguage, &QComboBox::currentIndexChanged, set,
            [this](int index) {
                auto data = ui->cbLanguage->itemData(index).toString();
                SettingManager::instance().setDefaultLang(data);
            });

    ui->cbTheme->addItems({tr("Dark"), tr("Light"), tr("System default")});
    connect(ui->cbTheme, &QComboBox::currentIndexChanged, set,
            &SettingManager::setThemeID);

    connect(ui->cbNativeTitile, &QCheckBox::toggled, set,
            &SettingManager::setUseNativeTitleBar);
    connect(ui->cbNativeFileDialog, &QCheckBox::toggled, set,
            &SettingManager::setUseNativeFileDialog);

    ui->cbWinState->addItems(
        {tr("Normal"), tr("Maximized"), tr("Full Screen")});
    connect(ui->cbWinState, &QComboBox::currentIndexChanged, this,
            [](int index) {
                Qt::WindowState state = Qt::WindowState::WindowMaximized;
                switch (index) {
                case 0:
                    state = Qt::WindowState::WindowNoState;
                    break;
                case 1:
                    state = Qt::WindowState::WindowMaximized;
                    break;
                default:
                    state = Qt::WindowState::WindowFullScreen;
                    break;
                }
                SettingManager::instance().setDefaultWinState(state);
            });

    Utilities::addSpecialMark(ui->lblLanguage);
    Utilities::addSpecialMark(ui->lblRestartTip);
    Utilities::addSpecialMark(ui->lblWinState);

    adjustSize();

    reload();

    setWindowTitle(tr("Settings"));
    setWindowIcon(ICONRES(QStringLiteral("setting")));
}

EditorSettingDialog::~EditorSettingDialog() { delete ui; }

void EditorSettingDialog::reload() {
    ui->cbLanguage->blockSignals(true);
    ui->cbTheme->blockSignals(true);
    ui->cbNativeTitile->blockSignals(true);
    ui->cbWinState->blockSignals(true);

    auto &set = SettingManager::instance();
    auto langs = LanguageManager::instance().langs();
    auto lang = set.defaultLang();
    if (lang.isEmpty()) {
        ui->cbLanguage->setCurrentIndex(0);
    } else {
        ui->cbLanguage->setCurrentIndex(langs.indexOf(lang) + 1);
    }

    ui->cbTheme->setCurrentIndex(set.themeID());

    ui->cbNativeTitile->setChecked(
        SettingManager::instance().useNativeTitleBar());
    ui->cbNativeFileDialog->setChecked(
        SettingManager::instance().useNativeFileDialog());

    int s;
    switch (set.defaultWinState()) {
    case Qt::WindowNoState:
    case Qt::WindowActive:
        s = 0;
        break;
    case Qt::WindowMinimized:
    case Qt::WindowMaximized:
        s = 1;
        break;
    case Qt::WindowFullScreen:
        s = 2;
        break;
    }

    ui->cbWinState->setCurrentIndex(s);

    ui->cbLanguage->blockSignals(false);
    ui->cbTheme->blockSignals(false);
    ui->cbNativeTitile->blockSignals(false);
    ui->cbWinState->blockSignals(false);
}
