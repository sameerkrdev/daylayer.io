// SPDX-License-Identifier: GPL-3.0-or-later
#include "tiling.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// A part of the screen: left, top, width and height, from 0 to 1.
struct Part {
    double x;
    double y;
    double width;
    double height;
};

constexpr double kThird = 1.0 / 3;
constexpr double kSixthHeight = 0.5;

const QHash<QString, Part>& parts() {
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QHash<QString, Part> table{
        {u"top-left"_s, {0, 0, 0.5, 0.5}},
        {u"top-right"_s, {0.5, 0, 0.5, 0.5}},
        {u"bottom-left"_s, {0, 0.5, 0.5, 0.5}},
        {u"bottom-right"_s, {0.5, 0.5, 0.5, 0.5}},
        {u"center-half"_s, {0.25, 0, 0.5, 1}},
        {u"almost-maximize"_s, {0.05, 0.05, 0.9, 0.9}},
        {u"top-third"_s, {0, 0, 1, kThird}},
        {u"middle-third"_s, {0, kThird, 1, kThird}},
        {u"bottom-third"_s, {0, 2 * kThird, 1, kThird}},
        {u"top-two-thirds"_s, {0, 0, 1, 2 * kThird}},
        {u"bottom-two-thirds"_s, {0, kThird, 1, 2 * kThird}},
        {u"left-third"_s, {0, 0, kThird, 1}},
        {u"center-third"_s, {kThird, 0, kThird, 1}},
        {u"right-third"_s, {2 * kThird, 0, kThird, 1}},
        {u"left-two-thirds"_s, {0, 0, 2 * kThird, 1}},
        {u"center-two-thirds"_s, {kThird / 2, 0, 2 * kThird, 1}},
        {u"right-two-thirds"_s, {kThird, 0, 2 * kThird, 1}},
        {u"first-fourth"_s, {0, 0, 0.25, 1}},
        {u"second-fourth"_s, {0.25, 0, 0.25, 1}},
        {u"third-fourth"_s, {0.5, 0, 0.25, 1}},
        {u"last-fourth"_s, {0.75, 0, 0.25, 1}},
        {u"left-three-fourths"_s, {0, 0, 0.75, 1}},
        {u"right-three-fourths"_s, {0.25, 0, 0.75, 1}},
        {u"top-left-sixth"_s, {0, 0, kThird, kSixthHeight}},
        {u"top-center-sixth"_s, {kThird, 0, kThird, kSixthHeight}},
        {u"top-right-sixth"_s, {2 * kThird, 0, kThird, kSixthHeight}},
        {u"bottom-left-sixth"_s, {0, 0.5, kThird, kSixthHeight}},
        {u"bottom-center-sixth"_s, {kThird, 0.5, kThird, kSixthHeight}},
        {u"bottom-right-sixth"_s, {2 * kThird, 0.5, kThird, kSixthHeight}},
        {u"center"_s, {1.0 / 6, 0.1, 2 * kThird, 0.8}},
        {u"reasonable"_s, {0.2, 0.2, 0.6, 0.6}},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    return table;
}

// The half `what` at `size` (1/2, 2/3 or 1/3), or nothing when `what` is no half.
std::optional<Part> half(const QString& what, double size) {
    if (what == u"left") {
        return Part{.x = 0, .y = 0, .width = size, .height = 1};
    }
    if (what == u"right") {
        return Part{.x = 1 - size, .y = 0, .width = size, .height = 1};
    }
    if (what == u"top") {
        return Part{.x = 0, .y = 0, .width = 1, .height = size};
    }
    if (what == u"bottom") {
        return Part{.x = 0, .y = 1 - size, .width = 1, .height = size};
    }
    return {};
}

int edge(int start, int length, double at) {
    return start + static_cast<int>(std::lround(at * length));
}

// The part of `area`, with `edges` at the area's edges and half of `gap` towards other
// windows, so that two windows side by side have `gap` between them.
QRect fill(const Part& part, const QRect& area, int gap, int edges) {
    constexpr double kEpsilon = 1e-6;
    const int inner = gap / 2;
    const auto inset = [gap, inner, edges](double at, bool start) {
        if (start) {
            return at < kEpsilon ? edges : inner;
        }
        return at > 1 - kEpsilon ? edges : gap - inner;
    };
    const int left = edge(area.x(), area.width(), part.x) + inset(part.x, true);
    const int right =
        edge(area.x(), area.width(), part.x + part.width) - inset(part.x + part.width, false);
    const int top = edge(area.y(), area.height(), part.y) + inset(part.y, true);
    const int bottom =
        edge(area.y(), area.height(), part.y + part.height) - inset(part.y + part.height, false);
    return {left, top, std::max(1, right - left), std::max(1, bottom - top)};
}

// Whether the window fills `target` already; apps such as terminals round their size a little.
bool fills(const QRect& frame, const QRect& target, const QRect& area) {
    constexpr int kShare = 50; // 2 % of the area.
    constexpr int kLeast = 4;
    const int across = std::max(kLeast, area.width() / kShare);
    const int down = std::max(kLeast, area.height() / kShare);
    return std::abs(frame.x() - target.x()) <= across &&
           std::abs(frame.x() + frame.width() - target.x() - target.width()) <= across &&
           std::abs(frame.y() - target.y()) <= down &&
           std::abs(frame.y() + frame.height() - target.y() - target.height()) <= down;
}

} // namespace

