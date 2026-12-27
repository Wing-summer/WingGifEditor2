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

#ifndef DEFINE_H
#define DEFINE_H

#include <cstdint>

#include <QImageReader>
#include <QSize>

constexpr auto FRAME_COUNT_LIMIT = 400;
constexpr auto FRAME_DEFAULT_DELAY = 40;
constexpr int FRAME_MAX_SIZE = UINT16_MAX;

[[nodiscard]] inline bool isSupportedGifCanvas(const QSize &size) {
    constexpr qint64 megabyte = 1024 * 1024;
    constexpr qint64 maxRasterBytes = 256 * megabyte;
    const auto readerLimit = QImageReader::allocationLimit();
    const auto byteBudget = readerLimit > 0
                                ? qMin(maxRasterBytes, readerLimit * megabyte)
                                : maxRasterBytes;
    return !size.isEmpty() && size.width() <= FRAME_MAX_SIZE &&
           size.height() <= FRAME_MAX_SIZE &&
           qint64(size.width()) * size.height() <= byteBudget / 4;
}

#endif // DEFINE_H
