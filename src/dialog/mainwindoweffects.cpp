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

#include <QItemSelectionModel>
#include <QMessageBox>

#include "QWingRibbon/ribbontabcontent.h"

#include "class/util/waitingloop.h"
#include "command/delframedircommand.h"
#include "command/insertframecommand.h"
#include "command/layercommand.h"
#include "control/editor/actionsidebar.h"
#include "control/editor/sidebarform.h"
#include "define.h"
#include "gifeffectdialog.h"
#include "mainwindow.h"

using GifFrameEffects::Kind;

namespace {
QVector<qint64> frameEndTimes(const GifContentModel &model) {
    QVector<qint64> result;
    result.reserve(model.frameCount());
    qint64 time = 0;
    for (qsizetype i = 0; i < model.frameCount(); ++i) {
        time += model.delay(i);
        result.append(time);
    }
    return result;
}
} // namespace

void MainWindow::buildEffectsPage(RibbonTabContent *tab) {
    {
        auto pannel = tab->addGroup(tr("Retouch"));
        addPannelAction(pannel, QStringLiteral("effect-pixelate"),
                        tr("Pixelate"), &MainWindow::on_pixelate);
        addPannelAction(pannel, QStringLiteral("effect-blur"), tr("Blur"),
                        &MainWindow::on_blur);
    }

    {
        auto pannel = tab->addGroup(tr("Overlays"));
        addPannelAction(pannel, QStringLiteral("effect-watermark"),
                        tr("Watermark"), &MainWindow::on_watermark);
        addPannelAction(pannel, QStringLiteral("effect-title"),
                        tr("Title Frame"), &MainWindow::on_titleframe);
        addPannelAction(pannel, QStringLiteral("effect-border"), tr("Border"),
                        &MainWindow::on_border);
        addPannelAction(pannel, QStringLiteral("effect-shadow"), tr("Shadow"),
                        &MainWindow::on_shadow);
        addPannelAction(pannel, QStringLiteral("effect-progress"),
                        tr("Progress Bar"), &MainWindow::on_progressbar);
    }

    {
        auto pannel = tab->addGroup(tr("Transitions"));
        addPannelAction(pannel, QStringLiteral("effect-fade"), tr("Fade"),
                        &MainWindow::on_fade);
        addPannelAction(pannel, QStringLiteral("effect-slide"), tr("Slide"),
                        &MainWindow::on_slide);
        addPannelAction(pannel, QStringLiteral("reverse"), tr("Smooth Loop"),
                        &MainWindow::on_smoothloop);
    }
}

void MainWindow::on_pixelate() {
    editFrameImages(Kind::Pixelate, tr("Pixelate"));
}

void MainWindow::on_blur() { editFrameImages(Kind::Blur, tr("Blur")); }

void MainWindow::on_watermark() {
    editFrameImages(Kind::Watermark, tr("Watermark"));
}

void MainWindow::presentEffect(
    const QString &title, GifEffectDialog *page,
    std::function<void(GifFrameEffects::Settings)> apply) {
    _player->stop();
    finishDrawing();
    connect(page, &GifEffectDialog::configurationChanged, _actionSidebar,
            &ActionSidebar::refreshApply);
    connect(page, &GifEffectDialog::applyRequested, _actionSidebar,
            &ActionSidebar::applyCurrent);
    connect(page, &GifEffectDialog::cancelRequested, _actionSidebar,
            &ActionSidebar::dismiss);
    _actionSidebar->present(
        title, page,
        [page, apply = std::move(apply)] {
            const auto settings = page->settings();
            apply(settings);
        },
        {}, [page] { return page->hasValidSettings(); });
}

