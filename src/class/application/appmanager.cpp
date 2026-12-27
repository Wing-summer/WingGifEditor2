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

#include "appmanager.h"
#ifdef WINGHEX_USE_FRAMELESS
#include "class/framelesshelper.h"
#endif

#include <QFont>

#include "class/settings/languagemanager.h"
#include "class/settings/settingmanager.h"
#include "class/settings/thememanager.h"
#include "dbghelper.h"
#include "dialog/mainwindow.h"

AppManager *AppManager::_instance = nullptr;

AppManager::AppManager(int &argc, char *argv[]) : QApplication(argc, argv) {
    ASSERT_SINGLETON;

    setApplicationName(APP_NAME);
    setOrganizationName(APP_ORG);
    setApplicationVersion(WINGGIF_VERSION);

    auto args = arguments();
    ThemeManager::instance().setTheme(
        ThemeManager::Theme(SettingManager::instance().themeID()));
    LanguageManager::instance();

#ifdef WINGHEX_USE_FRAMELESS
    FramelessHelper::initialize();
#endif
    _w = new MainWindow;

    if (args.size() > 1) {
        // only try to open the first file
        openFile(args.at(1));
    }

    _instance = this;
}

AppManager::~AppManager() {
    _w->deleteLater();
    _w = nullptr;
}

AppManager *AppManager::instance() { return _instance; }

MainWindow *AppManager::mainWindow() const { return _w; }

void AppManager::openFile(const QString &file) { _w->openGif(file); }
