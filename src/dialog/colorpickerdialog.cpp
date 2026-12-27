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

#include "colorpickerdialog.h"
#include "ui_colorpickerdialog.h"

#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSpinBox>

#include "utilities.h"

ColorPickerDialog::ColorPickerDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::ColorPickerDialog) {
    ui->setupUi(this);
    connect(ui->sbHue, &QSpinBox::valueChanged, ui->hueSlider,
            &QSlider::setValue);
    connect(ui->sbSaturation, &QSpinBox::valueChanged, ui->saturationSlider,
            &QSlider::setValue);
    connect(ui->sbBrightness, &QSpinBox::valueChanged, ui->brightnessSlider,
            &QSlider::setValue);
    connect(ui->sbAlpha, &QSpinBox::valueChanged, ui->alphaSlider,
            &QSlider::setValue);
    connect(ui->alphaSlider, &QSlider::valueChanged, this,
            &ColorPickerDialog::updateAlpha);
    for (auto *slider :
         {ui->hueSlider, ui->saturationSlider, ui->brightnessSlider}) {
        connect(slider, &QColorPickerSlider::valueChanged, this,
                qOverload<>(&ColorPickerDialog::updateColor));
    }
    connect(ui->leColor, &QLineEdit::editingFinished, this,
            &ColorPickerDialog::applyColorText);
    connect(ui->buttonBox->button(QDialogButtonBox::Reset),
            &QPushButton::clicked, this, &ColorPickerDialog::resetColor);
    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(ui->leColor, &QLineEdit::returnPressed, this, [this] {
        if (ui->buttonBox->isHidden()) {
            applyColorText();
            accept();
        }
    });
    setWindowIcon(ICONRES(QStringLiteral("color-palette")));
    setOptions({});

    ui->hueSlider->setGradientStops({{0.0 / 360.0, Qt::red},
                                     {60.0 / 360.0, Qt::yellow},
                                     {120.0 / 360.0, Qt::green},
                                     {180.0 / 360.0, Qt::cyan},
                                     {240.0 / 360.0, Qt::blue},
                                     {300.0 / 360.0, Qt::magenta},
                                     {359.0 / 360.0, Qt::red}});

    m_oldColor.setHsv(180, 255, 255);
    updateColor(m_oldColor);
}

ColorPickerDialog::~ColorPickerDialog() { delete ui; }

QColor ColorPickerDialog::getColor(const QColor &initial, QWidget *parent,
                                   const QString &title,
                                   QColorDialog::ColorDialogOptions options) {
    ColorPickerDialog picker(parent);
    if (!title.isEmpty()) {
        picker.setWindowTitle(title);
    }
    picker.setOptions(options);
    if (initial.isValid()) {
        auto color = initial;
        if (!picker.m_showAlpha) {
            color.setAlpha(255);
        }
        picker.setColor(color);
    }
    picker.adjustSize();
    Utilities::moveToCenter(&picker);
    return picker.exec() == QDialog::Accepted ? picker.color() : QColor();
}

void ColorPickerDialog::updateColor() {
    if (!m_updatingColor) {
        updateColor(QColor::fromHsv(
            ui->hueSlider->value(), ui->saturationSlider->value(),
            ui->brightnessSlider->value(),
            m_showAlpha ? ui->alphaSlider->value() : 255));
    }
}

void ColorPickerDialog::updateAlpha(int alpha) {
    if (!m_updatingColor) {
        auto color = m_color;
        color.setAlpha(alpha);
        updateColor(color);
    }
}

void ColorPickerDialog::updateHueSlider() {
    ui->saturationSlider->setGradientStops(
        {{0.0 / 255.0, QColor::fromHsv(ui->hueSlider->value(), 0, 255)},
         {255.0 / 255.0, QColor::fromHsv(ui->hueSlider->value(), 255, 255)}});
    ui->brightnessSlider->setGradientStops(
        {{0.0 / 255.0, QColor::fromHsv(ui->hueSlider->value(), 255, 0)},
         {255.0 / 255.0, QColor::fromHsv(ui->hueSlider->value(), 255, 255)}});
}

void ColorPickerDialog::updateColor(const QColor &color) {
    {
        const QScopedValueRollback updating(m_updatingColor, true);
        m_color = color;
        if (color.hsvHue() >= 0) {
            ui->hueSlider->setValue(color.hsvHue());
        }
        ui->saturationSlider->setValue(color.hsvSaturation());
        ui->brightnessSlider->setValue(color.value());
        ui->alphaSlider->setValue(color.alpha());
        auto transparent = color;
        transparent.setAlpha(0);
        auto opaque = color;
        opaque.setAlpha(255);
        ui->alphaSlider->setGradientStops({{0, transparent}, {1, opaque}});
        updateHueSlider();
        const auto name =
            color.name(m_showAlpha ? QColor::HexArgb : QColor::HexRgb);
        ui->leColor->setText(name);
        auto style = QStringLiteral("background-color: %1;").arg(name);
        if (m_showAlpha) {
            auto outline = palette().color(QPalette::Text);
            outline.setAlphaF(0.55);
            style += QStringLiteral("border: 1px solid %1;")
                         .arg(outline.name(QColor::HexArgb));
        }
        ui->wcolor->setStyleSheet(style);
    }
    Q_EMIT sigOnColorChanged();
}

QColor ColorPickerDialog::color() const { return m_color; }

void ColorPickerDialog::setColor(const QColor &newColor) {
    if (m_color == newColor) {
        return;
    }
    m_oldColor = newColor;
    updateColor(newColor);
}

void ColorPickerDialog::setOptions(QColorDialog::ColorDialogOptions options) {
    ui->buttonBox->setHidden(options.testFlag(QColorDialog::NoButtons));
    const bool showAlpha = options.testFlag(QColorDialog::ShowAlphaChannel);
    ui->alphaLabel->setVisible(showAlpha);
    ui->alphaSlider->setVisible(showAlpha);
    ui->sbAlpha->setVisible(showAlpha);
    if (m_showAlpha != showAlpha) {
        m_showAlpha = showAlpha;
        updateColor(m_color);
    }
}

void ColorPickerDialog::applyColorText() {
    QColor color(ui->leColor->text());
    if (!color.isValid()) {
        ui->leColor->setText(
            m_color.name(m_showAlpha ? QColor::HexArgb : QColor::HexRgb));
        return;
    }
    if (!m_showAlpha) {
        color.setAlpha(255);
    }
    if (color.rgba() != m_color.rgba()) {
        updateColor(color);
    }
}

void ColorPickerDialog::resetColor() { updateColor(m_oldColor); }
