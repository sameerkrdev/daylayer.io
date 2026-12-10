// SPDX-License-Identifier: GPL-3.0-or-later
#include "markup_painter.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainterPath>
#include <QPolygonF>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <vector>

namespace daylayer::app {

namespace {

constexpr qreal kArrowHead = 14;
constexpr int kBlurBlock = 16; // Pixelation block size in frame pixels.
constexpr qreal kCalloutRadius = 10;
constexpr qreal kCalloutTail = 18;
constexpr qreal kCalloutPad = 10;

// A mark from the overlay, in the overlay's logical pixels:
//   {kind, color, opacity, angle, width, dash, fill, bold, style, points: [x0, y0, x1, y1, ...],
//    text, size, number, stepStyle, source}
// kind is pen, marker, line, arrow, box, ellipse, text, emoji, callout, step, blur or image.
// A step's one point is its centre and `size` its radius; its badge shows `number` as a number, a
// letter or nothing (stepStyle number, letter or dot), and `text` is a label in a pill beside it,
// laid out as MarkupCanvas.stepLabelRect() does. Pen and marker points are the stroke; for every
// other kind the first and last points are opposite corners of its box. `angle` turns the mark
// clockwise, in degrees, about the centre of its points' bounding box. The overlay draws in three
// layers, and so does this: blur and image marks, then strokes and shapes, then text. Within a
// layer, marks keep their order.
struct Mark {
    QVariantMap data;
    QString kind;
    QPolygonF points;

