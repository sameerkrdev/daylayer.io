// SPDX-License-Identifier: GPL-3.0-or-later
#include "zones.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr double kEpsilon = 1e-6;
constexpr double kLeast = 0.05; // Of a screen's width or height.
constexpr double kSnap = 0.01;
constexpr qsizetype kMostZones = 32;
constexpr double kThird = 1.0 / 3;

bool same(double a, double b) {
    return std::abs(a - b) < kEpsilon;
}

// The zone's span along a line and its two edges across it.
struct Span {
    double from;
    double to;
    double near;
    double far;
};

Span spanOf(const QRectF& zone, bool vertical) {
    return vertical ? Span{.from = zone.top(),
                           .to = zone.bottom(),
                           .near = zone.left(),
                           .far = zone.right()}
                    : Span{.from = zone.left(),
                           .to = zone.right(),
                           .near = zone.top(),
                           .far = zone.bottom()};
}

QRectF zoneOf(const Span& span, bool vertical) {
    return vertical ? QRectF(QPointF(span.near, span.from), QPointF(span.far, span.to))
                    : QRectF(QPointF(span.from, span.near), QPointF(span.to, span.far));
}

bool isOn(const Span& span, const ZoneLine& line) {
    return span.from > line.from - kEpsilon && span.to < line.to + kEpsilon;
}

double area(const QRectF& zone) {
    return zone.width() * zone.height();
}

// Where zones end, but for the screen's edge, in order.
QList<double> endsOf(const Zones& zones, bool vertical) {
    QList<double> ends;
    for (const QRectF& zone : zones) {
        const double at = spanOf(zone, vertical).far;
        if (at < 1 - kEpsilon &&
            std::ranges::none_of(ends, [at](double end) { return same(end, at); })) {
            ends.append(at);
        }
    }
    std::ranges::sort(ends);
    return ends;
}

// Whether zones end at the line, or with `starts`, start there.
bool isBeside(const Zones& zones, const ZoneLine& line, bool starts) {
    return std::ranges::any_of(zones, [&](const QRectF& zone) {
        const Span span = spanOf(zone, line.vertical);
        return isOn(span, line) && same(starts ? span.near : span.far, line.at);
    });
}

// The lines at `at`: one for all zones that touch each other along it.
QList<ZoneLine> linesAt(const Zones& zones, bool vertical, double at) {
    QList<std::pair<double, double>> spans;
    for (const QRectF& zone : zones) {
        const Span span = spanOf(zone, vertical);
        if (same(span.near, at) || same(span.far, at)) {
            spans.append({span.from, span.to});
        }
    }
    std::ranges::sort(spans);
    QList<ZoneLine> lines;
    for (const auto& [from, to] : std::as_const(spans)) {
        if (!lines.isEmpty() && from < lines.constLast().to - kEpsilon) {
            lines.last().to = std::max(lines.constLast().to, to);
        } else {
            lines.append({.vertical = vertical, .at = at, .from = from, .to = to});
        }
    }
    lines.removeIf([&zones](const ZoneLine& line) {
        return !isBeside(zones, line, true) || !isBeside(zones, line, false);
    });
    return lines;
}

QString text(const char* words) {
    return QCoreApplication::translate("palette", words);
}

} // namespace

QList<ZoneLayout> zoneTemplates() {
    return {{.id = u"halves"_s,
             .name = text("Two halves"),
             .zones = {{0, 0, 0.5, 1}, {0.5, 0, 0.5, 1}}},
            {.id = u"two-thirds"_s,
             .name = text("Two thirds and one"),
             .zones = {{0, 0, 2 * kThird, 1}, {2 * kThird, 0, kThird, 1}}},
            {.id = u"columns"_s,
             .name = text("Three columns"),
             .zones = {{0, 0, kThird, 1}, {kThird, 0, kThird, 1}, {2 * kThird, 0, kThird, 1}}},
            {.id = u"focus"_s,
             .name = text("Wide middle"),
             .zones = {{0, 0, 0.25, 1}, {0.25, 0, 0.5, 1}, {0.75, 0, 0.25, 1}}},
            {.id = u"stack"_s,
             .name = text("Half and two"),
             .zones = {{0, 0, 0.5, 1}, {0.5, 0, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}}},
            {.id = u"quarters"_s,
             .name = text("Four quarters"),
             .zones = {
                 {0, 0, 0.5, 0.5}, {0.5, 0, 0.5, 0.5}, {0, 0.5, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}}}};
}

Zones turned(const Zones& zones) {
    Zones result;
    for (const QRectF& zone : zones) {
        result.append({zone.y(), zone.x(), zone.height(), zone.width()});
    }
    return result;
}

