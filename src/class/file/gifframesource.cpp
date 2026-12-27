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

#include "gifframesource.h"

#include <QPainter>
#include <QScopeGuard>
#include <QTemporaryFile>

GifFrameSource::~GifFrameSource() {
    if (!_path.isEmpty()) {
        QFile::remove(_path);
    }
}

bool GifFrameSource::snapshot(QFile &input) {
    // The document and clipboard must survive replacing the original file.
    QTemporaryFile file;
    if (!file.open()) {
        return false;
    }
    QByteArray buffer(256 * 1024, Qt::Uninitialized);
    while (!input.atEnd()) {
        const auto count = input.read(buffer.data(), buffer.size());
        if (count <= 0 || file.write(buffer.constData(), count) != count) {
            return false;
        }
    }
    if (!file.flush()) {
        return false;
    }
    _path = file.fileName();
    file.setAutoRemove(false);
    return true;
}

const QString &GifFrameSource::fileName() const { return _path; }

void GifFrameSource::append(const Entry &entry) { _entries.append(entry); }

int GifFrameSource::read(GifFileType *handle, GifByteType *data, int length) {
    auto file = static_cast<QFile *>(handle->UserData);
    return int(file->read(reinterpret_cast<char *>(data), length));
}

QImage GifFrameSource::image(qsizetype index) {
    QMutexLocker guard(&_mutex);
    Q_ASSERT(index >= 0 && index < _entries.size());
    QFile file(_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    auto handle = DGifOpen(&file, read, nullptr);
    if (!handle) {
        return {};
    }
    const auto close =
        qScopeGuard([handle] { DGifCloseFile(handle, nullptr); });

    // Resume at the post-disposal canvas or a complete opaque frame.
    // DISPOSE_PREVIOUS always needs the canvas preceding that frame.
    qsizetype first = index;
    while (first > 0 && first != _next && !_entries.at(first).independent) {
        --first;
    }
    QImage canvas;
    if (first == _next) {
        canvas = _canvas;
    }
    QImage result;
    for (auto i = first; i <= index; ++i) {
        const auto &entry = _entries.at(i);
        if (!file.seek(entry.offset) ||
            DGifGetImageHeader(handle) == GIF_ERROR) {
            return {};
        }
        result = decode(handle, entry, canvas);
        if (result.isNull()) {
            return {};
        }
    }
    _next = index + 1;
    if (_next < _entries.size() && !_entries.at(_next).independent) {
        _canvas = std::move(canvas);
    } else {
        _canvas = {};
    }
    return result;
}

QImage GifFrameSource::decode(GifFileType *handle, const Entry &entry,
                              QImage &canvas) {
    const auto &desc = handle->Image;
    const auto colors = desc.ColorMap ? desc.ColorMap : handle->SColorMap;
    if (!colors) {
        return {};
    }
    QImage patch(desc.Width, desc.Height, QImage::Format_Indexed8);
    if (patch.isNull()) {
        return {};
    }
    patch.setColorCount(colors->ColorCount);
    for (int i = 0; i < colors->ColorCount; ++i) {
        const auto &color = colors->Colors[i];
        patch.setColor(i, qRgba(color.Red, color.Green, color.Blue,
                                i == entry.transparent ? 0 : 255));
    }
    constexpr int offsets[] = {0, 4, 2, 1};
    constexpr int steps[] = {8, 8, 4, 2};
    const int passes = desc.Interlace ? 4 : 1;
    for (int pass = 0; pass < passes; ++pass) {
        const int step = desc.Interlace ? steps[pass] : 1;
        for (int y = offsets[pass]; y < desc.Height; y += step) {
            if (DGifGetLine(handle, patch.scanLine(y), desc.Width) ==
                GIF_ERROR) {
                return {};
            }
        }
    }
    QColor background = Qt::transparent;
    if (entry.transparent == NO_TRANSPARENT_COLOR && handle->SColorMap &&
        handle->SBackGroundColor < handle->SColorMap->ColorCount) {
        const auto &color = handle->SColorMap->Colors[handle->SBackGroundColor];
        background = QColor(color.Red, color.Green, color.Blue);
    }
    if (canvas.isNull()) {
        canvas = QImage(handle->SWidth, handle->SHeight, QImage::Format_ARGB32);
        if (canvas.isNull()) {
            return {};
        }
        canvas.fill(background);
    }
    auto composed = canvas;
    {
        QPainter painter(&composed);
        painter.drawImage(desc.Left, desc.Top, patch);
    }
    if (entry.disposal != DISPOSE_PREVIOUS) {
        canvas = composed;
        if (entry.disposal == DISPOSE_BACKGROUND) {
            QPainter painter(&canvas);
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.fillRect(desc.Left, desc.Top, desc.Width, desc.Height,
                             background);
        }
    }
    return composed;
}