void MainWindow::on_titleframe() {
    if (_model->frameCount() == 0) {
        return;
    }
    if (_model->frameCount() >= FRAME_COUNT_LIMIT) {
        QMessageBox::warning(this, qAppName(), tr("Too many GIF frames."));
        return;
    }
    const auto first = _model->image(0);
    auto page = new GifEffectDialog(Kind::Title, tr("Title Frame"), this);
    page->setPreview(first);
    page->setPreviewCaption(
        tr("The title is inserted before the first frame."));
    presentEffect(tr("Title Frame"), page, [this, first](const auto &options) {
        const auto frame = _model->generateFrame(
            GifFrameEffects::apply(first, options), options.delayMs);
        if (!frame) {
            QMessageBox::warning(this, qAppName(),
                                 tr("Could not store the edited frames."));
            return;
        }
        undo.push(new InsertFrameCommand(_model, 0, {frame}));
    });
}

void MainWindow::on_border() { editFrameImages(Kind::Border, tr("Border")); }

void MainWindow::on_shadow() { editFrameImages(Kind::Shadow, tr("Shadow")); }

void MainWindow::on_progressbar() {
    editFrameImages(Kind::Progress, tr("Progress Bar"));
}

void MainWindow::editFrameImages(Kind kind, const QString &title) {
    if (_model->frameCount() == 0) {
        return;
    }

    auto page = new GifEffectDialog(kind, title, this);
    if (kind == Kind::Watermark) {
        page->setWatermarkDirectory(_lastusedpath);
    }

    const auto refreshScope = [this, page] {
        const auto selection = _gallery->selectionModel();
        page->setFrameScope(selection->selectedRows().size(),
                            _model->frameCount(),
                            selection->currentIndex().isValid());
    };
    const auto refreshPreview = [this, page, kind] {
        const auto selection = _gallery->selectionModel();
        auto current = selection->currentIndex();
        if (!current.isValid()) {
            const auto rows = selection->selectedRows();
            current = rows.isEmpty() ? _model->index(0) : rows.constFirst();
        }
        const auto frame =
            current.isValid() ? _model->effectSource(current.row(),
                                                     page->settings().composite)
                              : QImage{};
        double progress = 0;
        if (kind == Kind::Progress && !frame.isNull()) {
            const auto times = frameEndTimes(*_model);
            if (!times.isEmpty() && times.last() > 0) {
                progress = double(times.at(current.row())) / times.last();
            }
        }
        page->setPreview(frame, {}, progress);
        page->setPreviewCaption(
            frame.isNull() ? tr("No frame available for preview.")
                           : tr("Preview: frame %1").arg(current.row() + 1));
    };
    connect(page, &GifEffectDialog::scopeChanged, page, refreshPreview);
    refreshScope();
    refreshPreview();
    auto selection = _gallery->selectionModel();
    connect(selection, &QItemSelectionModel::currentRowChanged, page,
            [page, refreshScope, refreshPreview] {
                if (page->isVisible()) {
                    refreshScope();
                    refreshPreview();
                }
            });
    connect(selection, &QItemSelectionModel::selectionChanged, page,
            [page, refreshScope] {
                if (page->isVisible()) {
                    refreshScope();
                }
            });
    presentEffect(title, page, [this, title](const auto &options) {
        applyFrameEffect(options, title);
    });
}

void MainWindow::applyFrameEffect(const GifFrameEffects::Settings &options,
                                  const QString &title) {
    auto indices =
        options.allFrames ? getAllFrameIndices() : getSelectedIndices();
    if (indices.isEmpty() && _gallery->currentIndex().isValid()) {
        indices.append(_gallery->currentIndex().row());
    }
    const auto times = options.kind == Kind::Progress ? frameEndTimes(*_model)
                                                      : QVector<qint64>{};
    if (indices.isEmpty()) {
        return;
    }
    GifLayer layer;
    layer.type = GifLayer::Type::Effect;
    layer.name = title;
    layer.effect = options;
    layer.frames = _model->frameIds(indices);
    if (!times.isEmpty() && times.last() > 0) {
        for (int row : std::as_const(indices)) {
            layer.progress.insert(_model->frame(row)->id(),
                                  double(times[row]) / times.last());
        }
    }
    auto layers = _model->layers();
    layers.insert(_model->effectIndex(options.composite), layer);
    undo.push(new LayerCommand(_model, layers, layer.frames));
}

