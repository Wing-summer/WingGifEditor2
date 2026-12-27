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

#include "gifcontentmodel.h"

#include <algorithm>

#include <QDir>
#include <QImageReader>
#include <QThread>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentMap>

#include "define.h"

GifContentModel::GifContentModel(QObject *parent)
    : QAbstractListModel(parent) {}

void GifContentModel::setLinkedListView(QListView *view) {
    if (view) {
        view->setModel(this);
    } else {
        if (_view) {
            _view->setModel(nullptr);
        }
    }
    _view = view;
}

void GifContentModel::setLinkedEditor(GifEditor *editor) { _editor = editor; }

QListView *GifContentModel::linkedListView() const { return _view; }

GifEditor *GifContentModel::linkedGifEditor() const { return _editor; }

QSharedPointer<GifFrame> GifContentModel::frame(qsizetype index) const {
    return _file.frame(index);
}

void GifContentModel::updateLinkedListViewCurrent() const {
    if (_view) {
        auto i = _view->currentIndex();
        emit _view->selectionModel()->currentRowChanged(i, i);
    }
}

GifFile::ErrorCode GifContentModel::readGifFile(const QString &gif) {
    GifFile file;
    connect(&file, &GifFile::sigUpdateUIProcess, this,
            &GifContentModel::sigUpdateUIProcess);
    const auto result = file.load(gif);
    if (result != GifFile::ErrorCode::SUCCEEDED) {
        return result;
    }
    if (file.frameCount() == 0) {
        return GifFile::ErrorCode::ERR_NOT_READABLE;
    }

    beginResetModel();
    _layers.clear();
    _revision.clear();
    _file.replaceFrames(file.size(), QVector<QSharedPointer<GifFrame>>(
                                         file.cbegin(), file.cend()));
    _file.setComment(file.comment());
    _thumbnails.clear();
    endResetModel();
    return result;
}

void GifContentModel::clearData() {
    beginResetModel();
    _layers.clear();
    _revision.clear();
    _file.clear();
    _thumbnails.clear();
    endResetModel();
}

void GifContentModel::resetDocument(
    const QSize &size, const QVector<QSharedPointer<GifFrame>> &frames) {
    beginResetModel();
    _layers.clear();
    _revision.clear();
    _file.clear();
    _file.replaceFrames(size, frames);
    _thumbnails.clear();
    endResetModel();
}

QSharedPointer<GifFrame> GifContentModel::generateFrame(const QImage &image,
                                                        int delay) {
    return _file.generateFrame(image, delay);
}

void GifContentModel::insertFrame(qsizetype index,
                                  const QSharedPointer<GifFrame> &frame) {
    beginInsertRows(QModelIndex(), index, index);
    _file.insertFrame(index, frame);
    endInsertRows();
}

void GifContentModel::insertFrames(
    qsizetype index, const QVector<QSharedPointer<GifFrame>> &frames) {
    if (frames.isEmpty()) {
        return;
    }
    beginInsertRows(QModelIndex(), index, index + frames.size() - 1);
    _file.insertFrames(index, frames);
    endInsertRows();
}

QVector<QSharedPointer<GifFrame>>
GifContentModel::removeFrames(qsizetype index, qsizetype count) {
    if (count == 0 || index < 0 || index >= frameCount()) {
        return {};
    }
    if (count < 0) {
        beginRemoveRows(QModelIndex(), index, this->frameCount() - 1);
    } else {
        beginRemoveRows(QModelIndex(), index, index + count - 1);
    }

    auto ret = _file.removeFrames(index, count);
    endRemoveRows();
    return ret;
}

QSharedPointer<GifFrame> GifContentModel::removeFrame(qsizetype index) {
    beginRemoveRows(QModelIndex(), index, index);
    auto ret = _file.removeFrame(index);
    endRemoveRows();
    return ret;
}

QPair<QSize, QVector<QSharedPointer<GifFrame>>> GifContentModel::replaceFrames(
    const QSize &frameSize, const QVector<QSharedPointer<GifFrame>> &frames) {
    Q_ASSERT(frames.size() == frameCount());
    if (_editor) {
        _editor->stopDrawing();
    }
    for (int i = 0; i < frames.size(); ++i) {
        frames[i]->_id = frame(i)->id();
    }
    auto r = _file.replaceFrames(frameSize, frames);
    emit dataChanged(this->index(0), this->index(frameCount() - 1));
    updateLinkedListViewCurrent();
    return r;
}

