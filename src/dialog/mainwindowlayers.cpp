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

#include <QCheckBox>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QMenu>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include "mainwindow.h"

namespace {
constexpr int GroupRole = Qt::UserRole + 1;

QString frameRanges(const QVector<int> &rows) {
    QStringList ranges;
    for (int i = 0; i < rows.size(); ++i) {
        const int start = rows.at(i);
        while (i + 1 < rows.size() && rows.at(i + 1) == rows.at(i) + 1) {
            ++i;
        }
        if (rows.at(i) == start) {
            ranges.append(QString::number(start + 1));
        } else {
            ranges.append(
                QStringLiteral("%1–%2").arg(start + 1).arg(rows.at(i) + 1));
        }
    }
    return ranges.join(QStringLiteral(", "));
}
} // namespace

void MainWindow::showLayers() {
    startDrawingTool();
    if (!_editor->drawingActive()) {
        return;
    }
    auto page = new QWidget(this);
    auto layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto grouped = new QCheckBox(tr("Group layers"), page);
    grouped->setChecked(_groupedLayers);
    grouped->setToolTip(tr("Turn off to drag layers in stacking order"));
    connect(grouped, &QCheckBox::toggled, this, &MainWindow::setGroupedLayers);
    layout->addWidget(grouped);
    auto list = new QListWidget(page);
    layout->addWidget(list, 1);
    list->setObjectName(QStringLiteral("drawingLayers"));

    list->setIconSize(QSize(10, 10));
    list->setDefaultDropAction(Qt::MoveAction);
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    list->setTextElideMode(Qt::ElideMiddle);
    connect(list, &QListWidget::itemClicked, this,
            &MainWindow::selectDrawingLayer);
    connect(list, &QListWidget::itemChanged, this,
            &MainWindow::changeLayerVisibility);
    connect(list->model(), &QAbstractItemModel::rowsMoved, this,
            &MainWindow::moveDrawingLayer);
    connect(list, &QListWidget::customContextMenuRequested, this,
            &MainWindow::showLayerMenu);
    _actionSidebar->present(tr("Layers"), page);
    _layers = list;
    setGroupedLayers(_groupedLayers);
}

void MainWindow::setGroupedLayers(bool grouped) {
    _groupedLayers = grouped;
    _layers->setDragDropMode(grouped ? QAbstractItemView::NoDragDrop
                                     : QAbstractItemView::InternalMove);
    _layers->setSelectionMode(grouped ? QAbstractItemView::ExtendedSelection
                                      : QAbstractItemView::SingleSelection);
    refreshLayers();
}

