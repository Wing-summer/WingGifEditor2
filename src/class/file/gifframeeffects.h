// SPDX-License-Identifier: AGPL-3.0-only
#ifndef GIFFRAMEEFFECTS_H
#define GIFFRAMEEFFECTS_H

#include <QColor>
#include <QImage>

namespace GifFrameEffects {
enum class Kind {
    Pixelate,
    Blur,
    Watermark,
    Title,
    Border,
    Shadow,
    Progress,
    Fade,
    Slide,
    SmoothLoop
};
enum class Anchor { TopLeft, TopRight, BottomLeft, BottomRight, Center };
enum class Direction { Left, Right, Up, Down };

struct Settings {
    Kind kind;
    QColor color{Qt::black};
    Anchor anchor = Anchor::BottomRight;
    Direction direction = Direction::Left;
    QRect region;
    QImage watermark;
    QString title;
    bool allFrames = false;
    bool composite = false;
    int pixels = 8;
    int sizePercent = 30;
    int opacity = 75;
    int steps = 5;
    int delayMs = 40;
    int minimumFrames = 2;
    int similarityPercent = 95;
};

QImage apply(const QImage &source, const Settings &settings,
             double progress = 0);
QImage transition(const QImage &before, const QImage &after,
                  const Settings &settings, double progress);
double similarity(const QImage &first, const QImage &other);
} // namespace GifFrameEffects

#endif // GIFFRAMEEFFECTS_H
