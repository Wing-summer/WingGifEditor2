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

#include "cropimagecommand.h"

CropImageCommand::CropImageCommand(GifContentModel *model, const QRect &rect,
                                   QUndoCommand *parent)
    : UndoCommand(model, parent), _rect(rect) {}

void CropImageCommand::undo() {
    Q_ASSERT(_cached.isValid());
    auto gif = model();
    gif->restoreTransform(_cached, false);
    if (auto editor = gif->linkedGifEditor()) {
        editor->fitOpenSize();
    }
}

void CropImageCommand::redo() {
    auto gif = model();
    if (_cached.isValid()) {
        gif->restoreTransform(_cached, true);
    } else {
        _cached = gif->cropFrames(_rect);
        if (!_cached.isValid()) {
            setObsolete(true);
            return;
        }
    }
    if (auto editor = gif->linkedGifEditor()) {
        editor->fitOpenSize();
    }
}
