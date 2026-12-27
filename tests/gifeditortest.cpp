// SPDX-License-Identifier: AGPL-3.0-only
#include "control/editor/gifeditor.h"

#include <QDialogButtonBox>
#include <QInputMethodEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTimer>
#include <QUndoStack>

#include "class/file/clipboardhelper.h"
#include "class/file/gifwriter.h"
#include "class/settings/thememanager.h"
#include "command/cropimagecommand.h"
#include "command/layercommand.h"
#include "command/removeframecommand.h"
#include "command/scaleframecommand.h"
#include "dialog/colorpickerdialog.h"

class GifEditorTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void sharedLayers();
    void layerGroups();
    void edgeHandles();
    void smallSelection();
    void transforms();
    void shapeSelection();
    void rotationAndLock();
    void selectionRepaint();
    void inputMethodFocus();
    void inputMethod();
    void textFormat();
    void textEditing();
    void resizeWhileTyping();
    void scaleText();
    void frameOperations();
    void compositeOrder();
    void clipboard();
    void exportLayers();
    void colorPicker();
    void themeIcons();

private:
    GifContentModel _model;
    QUndoStack _history;
    GifEditor *_editor = nullptr;
    FrameIds _scope;
    QImage _base;
    void picture();
};

void GifEditorTest::init() {
    _base = QImage(200, 120, QImage::Format_ARGB32);
    _base.fill(Qt::white);
    GifFile::data_type frames;
    for (int i = 0; i < 10; ++i) {
        frames.append(_model.generateFrame(_base, 20 + i * 10));
    }
    _model.resetDocument(_base.size(), frames);
    _scope = _model.frameIds({0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
    _editor = new GifEditor(_base);
    _editor->bindDocument(&_model, &_history);
    _editor->resize(450, 300);
    _editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(_editor));
    _editor->startDrawing(GifEditor::DrawingTool::Select, Qt::blue, 3, true);
    _editor->preview(4, _scope);
}

void GifEditorTest::cleanup() {
    delete _editor;
    _editor = nullptr;
    _history.clear();
    _model.clearData();
}

void GifEditorTest::picture() {
    QImage image(20, 20, QImage::Format_ARGB32);
    image.fill(Qt::red);
    _editor->insertPicture(image);
}

void GifEditorTest::sharedLayers() {
    picture();
    QCOMPARE(_model.layers().size(), 1);
    QCOMPARE(_model.layers().first().frames.size(), 10);
    _editor->setSingleFrame(true);
    QTest::keyClick(_editor, Qt::Key_Down, Qt::ShiftModifier);
    QTest::keyClick(_editor, Qt::Key_Down, Qt::ShiftModifier);
    _editor->setSingleFrame(false);
    QTest::keyClick(_editor, Qt::Key_Right, Qt::ShiftModifier);
    QCOMPARE(_model.image(4).pixelColor(105, 80), QColor(Qt::red));
    QCOMPARE(_model.image(3).pixelColor(105, 80), QColor(Qt::white));
    QCOMPARE(_model.layers().size(), 1);
    _editor->preview(4, _model.frameIds({2, 3, 4}));
    _editor->editLayers(GifEditor::LayerAction::Visibility);
    QCOMPARE(_model.layers().size(), 2);
    QCOMPARE(_model.image(4).pixelColor(105, 80), QColor(Qt::white));
    QCOMPARE(_model.image(0).pixelColor(105, 60), QColor(Qt::red));
    _history.undo();
    QCOMPARE(_model.layers().size(), 1);
    QCOMPARE(_model.image(4).pixelColor(105, 80), QColor(Qt::red));
    _history.redo();
    QCOMPARE(_model.layers().size(), 2);
}

void GifEditorTest::layerGroups() {
    picture();
    picture();
    const auto first = _model.layers().first().id;
    const auto second = _model.layers().last().id;
    const auto before = _model.image(4);
    _editor->groupLayers({first, second}, QStringLiteral("Title"));
    QCOMPARE(_model.layers().first().id, first);
    QCOMPARE(_model.layers().last().id, second);
    QCOMPARE(_model.layers().first().group, QStringLiteral("Title"));
    QCOMPARE(_model.layers().last().group, QStringLiteral("Title"));
    QCOMPARE(_model.image(4), before);
    _editor->preview(4, _model.frameIds({3, 4}));
    _editor->groupLayers({first}, {});
    QCOMPARE(_model.layers().size(), 3);
    QCOMPARE(_model.layers().first().frames.size(), 8);
    QCOMPARE(_model.layers().first().group, QStringLiteral("Title"));
    QVERIFY(_model.layers().at(1).group.isEmpty());
    QCOMPARE(_model.layers().at(1).frames, _editor->scope());
    _history.undo();
    QCOMPARE(_model.layers().size(), 2);
    _history.undo();
    QVERIFY(_model.layers().last().group.isEmpty());
    _history.redo();
    QCOMPARE(_model.layers().last().group, QStringLiteral("Title"));
}

void GifEditorTest::smallSelection() {
    picture();
    _editor->setZoom(50);
    auto view = _editor->viewport();
    QTest::mousePress(view, Qt::LeftButton, {}, _editor->mapFromScene(100, 60));
    QTest::mouseMove(view, _editor->mapFromScene(140, 60));
    QTest::mouseRelease(view, Qt::LeftButton, {},
                        _editor->mapFromScene(140, 60));
    QCOMPARE(_model.image(4).pixelColor(140, 60), QColor(Qt::red));
    QCOMPARE(_model.image(4).pixelColor(100, 60), QColor(Qt::white));
}

void GifEditorTest::edgeHandles() {
    picture();
    auto view = _editor->viewport();
    QTest::mousePress(view, Qt::LeftButton, {}, _editor->mapFromScene(110, 60));
    QTest::mouseMove(view, _editor->mapFromScene(130, 60));
    QTest::mouseRelease(view, Qt::LeftButton, {},
                        _editor->mapFromScene(130, 60));
    QCOMPARE(_model.image(4).pixelColor(125, 60), QColor(Qt::red));
    QCOMPARE(_model.image(4).pixelColor(125, 75), QColor(Qt::white));
    QTest::mousePress(view, Qt::LeftButton, {}, _editor->mapFromScene(110, 70));
    QTest::mouseMove(view, _editor->mapFromScene(110, 90));
    QTest::mouseRelease(view, Qt::LeftButton, {},
                        _editor->mapFromScene(110, 90));
    QCOMPARE(_model.image(4).pixelColor(125, 85), QColor(Qt::red));
}

void GifEditorTest::transforms() {
    picture();
    auto view = _editor->viewport();
    auto start = _editor->mapFromScene(110, 70);
    auto end = _editor->mapFromScene(130, 90);
    QTest::mousePress(view, Qt::LeftButton, {}, start);
    QTest::mouseMove(view, end);
    QTest::mouseRelease(view, Qt::LeftButton, {}, end);
    QCOMPARE(_model.image(4).pixelColor(125, 85), QColor(Qt::red));
    _history.undo();
    QCOMPARE(_model.image(4).pixelColor(125, 85), QColor(Qt::white));
    _editor->stopDrawing();
    _history.push(new ScaleFrameCommand(&_model, 100, 60, false));
    QCOMPARE(_model.image(4).pixelColor(42, 22), QColor(Qt::red));
    _history.undo();
    _history.push(new ScaleFrameCommand(&_model, 100, 60, true));
    QCOMPARE(_model.image(4).pixelColor(42, 22), QColor(Qt::white));
    QCOMPARE(_model.image(4).pixelColor(50, 30), QColor(Qt::red));
    _history.undo();
    _history.push(new CropImageCommand(&_model, QRect(0, 0, 20, 20)));
    QCOMPARE(_model.layers().size(), 1);
    _history.undo();
    QCOMPARE(_model.image(4).pixelColor(100, 60), QColor(Qt::red));
}

void GifEditorTest::shapeSelection() {
    _editor->startDrawing(GifEditor::DrawingTool::Rectangle, Qt::blue, 2, true);
    auto view = _editor->viewport();
    for (int x : {20, 100}) {
        QTest::mousePress(view, Qt::LeftButton, {},
                          _editor->mapFromScene(x, 20));
        QTest::mouseRelease(view, Qt::LeftButton, {},
                            _editor->mapFromScene(x + 30, 50));
    }
    QCOMPARE(_model.layers().size(), 2);
    QCOMPARE(_model.layers().first().name, GifEditor::tr("Rectangle"));
    _editor->startDrawing(GifEditor::DrawingTool::Select, Qt::blue, 2, true);
    QTest::mousePress(view, Qt::LeftButton, {}, _editor->mapFromScene(5, 5));
    QTest::mouseMove(view, _editor->mapFromScene(160, 80));
    QTest::mouseRelease(view, Qt::LeftButton, {},
                        _editor->mapFromScene(160, 80));
    QCOMPARE(_editor->selectedLayers().size(), 2);
    QTest::mousePress(view, Qt::LeftButton, Qt::ShiftModifier,
                      _editor->mapFromScene(35, 35));
    QTest::mouseMove(view, _editor->mapFromScene(75, 45));
    QTest::mouseRelease(view, Qt::LeftButton, Qt::ShiftModifier,
                        _editor->mapFromScene(75, 45));
    QCOMPARE(_history.count(), 3);
    QCOMPARE(_model.image(0).pixelColor(75, 23), QColor(Qt::blue));
    QCOMPARE(_model.image(0).pixelColor(155, 23), QColor(Qt::blue));
    _history.undo();
    QCOMPARE(_model.image(0).pixelColor(75, 23), QColor(Qt::white));
}

void GifEditorTest::selectionRepaint() {
    picture();
    _editor->setZoom(150);
    auto view = _editor->viewport();
    auto screen = _editor->screen();
    const auto window = _editor->winId();
    QTest::qWait(20);
    const auto selected = view->grab().toImage();
    const auto outside = _editor->mapFromScene(20, 20);
    QCOMPARE(selected.pixelColor(outside * selected.devicePixelRatio()),
             _base.pixelColor(20, 20));
    if (screen->grabWindow(window).isNull()) {
        QSKIP("Window capture is unavailable");
    }
    const auto center = _editor->mapFromScene(100, 60);
    const auto handle = _editor->mapFromScene(100, 50) - QPoint(0, 24);
    QTest::mousePress(view, Qt::LeftButton, {}, handle);
    QTest::mouseMove(view, center + QPoint(30, -30));
    QTest::mouseRelease(view, Qt::LeftButton, {}, center + QPoint(30, -30));
    QTest::qWait(20);
    QTest::mousePress(view, Qt::LeftButton, {}, center);
    for (int i = 1; i <= 5; ++i) {
        QTest::mouseMove(view, center + QPoint(10 * i, 3 * i));
        QTest::qWait(15);
    }
    const auto dragged = screen->grabWindow(window).toImage();
    view->repaint();
    const auto clean = screen->grabWindow(window).toImage();
    QTest::mouseRelease(view, Qt::LeftButton, {}, center + QPoint(50, 15));
    QVERIFY(dragged == clean);
}

void GifEditorTest::rotationAndLock() {
    picture();
    auto view = _editor->viewport();
    QTest::mousePress(view, Qt::LeftButton, {}, _editor->mapFromScene(100, 26));
    QTest::mouseMove(view, _editor->mapFromScene(134, 60));
    QTest::mouseRelease(view, Qt::LeftButton, {},
                        _editor->mapFromScene(134, 60));
    QVERIFY(qAbs(_model.layers().first().transform.m12() - 1.) < 0.001);
    _editor->editLayers(GifEditor::LayerAction::Lock);
    QVERIFY(_model.layers().first().locked);
    QTest::keyClick(_editor, Qt::Key_Delete);
    QCOMPARE(_model.layers().size(), 1);
    _history.undo();
    QVERIFY(!_model.layers().first().locked);
}

void GifEditorTest::inputMethodFocus() {
    QWidget window;
    GifEditor view(_base, &window);
    view.resize(450, 300);
    view.bindDocument(&_model, &_history);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    view.startDrawing(GifEditor::DrawingTool::Text, Qt::blue, 2, false);
    view.preview(4, _scope);
    QCOMPARE(QGuiApplication::focusObject(), &view);

    // Query at the same time as the platform input context, not after the
    // scene has processed the mouse event.
    QList<bool> states;
    QObject observer;
    connect(qApp, &QGuiApplication::focusObjectChanged, &observer,
            [&view, &states](QObject *object) {
                if (object == &view) {
                    QInputMethodQueryEvent query(Qt::ImEnabled);
                    QApplication::sendEvent(object, &query);
                    states.append(query.value(Qt::ImEnabled).toBool());
                }
            });
    QTest::mouseClick(view.viewport(), Qt::LeftButton, {},
                      view.mapFromScene(20, 25));
    QCOMPARE(states, QList<bool>({true}));
    QTest::keyClick(&view, Qt::Key_Escape);
    QCOMPARE(states, QList<bool>({true, false}));
}

void GifEditorTest::inputMethod() {
    _editor->startDrawing(GifEditor::DrawingTool::Text, Qt::blue, 2, false);
    QTest::mouseClick(_editor->viewport(), Qt::LeftButton, {},
                      _editor->mapFromScene(20, 25));
    auto focus = QApplication::focusWidget();
    QCOMPARE(focus, _editor);
    auto text = qgraphicsitem_cast<QGraphicsTextItem *>(
        _editor->QGraphicsView::scene()->focusItem());
    QVERIFY(text);
    QInputMethodQueryEvent query(Qt::ImEnabled | Qt::ImCursorRectangle |
                                 Qt::ImSurroundingText);
    QApplication::sendEvent(focus, &query);
    QVERIFY(query.value(Qt::ImEnabled).toBool());
    QVERIFY(query.value(Qt::ImCursorRectangle).toRectF().isValid());
    QInputMethodEvent preedit(QStringLiteral("ni"), {});
    QApplication::sendEvent(focus, &preedit);
    QVERIFY(preedit.isAccepted());
    QCOMPARE(text->document()->firstBlock().layout()->preeditAreaText(),
             QStringLiteral("ni"));
    QVERIFY(_model.layers().isEmpty());
    QCOMPARE(_history.count(), 0);
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("你好"));
    QApplication::sendEvent(focus, &commit);
    QVERIFY(commit.isAccepted());
    QCOMPARE(text->toPlainText(), QStringLiteral("你好"));
    QCOMPARE(_history.count(), 1);
    QCOMPARE(_model.layers().first().name, QStringLiteral("你好"));
    QApplication::sendEvent(focus, &query);
    QCOMPARE(query.value(Qt::ImSurroundingText).toString(),
             text->toPlainText());
    const auto id = _model.layers().first().id;
    QTest::keyClick(focus, Qt::Key_A, Qt::ControlModifier);
    QInputMethodEvent replacement(QStringLiteral("wen"), {});
    QApplication::sendEvent(focus, &replacement);
    QCOMPARE(_model.layers().size(), 1);
    QCOMPARE(_model.layers().first().name, QStringLiteral("你好"));
    QInputMethodEvent cancel;
    QApplication::sendEvent(focus, &cancel);
    QCOMPARE(text->textCursor().selectedText(), QStringLiteral("你好"));
    QCOMPARE(_history.count(), 1);
    QApplication::sendEvent(focus, &replacement);
    QInputMethodEvent replaceCommit;
    replaceCommit.setCommitString(QStringLiteral("文字"));
    QApplication::sendEvent(focus, &replaceCommit);
    QCOMPARE(_model.layers().first().id, id);
    QCOMPARE(_model.layers().first().name, QStringLiteral("文字"));
    QTest::keyClick(focus, Qt::Key_Escape);
    QVERIFY(!_editor->editingText());
    QApplication::sendEvent(focus, &query);
    QVERIFY(!query.value(Qt::ImEnabled).toBool());
}