void MainWindow::refreshLayers() {
    if (!_layers || !_editor->drawingActive()) {
        return;
    }
    QSignalBlocker guard(_layers);
    const auto current = _layers->currentItem();
    const auto active =
        current ? current->data(Qt::UserRole).toUuid() : QUuid();
    const int scroll = _layers->verticalScrollBar()->value();
    _layers->clear();
    const auto &layers = _model->layers();
    const auto &scope = _editor->scope();
    QHash<quint64, int> positions;
    for (int i = 0; i < _model->frameCount(); ++i) {
        positions.insert(_model->frame(i)->id(), i);
    }
    const QStringList types{tr("Shapes"), tr("Text"), tr("Pictures"),
                            tr("Effects")};
    QStringList order;
    QHash<QString, QList<QListWidgetItem *>> groups;
    for (auto it = layers.crbegin(); it != layers.crend(); ++it) {
        if (!it->frames.intersects(scope)) {
            continue;
        }
        QVector<int> rows;
        for (auto id : it->frames) {
            if (positions.contains(id)) {
                rows.append(positions.value(id));
            }
        }
        std::sort(rows.begin(), rows.end());
        auto label = tr("%1 · Frames %2").arg(it->name, frameRanges(rows));
        if (it->locked) {
            label = tr("Locked · %1").arg(label);
        }
        if (_editor->outside(it->id)) {
            label = tr("Outside canvas · %1").arg(label);
        }
        auto item = new QListWidgetItem(label);
        QString key;
        if (_groupedLayers) {
            if (!it->group.isEmpty()) {
                key = QStringLiteral("/") + it->group;
            } else if (it->type == GifLayer::Type::Path &&
                       !it->name.isEmpty()) {
                key = QStringLiteral(":") + it->name;
            } else {
                key = QStringLiteral(":") + types.at(int(it->type));
            }
        }
        if (!groups.contains(key)) {
            order.append(key);
        }
        groups[key].append(item);
        item->setToolTip(label);
        item->setData(Qt::UserRole, it->id);
        item->setCheckState(it->visible ? Qt::Checked : Qt::Unchecked);
        auto flags = item->flags() & ~Qt::ItemIsDropEnabled;
        if (it->locked) {
            flags &= ~Qt::ItemIsDragEnabled;
        }
        item->setFlags(flags);
    }
    for (const auto &key : std::as_const(order)) {
        const auto &items = groups[key];
        const bool collapsed = _groupedLayers && _collapsedGroups.contains(key);
        if (_groupedLayers) {
            const auto name = key.sliced(1);
            auto header = new QListWidgetItem(
                tr("%1 (%2)").arg(name).arg(items.size()), _layers);
            header->setData(GroupRole, key);
            header->setFlags(Qt::ItemIsEnabled);
            header->setBackground(
                ActionSidebar::headerColor(_layers->palette()));
            header->setForeground(_layers->palette().windowText());
            header->setIcon(style()->standardIcon(
                collapsed ? QStyle::SP_ArrowRight : QStyle::SP_ArrowDown));
        }
        for (auto item : items) {
            _layers->addItem(item);
            item->setHidden(collapsed);
            if (!collapsed && item->data(Qt::UserRole).toUuid() == active) {
                _layers->setCurrentItem(item);
            }
        }
    }
    syncLayerSelection();
    _layers->verticalScrollBar()->setValue(scroll);
}

void MainWindow::syncLayerSelection() {
    if (!_layers || !_editor->drawingActive()) {
        return;
    }
    const auto ids = _editor->selectedLayers();
    if (ids.isEmpty()) {
        return;
    }
    _layers->clearSelection();
    for (int i = 0; i < _layers->count(); ++i) {
        auto item = _layers->item(i);
        if (!item->isHidden() &&
            ids.contains(item->data(Qt::UserRole).toUuid())) {
            _layers->setCurrentItem(item, QItemSelectionModel::Select);
            if (!_groupedLayers) {
                break;
            }
        }
    }
}

void MainWindow::toggleLayerGroup(QListWidgetItem *header) {
    QSignalBlocker guard(_layers);
    const auto key = header->data(GroupRole).toString();
    const bool collapse = !_collapsedGroups.remove(key);
    if (collapse) {
        _collapsedGroups.insert(key);
    }
    header->setIcon(style()->standardIcon(collapse ? QStyle::SP_ArrowRight
                                                   : QStyle::SP_ArrowDown));
    for (int row = _layers->row(header) + 1; row < _layers->count(); ++row) {
        auto item = _layers->item(row);
        if (item->data(GroupRole).isValid()) {
            break;
        }
        if (collapse) {
            item->setSelected(false);
        }
        item->setHidden(collapse);
    }
}

void MainWindow::selectDrawingLayer(QListWidgetItem *item) {
    if (item->data(GroupRole).isValid()) {
        toggleLayerGroup(item);
        return;
    }
    if (_layers->selectedItems().size() > 1 || !item->isSelected()) {
        return;
    }
    const auto id = item->data(Qt::UserRole).toUuid();
    const auto &layers = _model->layers();
    const int index = LayerStack::indexOf(layers, id);
    if (index < 0) {
        return;
    }
    const auto &frames = layers[index].frames;
    if (!frames.contains(_editor->previewId())) {
        for (int row = 0; row < _model->frameCount(); ++row) {
            const auto key = _model->frame(row)->id();
            if (frames.contains(key) && _editor->scope().contains(key)) {
                _gallery->selectionModel()->setCurrentIndex(
                    _model->index(row), QItemSelectionModel::NoUpdate);
                _gallery->scrollTo(_model->index(row));
                break;
            }
        }
    }
    _editor->selectLayer(id);
}

