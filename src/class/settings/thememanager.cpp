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

#include "thememanager.h"

#include <QApplication>
#include <QFile>
#include <QStyleFactory>
#include <QStyleHints>

#include "themeiconstyle.h"
#include "themestylesheet.h"

ThemeManager::ThemeManager() {
    connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this,
            [this](Qt::ColorScheme) {
                if (_requestedTheme == Theme::System) {
                    setTheme(Theme::System);
                }
            });
}

ThemeManager &ThemeManager::instance() {
    static ThemeManager manager;
    return manager;
}

void ThemeManager::setTheme(Theme theme) {
    _requestedTheme = theme;
    if (theme == Theme::System) {
        theme = qApp->styleHints()->colorScheme() == Qt::ColorScheme::Dark
                    ? Theme::Dark
                    : Theme::Light;
    }
    applyTheme(theme);
}

void ThemeManager::applyTheme(Theme theme) {
    if (_style && theme == _appliedTheme) {
        return;
    }
    const auto basePath = theme == Theme::Dark ? QStringLiteral(":/dark/")
                                               : QStringLiteral(":/light/");
    QFile file(basePath + QStringLiteral("stylesheet.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("Could not open the application theme");
        return;
    }

    auto sheet = QString::fromUtf8(file.readAll());
    const auto settings = ThemeStyleSheet::extractSettings(sheet);
    auto proxy = static_cast<ThemeProxyStyle *>(_style.data());
    if (!proxy) {
        proxy = new ThemeProxyStyle(
            QStyleFactory::create(QStringLiteral("Fusion")));
        proxy->setIcons(settings.standardIcons,
                        basePath + QStringLiteral("standard-icons/"));
        _style = proxy;
        qApp->setStyle(proxy);
    } else {
        proxy->setIcons(settings.standardIcons,
                        basePath + QStringLiteral("standard-icons/"));
    }
    _appliedTheme = theme;
    _iconColors = settings.iconColors;
    auto palette = proxy->standardPalette();
    for (auto it = settings.paletteColors.cbegin();
         it != settings.paletteColors.cend(); ++it) {
        palette.setColor(it.key(), it.value());
    }
    qApp->setPalette(palette);
    qApp->setStyleSheet(sheet);
    emit sigOnThemeChanged(theme);
}

QString ThemeManager::iconResource(const QString &name) {
    return QStringLiteral(":/com.wingsummer.winggif/images/") + name +
           QStringLiteral(".svg");
}

QIcon ThemeManager::icon(const QString &name) const {
    const auto found = _icons.constFind(name);
    if (found != _icons.cend()) {
        return found.value();
    }
    const auto path = iconResource(name);
    const QIcon icon(new ThemeIconEngine(path));
    _icons.insert(name, icon);
    return icon;
}
