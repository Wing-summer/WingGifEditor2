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

#ifndef GIFFRAME_H
#define GIFFRAME_H

#include <QImage>
#include <QSharedPointer>
#include <QString>

class GifFrameSource;

class GifFrame {
    Q_DISABLE_COPY_MOVE(GifFrame)
public:
    explicit GifFrame(const QImage &image, int delay);
    explicit GifFrame(const QSharedPointer<GifFrameSource> &source,
                      qsizetype index, const QSize &size, int delay);

public:
    inline bool isIndexed() const { return !_source.isNull(); }

    QSharedPointer<GifFrame> duplicate() const;

    QImage image() const;
    QSize size() const;

    inline quint64 id() const { return _id; }

    quint64 cacheKey() const;
    const QString &fileName() const;
    bool isValidFrame() const;

    int delay() const;
    void setDelay(int newDelay);

private:
    friend class GifContentModel;
    quint64 _id = 0;
    GifFrame() = default;
    QSharedPointer<const QString> _path;
    QSharedPointer<GifFrameSource> _source;
    qsizetype _index = -1;
    QSize _size;
    quint64 _key = 0;
    int _delay = 0;
};

#endif // GIFFRAME_H
