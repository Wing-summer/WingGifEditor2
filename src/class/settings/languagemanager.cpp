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

#include "languagemanager.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QTranslator>

#include "settingmanager.h"

LanguageManager &LanguageManager::instance() {
    static LanguageManager manager;
    return manager;
}

LanguageManager::LanguageManager() {
    m_langs = {QStringLiteral("en_US"), QStringLiteral("zh_CN"),
               QStringLiteral("zh_TW")};
    m_langMap = {{QStringLiteral("en_US"), QStringLiteral("English")},
                 {QStringLiteral("zh_CN"), QStringLiteral("简体中文")},
                 {QStringLiteral("zh_TW"), QStringLiteral("繁體中文")}};
    for (const auto &lang : m_langs) {
        m_langsDisplay.append(m_langMap.value(lang));
    }

    const auto requested = SettingManager::instance().defaultLang();
    const QLocale locale =
        requested.isEmpty() ? QLocale::system() : QLocale(requested);
    const auto code = locale.name();
    _defaultLocale = QLocale(QLocale::English, QLocale::UnitedStates);
    if (code != QStringLiteral("zh_CN") && code != QStringLiteral("zh_TW")) {
        return;
    }
    auto translator = new QTranslator(this);
    if (!translator->load(QStringLiteral(":/i18n/" APP_NAME "_") + code)) {
        delete translator;
        return;
    }
    _defaultLocale = locale;
    qApp->installTranslator(translator);

    auto qtTranslator = new QTranslator(this);
    if (qtTranslator->load(
            QStringLiteral("qtbase_") + code,
            QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        qApp->installTranslator(qtTranslator);
    } else {
        delete qtTranslator;
    }
}

QString LanguageManager::currentLang() const { return _defaultLocale.name(); }

QLocale LanguageManager::defaultLocale() const { return _defaultLocale; }

QStringList LanguageManager::langs() const { return m_langs; }

QString LanguageManager::langDisplay(const QString &lang) const {
    return m_langMap.value(lang, lang);
}

QStringList LanguageManager::langsDisplay() const { return m_langsDisplay; }
