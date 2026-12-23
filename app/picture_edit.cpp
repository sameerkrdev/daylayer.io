// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture_edit.h"

#include <QColor>
#include <QPoint>
#include <QTransform>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

// Pixels are read and written where they lie: millions of them, with bounds checked beforehand.
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic,cppcoreguidelines-pro-type-reinterpret-cast)

// Calls run(first, last) for parts of 0 to `count`, on all processors.
void inParts(int count, const auto& run) {
    constexpr int kLeast = 64; // Lines that are worth a thread.
    const int parts = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1,
                                 std::max(1, count / kLeast));
    std::vector<std::jthread> threads;
    for (int part = 1; part < parts; ++part) {
        threads.emplace_back(
            [&run, count, part, parts] { run(count * part / parts, count * (part + 1) / parts); });
    }
    run(0, count / parts);
}

uchar byteOf(double value) {
    return static_cast<uchar>(std::lround(std::clamp(value, 0.0, 255.0)));
}

// One pass of a box blur along each of the lines first to last: `length` pixels, `step` apart.
void blurLines(const QRgb* from, QRgb* to, int first, int last, int length, qsizetype step,
               qsizetype line, int radius) {
    const auto parts = [](QRgb color) {
        return std::array<int, 4>{qRed(color), qGreen(color), qBlue(color), qAlpha(color)};
    };
    const int whole = (2 * radius) + 1;
    for (int index = first; index < last; ++index) {
        const QRgb* source = from + (index * line);
        QRgb* target = to + (index * line);
        const auto at = [&](int place) {
            return parts(source[std::clamp(place, 0, length - 1) * step]);
        };
        std::array<int, 4> sum{};
        for (int place = -radius; place <= radius; ++place) {
            const auto color = at(place);
            for (size_t i = 0; i < sum.size(); ++i) {
                sum.at(i) += color.at(i);
            }
        }
        for (int place = 0; place < length; ++place) {
            target[place * step] =
                qRgba(sum[0] / whole, sum[1] / whole, sum[2] / whole, sum[3] / whole);
            const auto next = at(place + radius + 1);
            const auto gone = at(place - radius);
            for (size_t i = 0; i < sum.size(); ++i) {
                sum.at(i) += next.at(i) - gone.at(i);
            }
        }
    }
}

// Three box blurs are close to a Gaussian one. `image` is premultiplied, so that what is
// see-through gives no colour.
QImage blurred(QImage image, int radius) {
    constexpr int kPasses = 3;
    QImage other(image.size(), image.format());
    const qsizetype line = image.bytesPerLine() / qsizetype{sizeof(QRgb)};
    for (int pass = 0; pass < kPasses; ++pass) {
        const auto* from = reinterpret_cast<const QRgb*>(image.constBits());
        auto* to = reinterpret_cast<QRgb*>(other.bits());
        inParts(image.height(), [&](int first, int last) {
            blurLines(from, to, first, last, image.width(), 1, line, radius);
        });
        const auto* back = reinterpret_cast<const QRgb*>(other.constBits());
        auto* result = reinterpret_cast<QRgb*>(image.bits());
        inParts(image.width(), [&](int first, int last) {
            blurLines(back, result, first, last, image.height(), line, 1, radius);
        });
    }
    return image;
}

double part(const QVariantMap& values, const char* key, double least = -1, double most = 1) {
    const double value = values.value(QLatin1StringView(key)).toDouble();
    return std::isfinite(value) ? std::clamp(value, least, most) : 0;
}

// The light of one channel before and after, for each of its 256 values.
std::array<double, 256> toneTable(const QVariantMap& values) {
    const double black = part(values, "black", 0, 0.95);
    const double white = std::max(black + 0.02, 1 + part(values, "white", -1, 0));
    const double gamma = std::pow(2.0, -1.5 * part(values, "middle"));
    const double brightness = part(values, "brightness");
    const double contrast = part(values, "contrast");
    const double shadows = part(values, "shadows");
    const double highlights = part(values, "highlights");
    std::array<double, 256> table{};
    for (size_t i = 0; i < table.size(); ++i) {
        double light =
            std::clamp(((static_cast<double>(i) / 255) - black) / (white - black), 0.0, 1.0);
        light = std::pow(light, gamma) + (brightness / 2);
        light = ((light - 0.5) * (1 + (contrast > 0 ? contrast * 1.5 : contrast))) + 0.5;
        light = std::clamp(light, 0.0, 1.0);
        // Neither turns the order of two shades round.
        light += shadows * light * (1 - light) * (1 - light);
        light += highlights * 0.33 * light * light * light;
        table.at(i) = std::clamp(light, 0.0, 1.0) * 255;
    }
    return table;
}

