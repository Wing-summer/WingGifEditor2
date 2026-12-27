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

#include "gifframe.h"

#include <atomic>

#include <QFile>
#include <QTemporaryDir>
#include <QTemporaryFile>

#include "gifframesource.h"

static std::atomic<quint64> nextKey{1};

GifFrame::GifFrame(const QImage &image, int delay) {
    if (image.isNull() || delay < 10 || delay > 655350) {
        return;
    }
    static const QTemporaryDir cache;
    if (!cache.isValid()) {
        return;
    }
    QTemporaryFile file(cache.filePath(QStringLiteral("frame_XXXXXX.png")));
    if (file.open() && image.save(&file, "PNG") && file.flush()) {

        _key = nextKey.fetch_add(1, std::memory_order_relaxed);
        _id = _key;
        _path = QSharedPointer<const QString>(new QString(file.fileName()),
                                              [](const QString *path) {
                                                  QFile::remove(*path);
                                                  delete path;
                                              });
        _size = image.size();
        file.setAutoRemove(false);
        setDelay(delay);
    }
}

GifFrame::GifFrame(const QSharedPointer<GifFrameSource> &source,
                   qsizetype index, const QSize &size, int delay)
    : _source(source), _index(index), _size(size) {
    Q_ASSERT(source);
    _id = _key = nextKey.fetch_add(1, std::memory_order_relaxed);
    setDelay(delay);
}

QSharedPointer<GifFrame> GifFrame::duplicate() const {
    Q_ASSERT(isValidFrame());
    QSharedPointer<GifFrame> result(new GifFrame);
    result->_path = _path;
    result->_source = _source;
    result->_index = _index;
    result->_size = _size;
    result->_delay = _delay;
    result->_key = nextKey.fetch_add(1, std::memory_order_relaxed);
    result->_id = result->_key;
    return result;
}

QImage GifFrame::image() const {
    return _source ? _source->image(_index) : QImage(fileName(), "PNG");
}

QSize GifFrame::size() const { return _size; }

quint64 GifFrame::cacheKey() const { return _key; }

const QString &GifFrame::fileName() const {
    if (_source) {
        return _source->fileName();
    }
    static const QString empty;
    return _path ? *_path : empty;
}

bool GifFrame::isValidFrame() const { return _source || !_path.isNull(); }

int GifFrame::delay() const { return _delay; }

void GifFrame::setDelay(int newDelay) {
    Q_ASSERT(newDelay > 0);
    _delay = qBound(1LL, (newDelay + 5LL) / 10, 65535LL) * 10;
}
