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

#ifndef THEMEMANAGER_H
#define THEMEMANAGER_H

#include <QHash>
#include <QIcon>
#include <QObject>
#include <QPointer>
#include <QStyle>

class ThemeManager : public QObject {
    Q_OBJECT

public:
    // These values are stored in existing settings.
    enum class Theme { Dark = 0, Light = 1, System = 2 };
    Q_ENUM(Theme)

    static ThemeManager &instance();
    void setTheme(Theme theme);

    Theme currentTheme() const { return _appliedTheme; }

    const QHash<QString, QColor> &iconColors() const { return _iconColors; }

    QIcon icon(const QString &name) const;

    static QString iconResource(const QString &name);

signals:
    void sigOnThemeChanged(Theme theme);

private:
    ThemeManager();
    void applyTheme(Theme theme);

    QPointer<QStyle> _style;
    Theme _requestedTheme = Theme::Dark;
    Theme _appliedTheme = Theme::Dark;
    QHash<QString, QColor> _iconColors;
    mutable QHash<QString, QIcon> _icons;
};

#endif // THEMEMANAGER_H
