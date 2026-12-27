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

#include "gifwriter.h"

#include <array>
#include <climits>
#include <cstring>

#include <QSaveFile>

#include "define.h"

namespace {
bool hasTransparency(const QImage &image) {
    for (int y = 0; y < image.height(); ++y) {
        auto pixels = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(pixels[x]) < 128) {
                return true;
            }
        }
    }
    return false;
}

QRect changedPixels(const QImage &before, const QImage &after) {
    int left = after.width();
    int top = after.height();
    int right = 0;
    int bottom = 0;
    for (int y = 0; y < after.height(); ++y) {
        auto old = reinterpret_cast<const QRgb *>(before.constScanLine(y));
        auto now = reinterpret_cast<const QRgb *>(after.constScanLine(y));
        if (memcmp(old, now, size_t(after.width()) * sizeof(QRgb)) == 0) {
            continue;
        }
        top = qMin(top, y);
        bottom = y;
        for (int x = 0; x < after.width(); ++x) {
            if (now[x] != old[x]) {
                left = qMin(left, x);
                right = qMax(right, x);
            }
        }
    }
    // Identical frames still contribute their delay to the timeline.
    return left <= right ? QRect(QPoint(left, top), QPoint(right, bottom))
                         : QRect(0, 0, 1, 1);
}
} // namespace

GifWriter::GifWriter(QObject *parent) : QObject(parent) {}

bool GifWriter::save(
    const QString &filename, unsigned int loopCount, qsizetype frameCount,
    const std::function<QPair<int, QImage>(qsizetype)> &frameProvider) {
    if (filename.isEmpty() || frameCount <= 0 || !frameProvider) {
        return false;
    }

    QSaveFile output(filename);
    if (!output.open(QIODevice::WriteOnly)) {
        return false;
    }
    const auto write = [](GifFileType *handle, const GifByteType *data,
                          int size) {
        return int(static_cast<QSaveFile *>(handle->UserData)
                       ->write(reinterpret_cast<const char *>(data), size));
    };
    auto handle = EGifOpen(&output, write, nullptr);
    if (handle) {
        EGifSetGifVersion(handle, true);
        auto [delay, key] = frameProvider(0);
        if (!isSupportedGifCanvas(key.size())) {
            return closeEHandleWithError(handle);
        }
        key = key.convertToFormat(QImage::Format_ARGB32);

        // Reserve palette index zero so disposal-to-background can clear alpha.
        std::array<GifColorType, 2> background{};
        auto global =
            GifMakeMapObject(int(background.size()), background.data());
        if (!global) {
            return closeEHandleWithError(handle);
        }
        const auto screen =
            EGifPutScreenDesc(handle, key.width(), key.height(), 8, 0, global);
        GifFreeMapObject(global);
        if (key.isNull() || screen == GIF_ERROR) {
            return closeEHandleWithError(handle);
        }

        unsigned char params[3] = {1, 0, 0};
        params[1] = (loopCount & 0xFF);
        params[2] = (loopCount >> 8) & 0xFF;

        if (EGifPutExtensionLeader(handle, APPLICATION_EXT_FUNC_CODE) ==
            GIF_ERROR) {
            return closeEHandleWithError(handle);
        }

        if (EGifPutExtensionBlock(handle, 11, (GifByteType *)"NETSCAPE2.0") ==
            GIF_ERROR) {
            return closeEHandleWithError(handle);
        }

        if (EGifPutExtensionBlock(handle, sizeof(params), params) ==
            GIF_ERROR) {
            return closeEHandleWithError(handle);
        }

        if (EGifPutExtensionTrailer(handle) == GIF_ERROR) {
            return closeEHandleWithError(handle);
        }

        if (!m_extString.isEmpty()) {
            if (EGifPutComment(handle, m_extString.data()) == GIF_ERROR) {
                return closeEHandleWithError(handle);
            }
        }

        const auto canvas = key.size();
        QImage previous;
        bool cleared = true;
        for (qsizetype i = 0; i < frameCount; ++i) {
            QImage next;
            int nextDelay = 0;
            if (i + 1 < frameCount) {
                auto frame = frameProvider(i + 1);
                next = frame.second.convertToFormat(QImage::Format_ARGB32);
                nextDelay = frame.first;
                if (next.size() != canvas) {
                    return closeEHandleWithError(handle);
                }
            }
            const bool clearAfter = !next.isNull() && hasTransparency(next);
            const auto rect = cleared || clearAfter
                                  ? key.rect()
                                  : changedPixels(previous, key);
            if (!addFrame(handle, key, rect, delay, clearAfter)) {
                return closeEHandleWithError(handle);
            }
            emit sigUpdateUIProcess();
            previous = std::move(key);
            key = std::move(next);
            delay = nextDelay;
            cleared = clearAfter;
        }

        return closeEHandle(handle) && output.commit();
    }

    return false;
}

