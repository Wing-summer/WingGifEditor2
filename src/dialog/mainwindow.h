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

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <functional>
#include <optional>

#include <QButtonGroup>
#include <QListWidget>
#include <QMainWindow>
#include <QPointer>
#include <QShortcut>
#include <QSplitter>
#include <QUndoStack>

#include "QWingRibbon/ribbon.h"
#include "QWingRibbon/ribbonbuttongroup.h"

#include "class/application/recentfilemanager.h"
#include "class/file/gifframeeffects.h"
#include "control/editor/actionsidebar.h"
#include "control/editor/gifcontentgallery.h"
#include "control/editor/gifeditor.h"
#include "dialog/gifeffectdialog.h"
#include "model/gifcontentmodel.h"
#include "model/playgifmanager.h"
#include "utilities.h"

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void openGif(const QString &filename);

private:
    template <typename Func>
    inline QToolButton *
    addPannelAction(RibbonButtonGroup *pannel, const QString &iconName,
                    const QString &title, Func &&slot,
                    const QKeySequence &shortcut = QKeySequence(),
                    QMenu *menu = nullptr) {
        return addPannelAction(pannel, ICONRES(iconName), title, slot, shortcut,
                               menu);
    }

    template <typename Func>
    inline QToolButton *
    addPannelAction(RibbonButtonGroup *pannel, const QIcon &icon,
                    const QString &title, Func &&slot,
                    const QKeySequence &shortcut = QKeySequence(),
                    QMenu *menu = nullptr) {
        Q_ASSERT(pannel);
        auto a = new QToolButton(pannel);
        a->setText(title);
        a->setIcon(icon);
        a->setToolTip(
            shortcut.isEmpty()
                ? QStringLiteral("<p align=\"center\">%1</p>").arg(title)
                : QStringLiteral(
                      "<p align=\"center\">%1</p><p align=\"center\">%2</p>")
                      .arg(title, shortcut.toString()));

        if (!shortcut.isEmpty()) {
            auto shortCut = new QShortcut(shortcut, this);
            a->installEventFilter(this);
            connect(shortCut, &QShortcut::activated, a, &QToolButton::click);
            _scs.insert(a, shortCut);
        }

        a->setMenu(menu);
        if (menu) {
#if QT_VERSION > QT_VERSION_CHECK(6, 6, 0)
            a->setArrowType(Qt::DownArrow);
#endif
            a->setPopupMode(QToolButton::InstantPopup);
        }
        connect(a, &QToolButton::clicked, this, slot);
        pannel->addButton(a);
        return a;
    }

    template <typename Func>
    inline QToolButton *
    addCheckablePannelAction(RibbonButtonGroup *pannel, const QString &iconName,
                             const QString &title, Func &&slot,
                             const QKeySequence &shortcut = QKeySequence()) {
        Q_ASSERT(pannel);
        auto a = new QToolButton(pannel);
        a->setText(title);
        a->setIcon(ICONRES(iconName));
        a->setCheckable(true);
        a->setChecked(false);

        if (!shortcut.isEmpty()) {
            auto shortCut = new QShortcut(shortcut, this);
            a->installEventFilter(this);
            connect(shortCut, &QShortcut::activated, a, &QToolButton::click);
            _scs.insert(a, shortCut);
        }

        connect(a, &QToolButton::toggled, this, slot);
        pannel->addButton(a);
        return a;
    }

    template <typename Func>
    inline QAction *newAction(const QString &title, Func &&slot,
                              const QKeySequence &shortcut = QKeySequence()) {
        auto a = new QAction;
        a->setText(title);
        a->setShortcutVisibleInContextMenu(true);
        a->setShortcut(shortcut);
        connect(a, &QAction::triggered, this, slot);
        return a;
    }

private:
    void buildUpRibbonBar();

    void updateTipMessage(const QString &msg);
    void clearTipMessage();

private slots:
    void on_new();
    void on_open();
    void on_save();
    void on_saveas();
    void on_export();
    void on_close();

    void on_undo();
    void on_redo();
    void on_copy();
    void on_cut();
    void on_paste();
    void on_del();
    void on_selall();
    void on_selreverse();
    void on_desel();
    void on_goto();

    void on_beginframe();
    void on_last();
    void on_play();
    void on_stop();
    void on_next();
    void on_endframe();

    void on_decreaseframe();
    void on_delbefore();
    void on_delafter();
    void on_reverse();
    void on_moveleft();
    void on_moveright();
    void on_createreverse();
    void on_setdelay();
    void on_scaledelay();
    void on_insertpic();
    void on_insertblank();
    void on_merge();

    void on_scalepic();
    void on_crop();
    void on_fliph();
    void on_flipv();
    void on_clockwise();
    void on_anticlockwise();

    void on_pixelate();
    void on_blur();
    void on_watermark();
    void on_titleframe();
    void on_border();
    void on_shadow();
    void on_progressbar();
    void on_fade();
    void on_slide();
    void on_smoothloop();

    void on_fullscreen();
    void on_about();
    void on_sponsor();
    void on_wiki();

