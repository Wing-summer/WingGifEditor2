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

#include "layercommand.h"

#include <utility>

LayerCommand::LayerCommand(GifContentModel *model, GifLayers next,
                           FrameIds affected, const QUuid &typing,
                           QUndoCommand *parent)
    : UndoCommand(model, parent), _other(std::move(next)),
      _affected(std::move(affected)), _typing(typing) {}

void LayerCommand::undo() {
    // Swapping the shared data restores a split and its edit in one step.
    model()->swapLayers(_other, _affected);
}

void LayerCommand::redo() { undo(); }

int LayerCommand::id() const {
    constexpr int TextEdit = 1;
    return _typing.isNull() ? -1 : TextEdit;
}

bool LayerCommand::mergeWith(const QUndoCommand *other) {
    const auto edit = dynamic_cast<const LayerCommand *>(other);
    return edit && _typing == edit->_typing && _affected == edit->_affected;
}
