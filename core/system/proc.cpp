// SPDX-License-Identifier: GPL-3.0-or-later
#include "proc.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kHour = 60LL * 60 * 1000;
constexpr qint64 kReadingsApart = 20'000; // The slowest pace of app/monitor is 15 s.

QList<QByteArray> fieldsOf(const QByteArray& line) {
    return line.simplified().split(' ');
}

double share(qint64 part, qint64 whole) {
    return whole > 0 ? std::clamp(static_cast<double>(part) / static_cast<double>(whole), 0.0, 1.0)
                     : 0.0;
}

// A number that a program may give as "[N/A]".
std::optional<double> numberIn(const QString& text) {
    bool ok = false;
    const double value = text.trimmed().toDouble(&ok);
    return ok ? std::optional(value) : std::nullopt;
}

} // namespace

QList<CpuTimes> cpuTimes(const QByteArray& stat) {
    QList<CpuTimes> result;
    const QList<QByteArray> lines = stat.split('\n');
    for (const QByteArray& line : lines) {
        if (!line.startsWith("cpu")) {
            continue;
        }
        const QList<QByteArray> fields = fieldsOf(line);
        CpuTimes times;
        // user nice system idle iowait irq softirq steal; the time of guests is in user already.
        for (qsizetype i = 1; i <= 8 && i < fields.size(); ++i) {
            const qint64 ticks = fields.at(i).toLongLong();
            times.all += ticks;
            if (i != 4 && i != 5) {
                times.busy += ticks;
            }
        }
        result.append(times);
    }
    return result;
}

double busyShare(const CpuTimes& before, const CpuTimes& now) {
    return share(now.busy - before.busy, now.all - before.all);
}

double Memory::usedShare() const {
    return share(total - available, total);
}

double Memory::swapShare() const {
    return share(swapTotal - swapFree, swapTotal);
}

Memory memoryIn(const QByteArray& meminfo) {
    QHash<QByteArray, qint64> values;
    const QList<QByteArray> lines = meminfo.split('\n');
    for (const QByteArray& line : lines) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0) {
            values.insert(line.first(colon),
                          fieldsOf(line.sliced(colon + 1)).constFirst().toLongLong() * 1024);
        }
    }
    return {.total = values.value("MemTotal"),
            .available = values.value("MemAvailable"),
            .cached = values.value("Cached") + values.value("SReclaimable"),
            .swapTotal = values.value("SwapTotal"),
            .swapFree = values.value("SwapFree")};
}

std::optional<double> pressureIn(const QByteArray& text) {
    const qsizetype at = text.indexOf("avg10=");
    if (!text.startsWith("some") || at < 0) {
        return std::nullopt;
    }
    const QByteArray rest = text.sliced(at + 6);
    return std::clamp(rest.first(std::max<qsizetype>(rest.indexOf(' '), 0)).toDouble() / 100, 0.0,
                      1.0);
}

QList<Counts> diskCounts(const QByteArray& text) {
    constexpr qint64 kSector = 512; // Always, whatever the disk's own sectors are.
    QList<Counts> result;
    const QList<QByteArray> lines = text.split('\n');
    for (const QByteArray& line : lines) {
        const QList<QByteArray> fields = fieldsOf(line);
        if (fields.size() >= 10) {
            result.append({.name = QString::fromUtf8(fields.at(2)),
                           .in = fields.at(5).toLongLong() * kSector,
                           .out = fields.at(9).toLongLong() * kSector});
        }
    }
    return result;
}

QList<Counts> networkCounts(const QByteArray& text) {
    QList<Counts> result;
    const QList<QByteArray> lines = text.split('\n');
    for (const QByteArray& line : lines) {
        const qsizetype colon = line.indexOf(':'); // The two lines of the head have none.
        if (colon < 0) {
            continue;
        }
        const QByteArray name = line.first(colon).trimmed();
        const QList<QByteArray> fields = fieldsOf(line.sliced(colon + 1));
        if (name != "lo" && fields.size() >= 9) {
            result.append({.name = QString::fromUtf8(name),
                           .in = fields.at(0).toLongLong(),
                           .out = fields.at(8).toLongLong()});
        }
    }
    return result;
}

double perSecond(qint64 before, qint64 now, double seconds) {
    return now > before && seconds > 0 ? static_cast<double>(now - before) / seconds : 0;
}

