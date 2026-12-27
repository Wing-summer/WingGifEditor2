// SPDX-License-Identifier: AGPL-3.0-only
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "class/file/giffile.h"
#include "class/file/gifframeeffects.h"
#include "class/file/gifwriter.h"

class GifRoundTrip : public QObject {
    Q_OBJECT

private slots:
    void keepsCanvasColorsTransparencyAndTiming();
    void failedSavePreservesDestination();
    void mergedFramesOutliveReader();
    void indexedFramesPreserveDisposal();
    void firstFrameCanCoverPartOfCanvas();
    void effectsPreservePixelsOutsideRegion();
    void overlaysAndTransitionsKeepCanvas();
    void canRestoreFramesBeyondInsertionLimit();
};

void GifRoundTrip::keepsCanvasColorsTransparencyAndTiming() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("result.gif"));
    const QSize canvas(13, 17);
    QImage background(canvas, QImage::Format_ARGB32);
    background.fill(Qt::red);
    QImage changed = background;
    changed.setPixelColor(0, 0, Qt::green);
    changed.setPixelColor(12, 0, Qt::blue);
    QImage transparent(canvas, QImage::Format_ARGB32);
    transparent.fill(Qt::transparent);
    transparent.setPixelColor(4, 8, Qt::yellow);

    const QVector<QImage> images{background,  changed,    transparent,
                                 transparent, background, background};
    const QVector<int> delays{10, 30, 40, 80, 120, 50};
    GifWriter writer;
    QVERIFY(writer.save(path, 0, images.size(), [&](qsizetype index) {
        return qMakePair(delays[index], images[index]);
    }));

    GifFile reader;
    QCOMPARE(reader.load(path), GifFile::ErrorCode::SUCCEEDED);
    QCOMPARE(reader.size(), canvas);
    QCOMPARE(reader.frameCount(), images.size());
    for (qsizetype i = 0; i < reader.frameCount(); ++i) {
        QCOMPARE(reader.delay(i), delays[i]);
        const auto frame = reader.image(i);
        QCOMPARE(frame.size(), canvas);
        for (int y = 0; y < canvas.height(); ++y) {
            for (int x = 0; x < canvas.width(); ++x) {
                const auto expected = images[i].pixelColor(x, y);
                const auto actual = frame.pixelColor(x, y);
                QCOMPARE(actual.alpha(), expected.alpha());
                if (actual.alpha() != 0) {
                    QCOMPARE(actual, expected);
                }
            }
        }
    }
}

void GifRoundTrip::failedSavePreservesDestination() {
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("original.gif"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray original("original bytes");
    QCOMPARE(file.write(original), original.size());
    file.close();

    QImage canvas(12, 10, QImage::Format_RGB32);
    canvas.fill(Qt::white);
    GifWriter writer;
    QVERIFY(!writer.save(path, 0, 2, [&](qsizetype index) {
        return qMakePair(40, index == 0 ? canvas : QImage{});
    }));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);
}

void GifRoundTrip::mergedFramesOutliveReader() {
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("source.gif"));
    QImage image(32, 24, QImage::Format_RGB32);
    image.fill(Qt::magenta);
    GifWriter writer;
    QVERIFY(writer.save(path, 0, 1,
                        [&](qsizetype) { return qMakePair(50, image); }));

    QSharedPointer<GifFrame> frame;
    {
        GifFile temporary;
        QCOMPARE(temporary.load(path), GifFile::ErrorCode::SUCCEEDED);
        frame = temporary.frame(0);
    }
    const auto backingFile = frame->fileName();
    QCOMPARE(frame->image().pixelColor(0, 0), QColor(Qt::magenta));
    frame.clear();
    QVERIFY(!QFile::exists(backingFile));
}

