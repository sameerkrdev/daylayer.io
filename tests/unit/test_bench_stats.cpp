// SPDX-License-Identifier: GPL-3.0-or-later
#include "bench_stats.h"

#include <QTest>

using daylayer::app::percentile;
using daylayer::app::smapsFieldKb;

class TestBenchStats : public QObject {
    Q_OBJECT

private slots:
    void nearestRankPercentile() {
        QVERIFY(!percentile({}, 95).has_value());
        QCOMPARE(percentile({5.0}, 95), std::optional(5.0));
        std::vector<double> v;
        for (int i = 100; i >= 1; --i) {
            v.push_back(i);
        }
        QCOMPARE(percentile(v, 50), std::optional(50.0));
        QCOMPARE(percentile(v, 95), std::optional(95.0));
        QCOMPARE(percentile(v, 100), std::optional(100.0));
        QCOMPARE(percentile({1.0, 2.0, 3.0}, 95), std::optional(3.0));
    }

    void parsesSmapsRollup() {
        const QByteArray text = "55d0-7ffd ---p 00000000 00:00 0 [rollup]\n"
                                "Rss:               81234 kB\n"
                                "Pss:               40000 kB\n"
                                "Pss_Anon:          12000 kB\n";
        QCOMPARE(smapsFieldKb(text, "Rss"), std::optional(81234LL));
        QCOMPARE(smapsFieldKb(text, "Pss"), std::optional(40000LL));
        QCOMPARE(smapsFieldKb(text, "Pss_Anon"), std::optional(12000LL));
        QVERIFY(!smapsFieldKb(text, "Swap").has_value());
        QVERIFY(!smapsFieldKb("Rss: lots\n", "Rss").has_value());
    }
};

QTEST_GUILESS_MAIN(TestBenchStats)
#include "test_bench_stats.moc"
