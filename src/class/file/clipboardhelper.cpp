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

#include "clipboardhelper.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QDataStream>
#include <QMimeData>

#include "class/file/gifframe.h"
#include "define.h"

namespace {
constexpr qsizetype ClipboardMemLimit = 2 * 1024 * 1024;
using Frames = QVector<QSharedPointer<GifFrame>>;

class FrameMimeData final : public QMimeData {
public:
    Frames frames;
    GifLayers layers;

    QStringList formats() const override {
        return {QStringLiteral("application/octet-stream")};
    }

protected:
    QVariant retrieveData(const QString &format, QMetaType) const override {
        if (format != QStringLiteral("application/octet-stream")) {
            return {};
        }
        QByteArray buffer;
        QDataStream stream(&buffer, QIODevice::WriteOnly);
        stream << QString::fromLatin1(APP_NAME) << frames.size();
        for (const auto &frame : frames) {
            const auto image =
                LayerStack::render(frame->image(), layers, frame->id());
            if (image.isNull()) {
                return {};
            }
            stream << frame->delay() << image;
            if (buffer.size() > ClipboardMemLimit ||
                stream.status() != QDataStream::Ok) {
                return {};
            }
        }
        return buffer;
    }
};

void copyFrames(const Frames &source, const GifLayers &layers, Frames &copies,
                GifLayers &copiedLayers) {
    QHash<quint64, quint64> ids;
    for (const auto &frame : source) {
        auto copy = frame->duplicate();
        ids.insert(frame->id(), copy->id());
        copies.append(copy);
    }
    copiedLayers = LayerStack::copy(layers, ids);
}
} // namespace

bool ClipBoardHelper::setImageFrames(const Frames &frames,
                                     const GifLayers &layers) {
    if (frames.isEmpty()) {
        return false;
    }
    auto data = new FrameMimeData;
    copyFrames(frames, layers, data->frames, data->layers);
    qApp->clipboard()->setMimeData(data);
    return true;
}

void ClipBoardHelper::getImageFrames(Frames &frames, GifLayers &layers) {
    frames.clear();
    layers.clear();
    const auto data = qApp->clipboard()->mimeData();
    if (!data) {
        return;
    }
    if (auto local = dynamic_cast<const FrameMimeData *>(data)) {
        copyFrames(local->frames, local->layers, frames, layers);
        return;
    }
    auto buffer = data->data("application/octet-stream");
    if (buffer.size() > ClipboardMemLimit) {
        return;
    }
    QBuffer bu(&buffer);
    auto b = bu.open(QBuffer::ReadOnly);
    Q_ASSERT(b);
    QDataStream s(&bu);

    QString sig;
    s >> sig;
    if (sig != APP_NAME) {
        return;
    }

    qsizetype total = 0;
    s >> total;
    if (s.status() != QDataStream::Ok || total < 1 ||
        total > FRAME_COUNT_LIMIT) {
        return;
    }
    for (qsizetype i = 0; i < total; ++i) {
        int delay;
        QImage image;
        s >> delay >> image;

        if (s.status() != QDataStream::Ok) {
            frames.clear();
            return;
        }
        auto img = QSharedPointer<GifFrame>::create(image, delay);
        if (!img->isValidFrame()) {
            continue;
        }

        frames.append(img);
    }
}
