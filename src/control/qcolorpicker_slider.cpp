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

#include "qcolorpicker_slider.hpp"

#include <cmath>

#include <QPaintEvent>
#include <QPainter>
#include <QStyleOptionSlider>

QColorPickerSlider::QColorPickerSlider(Qt::Orientation orientation,
                                       QWidget *parent)
    : QSlider(orientation, parent) {}

QColorPickerSlider::QColorPickerSlider(QWidget *parent)
    : QColorPickerSlider(Qt::Vertical, parent) {}

QColorPickerSlider::~QColorPickerSlider() = default;

void QColorPickerSlider::setGradientStops(QGradientStops gradientStops) {
    m_gradientStops = gradientStops;
    update();
}

void QColorPickerSlider::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    QRectF groove = rect().adjusted(1, 1, -1, -1);
    qreal r = orientation() == Qt::Horizontal ? groove.height() / 2.0
                                              : groove.width() / 2.0;

    QLinearGradient gradient;
    if (orientation() == Qt::Horizontal) {
        gradient = QLinearGradient(groove.left() + r, 0, groove.right() - r, 0);
    } else {
        gradient = QLinearGradient(0, groove.top() + r, 0, groove.bottom() - r);
    }
    gradient.setStops(m_gradientStops);

    const QBrush track(gradient);
    painter.setPen(Qt::NoPen);
    if (!track.isOpaque()) {
        auto outline = palette().color(QPalette::Text);
        outline.setAlphaF(0.55);
        painter.setPen(QPen(outline, 1));
    }
    painter.setBrush(track);
    painter.drawRoundedRect(groove, r, r);

    QColor leftColor =
        m_gradientStops.isEmpty() ? QColor() : m_gradientStops.first().second;
    QColor rightColor =
        m_gradientStops.isEmpty() ? QColor() : m_gradientStops.last().second;
    float leftPos = 0.0f, rightPos = 1.0f;

    const float valueFloat =
        (maximum() == minimum())
            ? 0.0f
            : float(value() - minimum()) / float(maximum() - minimum());

    for (int i = 0; i < m_gradientStops.size() - 1; ++i) {
        if (m_gradientStops.at(i).first <= valueFloat &&
            m_gradientStops.at(i + 1).first >= valueFloat) {
            leftColor = m_gradientStops.at(i).second;
            rightColor = m_gradientStops.at(i + 1).second;
            leftPos = m_gradientStops.at(i).first;
            rightPos = m_gradientStops.at(i + 1).first;
            break;
        }
    }

    QColor fill = leftColor;
    if (rightPos > leftPos) {
        const float t = (valueFloat - leftPos) / (rightPos - leftPos);
        fill = QColor::fromRgbF(
            leftColor.redF() + (rightColor.redF() - leftColor.redF()) * t,
            leftColor.greenF() + (rightColor.greenF() - leftColor.greenF()) * t,
            leftColor.blueF() + (rightColor.blueF() - leftColor.blueF()) * t,
            leftColor.alphaF() +
                (rightColor.alphaF() - leftColor.alphaF()) * t);
    }

    const QPointF c = handleCenter();
    const qreal outerRadius = qMin(width(), height()) / 2.0 - 1.0;
    const qreal borderWidth = 2.0;
    const qreal innerRadius = outerRadius - borderWidth;

    QColor borderColor = palette().color(QPalette::Text);
    painter.setPen(Qt::NoPen);
    painter.setBrush(borderColor);
    painter.drawEllipse(c, outerRadius, outerRadius);

    painter.setBrush(fill);
    painter.drawEllipse(c, innerRadius, innerRadius);
}

QRectF QColorPickerSlider::trackRect() const {
    const qreal r = qMin(width(), height()) / 2.0;

    if (orientation() == Qt::Horizontal) {
        return QRectF(r, 0.0, width() - 2.0 * r, height());
    } else {
        return QRectF(0.0, r, width(), height() - 2.0 * r);
    }
}

QPointF QColorPickerSlider::handleCenter() const {
    const auto track = trackRect();
    const auto t = maximum() == minimum()
                       ? 0.0
                       : qreal(value() - minimum()) / (maximum() - minimum());
    if (orientation() == Qt::Horizontal) {
        return QPointF(track.left() + t * track.width(), track.center().y());
    }
    return QPointF(track.center().x(), track.top() + t * track.height());
}

void QColorPickerSlider::setValueFromPosition(const QPoint &pos) {
    const auto track = trackRect();
    if (track.isEmpty()) {
        return;
    }
    const auto t = orientation() == Qt::Horizontal
                       ? (pos.x() - track.left()) / track.width()
                       : (pos.y() - track.top()) / track.height();
    const int v = minimum() + int(std::round(t * (maximum() - minimum())));
    setValue(v);
}

void QColorPickerSlider::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        setSliderDown(true);
        setValueFromPosition(event->pos());
        event->accept();
        return;
    }
    QSlider::mousePressEvent(event);
}

void QColorPickerSlider::mouseMoveEvent(QMouseEvent *event) {
    if (isSliderDown() && (event->buttons() & Qt::LeftButton)) {
        setValueFromPosition(event->pos());
        event->accept();
        return;
    }

    QSlider::mouseMoveEvent(event);
}

void QColorPickerSlider::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        setSliderDown(false);
        setValueFromPosition(event->pos());
        event->accept();
        return;
    }

    QSlider::mouseReleaseEvent(event);
}
