// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/desktop/widget_store.h"
#include "core/system/proc.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

const char* const kStat = "cpu  100 0 50 800 50 0 0 0 20 0\n"
                          "cpu0 60 0 20 400 20 0 0 0 20 0\n"
                          "cpu1 40 0 30 400 30 0 0 0 0 0\n"
                          "intr 12345\nctxt 1\n";

const char* const kMemInfo = "MemTotal:       16000000 kB\n"
                             "MemFree:         1000000 kB\n"
                             "MemAvailable:    8000000 kB\n"
                             "Cached:          5000000 kB\n"
                             "SwapTotal:       4000000 kB\n"
                             "SwapFree:        3000000 kB\n"
                             "SReclaimable:    1000000 kB\n";

const char* const kDisks = " 259       0 nvme0n1 100 5 2000 10 50 5 1000 20 0 30 40 0 0 0 0 0 0\n"
                           " 259       1 nvme0n1p1 1 0 8 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n";

const char* const kNetwork =
    "Inter-|   Receive                                                |  Transmit\n"
    " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs\n"
    "    lo: 500 5 0 0 0 0 0 0 500 5 0 0 0 0 0 0\n"
    "  wlo1: 1383205860 10 0 0 0 0 0 0 7000 20 0 0 0 0 0 0\n";

const char* const kProcess =
    "4242 (Web (Content) x) S 100 4242 4242 0 -1 4194560 1 0 0 0 250 50 0 0 20 0 28 0 9876 "
    "3000000000 5000 18446744073709551615 0 0 0 0 0 0 0 0 0 0 0 0 17 3 0 0 0 0 0 0 0 0 0 0 0 0 0\n";

const char* const kBattery = "DEVTYPE=power_supply\nPOWER_SUPPLY_NAME=BAT1\n"
                             "POWER_SUPPLY_TYPE=Battery\nPOWER_SUPPLY_STATUS=Discharging\n"
                             "POWER_SUPPLY_PRESENT=1\nPOWER_SUPPLY_CYCLE_COUNT=120\n"
                             "POWER_SUPPLY_POWER_NOW=12500000\n"
                             "POWER_SUPPLY_ENERGY_FULL_DESIGN=60000000\n"
                             "POWER_SUPPLY_ENERGY_FULL=54000000\nPOWER_SUPPLY_CAPACITY=81\n";

} // namespace

class TestMonitor : public QObject {
    Q_OBJECT

private slots:
    void processor() {
        const QList<CpuTimes> times = cpuTimes(kStat);
        QCOMPARE(times.size(), 3);
        QCOMPARE(times.at(0).busy, 150);
        QCOMPARE(times.at(0).all, 1000);
        QCOMPARE(busyShare(times.at(0), {.busy = 175, .all = 1100}), 0.25);
        QCOMPARE(busyShare(times.at(0), times.at(0)), 0.0);
        QCOMPARE(cpuTimes("").size(), 0);
    }

    void memory() {
        const Memory memory = memoryIn(kMemInfo);
        QCOMPARE(memory.total, 16'000'000LL * 1024);
        QCOMPARE(memory.usedShare(), 0.5);
        QCOMPARE(memory.swapShare(), 0.25);
        QCOMPARE(memory.cached, 6'000'000LL * 1024);
        QCOMPARE(memoryIn("").usedShare(), 0.0);
        QCOMPARE(pressureIn("some avg10=12.50 avg60=0.00 avg300=0.00 total=1\nfull avg10=0.0"),
                 std::optional(0.125));
        QVERIFY(!pressureIn(""));
        QCOMPARE(pressureIn("some avg10="), std::optional(0.0));
    }