void GifEditorTest::textFormat() {
    _editor->startDrawing(GifEditor::DrawingTool::Text, Qt::blue, 2, false);
    QTest::mouseClick(_editor->viewport(), Qt::LeftButton, {},
                      _editor->mapFromScene(20, 25));
    QTest::keyClicks(_editor, "ABC");
    QTest::keyClick(_editor, Qt::Key_Left, Qt::ShiftModifier);
    QTest::keyClick(_editor, Qt::Key_B, Qt::ControlModifier);
    QCOMPARE(_editor->drawingTextFormat().fontWeight(), int(QFont::Bold));
    QCOMPARE(_history.count(), 2);
    _history.undo();
    QVERIFY(_editor->editingText());
    QCOMPARE(_editor->drawingTextFormat().fontWeight(), int(QFont::Normal));
    _history.redo();
    QVERIFY(_editor->editingText());
    QCOMPARE(_editor->drawingTextFormat().fontWeight(), int(QFont::Bold));
    QTest::keyClick(_editor, Qt::Key_Home);
    QCOMPARE(_editor->drawingTextFormat().fontWeight(), int(QFont::Normal));
    QTest::keyClick(_editor, Qt::Key_I, Qt::ControlModifier);
    QTest::keyClicks(_editor, "X");
    QVERIFY(_editor->drawingTextFormat().fontItalic());
    QTest::keyClick(_editor, Qt::Key_Right);
    QVERIFY(!_editor->drawingTextFormat().fontItalic());
    QTest::keyClick(_editor, Qt::Key_Escape);
    QTextCharFormat change;
    change.setFontUnderline(true);
    _editor->formatDrawingText(change);
    QTextDocument document;
    document.setHtml(_model.layers().first().html);
    QTextCursor cursor(&document);
    for (int i = 1; i <= 4; ++i) {
        cursor.setPosition(i);
        QVERIFY(cursor.charFormat().fontUnderline());
        QCOMPARE(cursor.charFormat().fontItalic(), i == 1);
        QCOMPARE(cursor.charFormat().fontWeight() >= QFont::Bold, i == 4);
    }
}

