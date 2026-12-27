// SPDX-License-Identifier: AGPL-3.0-only
#include "gifframeeffects.h"

#include <algorithm>
#include <utility>

#include <QPainter>
#include <QRegion>

namespace GifFrameEffects {
namespace {
struct ColorSum {
    int red = 0;
    int green = 0;
    int blue = 0;
    int alpha = 0;

    void accumulate(QRgb pixel, int sign) {
        red += sign * qRed(pixel);
        green += sign * qGreen(pixel);
        blue += sign * qBlue(pixel);
        alpha += sign * qAlpha(pixel);
    }

    QRgb average(int count) const {
        return qRgba(red / count, green / count, blue / count, alpha / count);
    }
};

QImage blurPass(const QImage &source, int radius, bool vertical) {
    QImage output(source.size(), QImage::Format_ARGB32_Premultiplied);
    if (output.isNull()) {
        return {};
    }
    const auto length = vertical ? source.height() : source.width();
    const auto lines = vertical ? source.width() : source.height();
    radius = qBound(0, radius, length - 1);
    const auto count = radius * 2 + 1;
    const auto *input = reinterpret_cast<const QRgb *>(source.constBits());
    auto *result = reinterpret_cast<QRgb *>(output.bits());
    const qsizetype stride = source.bytesPerLine() / sizeof(QRgb);
    const qsizetype along = vertical ? stride : 1;
    const qsizetype across = vertical ? 1 : stride;

    for (int row = 0; row < lines; ++row) {
        const auto *from = input + row * across;
        auto *to = result + row * across;
        ColorSum sum;
        for (int offset = -radius; offset <= radius; ++offset) {
            sum.accumulate(from[qMax(0, offset) * along], 1);
        }
        for (int index = 0; index < length; ++index) {
            to[index * along] = sum.average(count);
            sum.accumulate(from[qMax(0, index - radius) * along], -1);
            sum.accumulate(from[qMin(length - 1, index + radius + 1) * along],
                           1);
        }
    }
    return output;
}

QImage blur(const QImage &source, int radius) {
    auto horizontal = blurPass(source, radius, false);
    return horizontal.isNull() ? QImage{} : blurPass(horizontal, radius, true);
}

QImage pixelate(QImage image, int block) {
    block = qBound(1, block, 200);
    for (int top = 0; top < image.height(); top += block) {
        const int bottom = qMin(top + block, image.height());
        for (int left = 0; left < image.width(); left += block) {
            const int right = qMin(left + block, image.width());
            ColorSum sum;
            for (int y = top; y < bottom; ++y) {
                const auto *pixels =
                    reinterpret_cast<const QRgb *>(image.constScanLine(y));
                for (int x = left; x < right; ++x) {
                    sum.accumulate(pixels[x], 1);
                }
            }
            const auto average = sum.average((right - left) * (bottom - top));
            for (int y = top; y < bottom; ++y) {
                auto *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
                std::fill(pixels + left, pixels + right, average);
            }
        }
    }
    return image;
}

QImage obscure(const QImage &image, const Settings &settings) {
    const auto region = settings.region.intersected(image.rect());
    if (region.isEmpty()) {
        return {};
    }
    auto patch = image.copy(region);
    if (settings.kind == Kind::Pixelate) {
        patch = pixelate(std::move(patch), settings.pixels);
    } else {
        patch = blur(patch, settings.pixels);
    }
    if (patch.isNull()) {
        return {};
    }
    auto result = image;
    QPainter painter(&result);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(region.topLeft(), patch);
    return result;
}

QPoint anchoredPosition(QSize canvas, QSize mark, Anchor anchor) {
    const auto space = canvas - mark;
    const auto x = qMin(qMax(1, canvas.width() / 40), space.width() / 2);
    const auto y = qMin(qMax(1, canvas.height() / 40), space.height() / 2);
    switch (anchor) {
    case Anchor::TopLeft:
        return {x, y};
    case Anchor::TopRight:
        return {space.width() - x, y};
    case Anchor::BottomLeft:
        return {x, space.height() - y};
    case Anchor::BottomRight:
        return {space.width() - x, space.height() - y};
    case Anchor::Center:
        return {space.width() / 2, space.height() / 2};
    }
    return {};
}

QImage shadow(const QImage &source, const Settings &settings) {
    const auto radius =
        qMin(settings.pixels, qMin(source.width(), source.height()) / 6);
    if (radius <= 0) {
        return source;
    }
    const QRect content(radius, radius, source.width() - radius * 3,
                        source.height() - radius * 3);
    auto subject = source.scaled(content.size(), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
    QImage mask(source.size(), QImage::Format_ARGB32_Premultiplied);
    if (mask.isNull() || subject.isNull()) {
        return {};
    }
    mask.fill(Qt::transparent);
    const auto origin =
        content.topLeft() + QPoint((content.width() - subject.width()) / 2,
                                   (content.height() - subject.height()) / 2);
    {
        QPainter painter(&mask);
        const auto offset = origin + QPoint(radius, radius);
        painter.drawImage(offset, subject);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(QRect(offset, subject.size()), settings.color);
    }
    auto result = blur(mask, radius);
    if (result.isNull()) {
        return {};
    }
    QPainter painter(&result);
    painter.drawImage(origin, subject);
    return result;
}

QImage titleFrame(QSize size, const Settings &settings) {
    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    if (result.isNull()) {
        return {};
    }
    result.fill(settings.color);
    const int margin = qMin(size.width(), size.height()) / 10;
    const QRect area = result.rect().adjusted(margin, margin, -margin, -margin);
    QPainter painter(&result);
    painter.setPen(qGray(settings.color.rgb()) > 140 ? Qt::black : Qt::white);
    auto font = painter.font();
    const auto flags = Qt::AlignCenter | Qt::TextWordWrap;
    for (int pixels = qMin(settings.pixels, area.height()); pixels > 0;
         --pixels) {
        font.setPixelSize(pixels);
        painter.setFont(font);
        const auto bounds = painter.boundingRect(area, flags, settings.title);
        if ((bounds.width() <= area.width() &&
             bounds.height() <= area.height()) ||
            pixels == 1) {
            painter.drawText(area, flags, settings.title);
            break;
        }
    }
    return result;
}

int blendChannel(int before, int after, int weight) {
    return (before * (256 - weight) + after * weight + 128) / 256;
}

QImage fade(const QImage &before, const QImage &after, double progress) {
    const auto first =
        before.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const auto second =
        after.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QImage result(first.size(), QImage::Format_ARGB32_Premultiplied);
    if (result.isNull() || second.isNull()) {
        return {};
    }
    const int weight = qRound(progress * 256);
    for (int y = 0; y < result.height(); ++y) {
        const auto *left =
            reinterpret_cast<const QRgb *>(first.constScanLine(y));
        const auto *right =
            reinterpret_cast<const QRgb *>(second.constScanLine(y));
        auto *out = reinterpret_cast<QRgb *>(result.scanLine(y));
        for (int x = 0; x < result.width(); ++x) {
            const auto a = left[x];
            const auto b = right[x];
            out[x] = qRgba(blendChannel(qRed(a), qRed(b), weight),
                           blendChannel(qGreen(a), qGreen(b), weight),
                           blendChannel(qBlue(a), qBlue(b), weight),
                           blendChannel(qAlpha(a), qAlpha(b), weight));
        }
    }
    return result;
}

QPoint slideOffset(QSize size, Direction direction) {
    switch (direction) {
    case Direction::Left:
        return {-size.width(), 0};
    case Direction::Right:
        return {size.width(), 0};
    case Direction::Up:
        return {0, -size.height()};
    case Direction::Down:
        return {0, size.height()};
    }
    return {};
}
} // namespace

QImage apply(const QImage &source, const Settings &settings, double progress) {
    if (source.isNull()) {
        return {};
    }
    if (settings.kind == Kind::Title) {
        return titleFrame(source.size(), settings);
    }
    auto result = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (result.isNull()) {
        return {};
    }
    switch (settings.kind) {
    case Kind::Pixelate:
    case Kind::Blur:
        return obscure(result, settings);
    case Kind::Shadow:
        return shadow(result, settings);
    case Kind::Watermark: {
        const auto limit = (result.size() * (settings.sizePercent / 100.0))
                               .expandedTo(QSize(1, 1))
                               .boundedTo(result.size());
        const auto markSize = settings.watermark.size()
                                  .scaled(limit, Qt::KeepAspectRatio)
                                  .expandedTo(QSize(1, 1));
        const auto mark = settings.watermark.scaled(
            markSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        if (mark.isNull()) {
            return {};
        }
        QPainter painter(&result);
        painter.setOpacity(settings.opacity / 100.0);
        painter.drawImage(
            anchoredPosition(result.size(), mark.size(), settings.anchor),
            mark);
        break;
    }
    case Kind::Border: {
        const auto width =
            qBound(1, settings.pixels,
                   qMax(1, qMin(result.width(), result.height()) / 2));
        QPainter painter(&result);
        const QRegion outside(result.rect());
        const QRegion inside(
            result.rect().adjusted(width, width, -width, -width));
        painter.setClipRegion(outside.subtracted(inside));
        painter.fillRect(result.rect(), settings.color);
        break;
    }
    case Kind::Progress: {
        const auto height = qBound(1, settings.pixels, result.height());
        const auto width = qRound(result.width() * qBound(0., progress, 1.));
        const bool top = settings.anchor == Anchor::TopLeft;
        QPainter painter(&result);
        painter.fillRect(0, top ? 0 : result.height() - height, width, height,
                         settings.color);
        break;
    }
    default:
        return {};
    }
    return result;
}

QImage transition(const QImage &before, const QImage &after,
                  const Settings &settings, double progress) {
    if (before.isNull() || before.size() != after.size()) {
        return {};
    }
    progress = qBound(0., progress, 1.);
    if (settings.kind == Kind::Fade) {
        return fade(before, after, progress);
    }
    if (settings.kind != Kind::Slide) {
        return {};
    }
    QImage result(before.size(), QImage::Format_ARGB32_Premultiplied);
    if (result.isNull()) {
        return {};
    }
    result.fill(Qt::transparent);
    const auto direction = slideOffset(result.size(), settings.direction);
    const auto offset = direction * progress;
    QPainter painter(&result);
    painter.drawImage(offset, before);
    painter.drawImage(offset - direction, after);
    return result;
}

double similarity(const QImage &first, const QImage &other) {
    if (first.isNull() || first.size() != other.size()) {
        return 0;
    }
    const auto a = first.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const auto b = other.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (a.isNull() || b.isNull()) {
        return 0;
    }
    quint64 distance = 0;
    for (int y = 0; y < a.height(); ++y) {
        const auto *left = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        const auto *right = reinterpret_cast<const QRgb *>(b.constScanLine(y));
        for (int x = 0; x < a.width(); ++x) {
            auto p = left[x];
            auto q = right[x];
            distance += std::max(
                {qAbs(qRed(p) - qRed(q)), qAbs(qGreen(p) - qGreen(q)),
                 qAbs(qBlue(p) - qBlue(q)), qAbs(qAlpha(p) - qAlpha(q))});
        }
    }
    return 100. * (1. - distance / (255. * a.width() * a.height()));
}
} // namespace GifFrameEffects