void GifContentModel::replaceFrame(qsizetype index,
                                   const QSharedPointer<GifFrame> frame) {
    Q_ASSERT(frame);
    if (_editor) {
        _editor->stopDrawing();
    }
    frame->_id = _file.frame(index)->id();
    _file.replaceFrame(index, frame);
    if (_view && _view->currentIndex().row() == index) {
        updateLinkedListViewCurrent();
    }
    emit dataChanged(this->index(index), this->index(index));
}

QMap<int, std::variant<QPair<int, int>, QSharedPointer<GifFrame>>>
GifContentModel::reduceFrameDryRun(qsizetype begin, qsizetype end,
                                   qsizetype step) {
    QMap<int, std::variant<QPair<int, int>, QSharedPointer<GifFrame>>> ret;
    auto ii = begin;
    auto q = step + 1;
    for (auto i = ii; i <= end; i++) {
        if (i == ii + step) {
            ii += q;
            ret.insert(i, frame(i));
        } else {
            auto d = delay(i);
            ret.insert(i, qMakePair(d, int(d * (q + 1) / q)));
        }
    }
    return ret;
}

void GifContentModel::applyReduceFrame(
    const QMap<int, std::variant<QPair<int, int>, QSharedPointer<GifFrame>>>
        &data) {

    for (auto &&[idx, value] : data.asKeyValueRange()) {
        if (std::holds_alternative<QPair<int, int>>(value)) {
            auto delayPair = std::get<QPair<int, int>>(value);
            auto frame = this->frame(idx);
            frame->setDelay(delayPair.second);
        }
    }

    auto it = data.cend();
    while (it != data.cbegin()) {
        --it;
        if (std::holds_alternative<QSharedPointer<GifFrame>>(it.value())) {
            removeFrame(it.key());
        }
    }
    updateLinkedListViewCurrent();
    emit dataChanged(index(0), index(frameCount() - 1), {Qt::DisplayRole});
}

void GifContentModel::undoReduceFrame(
    const QMap<int, std::variant<QPair<int, int>, QSharedPointer<GifFrame>>>
        &data) {
    for (auto &&[idx, value] : data.asKeyValueRange()) {
        if (std::holds_alternative<QPair<int, int>>(value)) {
            auto delayPair = std::get<QPair<int, int>>(value);
            auto frame = this->frame(idx);
            frame->setDelay(delayPair.first);
        } else {
            auto frame = std::get<QSharedPointer<GifFrame>>(value);
            insertFrame(idx, frame);
        }
    }
    updateLinkedListViewCurrent();
    emit dataChanged(index(0), index(frameCount() - 1), {Qt::DisplayRole});
}