void MainWindow::on_fade() { insertTransition(Kind::Fade, tr("Fade")); }

void MainWindow::on_slide() { insertTransition(Kind::Slide, tr("Slide")); }

void MainWindow::insertTransition(Kind kind, const QString &title) {
    const auto current = _gallery->currentIndex();
    const auto count = _model->frameCount();
    if (!current.isValid() || count < 2) {
        QMessageBox::information(
            this, qAppName(), tr("A transition requires at least two frames."));
        return;
    }
    if (count >= FRAME_COUNT_LIMIT) {
        QMessageBox::warning(this, qAppName(), tr("Too many GIF frames."));
        return;
    }
    const auto next = (current.row() + 1) % count;
    const auto before = _model->image(current.row());
    const auto after = _model->image(next);
    if (before.isNull() || after.isNull()) {
        QMessageBox::warning(this, qAppName(),
                             tr("Could not read the transition frames."));
        return;
    }

    auto page = new GifEffectDialog(kind, title, this);
    page->setFrameLimit(qMin<qsizetype>(60, FRAME_COUNT_LIMIT - count));
    page->setPreview(before, after);
    page->setPreviewCaption(tr("Locked transition: frame %1 → frame %2")
                                .arg(current.row() + 1)
                                .arg(next + 1));
    presentEffect(
        title, page,
        [this, before, after,
         position = current.row() + 1](const auto &options) {
            FrameBatch added;
            added.reserve(options.steps);
            {
                WaitingLoop waiting(tr("Creating transition..."), this);
                for (int step = 1; step <= options.steps; ++step) {
                    const double progress = double(step) / (options.steps + 1);
                    const auto image = GifFrameEffects::transition(
                        before, after, options, progress);
                    auto frame = _model->generateFrame(image, options.delayMs);
                    if (!frame) {
                        break;
                    }
                    added.append(frame);
                }
            }
            if (added.size() != options.steps) {
                QMessageBox::warning(this, qAppName(),
                                     tr("Could not store the edited frames."));
                return;
            }
            undo.push(new InsertFrameCommand(_model, position, added));
        });
}

void MainWindow::on_smoothloop() {
    const auto count = _model->frameCount();
    if (count < 2) {
        QMessageBox::information(this, qAppName(),
                                 tr("A loop requires at least two frames."));
        return;
    }
    auto page = new GifEffectDialog(Kind::SmoothLoop, tr("Smooth Loop"), this);
    page->setFrameLimit(int(count));
    presentEffect(tr("Smooth Loop"), page, [this, count](const auto &options) {
        constexpr QSize sampleSize(128, 128);
        int matching = -1;
        {
            WaitingLoop waiting(tr("Finding a loop point..."), this);
            const auto first = _model->thumbnail(0, sampleSize);
            for (int i = int(count) - 1; i >= options.minimumFrames - 1; --i) {
                const auto candidate = _model->thumbnail(i, sampleSize);
                if (GifFrameEffects::similarity(first, candidate) >=
                    options.similarityPercent) {
                    matching = i;
                    break;
                }
            }
        }
        if (matching < 0) {
            QMessageBox::information(
                this, qAppName(),
                tr("No frame meets the loop similarity threshold."));
            return;
        }
        if (matching == count - 1) {
            QMessageBox::information(
                this, qAppName(),
                tr("The last frame already matches the first frame."));
            return;
        }

        const auto removed = int(count) - 1 - matching;
        const auto message =
            tr("Keep frames 1 through %1? This removes %n trailing frame(s).",
               nullptr, removed)
                .arg(matching + 1);
        auto confirm = new SidebarForm(this);
        confirm->note(message);
        _actionSidebar->present(
            tr("Smooth Loop"), confirm,
            [this, matching] {
                undo.push(new DelFrameDirCommand(_model, matching,
                                                 DelDirection::After));
            },
            tr("Remove Trailing Frames"));
    });
}