// How red, green and blue become the new ones: hue and saturation.
std::array<double, 9> colorMatrix(double hue, double saturation) {
    constexpr double kRed = 0.2126;
    constexpr double kGreen = 0.7152;
    constexpr double kBlue = 0.0722;
    const double angle = hue * std::numbers::pi / 180;
    const double c = std::cos(angle) * (1 + saturation);
    const double s = std::sin(angle) * (1 + saturation);
    return {kRed + (c * (1 - kRed)) - (s * kRed),      kGreen - (c * kGreen) - (s * kGreen),
            kBlue - (c * kBlue) + (s * (1 - kBlue)),   kRed - (c * kRed) + (s * 0.143),
            kGreen + (c * (1 - kGreen)) + (s * 0.140), kBlue - (c * kBlue) - (s * 0.283),
            kRed - (c * kRed) - (s * (1 - kRed)),      kGreen - (c * kGreen) + (s * kGreen),
            kBlue + (c * (1 - kBlue)) + (s * kBlue)};
}

QImage straightened(const QImage& picture, double degrees) {
    const double angle = std::abs(degrees) * std::numbers::pi / 180;
    const double sine = std::sin(angle);
    const double cosine = std::cos(angle);
    const double width = picture.width();
    const double height = picture.height();
    const double shorter = std::min(width, height);
    // The largest upright rectangle inside the turned one.
    double newWidth = 0;
    double newHeight = 0;
    if (shorter <= 2 * sine * cosine * std::max(width, height)) {
        const double half = shorter / 2;
        newWidth = half / (width >= height ? sine : cosine);
        newHeight = half / (width >= height ? cosine : sine);
    } else {
        const double both = (cosine * cosine) - (sine * sine);
        newWidth = ((width * cosine) - (height * sine)) / both;
        newHeight = ((height * cosine) - (width * sine)) / both;
    }
    const QImage turned =
        picture.transformed(QTransform().rotate(degrees), Qt::SmoothTransformation);
    constexpr int kSoft = 4; // The turned edges are half see-through.
    const QSize size(std::max(1, static_cast<int>(newWidth) - kSoft),
                     std::max(1, static_cast<int>(newHeight) - kSoft));
    return turned.copy(QRect(
        QPoint((turned.width() - size.width()) / 2, (turned.height() - size.height()) / 2), size));
}

QImage cleared(QImage image, const QPoint& place, double tolerance, bool everywhere) {
    if (!image.rect().contains(place)) {
        return {};
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    const QRgb wanted = image.pixel(place);
    const int apart = static_cast<int>(tolerance * 255);
    const int width = image.width();
    const int height = image.height();
    const qsizetype line = image.bytesPerLine() / qsizetype{sizeof(QRgb)};
    auto* pixels = reinterpret_cast<QRgb*>(image.bits());
    const auto matches = [&](QRgb color) {
        return qAlpha(color) > 0 && std::abs(qRed(color) - qRed(wanted)) <= apart &&
               std::abs(qGreen(color) - qGreen(wanted)) <= apart &&
               std::abs(qBlue(color) - qBlue(wanted)) <= apart;
    };
    if (everywhere) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                QRgb& color = pixels[(y * line) + x];
                color = matches(color) ? 0 : color;
            }
        }
        return image;
    }
    std::vector<QPoint> next{place};
    while (!next.empty()) {
        const QPoint here = next.back();
        next.pop_back();
        QRgb& color = pixels[(here.y() * line) + here.x()];
        if (!matches(color)) {
            continue;
        }
        color = 0;
        for (const QPoint& side : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
            const QPoint there = here + side;
            if (there.x() >= 0 && there.x() < width && there.y() >= 0 && there.y() < height &&
                matches(pixels[(there.y() * line) + there.x()])) {
                next.push_back(there);
            }
        }
    }
    return image;
}

// Each pixel from the four at the edges beside it, the nearer the more.
// shortcut: smears patterns, until there is something that knows textures.
QImage covered(QImage image, const QRect& wanted) {
    const QRect area = wanted.intersected(image.rect());
    if (area.isEmpty() || area == image.rect()) {
        return {};
    }
    image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const QImage before = image;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        for (int x = area.left(); x <= area.right(); ++x) {
            std::array<double, 4> sum{};
            double weights = 0;
            const auto add = [&](const QPoint& edge, int distance) {
                if (!before.rect().contains(edge)) {
                    return;
                }
                const QRgb color = before.pixel(edge);
                const double weight = 1.0 / distance;
                sum[0] += qRed(color) * weight;
                sum[1] += qGreen(color) * weight;
                sum[2] += qBlue(color) * weight;
                sum[3] += qAlpha(color) * weight;
                weights += weight;
            };
            add({area.left() - 1, y}, x - area.left() + 1);
            add({area.right() + 1, y}, area.right() + 1 - x);
            add({x, area.top() - 1}, y - area.top() + 1);
            add({x, area.bottom() + 1}, area.bottom() + 1 - y);
            reinterpret_cast<QRgb*>(image.scanLine(y))[x] =
                qRgba(byteOf(sum[0] / weights), byteOf(sum[1] / weights), byteOf(sum[2] / weights),
                      byteOf(sum[3] / weights));
        }
    }
    return image;
}

} // namespace