    void countsAndRates() {
        const QList<Counts> disks = diskCounts(kDisks);
        QCOMPARE(disks.size(), 2);
        QCOMPARE(disks.at(0).name, u"nvme0n1"_s);
        QCOMPARE(disks.at(0).in, 2000 * 512);
        QCOMPARE(disks.at(0).out, 1000 * 512);
        const QList<Counts> network = networkCounts(kNetwork);
        QCOMPARE(network.size(), 1);
        QCOMPARE(network.at(0).name, u"wlo1"_s);
        QCOMPARE(network.at(0).in, 1383205860);
        QCOMPARE(network.at(0).out, 7000);
        QCOMPARE(perSecond(1000, 3000, 2), 1000.0);
        QCOMPARE(perSecond(3000, 1000, 2), 0.0); // Started again.
        QCOMPARE(perSecond(0, 1000, 0), 0.0);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void processes() {
        const auto process = processStat(kProcess);
        QVERIFY(process);
        QCOMPARE(process->pid, 4242);
        QCOMPARE(process->name, u"Web (Content) x"_s);
        QCOMPARE(process->state, 'S');
        QCOMPARE(process->parent, 100);
        QCOMPARE(process->ticks, 300);
        QCOMPARE(process->threads, 28);
        QCOMPARE(process->started, 9876);
        QCOMPARE(process->pages, 5000);
        QVERIFY(!processStat("4242 (gone"));
        QVERIFY(!processStat("4242 (x) S 1"));
        QVERIFY(!processStat(""));
    }

    void apps() {
        const QByteArray slice = "0::/user.slice/user-1000.slice/user@1000.service/app.slice/";
        QCOMPARE(appIn(slice + "app-gnome-org.gnome.Nautilus-1234.scope"), u"org.gnome.Nautilus"_s);
        QCOMPARE(appIn(slice + "app-gnome-google\\x2dchrome-1234.scope"), u"google-chrome"_s);
        QCOMPARE(appIn(slice + "app-flatpak-org.videolan.VLC-99.scope\n"), u"org.videolan.VLC"_s);
        QCOMPARE(appIn(slice + "snap.firefox.firefox-1b2c.scope"), u"firefox_firefox"_s);
        QCOMPARE(appIn(slice + "app-org.gnome.Terminal@autostart.service"),
                 u"org.gnome.Terminal"_s);
        QCOMPARE(appIn("0::/system.slice/cron.service"), QString());
        QCOMPARE(appIn(""), QString());
    }

    void tree() {
        const auto process = [](qint64 pid, qint64 parent) {
            ProcessStat stat;
            stat.pid = pid;
            stat.parent = parent;
            return stat;
        };
        // 3 is a child of 1, 4 of 3; 9's parent is not there.
        const QList<TreeRow> rows =
            treeOf({process(4, 3), process(1, 0), process(9, 77), process(3, 1), process(2, 1)});
        QList<std::pair<qsizetype, int>> seen;
        for (const TreeRow& row : rows) {
            seen.append({row.index, row.depth});
        }
        QCOMPARE(seen, (QList<std::pair<qsizetype, int>>{{1, 0}, {3, 1}, {0, 2}, {4, 1}, {2, 0}}));
    }

    void batteries() {
        const auto battery = batteryIn(kBattery);
        QVERIFY(battery);
        QCOMPARE(battery->name, u"BAT1"_s);
        QCOMPARE(battery->part, 0.81);
        QCOMPARE(battery->health, std::optional(0.9));
        QCOMPARE(battery->watts, 12.5);
        QCOMPARE(battery->cycles, 120);
        QVERIFY(!battery->ofDevice);
        QVERIFY(!batteryIn("POWER_SUPPLY_TYPE=Mains\nPOWER_SUPPLY_ONLINE=1\n"));
    }

    void graphics() {
        const QList<Graphics> cards =
            nvidiaIn(u"NVIDIA GeForce RTX 3050, 25, 512, 4096, 45, [N/A], 1500\nnonsense\n"_s);
        QCOMPARE(cards.size(), 1);
        QCOMPARE(cards.at(0).busy, std::optional(0.25));
        QCOMPARE(cards.at(0).memoryTotal, 4096LL * 1024 * 1024);
        QCOMPARE(cards.at(0).temperature, std::optional(45.0));
        QVERIFY(!cards.at(0).watts);
    }

    void uptime() {
        QCOMPARE(uptimeText(59), u"0 minutes"_s);
        QCOMPARE(uptimeText(3660), u"1 hour, 1 minute"_s);
        QCOMPARE(uptimeText((2 * 86400) + 7200 + 60), u"2 days, 2 hours"_s);
    }

    void history() {
        History history;
        constexpr qint64 kMinute = 60'000;
        history.add(0, 5);
        for (qint64 at = 100 * kMinute; at < 101 * kMinute; at += 1000) {
            history.add(at, at < (100 * kMinute) + 30'000 ? 0.2 : 0.4);
        }
        const QList<double> points = history.points(101 * kMinute, kMinute, 2);
        QCOMPARE(points.size(), 2);
        QVERIFY(qFuzzyCompare(points.at(0), 0.2));
        QVERIFY(qFuzzyCompare(points.at(1), 0.4));
        // Nothing was recorded before.
        QCOMPARE(history.points(101 * kMinute, 2 * kMinute, 2).at(0), -1.0);
        QCOMPARE(History().points(5, kMinute, 3), (QList<double>{-1, -1, -1}));
    }

    // Readings come a little more than a second apart, or slower: that is no gap.
    void historyJoinsReadings() {
        constexpr qint64 kSecond = 1000;
        for (const qint64 pace : {1040, 2000, 3000, 15'000}) {
            History history;
            for (qint64 at = 0; at <= 120 * kSecond; at += pace) {
                history.add(at, 0.5);
            }
            const QList<double> points = history.points(120 * kSecond, 60 * kSecond, 60);
            QCOMPARE(std::ranges::count(points, -1.0), 0);
        }
        History history;
        history.add(500, 0);
        history.add(4500, 1);
        history.add(40'500, 1); // Nobody looked for a while.
        const QList<double> points = history.points(41 * kSecond, 41 * kSecond, 41);
        QCOMPARE(points.at(2), 0.5);
        QCOMPARE(points.at(5), -1.0);
        QCOMPARE(points.at(39), -1.0);
        QCOMPARE(points.at(40), 1.0);
    }

    void limits() {
        LimitWatch watch;
        QVERIFY(!watch.isOver(0.95, 0.9, 0));
        QVERIFY(!watch.isOver(0.95, 0.9, 59'000));
        QVERIFY(watch.isOver(0.95, 0.9, 60'000));
        QVERIFY(!watch.isOver(0.95, 0.9, 200'000)); // Only once.
        QVERIFY(!watch.isOver(0.5, 0.9, 201'000));
        QVERIFY(!watch.isOver(0.95, 0.9, 202'000));
        QVERIFY(watch.isOver(0.95, 0.9, 262'000));
        QVERIFY(!watch.isOver(1, 0, 999'000)); // No limit.
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void widgets() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(u"widgets.json"_s);
        WidgetStore store;
        QVERIFY(store.load(path));
        const QString id = store.add({.id = {},
                                      .kind = u"note"_s,
                                      .size = u"small"_s,
                                      .settings = {{u"color"_s, u"rose"_s}},
                                      .places = {},
                                      .last = {}});
        QVERIFY(!id.isEmpty());
        QVERIFY(!store.toJson().at(0).toObject().contains(u"last"));
        const QJsonObject place{{u"screen"_s, u"laptop"_s}, {u"x"_s, 16}};
        QVERIFY(store.place(id, u"laptop 1920x1080"_s, place));
        QVERIFY(!store.place(u"other"_s, u"laptop"_s, place));

        WidgetStore again;
        QVERIFY(again.load(path));
        QCOMPARE(again.widgets().size(), 1);
        QCOMPARE(again.find(id)->settings.value(u"color").toString(), u"rose"_s);
        QCOMPARE(again.find(id)->last, place);
        QVERIFY(QFile::permissions(path).testFlag(QFile::ReadOwner));
        QVERIFY(!QFile::permissions(path).testAnyFlags(QFile::ReadGroup | QFile::ReadOther));
        QVERIFY(again.remove(id));
        QVERIFY(!again.remove(id));
        QVERIFY(!again.find(id));
    }

    void damagedWidgetsAreKept() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(u"widgets.json"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"([{"id": "a")");
        file.close();
        WidgetStore store;
        QVERIFY(store.load(path));
        QVERIFY(store.widgets().isEmpty());
        const QStringList left = QDir(folder.path()).entryList({u"*.damaged-*"_s}, QDir::Files);
        QCOMPARE(left.size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestMonitor)
#include "test_monitor.moc"