    explicit Mark(const QVariant& value) : data(value.toMap()) {
        kind = data.value(QStringLiteral("kind")).toString();
        const QVariantList coords = data.value(QStringLiteral("points")).toList();
        for (qsizetype i = 0; i + 1 < coords.size(); i += 2) {
            points.append({coords.at(i).toReal(), coords.at(i + 1).toReal()});
        }
    }
    [[nodiscard]] QString string(const char* key) const {
        return data.value(QLatin1StringView(key)).toString();
    }
    [[nodiscard]] qreal number(const char* key) const {
        return data.value(QLatin1StringView(key)).toReal();
    }
    [[nodiscard]] QColor color() const { return {string("color")}; }
    [[nodiscard]] qreal opacity() const {
        return data.value(QStringLiteral("opacity"), 1.0).toReal();
    }
    [[nodiscard]] QRectF box() const {
        return QRectF(points.constFirst(), points.constLast()).normalized();
    }
    [[nodiscard]] bool isLayered() const { return kind == u"blur" || kind == u"image"; }
    [[nodiscard]] bool isText() const { return kind == u"text" || kind == u"emoji"; }
};

QPen penFor(const Mark& mark) {
    QPen pen(mark.color(), mark.number("width"), Qt::SolidLine,
             mark.kind == u"marker" ? Qt::FlatCap : Qt::RoundCap, Qt::RoundJoin);
    // Dash lengths are in line widths, as in the overlay's Canvas.
    if (mark.string("dash") == u"dash") {
        pen.setDashPattern({3, 2.5});
    } else if (mark.string("dash") == u"dot") {
        pen.setDashPattern({0.01, 2});
    }
    return pen;
}

QFont stepFont(qreal radius, bool bold) {
    QFont font(QStringLiteral("sans-serif"));
    font.setPixelSize(std::max(1, static_cast<int>(radius)));
    font.setBold(bold);
    return font;
}

QString stepBadge(const Mark& mark) {
    const QString style = mark.string("stepStyle");
    if (style == u"dot") {
        return {};
    }
    auto n = static_cast<int>(mark.number("number"));
    if (style != u"letter") {
        return QString::number(n);
    }
    QString letters; // 1 → A, 26 → Z, 27 → AA.
    while (n > 0) {
        n -= 1;
        letters.prepend(QChar(u'A' + (n % 26)));
        n /= 26;
    }
    return letters;
}

// The pill beside a step holding its label; empty when the label is.
QRectF stepLabelRect(const Mark& mark) {
    const QString label = mark.string("text");
    if (label.isEmpty()) {
        return {};
    }
    const qreal radius = mark.number("size");
    const QPointF centre = mark.points.constFirst();
    const qreal width = QFontMetricsF(stepFont(radius, false)).horizontalAdvance(label) + radius;
    return {centre.x() + (1.3 * radius), centre.y() - radius, width, 2 * radius};
}

// The callout bubble: a rounded box with a tail from its lower left corner.
QPainterPath calloutPath(const QRectF& box) {
    QPainterPath path;
    path.addRoundedRect(box, kCalloutRadius, kCalloutRadius);
    QPainterPath tail;
    const qreal left = box.left() + std::min(box.width() * 0.2, 40.0);
    tail.moveTo(left, box.bottom() - 1);
    tail.lineTo(left + kCalloutTail, box.bottom() - 1);
    tail.lineTo(left - (kCalloutTail / 2), box.bottom() + kCalloutTail);
    tail.closeSubpath();
    return path.united(tail);
}

// Black or white, whichever reads better on `background`.
QColor textOn(const QColor& background) {
    return background.lightnessF() > 0.6 ? QColor(Qt::black) : QColor(Qt::white);
}

void paintLayered(QPainter& painter, const Mark& mark, const QImage& pixelated, qreal scaleX,
                  qreal scaleY) {
    const QRectF area = mark.box();
    if (mark.kind == u"image") {
        // Fit inside the mark's box, centred, as the overlay's Image does.
        const QImage image(QUrl(mark.string("source")).toLocalFile());
        const QSizeF fitted = QSizeF(image.size()).scaled(area.size(), Qt::KeepAspectRatio);
        painter.drawImage(
            QRectF(area.center() - QPointF(fitted.width(), fitted.height()) / 2, fitted), image);
    } else if (mark.string("style") == u"redact") {
        painter.fillRect(area, Qt::black);
    } else {
        painter.drawImage(area, pixelated,
                          QRectF(area.x() * scaleX, area.y() * scaleY, area.width() * scaleX,
                                 area.height() * scaleY));
    }
}

void paintArrowHead(QPainter& painter, const QPointF& from, const QPointF& to, qreal width) {
    const qreal angle = std::atan2(to.y() - from.y(), to.x() - from.x());
    const qreal head = std::max(kArrowHead, width * 4);
    for (const qreal side : {-0.5, 0.5}) {
        painter.drawLine(
            to, to - QPointF(std::cos(angle + side) * head, std::sin(angle + side) * head));
    }
}

void paintShape(QPainter& painter, const Mark& mark) {
    const QPen pen = penFor(mark);
    painter.setPen(pen);
    const bool filled = mark.data.value(QStringLiteral("fill")).toBool();
    painter.setBrush(filled ? QBrush(mark.color()) : QBrush(Qt::NoBrush));
    const QPointF first = mark.points.constFirst();
    const QPointF last = mark.points.constLast();
    if (mark.kind == u"box") {
        painter.drawRect(mark.box());
    } else if (mark.kind == u"ellipse") {
        painter.drawEllipse(mark.box());
    } else if (mark.kind == u"callout") {
        painter.setPen(Qt::NoPen);
        painter.setBrush(mark.color());
        painter.drawPath(calloutPath(mark.box()));
    } else if (mark.kind == u"step") {
        const qreal radius = mark.number("size");
        painter.setPen(Qt::NoPen);
        painter.setBrush(mark.color());
        painter.drawEllipse(first, radius, radius);
        if (const QRectF pill = stepLabelRect(mark); !pill.isEmpty()) {
            painter.drawRoundedRect(pill, radius, radius);
        }
    } else if (mark.kind == u"line" || mark.kind == u"arrow") {
        painter.drawLine(first, last);
        if (mark.kind == u"arrow") {
            painter.setPen(QPen(pen.color(), pen.widthF(), Qt::SolidLine, Qt::RoundCap));
            paintArrowHead(painter, first, last, pen.widthF());
        }
    } else {
        painter.drawPolyline(mark.points);
    }
}

// Text is laid out as the overlay's Text items lay it out: top-left aligned, callouts wrapped.
void paintText(QPainter& painter, const Mark& mark) {
    QFont font(QStringLiteral("sans-serif"));
    const QPointF first = mark.points.constFirst();
    if (mark.kind == u"step") {
        const qreal radius = mark.number("size");
        painter.setPen(textOn(mark.color()));
        painter.setFont(stepFont(radius, true));
        painter.drawText(QRectF(first.x() - radius, first.y() - radius, 2 * radius, 2 * radius),
                         Qt::AlignCenter, stepBadge(mark));
        if (const QRectF pill = stepLabelRect(mark); !pill.isEmpty()) {
            painter.setFont(stepFont(radius, false));
            painter.drawText(pill.adjusted(radius / 2, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
                             mark.string("text"));
        }
        return;
    }
    font.setPixelSize(static_cast<int>(mark.number("size")));
    font.setBold(mark.data.value(QStringLiteral("bold")).toBool());
    painter.setFont(font);
    if (mark.kind == u"callout") {
        painter.setPen(textOn(mark.color()));
        painter.drawText(mark.box().adjusted(kCalloutPad, kCalloutPad, -kCalloutPad, -kCalloutPad),
                         Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, mark.string("text"));
        return;
    }
    painter.setPen(mark.color());
    painter.drawText(QRectF(mark.box().topLeft(), QSizeF(1e5, 1e5)), Qt::AlignLeft | Qt::AlignTop,
                     mark.string("text"));
}

} // namespace

QImage pixelate(const QImage& frame) {
    return frame
        .scaled(std::max(1, frame.width() / kBlurBlock), std::max(1, frame.height() / kBlurBlock),
                Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .scaled(frame.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

void paintMarks(QPainter& painter, const QVariantList& values, const QImage& pixelated,
                qreal scaleX, qreal scaleY) {
    std::vector<Mark> marks;
    marks.reserve(static_cast<std::size_t>(values.size()));
    for (const QVariant& value : values) {
        Mark mark(value);
        if (!mark.points.isEmpty()) {
            marks.push_back(std::move(mark));
        }
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setRenderHint(QPainter::TextAntialiasing);
    // Applies the mark's opacity and angle around one paint call.
    const auto transformed = [&painter](const Mark& mark, const auto& paint) {
        painter.save();
        painter.setOpacity(mark.opacity());
        const qreal angle = mark.number("angle");
        if (angle != 0) {
            const QPointF centre = mark.points.boundingRect().center();
            painter.translate(centre);
            painter.rotate(angle);
            painter.translate(-centre);
        }
        paint();
        painter.restore();
    };
    for (const Mark& mark : marks) {
        if (mark.isLayered()) {
            transformed(mark, [&] { paintLayered(painter, mark, pixelated, scaleX, scaleY); });
        }
    }
    for (const Mark& mark : marks) {
        if (!mark.isLayered() && !mark.isText()) {
            transformed(mark, [&] { paintShape(painter, mark); });
        }
    }
    for (const Mark& mark : marks) {
        if (mark.isText() || mark.kind == u"callout" || mark.kind == u"step") {
            transformed(mark, [&] { paintText(painter, mark); });
        }
    }
}

} // namespace daylayer::app