QImage adjusted(const QImage& picture, const QVariantMap& values) {
    const bool any =
        std::ranges::any_of(values, [](const QVariant& value) { return value.toDouble() != 0; });
    if (!any || picture.isNull()) {
        return picture;
    }
    const int longest = std::max(picture.width(), picture.height());
    QImage image = picture;
    if (const double blur = part(values, "blur", 0); blur > 0) {
        image = blurred(image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
                        std::max(1, static_cast<int>(blur * longest / 60)));
    }
    QImage soft; // To sharpen: what is not in it is what stands out.
    const double sharpen = part(values, "sharpen", 0) * 2;
    if (sharpen > 0) {
        soft = blurred(image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
                       std::max(1, longest / 2000))
                   .convertToFormat(QImage::Format_ARGB32);
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    const std::array<double, 256> tone = toneTable(values);
    const std::array<double, 9> colors =
        colorMatrix(part(values, "hue", -180, 180), part(values, "saturation"));
    const double warm = part(values, "temperature") * 0.25;
    const double tint = part(values, "tint") * 0.2;
    const double vignette = part(values, "vignette", 0);
    const double middleX = image.width() / 2.0;
    const double middleY = image.height() / 2.0;
    uchar* bits = image.bits();
    const qsizetype line = image.bytesPerLine();
    inParts(image.height(), [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            auto* row = reinterpret_cast<QRgb*>(bits + (y * line));
            const auto* softRow =
                soft.isNull() ? nullptr : reinterpret_cast<const QRgb*>(soft.constScanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                const QRgb color = row[x];
                const auto light = [&](int value, int softValue) {
                    const double sharp =
                        softRow == nullptr ? value : value + ((value - softValue) * sharpen);
                    return tone.at(byteOf(sharp));
                };
                const QRgb other = softRow == nullptr ? color : softRow[x];
                const double red = light(qRed(color), qRed(other)) * (1 + warm);
                const double green = light(qGreen(color), qGreen(other)) * (1 - tint);
                const double blue = light(qBlue(color), qBlue(other)) * (1 - warm);
                double shade = 1;
                if (vignette > 0) {
                    const double across = (x - middleX) / middleX;
                    const double down = (y - middleY) / middleY;
                    const double far = ((across * across) + (down * down)) / 2;
                    shade = 1 - (vignette * far * far);
                }
                row[x] = qRgba(
                    byteOf(((colors[0] * red) + (colors[1] * green) + (colors[2] * blue)) * shade),
                    byteOf(((colors[3] * red) + (colors[4] * green) + (colors[5] * blue)) * shade),
                    byteOf(((colors[6] * red) + (colors[7] * green) + (colors[8] * blue)) * shade),
                    qAlpha(color));
            }
        }
    });
    return image;
}

// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic,cppcoreguidelines-pro-type-reinterpret-cast)

QImage edited(const QImage& picture, const QString& change, const QVariantMap& options) {
    if (picture.isNull()) {
        return {};
    }
    const auto number = [&options](const char* key) {
        const double value = options.value(QLatin1StringView(key)).toDouble();
        constexpr double kMost = 1e6;
        return std::isfinite(value)
                   ? static_cast<int>(std::lround(std::clamp(value, -kMost, kMost)))
                   : 0;
    };
    const QRect area(number("x"), number("y"), number("width"), number("height"));
    if (change == u"crop") {
        const QRect inside = area.intersected(picture.rect());
        return inside.isEmpty() ? QImage() : picture.copy(inside);
    }
    if (change == u"turn") {
        return picture.transformed(QTransform().rotate(90 * std::round(number("degrees") / 90.0)));
    }
    if (change == u"mirror" || change == u"flip") {
        return picture.flipped(change == u"flip" ? Qt::Vertical : Qt::Horizontal);
    }
    if (change == u"straighten") {
        const double degrees = part(options, "degrees", -45, 45);
        return degrees == 0 ? picture : straightened(picture, degrees);
    }
    if (change == u"resize") {
        constexpr int kMostSide = 16384;
        constexpr qint64 kMostPixels = 100'000'000;
        if (area.width() < 1 || area.height() < 1 ||
            std::max(area.width(), area.height()) > kMostSide ||
            qint64{area.width()} * area.height() > kMostPixels) {
            return {};
        }
        return picture.scaled(area.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    if (change == u"clear") {
        return cleared(picture, area.topLeft(), part(options, "tolerance", 0),
                       options.value(u"everywhere"_s).toBool());
    }
    return change == u"cover" ? covered(picture, area) : QImage();
}

} // namespace daylayer::app