QImage GifContentModel::thumbnail(qsizetype index, const QSize &size) const {
    if (index < 0 || index >= frameCount() || size.isEmpty()) {
        return {};
    }
    const auto frame = _file.frame(index);
    const auto key = QStringLiteral("%1|%2|%3|%4")
                         .arg(frame->cacheKey())
                         .arg(size.width())
                         .arg(size.height())
                         .arg(_revision.value(frame->id()));
    if (auto cached = _thumbnails.object(key)) {
        return *cached;
    }
    const auto scaledSize =
        frame->size().scaled(size, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
    const auto layered = std::any_of(
        _layers.cbegin(), _layers.cend(), [&frame](const GifLayer &layer) {
            return layer.visible && layer.frames.contains(frame->id());
        });
    QImage image;
    if (frame->isIndexed() || layered) {
        const auto composed = this->image(index);
        if (!composed.isNull()) {
            image = composed.scaled(scaledSize, Qt::IgnoreAspectRatio,
                                    Qt::SmoothTransformation);
        }
    } else {
        QImageReader reader(frame->fileName(), "PNG");
        reader.setScaledSize(scaledSize);
        image = reader.read();
    }
    if (!image.isNull()) {
        _thumbnails.insert(key, new QImage(image), image.sizeInBytes());
    }
    return image;
}

int GifContentModel::effectIndex(bool composite) const {
    if (composite) {
        return _layers.size();
    }
    int i = 0;
    while (i < _layers.size() && _layers[i].type == GifLayer::Type::Effect &&
           !_layers[i].effect.composite) {
        ++i;
    }
    return i;
}

QImage GifContentModel::effectSource(int row, bool composite) const {
    return LayerStack::render(baseImage(row), _layers, frame(row)->id(),
                              effectIndex(composite));
}

QImage GifContentModel::image(qsizetype index) const {
    const auto base = baseImage(index);
    if (base.isNull() || _layers.isEmpty()) {
        return base;
    }
    return LayerStack::render(base, _layers, frame(index)->id());
}

FrameIds GifContentModel::frameIds(const QVector<int> &rows) const {
    FrameIds ids;
    for (int i : rows) {
        if (i >= 0 && i < frameCount()) {
            ids.insert(frame(i)->id());
        }
    }
    return ids;
}

GifLayers GifContentModel::pruneLayers() {
    if (_layers.isEmpty()) {
        return {};
    }
    FrameIds remaining;
    for (auto it = _file.cbegin(); it != _file.cend(); ++it) {
        remaining.insert((*it)->id());
    }
    const auto previous = _layers;
    for (auto &layer : _layers) {
        layer.retain(remaining);
    }
    _layers.removeIf(
        [](const GifLayer &layer) { return layer.frames.isEmpty(); });
    emit layersChanged();
    return previous;
}

void GifContentModel::swapLayers(GifLayers &other, const FrameIds &affected) {
    _layers.swap(other);
    for (auto id : affected) {
        ++_revision[id];
    }
    // Notify contiguous runs without requesting a single pixel.
    int first = -1;
    for (int i = 0; i <= frameCount(); ++i) {
        if (i < frameCount() && affected.contains(frame(i)->id())) {
            if (first < 0) {
                first = i;
            }
        } else if (first >= 0) {
            emit dataChanged(index(first), index(i - 1), {Qt::DecorationRole});
            first = -1;
        }
    }
    emit layersChanged();
}

void GifContentModel::restoreTransform(const Result &result, bool redo) {
    const auto &data = redo ? result.newdata : result.olddata;
    _layers = redo ? result.newLayers : result.oldLayers;
    replaceFrames(data.first, data.second);
}

int GifContentModel::delay(qsizetype index) const { return _file.delay(index); }

QString GifContentModel::comment() const { return _file.comment(); }

void GifContentModel::setComment(const QString &comment) {
    _file.setComment(comment);
}

int GifContentModel::width() const { return _file.width(); }

int GifContentModel::height() const { return _file.height(); }

QSize GifContentModel::frameSize() const { return _file.size(); }

qsizetype GifContentModel::frameCount() const { return _file.frameCount(); }

GifContentModel::Result GifContentModel::transformFrames(
    const QSize &size, const QTransform &matrix, bool objects, bool resize,
    const std::function<QImage(const QImage &)> &transform) {
    const auto bytesPerWorker =
        4 * (qint64(width()) * height() + qint64(size.width()) * size.height());
    constexpr qint64 workingBudget = 128 * 1024 * 1024;
    QThreadPool pool;
    pool.setMaxThreadCount(
        qBound(1, int(workingBudget / qMax(1LL, bytesPerWorker)),
               qMax(1, qMin(4, QThread::idealThreadCount()))));

    const auto edited = QtConcurrent::blockingMapped<GifFile::data_type>(
        &pool, _file.cbegin(), _file.cend(),
        [this, &transform](const auto &source) {
            return generateFrame(transform(source->image()), source->delay());
        });
    if (std::any_of(edited.cbegin(), edited.cend(),
                    [](const auto &frame) { return frame.isNull(); })) {
        emit frameWriteFailed();
        return {};
    }
    const auto before = _layers;
    LayerStack::transform(_layers, matrix, objects, resize);
    const auto old = replaceFrames(size, edited);
    return {old, {size, edited}, before, _layers};
}

GifContentModel::Result GifContentModel::cropFrames(const QRect &rect) {
    if (!rect.isValid() || !QRect(QPoint(), frameSize()).contains(rect)) {
        return {};
    }
    return transformFrames(
        rect.size(), QTransform::fromTranslate(-rect.x(), -rect.y()), true,
        false, [rect](const QImage &image) { return image.copy(rect); });
}

void GifContentModel::setFrameDelay(qsizetype index, int delay) {
    auto frame = _file.frame(index);
    frame->setDelay(delay);
    emit dataChanged(this->index(index), this->index(index));
}

GifContentModel::Result GifContentModel::setFrameImage(qsizetype index,
                                                       const QImage &img) {
    if (index < 0 || index >= frameCount()) {
        return {};
    }
    if (img.size() != frameSize()) {
        return {};
    }

    auto size = frameSize();
    auto frame = _file.frame(index);
    auto nframe = generateFrame(img, frame->delay());
    if (!nframe) {
        emit frameWriteFailed();
        return {};
    }
    replaceFrame(index, nframe);

    return {{size, {frame}}, {size, {nframe}}};
}

GifContentModel::Result GifContentModel::scaleFrames(int width, int height,
                                                     bool objects) {
    const QSize size(width, height);
    if (!isSupportedGifCanvas(size)) {
        emit frameWriteFailed();
        return {};
    }
    return transformFrames(
        size,
        QTransform::fromScale(double(width) / this->width(),
                              double(height) / this->height()),
        objects, true, [size](const QImage &image) {
            return image.scaled(size, Qt::IgnoreAspectRatio,
                                Qt::SmoothTransformation);
        });
}

QMap<int, QSharedPointer<GifFrame>>
GifContentModel::flipFrames(const QVector<int> &indices, Qt::Orientation dir) {
    QMap<int, QSharedPointer<GifFrame>> edited;
    for (const int index : indices) {
        const auto source = _file.frame(index);
        const auto image = source->image().flipped(dir);
        auto frame = generateFrame(image, source->delay());
        if (!frame) {
            emit frameWriteFailed();
            return {};
        }
        edited.insert(index, frame);
    }
    for (const auto [index, frame] : edited.asKeyValueRange()) {
        replaceFrame(index, frame);
    }
    return edited;
}

void GifContentModel::reverseFrames(qsizetype begin, qsizetype end) {
    if ((end > 0 && end <= begin) || begin < 0 || end > frameCount()) {
        return;
    }
    if (_editor) {
        _editor->stopDrawing();
    }
    if (end < 0) {
        std::reverse(std::next(_file.begin(), begin), _file.end());
        emit dataChanged(this->index(begin), this->index(frameCount() - 1));
    } else {
        std::reverse(std::next(_file.begin(), begin),
                     std::next(_file.begin(), end));
        emit dataChanged(this->index(begin), this->index(end - 1));
    }
    updateLinkedListViewCurrent();
}

GifContentModel::Result GifContentModel::rotateFrames(bool clockwise) {
    QTransform transform;
    transform.rotate(clockwise ? -90 : 90);
    return transformFrames(frameSize().transposed(),
                           QImage::trueMatrix(transform, width(), height()),
                           true, false, [transform](const QImage &image) {
                               return image.transformed(transform);
                           });
}

void GifContentModel::moveFrames(qsizetype index, MoveFrameDirection dir,
                                 qsizetype count) {
    if (count <= 0 || index < 0) {
        return;
    }
    switch (dir) {
    case MoveFrameDirection::Left: {
        if (index == 0) {
            return;
        }
        auto b = beginMoveRows(QModelIndex(), index, index + count - 1,
                               QModelIndex(), index - 1);
        Q_ASSERT(b);
        auto src_begin = std::next(_file.begin(), index);
        auto src_end = std::next(src_begin, count);
        auto dest = std::prev(src_begin);
        std::rotate(dest, src_begin, src_end);
    } break;
    case MoveFrameDirection::Right: {
        if (index + count >= frameCount()) {
            return;
        }
        auto b = beginMoveRows(QModelIndex(), index, index + count - 1,
                               QModelIndex(), index + count + 1);
        Q_ASSERT(b);
        auto src_begin = std::next(_file.begin(), index);
        auto src_end = std::next(src_begin, count);
        auto dest = std::next(src_end);
        std::rotate(src_begin, src_end, dest);
    } break;
    }

    endMoveRows();
}

int GifContentModel::rowCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return frameCount();
}

QVariant GifContentModel::data(const QModelIndex &index, int role) const {
    switch (role) {
    case Qt::DisplayRole: {
        auto i = index.row();
        return QString(QString::number(delay(i)) + QStringLiteral(" ms"));
    }
    case Qt::DecorationRole: {
        return image(index.row());
    }
    case Qt::ToolTipRole: {
        break;
    }
    case Qt::TextAlignmentRole:
        return Qt::AlignCenter;
    }
    return {};
}
