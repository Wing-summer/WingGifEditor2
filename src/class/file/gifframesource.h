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

#ifndef GIFFRAMESOURCE_H
#define GIFFRAMESOURCE_H

#include <QFile>
#include <QImage>
#include <QMutex>
#include <QVector>

#include "giflib/gif_lib.h"

class GifFrameSource {
public:
    struct Entry {
        qint64 offset;
        int disposal;
        int transparent;
        bool independent;
    };

    ~GifFrameSource();

    bool snapshot(QFile &input);
    const QString &fileName() const;
    void append(const Entry &entry);
    QImage image(qsizetype index);
    static int read(GifFileType *handle, GifByteType *data, int length);

private:
    QImage decode(GifFileType *handle, const Entry &entry, QImage &canvas);

    QString _path;
    QVector<Entry> _entries;
    QMutex _mutex;
    qsizetype _next = 0;
    QImage _canvas;
};

#endif // GIFFRAMESOURCE_H