void MainWindow::changeLayerVisibility(QListWidgetItem *item) {
    const auto id = item->data(Qt::UserRole).toUuid();
    QTimer::singleShot(0, _layers, [this, id] {
        _editor->editLayers(GifEditor::LayerAction::Visibility, {id});
    });
}

void MainWindow::moveDrawingLayer(const QModelIndex &, int first, int,
                                  const QModelIndex &, int destination) {
    const int row = destination > first ? destination - 1 : destination;
    const auto id = _layers->item(row)->data(Qt::UserRole).toUuid();
    const auto below = _layers->item(row + 1);
    const auto target = below ? below->data(Qt::UserRole).toUuid() : QUuid();
    QTimer::singleShot(0, _layers, [this, id, target] {
        _editor->editLayers(GifEditor::LayerAction::Reorder, {id}, target);
        refreshLayers();
    });
}

void MainWindow::assignLayerGroup(const QList<QUuid> &ids) {
    QStringList names;
    for (const auto &layer : _model->layers()) {
        if (!layer.group.isEmpty() && !names.contains(layer.group)) {
            names.append(layer.group);
        }
    }
    names.prepend(QString());
    bool ok = false;
    const auto name = QInputDialog::getItem(this, tr("Move to group"),
                                            tr("Choose or enter a group name"),
                                            names, 0, true, &ok)
                          .trimmed();
    if (ok && !name.isEmpty()) {
        _collapsedGroups.remove(QStringLiteral("/") + name);
        _editor->groupLayers(ids, name);
    }
}

void MainWindow::showLayerMenu(const QPoint &pos) {
    auto item = _layers->itemAt(pos);
    if (!item) {
        return;
    }
    using Action = GifEditor::LayerAction;
    const auto id = item->data(Qt::UserRole).toUuid();
    QList<QUuid> ids;
    if (id.isNull()) {
        for (int row = _layers->row(item) + 1; row < _layers->count(); ++row) {
            auto child = _layers->item(row);
            if (child->data(GroupRole).isValid()) {
                break;
            }
            ids.append(child->data(Qt::UserRole).toUuid());
        }
    } else if (item->isSelected()) {
        for (auto &&selected : _layers->selectedItems()) {
            ids.append(selected->data(Qt::UserRole).toUuid());
        }
    } else {
        ids.append(id);
    }
    QMenu menu(this);
    auto group = menu.addAction(tr("Move to group..."));
    auto reset = menu.addAction(tr("Group by type"));
    menu.addSeparator();
    const auto &layers = _model->layers();
    const auto index = LayerStack::indexOf(layers, id);
    if (index >= 0 && ids.size() == 1) {
        selectDrawingLayer(item);
        const auto &layer = layers.at(index);
        menu.addAction(layer.locked ? tr("Unlock") : tr("Lock"))
            ->setData(int(Action::Lock));
        if (!layer.locked) {
            menu.addAction(tr("Duplicate"))->setData(int(Action::Duplicate));
            menu.addAction(tr("Raise"))->setData(int(Action::Raise));
            menu.addAction(tr("Lower"))->setData(int(Action::Lower));
            if (layer.type != GifLayer::Type::Effect) {
                menu.addAction(tr("Move into canvas"))
                    ->setData(int(Action::Center));
            }
            menu.addAction(tr("Delete"))->setData(int(Action::Remove));
        }
    }
    if (auto result = menu.exec(_layers->viewport()->mapToGlobal(pos))) {
        if (result == group) {
            assignLayerGroup(ids);
        } else if (result == reset) {
            _editor->groupLayers(ids, {});
        } else {
            _editor->editLayers(Action(result->data().toInt()), {id});
        }
    }
}
