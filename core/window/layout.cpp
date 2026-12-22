// SPDX-License-Identifier: GPL-3.0-or-later
#include "layout.h"

#include "tiling.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr double kWhole = 100;

Length lengthOf(QString text) {
    const bool percent = text.endsWith(u'%');
    if (percent) {
        text.chop(1);
    }
    return {.value = text.toDouble(), .percent = percent};
}

std::optional<Length> sizeOf(const QString& text) {
    return text == u"*" ? std::nullopt : std::optional(lengthOf(text));
}

int pixels(const Length& length, int whole) {
    return static_cast<int>(
        std::lround(length.percent ? length.value * whole / kWhole : length.value));
}

// Finds `pattern` in `text` and takes it out.
QRegularExpressionMatch take(QString& text, const QRegularExpression& pattern) {
    const QRegularExpressionMatch match = pattern.match(text);
    if (match.hasMatch()) {
        text.replace(match.capturedStart(), match.capturedLength(), u" "_s);
    }
    return match;
}

// "left top" is "top-left"; nothing for words that name no place.
std::optional<QString> anchorOf(const QString& words) {
    QString across;
    QString down;
    for (const QString& word : words.split(QRegularExpression(u"[\\s-]+"_s), Qt::SkipEmptyParts)) {
        if (word == u"top" || word == u"bottom") {
            down = word;
        } else if (word == u"left" || word == u"right") {
            across = word;
        } else if (word != u"center" && word != u"centre" && word != u"middle") {
            return std::nullopt;
        }
    }
    if (words.simplified().isEmpty()) {
        return QString();
    }
    if (across.isEmpty() && down.isEmpty()) {
        return u"center"_s;
    }
    return across.isEmpty() || down.isEmpty() ? across + down : down + u'-' + across;
}

QString number(double value) {
    return QString::number(value, 'f', 2).remove(QRegularExpression(u"\\.?0+$"_s));
}

} // namespace

std::optional<OwnPlace> parsePlace(const QString& text) {
    static const QRegularExpression size(
        u"(\\d+(?:\\.\\d+)?%?|\\*)\\s*[x×]\\s*(\\d+(?:\\.\\d+)?%?|\\*)"_s);
    static const QRegularExpression offset(
        u"([+-]\\s?\\d+(?:\\.\\d+)?%?)[\\s,]*([+-]\\s?\\d+(?:\\.\\d+)?%?)"_s);
    static const QRegularExpression screen(u"\\bscreen\\s+([a-z0-9-]+)\\s*$"_s);
    QString rest = text.trimmed().toLower();
    if (rest.isEmpty()) {
        return std::nullopt;
    }
    OwnPlace place;
    if (const auto match = take(rest, screen); match.hasMatch()) {
        place.screen = match.captured(1).toUpper();
    }
    if (const auto match = take(rest, size); match.hasMatch()) {
        place.width = sizeOf(match.captured(1));
        place.height = sizeOf(match.captured(2));
        if ((place.width && place.width->value < 1) || (place.height && place.height->value < 1)) {
            return std::nullopt;
        }
    }
    if (const auto match = take(rest, offset); match.hasMatch()) {
        place.x = lengthOf(match.captured(1).remove(u' '));
        place.y = lengthOf(match.captured(2).remove(u' '));
    }
    const std::optional<QString> anchor = anchorOf(rest);
    if (!anchor) {
        return std::nullopt;
    }
    place.anchor = *anchor;
    if (place.anchor.isEmpty() && !place.screen.isEmpty()) {
        place.anchor = u"center"_s; // Its old place says nothing on another screen.
    }
    return place;
}

QRect placedFrame(const OwnPlace& place, const QRect& frame, const QRect& area) {
    const int width = std::clamp(place.width ? pixels(*place.width, area.width()) : frame.width(),
                                 1, std::max(1, area.width()));
    const int height =
        std::clamp(place.height ? pixels(*place.height, area.height()) : frame.height(), 1,
                   std::max(1, area.height()));
    int x = frame.x() - area.x();
    int y = frame.y() - area.y();
    if (!place.anchor.isEmpty()) {
        x = (area.width() - width) / 2;
        y = (area.height() - height) / 2;
        if (place.anchor.endsWith(u"left")) {
            x = 0;
        } else if (place.anchor.endsWith(u"right")) {
            x = area.width() - width;
        }
        if (place.anchor.startsWith(u"top")) {
            y = 0;
        } else if (place.anchor.startsWith(u"bottom")) {
            y = area.height() - height;
        }
    }
    return movedFrame(
        QRect(0, 0, width, height), area,
        QPoint(x + pixels(place.x, area.width()), y + pixels(place.y, area.height())));
}

