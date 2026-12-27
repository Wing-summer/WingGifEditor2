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

#ifndef THEMEICONSTYLE_H
#define THEMEICONSTYLE_H

#include <QHash>
#include <QIcon>
#include <QIconEngine>
#include <QProxyStyle>

class ThemeProxyStyle final : public QProxyStyle {
public:
    explicit ThemeProxyStyle(QStyle *base);

public:
    virtual QIcon standardIcon(StandardPixmap role, const QStyleOption *option,
                               const QWidget *widget) const override;

    virtual QPixmap standardPixmap(StandardPixmap role,
                                   const QStyleOption *option,
                                   const QWidget *widget) const override;

    void setIcons(const QHash<int, QString> &paths, const QString &iconPrefix);

private:
    QIcon themedIcon(StandardPixmap role) const;

private:
    QHash<int, QString> m_paths;
    QString m_iconPrefix;
    mutable QHash<int, QIcon> m_icons;
};

class ThemeIconEngine final : public QIconEngine {
public:
    explicit ThemeIconEngine(const QString &path);

public:
    QIconEngine *clone() const override;
    bool isNull() override;
    QPixmap pixmap(const QSize &size, QIcon::Mode mode,
                   QIcon::State state) override;
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode,
                         QIcon::State state, qreal scale) override;
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode,
               QIcon::State state) override;

private:
    QString m_path;
    QIcon m_original;
};

#endif // THEMEICONSTYLE_H