std::optional<ProcessStat> processStat(const QByteArray& text) {
    // The name is in brackets and may itself have brackets and spaces.
    const qsizetype open = text.indexOf('(');
    const qsizetype close = text.lastIndexOf(')');
    if (open < 1 || close < open) {
        return std::nullopt;
    }
    const QList<QByteArray> fields = fieldsOf(text.sliced(close + 1));
    if (fields.size() < 22) {
        return std::nullopt;
    }
    // Field 3 of proc(5), the state, is the first one here.
    return ProcessStat{.pid = text.first(open).trimmed().toLongLong(),
                       .parent = fields.at(1).toLongLong(),
                       .name = QString::fromUtf8(text.sliced(open + 1, close - open - 1)),
                       .state = fields.at(0).isEmpty() ? '?' : fields.at(0).front(),
                       .threads = fields.at(17).toInt(),
                       .ticks = fields.at(11).toLongLong() + fields.at(12).toLongLong(),
                       .started = fields.at(19).toLongLong(),
                       .pages = fields.at(21).toLongLong()};
}

QString appIn(const QByteArray& cgroup) {
    QString unit = QString::fromUtf8(cgroup).trimmed().section(u'/', -1);
    // systemd writes "-" and other letters in a name as "\x2d".
    static const QRegularExpression escaped(uR"(\\x([0-9a-f]{2}))"_s);
    for (QRegularExpressionMatch match = escaped.match(unit); match.hasMatch();
         match = escaped.match(unit)) {
        unit.replace(match.capturedStart(), match.capturedLength(),
                     QChar(match.capturedView(1).toInt(nullptr, 16)));
    }
    // app[-<launcher>]-<id>-<number>.scope, or app-<id>@<text>.service: the names that the
    // desktops agreed on. Snap has its own.
    static const QRegularExpression app(
        uR"(^app-(?:gnome-|flatpak-|KDE-)?(.+?)(?:-\d+\.scope|(?:@[^@]*)?\.(?:service|slice))$)"_s);
    static const QRegularExpression snap(uR"(^snap\.([^.]+)\.([^.-]+)[-.].*$)"_s);
    if (const auto match = app.match(unit); match.hasMatch()) {
        return match.captured(1);
    }
    if (const auto match = snap.match(unit); match.hasMatch()) {
        return match.captured(1) + u'_' + match.captured(2);
    }
    return {};
}

QList<TreeRow> treeOf(const QList<ProcessStat>& processes) {
    QHash<qint64, qsizetype> places;
    for (qsizetype i = 0; i < processes.size(); ++i) {
        places.insert(processes.at(i).pid, i);
    }
    QHash<qint64, QList<qsizetype>> children;
    QList<TreeRow> open; // Still to be written, the next one last.
    for (qsizetype i = processes.size() - 1; i >= 0; --i) {
        const ProcessStat& process = processes.at(i);
        if (places.contains(process.parent) && process.parent != process.pid) {
            children[process.parent].append(i);
        } else {
            open.append({.index = i, .depth = 0});
        }
    }
    QList<TreeRow> result;
    result.reserve(processes.size());
    while (!open.isEmpty()) {
        const TreeRow row = open.takeLast();
        result.append(row);
        const QList<qsizetype> under = children.take(processes.at(row.index).pid);
        for (const qsizetype child : under) {
            open.append({.index = child, .depth = row.depth + 1});
        }
    }
    return result;
}

std::optional<Battery> batteryIn(const QByteArray& uevent) {
    QHash<QByteArray, QByteArray> values;
    const QList<QByteArray> lines = uevent.split('\n');
    for (const QByteArray& line : lines) {
        const qsizetype equals = line.indexOf('=');
        if (line.startsWith("POWER_SUPPLY_") && equals > 0) {
            values.insert(line.first(equals).sliced(13), line.sliced(equals + 1).trimmed());
        }
    }
    if (values.value("TYPE") != "Battery" || values.value("PRESENT") == "0" ||
        !values.contains("CAPACITY")) {
        return std::nullopt;
    }
    const auto number = [&values](const char* key) { return values.value(key).toDouble(); };
    Battery battery;
    battery.name = QString::fromUtf8(values.value("MODEL_NAME")).trimmed();
    if (battery.name.isEmpty()) {
        battery.name = QString::fromUtf8(values.value("NAME"));
    }
    battery.part = std::clamp(number("CAPACITY") / 100, 0.0, 1.0);
    battery.status = QString::fromUtf8(values.value("STATUS"));
    battery.cycles = values.value("CYCLE_COUNT").toInt();
    battery.ofDevice = values.value("SCOPE") == "Device";
    // In millionths of a watt, or of a volt and an ampere.
    battery.watts = values.contains("POWER_NOW")
                        ? std::abs(number("POWER_NOW")) / 1e6
                        : std::abs(number("CURRENT_NOW")) * number("VOLTAGE_NOW") / 1e12;
    const QByteArray unit = values.contains("ENERGY_FULL") ? "ENERGY" : "CHARGE";
    const double now = values.value(unit + "_FULL").toDouble();
    const double before = values.value(unit + "_FULL_DESIGN").toDouble();
    if (now > 0 && before > 0) {
        battery.health = std::min(now / before, 1.0);
    }
    return battery;
}

