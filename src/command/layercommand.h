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

#ifndef LAYERCOMMAND_H
#define LAYERCOMMAND_H

#include "undocommand.h"

class LayerCommand final : public UndoCommand {
public:
    explicit LayerCommand(GifContentModel *model, GifLayers next,
                          FrameIds affected, const QUuid &typing = {},
                          QUndoCommand *parent = nullptr);

public:
    virtual void undo() override;
    virtual void redo() override;
    virtual int id() const override;
    virtual bool mergeWith(const QUndoCommand *other) override;

private:
    GifLayers _other;
    FrameIds _affected;
    QUuid _typing;
};

#endif // LAYERCOMMAND_H