void GifEditorTest::resizeWhileTyping() {
    _editor->startDrawing(GifEditor::DrawingTool::Text, Qt::blue, 2, false);
    auto viewport = _editor->viewport();
    QTest::mouseClick(viewport, Qt::LeftButton, {},
                      _editor->mapFromScene(20, 25));
    auto text = qgraphicsitem_cast<QGraphicsTextItem *>(
        _editor->QGraphicsView::scene()->focusItem());
    QVERIFY(text);
    const auto dragRightEdge = [&](int delta) {
        const auto bounds = text->sceneBoundingRect();
        const QPointF edge(bounds.right(), bounds.center().y());
        const auto end = _editor->mapFromScene(edge + QPointF(delta, 0));
        QTest::mousePress(viewport, Qt::LeftButton, {},
                          _editor->mapFromScene(edge));
        QTest::mouseMove(viewport, end);
        QTest::mouseRelease(viewport, Qt::LeftButton, {}, end);
    };
    const auto width = _editor->drawingTextWidth();
    dragRightEdge(-30);
    QCOMPARE(_editor->drawingTextWidth(), width - 30);
    QVERIFY(_model.layers().isEmpty());
    QTest::keyClicks(_editor, "Hello");
    dragRightEdge(30);
    QVERIFY(_editor->editingText());
    QCOMPARE(_editor->drawingTextWidth(), width);
    QTest::keyClicks(_editor, "!");
    QCOMPARE(text->toPlainText(), QStringLiteral("Hello!"));
    _history.undo();
    QCOMPARE(_editor->drawingTextWidth(), width);
    _history.undo();
    QCOMPARE(_editor->drawingTextWidth(), width - 30);
    _history.redo();
    QCOMPARE(_editor->drawingTextWidth(), width);
}