QList<Graphics> nvidiaIn(const QString& csv) {
    constexpr double kMebi = 1024.0 * 1024.0;
    QList<Graphics> result;
    const QStringList lines = csv.split(u'\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const QStringList fields = line.split(u',');
        if (fields.size() < 7) {
            continue;
        }
        const std::optional<double> busy = numberIn(fields.at(1));
        result.append(
            {.name = fields.at(0).trimmed(),
             .busy = busy ? std::optional(std::clamp(*busy / 100, 0.0, 1.0)) : std::nullopt,
             .memoryUsed = static_cast<qint64>(numberIn(fields.at(2)).value_or(0) * kMebi),
             .memoryTotal = static_cast<qint64>(numberIn(fields.at(3)).value_or(0) * kMebi),
             .temperature = numberIn(fields.at(4)),
             .watts = numberIn(fields.at(5)),
             .clock = numberIn(fields.at(6))});
    }
    return result;
}

QString uptimeText(qint64 seconds) {
    const auto words = [](qint64 count, const char* one, const char* many) {
        return count == 1 ? QCoreApplication::translate("daylayer::core", one)
                          : QCoreApplication::translate("daylayer::core", many).arg(count);
    };
    const qint64 minutes = seconds / 60 % 60;
    const qint64 hours = seconds / 3600 % 24;
    const qint64 days = seconds / 86400;
    const QString minute = words(minutes, "1 minute", "%1 minutes");
    const QString hour = words(hours, "1 hour", "%1 hours");
    if (days > 0) {
        return words(days, "1 day", "%1 days") + u", "_s + hour;
    }
    return hours > 0 ? hour + u", "_s + minute : minute;
}

void History::add(qint64 at, double value) {
    m_points.append({.at = at, .value = value});
    // Not at every call: a list gives its start away for nothing, but tidying it does not.
    if (m_points.constFirst().at < at - kHour - 60'000) {
        const auto keep = std::ranges::find_if(
            m_points, [at](const Point& point) { return point.at >= at - kHour; });
        m_points.erase(m_points.begin(), keep);
    }
}

QList<double> History::points(qint64 now, qint64 span, int parts) const {
    QList<double> sums(parts, 0);
    QList<int> counts(parts, 0);
    const qint64 from = now - span;
    const auto first = std::ranges::lower_bound(m_points, from, std::ranges::less(), &Point::at);
    for (auto point = first; point != m_points.cend(); ++point) {
        const auto part = std::clamp<qint64>((point->at - from) * parts / span, 0, parts - 1);
        sums[part] += point->value;
        ++counts[part];
    }
    for (qsizetype i = 0; i < parts; ++i) {
        sums[i] = counts.at(i) > 0 ? sums.at(i) / counts.at(i) : -1;
    }
    // Readings are often further apart than a part is long: a line goes from one to the next.
    const double length = static_cast<double>(span) / parts;
    const auto place = [&](qint64 at) { return (static_cast<double>(at - from) / length) - 0.5; };
    for (auto point = first; point != m_points.cend(); ++point) {
        if (point == m_points.cbegin() || point->at - std::prev(point)->at > kReadingsApart) {
            continue;
        }
        const Point& before = *std::prev(point);
        const double start = place(before.at);
        const double end = place(point->at);
        // By the middle of each part.
        for (int i = std::max(0, static_cast<int>(std::ceil(start))); i < parts && i <= end; ++i) {
            if (counts.at(i) == 0 && end > start) {
                sums[i] =
                    before.value + ((point->value - before.value) * (i - start) / (end - start));
            }
        }
    }
    return sums;
}

bool LimitWatch::isOver(double value, double limit, qint64 now) {
    constexpr qint64 kLong = 60'000;
    if (limit <= 0 || value < limit) {
        m_since = -1;
        m_told = false;
        return false;
    }
    if (m_since < 0) {
        m_since = now;
    }
    if (m_told || now - m_since < kLong) {
        return false;
    }
    m_told = true;
    return true;
}

} // namespace daylayer::core
