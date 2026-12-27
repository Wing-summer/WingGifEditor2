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

#include "giffile.h"

#include <QFile>

#include "define.h"
#include "gifframesource.h"

GifFile::GifFile(QObject *parent)
    : QObject(parent), m_frameCache(64 * 1024 * 1024) {}

GifFile::~GifFile() { clear(); }

bool GifFile::isNull() const { return m_frameSize.isEmpty(); }

int GifFile::width() const { return m_frameSize.width(); }

int GifFile::height() const { return m_frameSize.height(); }

QSize GifFile::size() const { return m_frameSize; }

void GifFile::clear() {
    m_frameSize = {};
    m_framesData.clear();
    m_frameCache.clear();
    m_comment.clear();
}

GifFile::ErrorCode GifFile::load(const QString &filename) {
    clear();

    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        return ErrorCode::ERR_OPEN_FAILED;
    }

    auto source = QSharedPointer<GifFrameSource>::create();
    if (!source->snapshot(file)) {
        return ErrorCode::ERR_READ_FAILED;
    }
    QFile snapshot(source->fileName());
    if (!snapshot.open(QIODevice::ReadOnly)) {
        return ErrorCode::ERR_OPEN_FAILED;
    }
    int error;
    auto handle = DGifOpen(&snapshot, GifFrameSource::read, &error);
    if (handle) {
        int animDelay = FRAME_DEFAULT_DELAY;
        int disposalMode = DISPOSAL_UNSPECIFIED;
        int transparentIndex = NO_TRANSPARENT_COLOR;
        GifRecordType recordType;

        m_frameSize = QSize(handle->SWidth, handle->SHeight);
        if (!isSupportedGifCanvas(m_frameSize)) {
            handle->Error = D_GIF_ERR_DATA_TOO_BIG;
            return closeHandleWithError(handle);
        }

        do {
            if (DGifGetRecordType(handle, &recordType) == GIF_ERROR) {
                return closeHandleWithError(handle);
            }

            switch (recordType) {
            case IMAGE_DESC_RECORD_TYPE: {
                const auto offset = snapshot.pos();
                if (DGifGetImageHeader(handle) == GIF_ERROR) {
                    return closeHandleWithError(handle);
                }

                int topRow = handle->Image.Top;
                int leftCol = handle->Image.Left;
                int width = handle->Image.Width;
                int height = handle->Image.Height;

                if (width <= 0 || height <= 0 || width > (INT_MAX / height) ||
                    leftCol + width > handle->SWidth ||
                    topRow + height > handle->SHeight) {
                    return closeHandleWithError(handle);
                }

                if (!handle->Image.ColorMap && !handle->SColorMap) {
                    handle->Error = D_GIF_ERR_NO_COLOR_MAP;
                    return closeHandleWithError(handle);
                }
                GifByteType *block = nullptr;
                do {
                    if (DGifGetCodeNext(handle, &block) == GIF_ERROR) {
                        return closeHandleWithError(handle);
                    }
                } while (block);
                const bool independent =
                    width == handle->SWidth && height == handle->SHeight &&
                    transparentIndex == NO_TRANSPARENT_COLOR &&
                    disposalMode != DISPOSE_PREVIOUS;
                source->append(
                    {offset, disposalMode, transparentIndex, independent});
                m_framesData.append(QSharedPointer<GifFrame>::create(
                    source, frameCount(), m_frameSize,
                    animDelay > 0 ? animDelay : FRAME_DEFAULT_DELAY));
                animDelay = FRAME_DEFAULT_DELAY;
                disposalMode = DISPOSAL_UNSPECIFIED;
                transparentIndex = NO_TRANSPARENT_COLOR;
            } break;
            case EXTENSION_RECORD_TYPE: {
                GifByteType *extData;
                int extFunction;

                if (DGifGetExtension(handle, &extFunction, &extData) ==
                    GIF_ERROR) {
                    return closeHandleWithError(handle);
                }

                while (extData != nullptr) {
                    switch (extFunction) {
                    case GRAPHICS_EXT_FUNC_CODE: {
                        GraphicsControlBlock b;
                        if (DGifExtensionToGCB(extData[0], extData + 1, &b) ==
                            GIF_ERROR) {
                            return closeHandleWithError(handle);
                        }
                        animDelay = b.DelayTime * 10;
                        disposalMode = b.DisposalMode;
                        transparentIndex = b.TransparentColor;
                    } break;
                    case COMMENT_EXT_FUNC_CODE: {
                        auto len = extData[0];
                        m_comment += QString::fromUtf8(
                            reinterpret_cast<const char *>(extData + 1), len);
                    }
                    default:
                        break;
                    }

                    if (DGifGetExtensionNext(handle, &extData) == GIF_ERROR) {
                        return closeHandleWithError(handle);
                    }
                }
            } break;

            case TERMINATE_RECORD_TYPE:
                break;

            default:
                break;
            }

            emit sigUpdateUIProcess();
        } while (recordType != TERMINATE_RECORD_TYPE);

        return closeHandle(handle);
    } else {
        return ErrorCode(error);
    }
}