void GifRoundTrip::indexedFramesPreserveDisposal() {
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("indexed.gif"));
    auto handle =
        EGifOpenFileName(QFile::encodeName(path).constData(), false, nullptr);
    QVERIFY(handle);
    GifColorType colors[4]{{0, 0, 0}, {255, 0, 0}, {0, 255, 0}, {0, 0, 255}};
    auto palette = GifMakeMapObject(4, colors);
    QCOMPARE(EGifPutScreenDesc(handle, 4, 1, 2, 0, palette), GIF_OK);
    GifFreeMapObject(palette);
    const int modes[] = {DISPOSE_DO_NOT, DISPOSE_PREVIOUS, DISPOSE_BACKGROUND,
                         DISPOSE_DO_NOT};
    for (int i = 0; i < 4; ++i) {
        GraphicsControlBlock control{modes[i], false, 5, NO_TRANSPARENT_COLOR};
        GifByteType block[4];
        EGifGCBToExtension(&control, block);
        QCOMPARE(EGifPutExtension(handle, GRAPHICS_EXT_FUNC_CODE, 4, block),
                 GIF_OK);
        const int width = i == 0 ? 4 : 1;
        QCOMPARE(EGifPutImageDesc(handle, i, 0, width, 1, false, nullptr),
                 GIF_OK);
        GifPixelType pixels[4]{GifPixelType(i == 0 ? 1 : 2), 1, 1, 1};
        QCOMPARE(EGifPutLine(handle, pixels, width), GIF_OK);
    }
    QCOMPARE(EGifCloseFile(handle, nullptr), GIF_OK);
    GifFile file;
    QCOMPARE(file.load(path), GifFile::ErrorCode::SUCCEEDED);
    QCOMPARE(file.frameCount(), 4);
    QVERIFY(file.frame(3)->isIndexed());
    QCOMPARE(file.frame(3)->fileName(), file.frame(0)->fileName());
    QVERIFY(QFile::remove(path));
    for (int i : {3, 0, 1, 2, 3, 1, 3}) {
        auto image = file.frame(i)->image();
        QCOMPARE(image.pixelColor(0, 0), QColor(Qt::red));
        QCOMPARE(image.pixelColor(1, 0), QColor(i == 1 ? Qt::green : Qt::red));
        QCOMPARE(image.pixelColor(2, 0), QColor(i == 2   ? Qt::green
                                                : i == 3 ? Qt::black
                                                         : Qt::red));
        QCOMPARE(image.pixelColor(3, 0), QColor(i == 3 ? Qt::green : Qt::red));
    }
}

void GifRoundTrip::firstFrameCanCoverPartOfCanvas() {
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("partial.gif"));
    auto handle =
        EGifOpenFileName(QFile::encodeName(path).constData(), false, nullptr);
    QVERIFY(handle);
    GifColorType colors[2]{{0, 0, 0}, {0, 0, 255}};
    auto palette = GifMakeMapObject(2, colors);
    QCOMPARE(EGifPutScreenDesc(handle, 40, 30, 1, 0, palette), GIF_OK);
    GifFreeMapObject(palette);
    QCOMPARE(EGifPutImageDesc(handle, 12, 14, 3, 3, true, nullptr), GIF_OK);
    GifPixelType row[3]{1, 1, 1};
    for (int i = 0; i < 3; ++i) {
        QCOMPARE(EGifPutLine(handle, row, 3), GIF_OK);
    }
    QCOMPARE(EGifCloseFile(handle, nullptr), GIF_OK);

    GifFile reader;
    QCOMPARE(reader.load(path), GifFile::ErrorCode::SUCCEEDED);
    const auto frame = reader.image(0);
    QCOMPARE(frame.size(), QSize(40, 30));
    QCOMPARE(frame.pixelColor(0, 0), QColor(Qt::black));
    QCOMPARE(frame.pixelColor(13, 15), QColor(Qt::blue));
    QCOMPARE(frame.pixelColor(13, 16), QColor(Qt::blue));
}

