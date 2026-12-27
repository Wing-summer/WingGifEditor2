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

#include "imagesequencelist.h"

#include <algorithm>

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>

void ImageSequenceList::dragEnterEvent(QDragEnterEvent *event) {
    if (acceptFiles(event)) {
        return;
    }
    QListWidget::dragEnterEvent(event);
}

void ImageSequenceList::dragMoveEvent(QDragMoveEvent *event) {
    if (acceptFiles(event)) {
        return;
    }
    QListWidget::dragMoveEvent(event);
}

void ImageSequenceList::dropEvent(QDropEvent *event) {
    if (acceptFiles(event)) {
        QStringList paths;
        for (const auto &url : event->mimeData()->urls()) {
            if (url.isLocalFile()) {
                paths.append(url.toLocalFile());
            }
        }
        emit filesDropped(paths);
        return;
    }
    QListWidget::dropEvent(event);
    emit reordered();
}

bool ImageSequenceList::acceptFiles(QDropEvent *event) const {
    if (event->source() == this || !event->mimeData()->hasUrls() ||
        !event->possibleActions().testFlag(Qt::CopyAction)) {
        return false;
    }
    const auto urls = event->mimeData()->urls();
    if (std::none_of(urls.cbegin(), urls.cend(),
                     [](const QUrl &url) { return url.isLocalFile(); })) {
        return false;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    return true;
}