void GifEditorTest::scaleText() {
    _editor->startDrawing(GifEditor::DrawingTool::Text, Qt::blue, 2, false);
    auto viewport = _editor->viewport();
    QTest::mouseClick(viewport, Qt::LeftButton, {},
                      _editor->mapFromScene(20, 25));
    QTest::keyClicks(_editor, "Hello");
    auto text = qgraphicsitem_cast<QGraphicsTextItem *>(
        _editor->QGraphicsView::scene()->focusItem());
    QVERIFY(text);
    const auto before = text->sceneBoundingRect();
    const auto corner = _editor->mapFromScene(before.bottomRight());
    const auto start = corner - QPoint(2, 2);
    const auto end = start - QPoint(25, 0);
    QTest::mousePress(viewport, Qt::LeftButton, {}, start);
    QTest::mouseMove(viewport, end);
    QTest::mouseRelease(viewport, Qt::LeftButton, {}, end);
    QCOMPARE(text->sceneBoundingRect().topLeft(), before.topLeft());
    QCOMPARE(text->sceneBoundingRect().height(), before.height());
    QCOMPARE(_editor->mapFromScene(text->sceneBoundingRect().bottomRight()),
             corner - QPoint(25, 0));
    QTest::keyClicks(_editor, "!");
    QCOMPARE(text->toPlainText(), QStringLiteral("Hello!"));
    QTest::keyClick(_editor, Qt::Key_Escape);
    const auto bounds = text->sceneBoundingRect();
    const auto bottom =
        _editor->mapFromScene(bounds.center().x(), bounds.bottom());
    QTest::mousePress(viewport, Qt::LeftButton, {}, bottom);
    QTest::mouseMove(viewport, bottom + QPoint(0, 10));
    QTest::mouseRelease(viewport, Qt::LeftButton, {}, bottom + QPoint(0, 10));
    QCOMPARE(text->sceneBoundingRect().width(), bounds.width());
    QVERIFY(text->sceneBoundingRect().height() > bounds.height());
}