void GifRoundTrip::effectsPreservePixelsOutsideRegion() {
    using namespace GifFrameEffects;
    QImage image(12, 10, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 3; y < 7; ++y) {
        for (int x = 3; x < 7; ++x) {
            image.setPixelColor(x, y, (x + y) % 2 ? Qt::black : Qt::white);
        }
    }
    for (auto kind : {Kind::Pixelate, Kind::Blur}) {
        Settings options{kind};
        options.region = QRect(3, 3, 4, 4);
        options.pixels = 4;
        const auto result = apply(image, options);
        QCOMPARE(result.size(), image.size());
        QCOMPARE(result.pixelColor(2, 3), QColor(Qt::white));
        QCOMPARE(result.pixelColor(7, 4), QColor(Qt::white));
        const auto center = result.pixelColor(4, 4);
        QVERIFY(center.red() > 0 && center.red() < 255);
        QCOMPARE(center.alpha(), 255);
    }
}

void GifRoundTrip::overlaysAndTransitionsKeepCanvas() {
    using namespace GifFrameEffects;
    QImage red(20, 16, QImage::Format_ARGB32);
    red.fill(Qt::red);
    QImage blue(red.size(), red.format());
    blue.fill(Qt::blue);

    Settings watermark{Kind::Watermark};
    watermark.watermark = blue;
    watermark.sizePercent = 50;
    watermark.opacity = 100;
    watermark.anchor = Anchor::Center;
    const auto marked = apply(red, watermark);
    QCOMPARE(marked.size(), red.size());
    QCOMPARE(marked.pixelColor(10, 8), QColor(Qt::blue));
    QCOMPARE(marked.pixelColor(0, 0), QColor(Qt::red));

    Settings border{Kind::Border};
    border.pixels = 2;
    border.color = Qt::black;
    const auto bordered = apply(red, border);
    QCOMPARE(bordered.pixelColor(0, 0), QColor(Qt::black));
    QCOMPARE(bordered.pixelColor(10, 8), QColor(Qt::red));

    Settings progress{Kind::Progress};
    progress.pixels = 2;
    progress.anchor = Anchor::TopLeft;
    progress.color = Qt::green;
    const auto bar = apply(red, progress, 0.5);
    QCOMPARE(bar.pixelColor(9, 0), QColor(Qt::green));
    QCOMPARE(bar.pixelColor(10, 0), QColor(Qt::red));

    Settings shadow{Kind::Shadow};
    shadow.pixels = 2;
    const auto shaded = apply(red, shadow);
    QCOMPARE(shaded.size(), red.size());
    QCOMPARE(shaded.pixelColor(0, 0).alpha(), 0);
    QCOMPARE(shaded.pixelColor(10, 8), QColor(Qt::red));

    Settings fade{Kind::Fade};
    const auto mixed = transition(red, blue, fade, 0.5).pixelColor(10, 8);
    QVERIFY(mixed.alpha() >= 254);
    QVERIFY(qAbs(mixed.red() - mixed.blue()) <= 1);
    QVERIFY(mixed.red() >= 127);
    blue.fill(Qt::transparent);
    const auto fading = transition(red, blue, fade, 0.5).pixelColor(10, 8);
    QVERIFY(qAbs(fading.alpha() - 128) <= 1);
    QCOMPARE(fading.red(), 255);

    blue.fill(Qt::blue);
    Settings slide{Kind::Slide};
    slide.direction = Direction::Left;
    const auto sliding = transition(red, blue, slide, 0.5);
    QCOMPARE(sliding.pixelColor(9, 3), QColor(Qt::red));
    QCOMPARE(sliding.pixelColor(10, 3), QColor(Qt::blue));
    QCOMPARE(similarity(red, red), 100.);
    QCOMPARE(similarity(red, blue), 0.);
}

void GifRoundTrip::canRestoreFramesBeyondInsertionLimit() {
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::red);
    GifFile file;
    const auto frame = file.generateFrame(image, 40);
    QVERIFY(frame);
    QVector<QSharedPointer<GifFrame>> frames(420, frame);
    file.replaceFrames(image.size(), frames);
    const auto tail = file.removeFrames(300, -1);
    QCOMPARE(file.frameCount(), 300);
    file.insertFrames(file.frameCount(), tail);
    QCOMPARE(file.frameCount(), 420);
    QCOMPARE(file.frame(419), frame);
}

QTEST_GUILESS_MAIN(GifRoundTrip)
#include "gifroundtrip.moc"