int GifFile::delay(qsizetype index) const {
    return index >= 0 && index < m_framesData.size()
               ? m_framesData[index]->delay()
               : 0;
}

QImage GifFile::image(qsizetype index) const {
    if (index < 0 || index >= m_framesData.size()) {
        return {};
    }
    auto key = m_framesData[index]->cacheKey();
    if (auto cached = m_frameCache.object(key)) {
        return *cached;
    }
    auto frame = m_framesData[index]->image();
    if (!frame.isNull()) {
        m_frameCache.insert(key, new QImage(frame), frame.sizeInBytes());
    }
    return frame;
}

qsizetype GifFile::frameCount() const { return m_framesData.size(); }

QString GifFile::comment() const { return m_comment; }

GifFile::const_iterator GifFile::constEnd() const noexcept {
    return m_framesData.constEnd();
}

GifFile::const_iterator GifFile::constBegin() const noexcept {
    return m_framesData.constBegin();
}

GifFile::const_iterator GifFile::cend() const noexcept {
    return m_framesData.cend();
}

GifFile::const_iterator GifFile::cbegin() const noexcept {
    return m_framesData.cbegin();
}

GifFile::iterator GifFile::begin() { return m_framesData.begin(); }

GifFile::iterator GifFile::end() { return m_framesData.end(); }

GifFile::const_iterator GifFile::begin() const { return m_framesData.begin(); }

GifFile::const_iterator GifFile::end() const { return m_framesData.end(); }

QSharedPointer<GifFrame> GifFile::frame(qsizetype index) const {
    return m_framesData[index];
}

void GifFile::replaceFrame(qsizetype index,
                           const QSharedPointer<GifFrame> &frame) {
    m_framesData[index] = frame;
}

QSharedPointer<GifFrame> GifFile::generateFrame(const QImage &image,
                                                int delay) {
    if (!isValidGifFrame(image, delay)) {
        return {};
    }
    auto frame = QSharedPointer<GifFrame>::create(image, delay);
    return frame->isValidFrame() ? frame : QSharedPointer<GifFrame>{};
}

void GifFile::insertFrame(qsizetype index,
                          const QSharedPointer<GifFrame> &frame) {
    if (frame) {
        m_framesData.insert(index, frame);
    }
}

void GifFile::insertFrames(qsizetype index,
                           const QVector<QSharedPointer<GifFrame>> &frames) {
    auto n = frames.size();
    if (n == 0) {
        return;
    }
    auto oldSize = m_framesData.size();
    m_framesData.resize(oldSize + n);
    std::move_backward(std::next(m_framesData.begin(), index),
                       std::next(m_framesData.begin(), oldSize),
                       m_framesData.end());
    std::copy(frames.begin(), frames.end(),
              std::next(m_framesData.begin(), index));
}

QSharedPointer<GifFrame> GifFile::removeFrame(qsizetype index) {
    auto ret = m_framesData.takeAt(index);
    m_frameCache.remove(ret->cacheKey());
    return ret;
}

QVector<QSharedPointer<GifFrame>> GifFile::removeFrames(qsizetype index,
                                                        qsizetype count) {
    auto ret = m_framesData.mid(index, count);
    m_framesData.remove(index, ret.size());
    for (auto &frame : ret) {
        m_frameCache.remove(frame->cacheKey());
    }
    return ret;
}

void GifFile::removeFrameIf(
    const std::function<bool(qsizetype, QSharedPointer<GifFrame>)> &fn) {
    if (!fn) {
        return;
    }
    auto total = m_framesData.size();
    for (int i = total - 1; i >= 0; --i) {
        const auto &frame = m_framesData.at(i);
        if (fn(i, frame)) {
            m_frameCache.remove(frame->cacheKey());
            m_framesData.removeAt(i);
        }
    }
}

QPair<QSize, QVector<QSharedPointer<GifFrame>>>
GifFile::replaceFrames(const QSize &frameSize,
                       const QVector<QSharedPointer<GifFrame>> &frames) {
    auto r = qMakePair(m_frameSize, m_framesData);
    m_frameSize = frameSize;
    m_framesData = frames;
    m_frameCache.clear();
    return r;
}

GifFile::ErrorCode GifFile::closeHandleWithError(GifFileType *handle) {
    const auto error = handle->Error;
    closeHandle(handle);
    clear();
    return error ? ErrorCode(error) : ErrorCode::ERR_IMAGE_DEFECT;
}

GifFile::ErrorCode GifFile::closeHandle(GifFileType *handle) {
    int error = D_GIF_SUCCEEDED;
    if (DGifCloseFile(handle, &error) == GIF_ERROR) {
        clear();
    }
    return ErrorCode(error);
}

bool GifFile::isValidGifFrame(const QImage &image, int delay) {
    if (image.isNull() || !isSupportedGifCanvas(image.size())) {
        return false;
    }
    if (delay < delayLimitMin() || delay > delayLimitMax()) {
        return false;
    }
    return true;
}

int GifFile::delayLimitMin() { return 10; }

int GifFile::delayLimitMax() { return 655350; }

void GifFile::setComment(const QString &newComment) { m_comment = newComment; }
