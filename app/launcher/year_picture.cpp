// SPDX-License-Identifier: GPL-3.0-or-later
#include "year_picture.h"

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainter>

#include <algorithm>

namespace daylayer::app {

QImage yearPicture(const QString& title, const QStringList& lines) {
    constexpr int kWidth = 1080;
    constexpr int kEdge = 90;
    constexpr int kTitle = 60; // Font sizes in pixels.
    constexpr int kLine = 34;
    constexpr int kRow = 66;
    constexpr int kTop = 260; // Where the lines start.
    const int height =
        std::max<int>(kWidth, kTop + (static_cast<int>(lines.size()) * kRow) + kEdge);
    QImage image(kWidth, height, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    QLinearGradient back(0, 0, kWidth, height);
    back.setColorAt(0, QColor(0x2B, 0x1A, 0x12));
    back.setColorAt(1, QColor(0x8A, 0x3B, 0x12));
    painter.fillRect(image.rect(), back);
    QFont font = QGuiApplication::font();
    font.setPixelSize(kTitle);
    font.setWeight(QFont::Bold);
    painter.setFont(font);
    painter.setPen(Qt::white);
    constexpr int kInside = kWidth - (2 * kEdge);
    painter.drawText(QRect(kEdge, kEdge, kInside, kTop - kEdge), Qt::AlignLeft | Qt::TextWordWrap,
                     title);
    font.setPixelSize(kLine);
    font.setWeight(QFont::Medium);
    painter.setFont(font);
    painter.setPen(QColor(0xFF, 0xE8, 0xDA));
    int y = kTop;
    for (const QString& line : lines) {
        painter.drawText(QRect(kEdge, y, kInside, kRow), Qt::AlignLeft | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(line, Qt::ElideRight, kInside));
        y += kRow;
    }
    return image;
}

} // namespace daylayer::app