private:
    RibbonTabContent *buildFilePage(RibbonTabContent *tab);
    RibbonTabContent *buildEditPage(RibbonTabContent *tab);
    void buildDrawingPage(RibbonTabContent *tab);
    void addDrawingTool(RibbonButtonGroup *pannel, GifEditor::DrawingTool tool,
                        const QString &icon, const QString &title);
    void updateEditStateWidgets();
    void onRibbonTabChanged(int index);
    void onCurrentFrameChanged(const QModelIndex &current);
    bool canDrawOnCurrentFrame() const;
    void selectDrawingTool();
    void chooseDrawingColor();
    void updateDrawingSwatch();
    void chooseDrawingWidth();
    void showDrawingTextFormat();
    void finishDrawing();
    void updateDrawingPreview();
    void showLayers();
    void refreshLayers();
    void setGroupedLayers(bool grouped);
    void assignLayerGroup(const QList<QUuid> &ids);
    void toggleLayerGroup(QListWidgetItem *header);
    void selectDrawingLayer(QListWidgetItem *item);
    void changeLayerVisibility(QListWidgetItem *item);
    void moveDrawingLayer(const QModelIndex &, int first, int,
                          const QModelIndex &, int destination);
    void showLayerMenu(const QPoint &pos);
    void syncLayerSelection();
    void insertDrawingPicture();
    void setDrawingScope(bool single);
    void drawingHistory(bool redo);
    void updateLayerPreview();
    void onHistoryChanged();
    void onDrawingStopped();
    void startDrawingTool();
    void updateDrawingControls();
    void clearDrawingTool();
    RibbonTabContent *buildViewPage(RibbonTabContent *tab);
    RibbonTabContent *buildSettingPage(RibbonTabContent *tab);
    RibbonTabContent *buildAboutPage(RibbonTabContent *tab);

    GifFile::ErrorCode readGif(const QString &gif);
    bool writeGif(const QString &gif, QString &comment,
                  unsigned int loopCount = 0);
    bool exportGifFrames(const QString &dirPath, const char *ext,
                         const QVector<int> &indices);
    void showSaveOptions(bool saveAs);
    void showFileInfo();
    void showFrameDelay(const QString &title, std::function<void(int)> apply);
    using FrameBatch = QVector<QSharedPointer<GifFrame>>;
    using FrameSource = std::function<QPair<int, QImage>(qsizetype)>;
    using FrameBatchReady =
        std::function<void(FrameBatch, Qt::AspectRatioMode)>;
    static GifLayers fittedLayers(GifLayers layers, const FrameBatch &source,
                                  const FrameBatch &batch,
                                  Qt::AspectRatioMode mode);
    void prepareFrames(const QSize &size, qsizetype count, FrameSource source,
                       FrameBatchReady ready,
                       std::optional<Qt::AspectRatioMode> mode = {},
                       FrameBatch frames = {});
    void insertFrames(qsizetype index, FrameBatch frames,
                      std::function<void()> onInserted = {},
                      GifLayers layers = {});

    void setSaved(bool b);

    bool ensureSafeClose();

    bool checkIsGif(QString filename);

    void setEditModeEnabled(bool b);
    void updatePlayState();

    QVector<int> getSelectedIndices() const;
    QVector<int> getAllFrameIndices() const;
    bool isGLobalOp() const;
    void updateGlobalMark();

    void loadCacheIcon();
    void updateGifMessage();

    void setAsNewGif();
    bool isNewGif() const;

    void buildEffectsPage(RibbonTabContent *tab);
    void presentEffect(const QString &title, GifEffectDialog *page,
                       std::function<void(GifFrameEffects::Settings)> apply);
    void editFrameImages(GifFrameEffects::Kind kind, const QString &title);
    void applyFrameEffect(const GifFrameEffects::Settings &options,
                          const QString &title);
    void insertTransition(GifFrameEffects::Kind kind, const QString &title);

    static bool checkGlobalModifiers(const Qt::KeyboardModifiers &mods);

protected:
    virtual void closeEvent(QCloseEvent *event) override;
    virtual void keyPressEvent(QKeyEvent *event) override;
    virtual void keyReleaseEvent(QKeyEvent *event) override;
    virtual void focusInEvent(QFocusEvent *event) override;
    virtual void enterEvent(QEnterEvent *event) override;

private:
    Ribbon *m_ribbon = nullptr;
    RibbonTabContent *_drawingPage = nullptr;
    QButtonGroup *_drawingTools = nullptr;
    QToolButton *_drawingColorButton = nullptr;
    QToolButton *_drawingWidthButton = nullptr;
    QToolButton *_drawingFillButton = nullptr;
    QToolButton *_finishDrawingButton = nullptr;
    QToolButton *_singleFrameButton = nullptr;
    QPointer<QListWidget> _layers;
    QPointer<QWidget> _textFormatPage;
    bool _groupedLayers = true;
    QSet<QString> _collapsedGroups;
    QShortcut *_playShortcut = nullptr;

    QColor _drawingColor{Qt::red};
    int _strokeWidth = 3;
    bool _editModeEnabled = false;
    QStatusBar *m_status = nullptr;

    QLabel *_status = nullptr;
    QSplitter *_splitter = nullptr;
    ActionSidebar *_actionSidebar = nullptr;
    PlayGifManager *_player = nullptr;
    GifEditor *_editor = nullptr;
    GifContentModel *_model = nullptr;
    GifContentGallery *_gallery = nullptr;
    QString _curfilename;
    unsigned int _saveLoop = 0;
    QString _lastusedpath;

    QMenu *m_recentMenu = nullptr;
    RecentFileManager *m_recentmanager = nullptr;

    QToolButton *_btnPlayerStop = nullptr;
    QToolButton *_btnUndoAction = nullptr;
    QToolButton *_btnRedoAction = nullptr;

    QList<QWidget *> _playDisWidgets;
    QList<QToolButton *> _gTools;
    QList<QWidget *> m_editStateWidgets;
    QHash<QWidget *, QShortcut *> _scs;

    QUndoStack undo;

    QIcon _infoSaved;
    QIcon _infoUnsaved;

    QToolButton *m_iSaved = nullptr;
    QToolButton *m_iBatch = nullptr;

    // QObject interface
public:
    virtual bool eventFilter(QObject *watched, QEvent *event) override;
};
#endif // MAINWINDOW_H
