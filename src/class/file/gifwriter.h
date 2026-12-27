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

#ifndef GIFWRITER_H
#define GIFWRITER_H

#include <functional>

#include <QImage>
#include <QObject>
#include <QString>

#include "giflib/gif_lib.h"

class GifWriter : public QObject {
    Q_OBJECT
public:
    explicit GifWriter(QObject *parent = nullptr);

    bool
    save(const QString &filename, unsigned int loopCount, qsizetype frameCount,
         const std::function<QPair<int, QImage>(qsizetype)> &frameProvider);

    void clear();

    QString extString() const;

    void setExtString(const QString &newExtString);

signals:
    void sigUpdateUIProcess();

private:
    bool closeEHandle(GifFileType *handle);

    bool closeEHandleWithError(GifFileType *handle);

    bool addFrame(GifFileType *handle, const QImage &image, const QRect &rect,
                  int delay, bool clearAfter);

private:
    QByteArray m_extString;
};

#endif // GIFWRITER_H
