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

#include "rotateframecommand.h"

RotateFrameCommand::RotateFrameCommand(GifContentModel *model, bool isclockwise,
                                       QUndoCommand *parent)
    : UndoCommand(model, parent), clockwise(isclockwise) {}

void RotateFrameCommand::undo() {
    auto gif = model();
    gif->restoreTransform(_cached, false);
    if (auto editor = gif->linkedGifEditor()) {
        editor->fitOpenSize();
    }
}

void RotateFrameCommand::redo() {
    auto gif = model();
    if (_cached.isValid()) {
        gif->restoreTransform(_cached, true);
    } else {
        _cached = gif->rotateFrames(clockwise);
        if (!_cached.isValid()) {
            setObsolete(true);
            return;
        }
    }
    if (auto editor = gif->linkedGifEditor()) {
        editor->fitOpenSize();
    }
}
