// SPDX-License-Identifier: AGPL-3.0-only
#include "control/editor/imagecropper/imagecropper.h"

#include <QGraphicsProxyWidget>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QImage>
#include <QtTest>

class ImageCropperTest : public QObject {
    Q_OBJECT

private slots:
    void resizeFullSelection_data();
    void resizeFullSelection();
};

void ImageCropperTest::resizeFullSelection_data() {
    QTest::addColumn<qreal>("zoom");
    QTest::addColumn<Qt::Edges>("edges");
    QTest::addColumn<QPoint>("drag");
    QTest::newRow("left-25pc")
        << qreal(0.25) << Qt::Edges(Qt::LeftEdge) << QPoint(7, 0);
    QTest::newRow("top-25pc")
        << qreal(0.25) << Qt::Edges(Qt::TopEdge) << QPoint(0, 7);
    QTest::newRow("top-left-50pc")
        << qreal(0.5) << (Qt::TopEdge | Qt::LeftEdge) << QPoint(7, 7);
    QTest::newRow("bottom-right-100pc")
        << qreal(1) << (Qt::BottomEdge | Qt::RightEdge) << QPoint(-7, -7);
    QTest::newRow("center-drag-100pc")
        << qreal(1) << Qt::Edges{} << QPoint(7, 7);
    QTest::newRow("left-175pc")
        << qreal(1.75) << Qt::Edges(Qt::LeftEdge) << QPoint(7, 0);
}

void ImageCropperTest::resizeFullSelection() {
    QFETCH(qreal, zoom);
    QFETCH(Qt::Edges, edges);
    QFETCH(QPoint, drag);
    const QSize size(320, 240);
    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::white);

    QGraphicsScene scene;
    auto cropper = new ImageCropper;
    cropper->setImage(image);
    scene.addWidget(cropper);
    QGraphicsView view(&scene);
    view.setSceneRect(QRectF(QPointF(), size));
    view.resize(680, 520);
    view.scale(zoom, zoom);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    cropper->setSelRect(0, 0, size.width(), size.height());

    const auto inset = 6 / zoom;
    auto origin = view.mapFromScene(
        edges.testFlag(Qt::LeftEdge)    ? inset
        : edges.testFlag(Qt::RightEdge) ? size.width() - inset
                                        : size.width() / 2.0,
        edges.testFlag(Qt::TopEdge)      ? inset
        : edges.testFlag(Qt::BottomEdge) ? size.height() - inset
                                         : size.height() / 2.0);
    QVERIFY(view.viewport()->rect().contains(origin));
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, origin);
    QTest::mouseMove(view.viewport(), origin + drag);
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                        origin + drag);

    QRectF expected(QPointF(), size);
    if (edges.testFlag(Qt::LeftEdge)) {
        expected.setLeft(drag.x() / zoom);
    }
    if (edges.testFlag(Qt::TopEdge)) {
        expected.setTop(drag.y() / zoom);
    }
    if (edges.testFlag(Qt::RightEdge)) {
        expected.setRight(size.width() + drag.x() / zoom);
    }
    if (edges.testFlag(Qt::BottomEdge)) {
        expected.setBottom(size.height() + drag.y() / zoom);
    }
    QCOMPARE(cropper->selRect(), expected);
}

QTEST_MAIN(ImageCropperTest)
#include "imagecroppertest.moc"