void GifWriter::clear() {}

QString GifWriter::extString() const { return QString::fromUtf8(m_extString); }

void GifWriter::setExtString(const QString &newExtString) {
    auto buf = newExtString.toUtf8();
    m_extString = buf.left(255);
}

bool GifWriter::closeEHandle(GifFileType *handle) {
    return EGifCloseFile(handle, nullptr) != GIF_ERROR;
}

bool GifWriter::closeEHandleWithError(GifFileType *handle) {
    closeEHandle(handle);
    return false;
}

bool GifWriter::addFrame(GifFileType *handle, const QImage &image,
                         const QRect &rect, int delay, bool clearAfter) {
    const auto source = image.copy(rect);
    const auto indexed =
        source.convertToFormat(QImage::Format_RGB32)
            .convertToFormat(QImage::Format_Indexed8, Qt::DiffuseDither);
    if (indexed.isNull()) {
        return false;
    }

    constexpr int paletteSize = 256;
    std::array<GifColorType, paletteSize> colors{};
    const auto table = indexed.colorTable();
    auto transparent = NO_TRANSPARENT_COLOR;
    std::array<GifByteType, paletteSize> remap{};
    for (qsizetype i = 0; i < table.size(); ++i) {
        colors[i] = {GifByteType(qRed(table[i])), GifByteType(qGreen(table[i])),
                     GifByteType(qBlue(table[i]))};
        remap[i] = GifByteType(i);
    }
    const bool usesTransparency = clearAfter || hasTransparency(source);
    if (usesTransparency) {
        transparent = qMin(int(table.size()), paletteSize - 1);
        if (table.size() == paletteSize) {
            const auto displaced = colors[transparent];
            auto smallest = INT_MAX;
            for (int i = 0; i < transparent; ++i) {
                const auto candidate = colors[i];
                const int red = candidate.Red - displaced.Red;
                const int green = candidate.Green - displaced.Green;
                const int blue = candidate.Blue - displaced.Blue;
                const int distance = red * red + green * green + blue * blue;
                if (distance < smallest) {
                    smallest = distance;
                    remap[transparent] = GifByteType(i);
                }
            }
        }
    }
    if (transparent > 0) {
        std::swap(colors[0], colors[transparent]);
        for (auto &value : remap) {
            if (value == transparent) {
                value = 0;
            } else if (value == 0) {
                value = GifByteType(transparent);
            }
        }
        transparent = 0;
    }

    int colorCount = 2;
    while (colorCount < table.size() || colorCount <= transparent) {
        colorCount *= 2;
    }
    if (usesTransparency && table.size() == colorCount &&
        colorCount < paletteSize) {
        colorCount *= 2;
    }
    auto palette = GifMakeMapObject(colorCount, colors.data());
    if (!palette) {
        return false;
    }
    GraphicsControlBlock control{
        clearAfter ? DISPOSE_BACKGROUND : DISPOSE_DO_NOT, false,
        qBound(1, delay / 10, 65535), transparent};
    GifByteType extension[4];
    const auto extensionSize = EGifGCBToExtension(&control, extension);
    const auto written =
        EGifPutExtension(handle, GRAPHICS_EXT_FUNC_CODE, extensionSize,
                         extension) != GIF_ERROR &&
        EGifPutImageDesc(handle, rect.x(), rect.y(), rect.width(),
                         rect.height(), false, palette) != GIF_ERROR;
    GifFreeMapObject(palette);
    if (!written) {
        return false;
    }

    QByteArray line(rect.width(), Qt::Uninitialized);
    auto pixels = reinterpret_cast<GifPixelType *>(line.data());
    for (int y = 0; y < rect.height(); ++y) {
        const auto indexes = indexed.constScanLine(y);
        const auto original =
            reinterpret_cast<const QRgb *>(source.constScanLine(y));
        for (int x = 0; x < rect.width(); ++x) {
            pixels[x] = usesTransparency && qAlpha(original[x]) < 128
                            ? 0
                            : remap[indexes[x]];
        }
        if (EGifPutLine(handle, pixels, rect.width()) == GIF_ERROR) {
            return false;
        }
    }
    return true;
}
