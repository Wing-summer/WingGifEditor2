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

#include "themeiconstyle.h"

#include <QApplication>
#include <QDomDocument>
#include <QFile>
#include <QMetaEnum>
#include <QPainter>
#include <QPixmapCache>
#include <QStyleOption>
#include <QSvgRenderer>

#include "thememanager.h"

ThemeProxyStyle::ThemeProxyStyle(QStyle *base) : QProxyStyle(base) {}

QIcon ThemeProxyStyle::standardIcon(StandardPixmap role,
                                    const QStyleOption *option,
                                    const QWidget *widget) const {
    const auto icon = themedIcon(role);
    return icon.isNull() ? QProxyStyle::standardIcon(role, option, widget)
                         : icon;
}

QPixmap ThemeProxyStyle::standardPixmap(StandardPixmap role,
                                        const QStyleOption *option,
                                        const QWidget *widget) const {
    const auto size =
        QProxyStyle::pixelMetric(PM_SmallIconSize, option, widget);
    auto pixmap = themedIcon(role).pixmap(size, size);
    if (!pixmap.isNull()) {
        return pixmap;
    }
    return QProxyStyle::standardPixmap(role, option, widget);
}

void ThemeProxyStyle::setIcons(const QHash<int, QString> &paths,
                               const QString &iconPrefix) {
    m_paths = paths;
    m_iconPrefix = iconPrefix;
    m_icons.clear();
}

QIcon ThemeProxyStyle::themedIcon(StandardPixmap role) const {
    const auto found = m_icons.constFind(int(role));
    if (found != m_icons.cend()) {
        return found.value();
    }
    auto path = m_paths.value(int(role));
    if (path.isEmpty()) {
        // QSS cannot name every Qt standard role; QRC aliases cover the
        // rest.
        const auto roles = QMetaEnum::fromType<QStyle::StandardPixmap>();
        const auto key = roles.valueToKey(int(role));
        if (!key) {
            return {};
        }
        path = m_iconPrefix + QString::fromLatin1(key) + QStringLiteral(".svg");
        if (!QFile::exists(path)) {
            return {};
        }
    }
    const QIcon icon(path);
    m_icons.insert(int(role), icon);
    return icon;
}

namespace {
void applyRoles(QDomElement element, const QHash<QString, QColor> &colors) {
    for (const auto &property :
         {QStringLiteral("fill"), QStringLiteral("stroke")}) {
        const QString attribute = QStringLiteral("data-theme-") + property;
        const auto color = colors.value(element.attribute(attribute));
        if (color.isValid()) {
            element.setAttribute(property, color.name());
        }
    }
    for (auto child = element.firstChildElement(); !child.isNull();
         child = child.nextSiblingElement()) {
        applyRoles(child, colors);
    }
}
} // namespace

ThemeIconEngine::ThemeIconEngine(const QString &path)
    : m_path(path), m_original(path) {}

QIconEngine *ThemeIconEngine::clone() const {
    return new ThemeIconEngine(*this);
}

bool ThemeIconEngine::isNull() { return m_original.isNull(); }

QPixmap ThemeIconEngine::pixmap(const QSize &size, QIcon::Mode mode,
                                QIcon::State state) {
    return scaledPixmap(size, mode, state, 1.0);
}

QPixmap ThemeIconEngine::scaledPixmap(const QSize &size, QIcon::Mode mode,
                                      QIcon::State state, qreal scale) {
    const auto &theme = ThemeManager::instance();
    if (theme.currentTheme() != ThemeManager::Theme::Light) {
        return m_original.pixmap(size, scale, mode, state);
    }
    const auto palette = QApplication::palette();
    const auto key = QStringLiteral("winggif/%1/%2x%3/%4/%5/%6/%7")
                         .arg(m_path)
                         .arg(size.width())
                         .arg(size.height())
                         .arg(scale)
                         .arg(int(mode))
                         .arg(int(state))
                         .arg(palette.cacheKey());
    QPixmap image;
    if (QPixmapCache::find(key, &image)) {
        return image;
    }
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto data = file.readAll();
    QDomDocument document;
    if (!data.contains("data-theme-") || !document.setContent(data)) {
        image = m_original.pixmap(size, scale, mode, state);
    } else {
        applyRoles(document.documentElement(), theme.iconColors());
        QSvgRenderer renderer(document.toByteArray(0));
        if (!renderer.isValid()) {
            return m_original.pixmap(size, scale, mode, state);
        }
        image = QPixmap(size * scale);
        image.fill(Qt::transparent);
        renderer.setAspectRatioMode(Qt::KeepAspectRatio);
        {
            QPainter painter(&image);
            renderer.render(&painter);
        }
        image.setDevicePixelRatio(scale);
        if (mode == QIcon::Disabled || mode == QIcon::Selected) {
            QStyleOption option;
            option.palette = palette;
            image = QApplication::style()->generatedIconPixmap(mode, image,
                                                               &option);
            image.setDevicePixelRatio(scale);
        }
    }
    QPixmapCache::insert(key, image);
    return image;
}

void ThemeIconEngine::paint(QPainter *painter, const QRect &rect,
                            QIcon::Mode mode, QIcon::State state) {
    const auto ratio = painter->device()->devicePixelRatioF();
    painter->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, ratio));
}