QRect zoneFrame(const QRectF& part, const QRect& area, int gap, int edges) {
    return fill({.x = part.x(), .y = part.y(), .width = part.width(), .height = part.height()},
                area, gap, edges);
}

bool isHalf(const QString& what) {
    return half(what, 0.5).has_value();
}

std::optional<QRectF> windowPart(const QString& what) {
    std::optional<Part> part = half(what, 0.5);
    if (!part && parts().contains(what)) {
        part = parts().value(what);
    }
    return part ? std::optional(QRectF(part->x, part->y, part->width, part->height)) : std::nullopt;
}

std::optional<QRect> windowFrame(const QString& what, const QRect& frame, const QRect& area,
                                 int gap, bool cycle, int edges) {
    const int most = std::min(area.width(), area.height()) / 4;
    gap = std::clamp(gap, 0, most);
    edges = edges < 0 ? gap : std::min(edges, most);
    if (isHalf(what)) {
        static constexpr std::array kSizes{0.5, 2 * kThird, kThird};
        const auto at = [&](double size) {
            return fill(half(what, size).value_or(Part{}), area, gap, edges);
        };
        double size = kSizes[0];
        for (std::size_t i = 0; cycle && i < kSizes.size(); ++i) {
            if (fills(frame, at(kSizes.at(i)), area)) {
                size = kSizes.at((i + 1) % kSizes.size());
                break;
            }
        }
        return at(size);
    }
    if (const auto found = parts().constFind(what); found != parts().cend()) {
        return fill(*found, area, gap, edges);
    }
    if (what == u"larger" || what == u"smaller") {
        constexpr int kStep = 10; // A tenth of the screen, half of it on each side.
        constexpr int kLeast = 5;
        const int sign = what == u"larger" ? 1 : -1;
        const QSize size = QSize(frame.width() + (sign * area.width() / kStep),
                                 frame.height() + (sign * area.height() / kStep))
                               .expandedTo(area.size() / kLeast)
                               .boundedTo(area.size());
        return movedFrame(
            QRect({}, size), area,
            frame.topLeft() - area.topLeft() -
                QPoint((size.width() - frame.width()) / 2, (size.height() - frame.height()) / 2));
    }
    gap = edges; // Only edges from here on.
    const int right = area.x() + area.width() - frame.width() - gap;
    const int bottom = area.y() + area.height() - frame.height() - gap;
    const int middleX = area.x() + ((area.width() - frame.width()) / 2);
    const int middleY = area.y() + ((area.height() - frame.height()) / 2);
    if (what == u"maximize-height") {
        return QRect(frame.x(), area.y() + gap, frame.width(), area.height() - (2 * gap));
    }
    if (what == u"maximize-width") {
        return QRect(area.x() + gap, frame.y(), area.width() - (2 * gap), frame.height());
    }
    if (what == u"move-left") {
        return QRect(QPoint(area.x() + gap, frame.y()), frame.size());
    }
    if (what == u"move-right") {
        return QRect(QPoint(right, frame.y()), frame.size());
    }
    if (what == u"move-up") {
        return QRect(QPoint(frame.x(), area.y() + gap), frame.size());
    }
    if (what == u"move-down") {
        return QRect(QPoint(frame.x(), bottom), frame.size());
    }
    if (what == u"move-center") {
        return QRect(QPoint(middleX, middleY), frame.size());
    }
    return {};
}

QRect resizedFrame(const QRect& frame, const QRect& area, QSize size) {
    const QSize fitting = size.boundedTo(area.size());
    const int x = std::clamp(frame.x(), area.x(), area.x() + area.width() - fitting.width());
    const int y = std::clamp(frame.y(), area.y(), area.y() + area.height() - fitting.height());
    return {QPoint(x, y), fitting};
}

QRect movedFrame(const QRect& frame, const QRect& area, QPoint to) {
    const int x = std::clamp(area.x() + to.x(), area.x(),
                             std::max(area.x(), area.x() + area.width() - frame.width()));
    const int y = std::clamp(area.y() + to.y(), area.y(),
                             std::max(area.y(), area.y() + area.height() - frame.height()));
    return {QPoint(x, y), frame.size()};
}

std::optional<QPoint> twoNumbers(const QString& text) {
    static const QRegularExpression pattern(u"^\\s*(\\d{1,5})\\s*[x×X,\\s]\\s*(\\d{1,5})\\s*$"_s);
    const QRegularExpressionMatch match = pattern.match(text);
    if (!match.hasMatch()) {
        return {};
    }
    return QPoint(match.captured(1).toInt(), match.captured(2).toInt());
}

} // namespace daylayer::core
