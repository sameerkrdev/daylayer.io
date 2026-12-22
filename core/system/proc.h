// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

// What the resource monitor (SYS-090 to SYS-109) reads: the texts of Linux's /proc and /sys, and
// what is worked out from them. The files themselves are read in app/monitor/.
namespace daylayer::core {

// Time that a processor has counted since the start, in its own ticks.
struct CpuTimes {
    qint64 busy = 0;
    qint64 all = 0;
};
// /proc/stat: all together first, then each core.
[[nodiscard]] QList<CpuTimes> cpuTimes(const QByteArray& stat);
// How busy it was between two times, 0 to 1.
[[nodiscard]] double busyShare(const CpuTimes& before, const CpuTimes& now);

struct Memory { // Bytes.
    qint64 total = 0;
    qint64 available = 0;
    qint64 cached = 0;
    qint64 swapTotal = 0;
    qint64 swapFree = 0;

    [[nodiscard]] double usedShare() const;
    [[nodiscard]] double swapShare() const;
};
[[nodiscard]] Memory memoryIn(const QByteArray& meminfo);
// /proc/pressure/memory: the share of the last ten seconds, 0 to 1, in which a program had to wait
// for memory. Nothing where the kernel does not tell.
[[nodiscard]] std::optional<double> pressureIn(const QByteArray& text);

// Bytes in and out since the start, of a disk or a network interface.
struct Counts {
    QString name;
    qint64 in = 0;
    qint64 out = 0;
};
// /proc/diskstats, partitions too: `in` is read, `out` written.
[[nodiscard]] QList<Counts> diskCounts(const QByteArray& text);
// /proc/net/dev without the loopback: `in` is received, `out` sent.
[[nodiscard]] QList<Counts> networkCounts(const QByteArray& text);
// Bytes in a second between two counts; 0 when they started again, as after a cable was pulled.
[[nodiscard]] double perSecond(qint64 before, qint64 now, double seconds);

struct ProcessStat {
    qint64 pid = 0;
    qint64 parent = 0;
    QString name;
    char state = '?';
    int threads = 0;
    qint64 ticks = 0;   // Processor time, in the ticks of CpuTimes.
    qint64 started = 0; // Ticks after the computer started: with the pid, it is this process only.
    qint64 pages = 0;   // Of memory.
};
// /proc/<pid>/stat.
[[nodiscard]] std::optional<ProcessStat> processStat(const QByteArray& text);
// The app that /proc/<pid>/cgroup says a process belongs to, as a .desktop file's name where the
// desktop started it as one; empty for others.
[[nodiscard]] QString appIn(const QByteArray& cgroup);

// Rows of a tree: the index into `processes` and how deep it is, parents before their children.
struct TreeRow {
    qsizetype index = 0;
    int depth = 0;
};
[[nodiscard]] QList<TreeRow> treeOf(const QList<ProcessStat>& processes);

struct Battery {
    QString name;
    double part = 0; // 0 to 1.
    QString status;  // The kernel's word: "Charging", "Discharging", "Full".
    double watts = 0;
    std::optional<double> health; // What it holds now of what it held when new.
    int cycles = 0;
    bool ofDevice = false; // A mouse or headphones.
};
// /sys/class/power_supply/<name>/uevent; nothing for a charger.
[[nodiscard]] std::optional<Battery> batteryIn(const QByteArray& uevent);

struct Graphics {
    QString name;
    std::optional<double> busy; // 0 to 1.
    qint64 memoryUsed = 0;      // Bytes.
    qint64 memoryTotal = 0;
    std::optional<double> temperature; // °C.
    std::optional<double> watts;
    std::optional<double> clock; // MHz.
};
// What nvidia-smi writes for "name,utilization.gpu,memory.used,memory.total,temperature.gpu,
// power.draw,clocks.gr" as CSV without units.
[[nodiscard]] QList<Graphics> nvidiaIn(const QString& csv);

// "2 days, 3 hours", "3 hours, 5 minutes" or "5 minutes".
[[nodiscard]] QString uptimeText(qint64 seconds);

// The last hour of one number. Nothing is recorded while nobody looks, so it has gaps.
class History {
public:
    void add(qint64 at, double value); // `at` in milliseconds, never going back.
    // The last `span` milliseconds in `parts` equal parts, the average of each. A part between
    // two readings that belong together is on the line between them; -1 where nobody looked.
    [[nodiscard]] QList<double> points(qint64 now, qint64 span, int parts) const;

private:
    struct Point {
        qint64 at;
        double value;
    };
    QList<Point> m_points;
};

// Says once that a number has been above its limit for a minute, and again only after it was below
// it (SYS-104).
class LimitWatch {
public:
    // A limit of 0 is none.
    [[nodiscard]] bool isOver(double value, double limit, qint64 now);

private:
    qint64 m_since = -1;
    bool m_told = false;
};

} // namespace daylayer::core