QString placeOf(const QString& builtIn) {
    // Twelfths and hundredths of it are whole pixels.
    constexpr int kSide = 12000;
    const QRect area(0, 0, kSide, kSide);
    const auto frame = windowFrame(builtIn, {0, 0, 100, 100}, area, 0, false);
    if (!frame || windowFrame(builtIn, {500, 700, 900, 300}, area, 0, false) != frame) {
        return {};
    }
    const auto part = [](int at) { return number(at * kWhole / kSide) + u'%'; };
    QString text = u"%1x%2 top left"_s.arg(part(frame->width()), part(frame->height()));
    if (frame->x() != 0 || frame->y() != 0) {
        text += u" +%1 +%2"_s.arg(part(frame->x()), part(frame->y()));
    }
    return text;
}

QByteArray toJson(const WindowBook& book) {
    QJsonArray commands;
    for (const WindowBook::Command& command : book.commands) {
        commands.append(QJsonObject{{u"name"_s, command.name}, {u"place"_s, command.place}});
    }
    QJsonArray layouts;
    for (const Layout& layout : book.layouts) {
        QJsonArray windows;
        for (const LayoutWindow& window : layout.windows) {
            windows.append(
                QJsonObject{{u"app"_s, window.app},
                            {u"argument"_s, window.argument},
                            {u"screen"_s, window.screen},
                            {u"place"_s, QJsonArray{window.place.x(), window.place.y(),
                                                    window.place.width(), window.place.height()}},
                            {u"maximized"_s, window.maximized}});
        }
        layouts.append(QJsonObject{
            {u"name"_s, layout.name}, {u"others"_s, layout.others}, {u"windows"_s, windows}});
    }
    return QJsonDocument(QJsonObject{{u"commands"_s, commands}, {u"layouts"_s, layouts}}).toJson();
}

std::optional<WindowBook> windowBook(const QByteArray& json) {
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return std::nullopt;
    }
    WindowBook book;
    for (const QJsonValue value : document[u"commands"].toArray()) {
        book.commands.append(
            {.name = value[u"name"].toString(), .place = value[u"place"].toString()});
    }
    for (const QJsonValue value : document[u"layouts"].toArray()) {
        Layout layout{.name = value[u"name"].toString(),
                      .others = value[u"others"].toString(),
                      .windows = {}};
        for (const QJsonValue window : value[u"windows"].toArray()) {
            const QJsonArray place = window[u"place"].toArray();
            layout.windows.append(
                {.app = window[u"app"].toString(),
                 .argument = window[u"argument"].toString(),
                 .screen = window[u"screen"].toString(),
                 .place = QRectF(place.at(0).toDouble(), place.at(1).toDouble(),
                                 place.at(2).toDouble(1), place.at(3).toDouble(1)),
                 .maximized = window[u"maximized"].toBool()});
        }
        book.layouts.append(layout);
    }
    return book;
}

QRectF partOf(const QRect& frame, const QRect& area) {
    const double width = std::max(1, area.width());
    const double height = std::max(1, area.height());
    return {(frame.x() - area.x()) / width, (frame.y() - area.y()) / height, frame.width() / width,
            frame.height() / height};
}

QRect partIn(const QRectF& part, const QRect& area) {
    const auto at = [](double from, int length) {
        return static_cast<int>(std::lround(from * length));
    };
    const int left = at(part.left(), area.width());
    const int top = at(part.top(), area.height());
    const QSize size(std::clamp(at(part.right(), area.width()) - left, 1, area.width()),
                     std::clamp(at(part.bottom(), area.height()) - top, 1, area.height()));
    return movedFrame(QRect({}, size), area, {left, top});
}

QList<int> matchWindows(const QStringList& wanted, const QStringList& open,
                        const QList<bool>& fresh) {
    QList<int> result;
    QSet<int> taken;
    for (const QString& app : wanted) {
        int found = -1;
        for (int i = 0; i < static_cast<int>(open.size()); ++i) {
            if (open.at(i) != app || taken.contains(i)) {
                continue;
            }
            if (found < 0 || (fresh.value(i) && !fresh.value(found))) {
                found = i;
            }
        }
        taken.insert(found);
        result.append(found);
    }
    return result;
}

} // namespace daylayer::core