void GifEditorTest::textEditing() {
    _editor->startDrawing(GifEditor::DrawingTool::Text, Qt::blue, 2, false);
    const auto pos = _editor->mapFromScene(20, 25);
    QTest::mouseClick(_editor->viewport(), Qt::LeftButton, {}, pos);
    QTest::keyClicks(_editor, "Hello");
    QCOMPARE(_model.layers().size(), 1);
    QCOMPARE(_model.layers().first().name, QStringLiteral("Hello"));
    QCOMPARE(_history.count(), 1);
    _editor->stopDrawing();
    QVERIFY(_model.image(4) != _base);
    _editor->startDrawing(GifEditor::DrawingTool::Select, Qt::blue, 2, false);
    _editor->preview(4, _model.frameIds({2, 3, 4}));
    QTest::mouseDClick(_editor->viewport(), Qt::LeftButton, {},
                       pos + QPoint(6, 10));
    QTest::keyClick(_editor, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(_editor, "Goodbye");
    QCOMPARE(_model.layers().size(), 2);
    QCOMPARE(_model.layers().last().name, QStringLiteral("Goodbye"));
    _history.undo();
    QCOMPARE(_model.layers().size(), 1);
    QCOMPARE(_model.layers().first().name, QStringLiteral("Hello"));
}

void GifEditorTest::frameOperations() {
    picture();
    _editor->stopDrawing();
    auto original = _model.frame(4)->id();
    _model.moveFrames(4, GifContentModel::MoveFrameDirection::Right);
    QCOMPARE(_model.frame(5)->id(), original);
    _history.push(new RemoveFrameCommand(&_model, {1, 5, 8}));
    QCOMPARE(_model.frameCount(), 7);
    QCOMPARE(_model.delay(4), 80);
    _history.undo();
    QCOMPARE(_model.frame(5)->id(), original);
    QCOMPARE(_model.image(5).pixelColor(100, 60), QColor(Qt::red));
}

void GifEditorTest::compositeOrder() {
    picture();
    auto layers = _model.layers();
    GifLayer blur;
    blur.frames = _scope;
    blur.type = GifLayer::Type::Effect;
    blur.effect.kind = GifFrameEffects::Kind::Blur;
    blur.effect.region = _base.rect();
    blur.effect.composite = true;
    layers.append(blur);
    _history.push(new LayerCommand(&_model, layers, _scope));
    const auto blurred = _model.image(4);
    QVERIFY(blurred.pixelColor(90, 60) != QColor(Qt::red));
    _editor->editLayers(GifEditor::LayerAction::Raise, {layers.first().id});
    QCOMPARE(_model.image(4).pixelColor(90, 60), QColor(Qt::red));
    _history.undo();
    QCOMPARE(_model.image(4), blurred);
}

void GifEditorTest::clipboard() {
    picture();
    QVERIFY(ClipBoardHelper::setImageFrames({_model.frame(3), _model.frame(5)},
                                            _model.layers()));
    GifFile::data_type copies;
    GifLayers layers;
    ClipBoardHelper::getImageFrames(copies, layers);
    QCOMPARE(copies.size(), 2);
    QCOMPARE(layers.size(), 1);
    QCOMPARE(layers.first().frames.size(), 2);
    QVERIFY(layers.first().id != _model.layers().first().id);
    QVERIFY(!layers.first().frames.intersects(_scope));
    QCOMPARE(copies.first()->fileName(), _model.frame(3)->fileName());
}

void GifEditorTest::exportLayers() {
    picture();
    QTemporaryDir dir;
    GifWriter writer;
    const auto path = dir.filePath(QStringLiteral("result.gif"));
    QVERIFY(writer.save(path, 0, _model.frameCount(), [this](qsizetype row) {
        return qMakePair(_model.delay(row), _model.image(row));
    }));
    GifFile reader;
    QCOMPARE(reader.load(path), GifFile::ErrorCode::SUCCEEDED);
    for (int row : {9, 4, 0, 8}) {
        QCOMPARE(reader.image(row).pixelColor(100, 60), QColor(Qt::red));
        QCOMPARE(reader.delay(row), _model.delay(row));
    }
    QCOMPARE(_model.layers().size(), 1);
}

void GifEditorTest::colorPicker() {
    const QColor initial(47, 121, 192, 137);
    QTimer::singleShot(0, this, [initial] {
        auto dialog =
            qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        QTimer::singleShot(2000, dialog, &QDialog::reject);
        auto picker = qobject_cast<ColorPickerDialog *>(dialog);
        auto field = dialog->findChild<QLineEdit *>(QStringLiteral("leColor"));
        auto hue = dialog->findChild<QSpinBox *>(QStringLiteral("sbHue"));
        auto alpha = dialog->findChild<QSpinBox *>(QStringLiteral("sbAlpha"));
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        QVERIFY(picker && field && hue && alpha && buttons);
        QCOMPARE(picker->color(), initial);
        QCOMPARE(field->text(), initial.name(QColor::HexArgb));
        alpha->setValue(64);
        QCOMPARE(picker->color().rgb(), initial.rgb());
        QCOMPARE(picker->color().alpha(), 64);
        hue->setValue(120);
        QCOMPARE(picker->color().hsvHue(), 120);
        QCOMPARE(picker->color().alpha(), 64);
        buttons->button(QDialogButtonBox::Reset)->click();
        QCOMPARE(picker->color(), initial);
        field->setFocus();
        field->selectAll();
        QTest::keyClicks(field, "#804488cc");
        QTest::keyClick(field, Qt::Key_Return);
        buttons->button(QDialogButtonBox::Ok)->click();
    });
    const auto ink = ColorPickerDialog::getColor(
        initial, _editor, {}, QColorDialog::ShowAlphaChannel);
    QCOMPARE(ink, QColor(68, 136, 204, 128));

    QTimer::singleShot(0, this, [] {
        auto dialog =
            qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        dialog->reject();
    });
    QVERIFY(!ColorPickerDialog::getColor({}, _editor).isValid());
}

void GifEditorTest::themeIcons() {
    auto &themes = ThemeManager::instance();
    themes.setTheme(ThemeManager::Theme::Dark);
    const auto fill = themes.icon(QStringLiteral("draw-fill"));
    const auto line = themes.icon(QStringLiteral("draw-line"));
    const auto exportIcon = themes.icon(QStringLiteral("export"));
    const auto status = themes.icon(QStringLiteral("unsaved"));
    const QSize size(24, 24);
    const auto original = fill.pixmap(size, 1.0).toImage();
    const auto darkExport = exportIcon.pixmap(size, 1.0).toImage();
    QCOMPARE(darkExport.pixelColor(15, 7), QColor(0xe6, 0xc1, 0x7b));
    const auto red = status.pixmap(size, 1.0).toImage();
    QVERIFY(!red.isNull());
    QCOMPARE(original.pixelColor(12, 12), QColor(0x43, 0x88, 0xbd));

    themes.setTheme(ThemeManager::Theme::Light);
    const auto accent = themes.iconColors().value(QStringLiteral("accent"));
    QVERIFY(accent.isValid());
    QCOMPARE(exportIcon.pixmap(size, 1.0).toImage().pixelColor(15, 7),
             themes.iconColors().value(QStringLiteral("gold")));
    QVERIFY(accent.lightness() < original.pixelColor(12, 12).lightness());
    QCOMPARE(fill.pixmap(size, 1.0).toImage().pixelColor(12, 12), accent);
    QCOMPARE(status.pixmap(size, 1.0).toImage(), red);
    const auto stroke = line.pixmap(size, 2.0);
    QCOMPARE(stroke.size(), QSize(48, 48));
    QCOMPARE(stroke.devicePixelRatio(), 2.0);
    QCOMPARE(stroke.toImage().pixelColor(24, 24), accent);
    const auto disabled = line.pixmap(size, 2.0, QIcon::Disabled);
    QVERIFY(!disabled.isNull());
    QVERIFY(disabled.toImage() != stroke.toImage());

    themes.setTheme(ThemeManager::Theme::Dark);
    QCOMPARE(fill.pixmap(size, 1.0).toImage(), original);
    QCOMPARE(exportIcon.pixmap(size, 1.0).toImage(), darkExport);
}

QTEST_MAIN(GifEditorTest)
#include "gifeditortest.moc"