bool usable(const Zones& zones) {
    return !zones.isEmpty() && zones.size() <= kMostZones &&
           std::ranges::all_of(zones, [](const QRectF& zone) {
               return zone.left() > -kEpsilon && zone.top() > -kEpsilon &&
                      zone.right() < 1 + kEpsilon && zone.bottom() < 1 + kEpsilon &&
                      zone.width() > kLeast - kEpsilon && zone.height() > kLeast - kEpsilon;
           });
}

QStringList monitorKeys(const QList<Monitor>& monitors) {
    QStringList keys;
    for (const Monitor& monitor : monitors) {
        const bool known = !monitor.model.isEmpty() && !monitor.serial.isEmpty();
        keys.append(known ? QStringList{monitor.maker, monitor.model, monitor.serial}.join(u' ')
                          : monitor.connector);
    }
    QStringList result = keys;
    for (qsizetype i = 0; i < keys.size(); ++i) {
        if (keys.count(keys.at(i)) > 1) {
            result[i] = monitors.at(i).connector;
        }
    }
    return result;
}

int nextTo(const QList<QRect>& places, const QRect& from, Side side) {
    const bool across = side == Side::Left || side == Side::Right;
    const bool onwards = side == Side::Right || side == Side::Down;
    const auto start = [across](const QRect& rect) { return across ? rect.x() : rect.y(); };
    const auto length = [across](const QRect& rect) {
        return across ? rect.width() : rect.height();
    };
    int best = -1;
    int least = std::numeric_limits<int>::max();
    for (int i = 0; i < static_cast<int>(places.size()); ++i) {
        const QRect& place = places.at(i);
        const int there = (2 * start(place)) + length(place);
        const int here = (2 * start(from)) + length(from);
        const int ahead = onwards ? there - here : here - there;
        if (ahead <= 2 || isPlaced(from, place)) {
            continue;
        }
        // Only what lies in line with it.
        const QRect lane = across ? QRect(place.x(), from.y(), place.width(), from.height())
                                  : QRect(from.x(), place.y(), from.width(), place.height());
        if (!lane.intersects(place)) {
            continue;
        }
        const QPoint apart = place.center() - from.center();
        const int score = (ahead / 2) + (2 * std::abs(across ? apart.y() : apart.x()));
        if (score < least) {
            least = score;
            best = i;
        }
    }
    return best;
}

bool isPlaced(const QRect& frame, const QRect& place) {
    constexpr int kNear = 24;
    return std::abs(frame.x() - place.x()) <= kNear && std::abs(frame.y() - place.y()) <= kNear &&
           std::abs(frame.width() - place.width()) <= kNear &&
           std::abs(frame.height() - place.height()) <= kNear;
}

QList<ZoneLine> linesOf(const Zones& zones) {
    QList<ZoneLine> lines;
    for (const bool vertical : {true, false}) {
        for (const double at : endsOf(zones, vertical)) {
            lines += linesAt(zones, vertical, at);
        }
    }
    return lines;
}

std::optional<Zones> split(const Zones& zones, int index, bool sideBySide) {
    if (index < 0 || index >= zones.size()) {
        return {};
    }
    const QRectF zone = zones.at(index);
    Zones result = zones;
    if (sideBySide) {
        const double half = zone.width() / 2;
        result[index] = {zone.x(), zone.y(), half, zone.height()};
        result.insert(index + 1, {zone.x() + half, zone.y(), zone.width() - half, zone.height()});
    } else {
        const double half = zone.height() / 2;
        result[index] = {zone.x(), zone.y(), zone.width(), half};
        result.insert(index + 1, {zone.x(), zone.y() + half, zone.width(), zone.height() - half});
    }
    return usable(result) ? std::optional(result) : std::nullopt;
}

std::optional<Zones> merged(const Zones& zones, const QList<int>& indexes) {
    QRectF whole;
    double sum = 0;
    for (const int index : indexes) {
        if (index < 0 || index >= zones.size() || indexes.count(index) > 1) {
            return {};
        }
        whole = whole.united(zones.at(index));
        sum += area(zones.at(index));
    }
    if (indexes.size() < 2 || std::abs(area(whole) - sum) > kEpsilon) {
        return {}; // They make no rectangle.
    }
    Zones result;
    const int first = *std::ranges::min_element(indexes);
    for (int i = 0; i < static_cast<int>(zones.size()); ++i) {
        if (i == first) {
            result.append(whole);
        } else if (!indexes.contains(i)) {
            result.append(zones.at(i));
        }
    }
    return result;
}

