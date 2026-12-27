// SPDX-License-Identifier: AGPL-3.0-only
#ifndef SIDEBARFORM_H
#define SIDEBARFORM_H

#include <QColor>
#include <QComboBox>
#include <QFormLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

class SidebarForm : public QWidget {
public:
    explicit SidebarForm(QWidget *parent) : QWidget(parent) {
        auto outer = new QVBoxLayout(this);
        _rows = new QFormLayout;
        _rows->setRowWrapPolicy(QFormLayout::WrapLongRows);
        outer->addLayout(_rows);
        outer->addStretch();
    }

    QFormLayout *rows() const { return _rows; }

    QSpinBox *spin(const QString &label, const QString &name, int minimum,
                   int maximum, int value) {
        auto input = new QSpinBox(this);
        input->setObjectName(name);
        input->setRange(minimum, maximum);
        input->setValue(value);
        input->setMaximumWidth(132);
        _rows->addRow(label, input);
        return input;
    }

    QLabel *note(const QString &text) {
        auto label = new QLabel(this);
        label->setTextFormat(Qt::PlainText);
        label->setText(text);
        label->setWordWrap(true);
        _rows->addRow(label);
        return label;
    }

    static void configureColors(QComboBox *box, const QColor &initial) {
        box->setEditable(true);
        box->setSizeAdjustPolicy(
            QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(9);
        box->setInsertPolicy(QComboBox::NoInsert);
        for (const auto &name :
             {QStringLiteral("#000000"), QStringLiteral("#ffffff"),
              QStringLiteral("#e53935"), QStringLiteral("#1e88e5"),
              QStringLiteral("#43a047"), QStringLiteral("#fdd835")}) {
            QPixmap swatch(16, 16);
            swatch.fill(QColor::fromString(name));
            box->addItem(QIcon(swatch), name);
        }
        box->setEditText(initial.name(
            initial.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb));
    }

    static QColor hexColor(const QString &text) {
        const auto name = text.trimmed();
        if ((name.size() != 7 && name.size() != 9) ||
            !name.startsWith(QLatin1Char('#'))) {
            return {};
        }
        return QColor::fromString(name);
    }

private:
    QFormLayout *_rows = nullptr;
};
#endif