std::optional<Zones> withLineAt(const Zones& zones, const ZoneLine& line, double to, bool snap) {
    if (snap) {
        for (const double at : {0.5, kThird, 2 * kThird, 0.25, 0.75}) {
            if (std::abs(to - at) <= kSnap) {
                to = at;
                break;
            }
        }
    }
    double least = 0;
    double most = 1;
    bool found = false;
    for (const QRectF& zone : zones) {
        const Span span = spanOf(zone, line.vertical);
        if (!isOn(span, line)) {
            continue;
        }
        if (same(span.far, line.at)) {
            least = std::max(least, span.near + kLeast);
            found = true;
        } else if (same(span.near, line.at)) {
            most = std::min(most, span.far - kLeast);
        }
    }
    if (!found || least > most) {
        return {};
    }
    to = std::clamp(to, least, most);
    Zones result = zones;
    for (QRectF& zone : result) {
        Span span = spanOf(zone, line.vertical);
        if (!isOn(span, line)) {
            continue;
        }
        if (same(span.far, line.at)) {
            span.far = to;
        } else if (same(span.near, line.at)) {
            span.near = to;
        } else {
            continue;
        }
        zone = zoneOf(span, line.vertical);
    }
    return result;
}

std::optional<Zones> withoutLine(const Zones& zones, const ZoneLine& line) {
    QList<int> before;
    QList<int> after;
    for (int i = 0; i < static_cast<int>(zones.size()); ++i) {
        const Span span = spanOf(zones.at(i), line.vertical);
        if (isOn(span, line) && same(span.far, line.at)) {
            before.append(i);
        } else if (isOn(span, line) && same(span.near, line.at)) {
            after.append(i);
        }
    }
    if (before.isEmpty() || after.isEmpty()) {
        return {};
    }
    // The side with one zone gives its room to those on the other side; otherwise the zones on
    // both sides must face each other in pairs.
    QList<int>& gone = after.size() == 1 ? after : before;
    const QList<int>& grown = after.size() == 1 ? before : after;
    Zones result = zones;
    for (const int index : grown) {
        Span span = spanOf(zones.at(index), line.vertical);
        const auto facing = std::ranges::find_if(gone, [&](int other) {
            const Span there = spanOf(zones.at(other), line.vertical);
            return gone.size() == 1 || (same(there.from, span.from) && same(there.to, span.to));
        });
        if (facing == gone.end()) {
            return {};
        }
        const Span there = spanOf(zones.at(*facing), line.vertical);
        span.near = std::min(span.near, there.near);
        span.far = std::max(span.far, there.far);
        result[index] = zoneOf(span, line.vertical);
    }
    if (gone.size() > 1 && gone.size() != grown.size()) {
        return {};
    }
    std::ranges::sort(gone, std::ranges::greater());
    for (const int index : std::as_const(gone)) {
        result.removeAt(index);
    }
    return result;
}

Zones tiles(int windows) {
    if (windows < 2) {
        return windows < 1 ? Zones() : Zones{QRectF(0, 0, 1, 1)};
    }
    Zones result{QRectF(0, 0, 0.5, 1)};
    const int rest = windows - 1;
    for (int i = 0; i < rest; ++i) {
        const double top = static_cast<double>(i) / rest;
        result.append(QRectF(0.5, top, 0.5, (static_cast<double>(i + 1) / rest) - top));
    }
    return result;
}

QList<MonitorMemory::Spot> MonitorMemory::update(const QStringList& screens,
                                                 const QList<Spot>& windows) {
    for (const Spot& spot : std::as_const(m_now)) {
        if (!screens.contains(spot.screen) && m_screens.contains(spot.screen)) {
            moved(spot.window); // Only the last place counts.
            m_away.append(spot);
        }
    }
    QList<Spot> back;
    m_away.removeIf([&](const Spot& spot) {
        if (std::ranges::find(windows, spot.window, &Spot::window) == windows.end()) {
            return true; // It closed.
        }
        if (!screens.contains(spot.screen)) {
            return false;
        }
        back.append(spot);
        return true;
    });
    m_screens = screens;
    m_now = windows;
    return back;
}

void MonitorMemory::moved(unsigned window) {
    m_away.removeIf([window](const Spot& spot) { return spot.window == window; });
}

QList<AppRule> appRules(const QString& lines) {
    static const QRegularExpression place(u"\\bplace\\s+(\\d{1,2})\\b"_s,
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression desktop(u"\\bdesktop\\s+(\\d{1,2})\\b"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    QList<AppRule> rules;
    for (const QString& line : lines.split(u'\n', Qt::SkipEmptyParts)) {
        const QString where = line.section(u':', 1);
        const AppRule rule{.app = line.section(u':', 0, 0).trimmed(),
                           .place = place.match(where).captured(1).toInt(),
                           .desktop = desktop.match(where).captured(1).toInt()};
        if (!rule.app.isEmpty() && (rule.place > 0 || rule.desktop > 0)) {
            rules.append(rule);
        }
    }
    return rules;
}

} // namespace daylayer::core
