// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/window/zones.h"

#include <QTest>

#include <algorithm>

using namespace daylayer::core; // NOLINT(google-build-using-namespace): only its tests.
using namespace Qt::StringLiterals;

namespace {

// NOLINTBEGIN(cert-err58-cpp): a test may end there.
const Zones kHalves{{0, 0, 0.5, 1}, {0.5, 0, 0.5, 1}};
// One on the left, two on the right.
const Zones kStack{{0, 0, 0.5, 1}, {0.5, 0, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}};
const QList<QRect> kPlaces{{0, 0, 500, 1000}, {500, 0, 500, 500}, {500, 500, 500, 500}};
// NOLINTEND(cert-err58-cpp)

} // namespace

class TestZones : public QObject {
    Q_OBJECT

private slots:
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void templatesCanBeUsed() {
        const QList<ZoneLayout> all = zoneTemplates();
        QCOMPARE(all.size(), 6);
        for (const ZoneLayout& layout : all) {
            QVERIFY(usable(layout.zones));
            QVERIFY(usable(turned(layout.zones)));
        }
        QCOMPARE(turned(kHalves), (Zones{{0, 0, 1, 0.5}, {0, 0.5, 1, 0.5}}));
        QVERIFY(!usable({}));
        QVERIFY(!usable({{0.9, 0, 0.5, 1}}));
        QVERIFY(!usable({{0, 0, 0.01, 1}}));
    }

    static void monitorsAreKnownAgain() {
        const Monitor one{
            .connector = u"DP-1"_s, .maker = u"DEL"_s, .model = u"U27"_s, .serial = u"42"_s};
        Monitor twin = one;
        twin.connector = u"DP-2"_s;
        const Monitor panel{.connector = u"eDP-1"_s, .maker = u"BOE"_s, .model = {}, .serial = {}};
        QCOMPARE(monitorKeys({one, panel}), (QStringList{u"DEL U27 42"_s, u"eDP-1"_s}));
        QCOMPARE(monitorKeys({one, twin}), (QStringList{u"DP-1"_s, u"DP-2"_s}));
    }

    static void theNextPlace() {
        QCOMPARE(nextTo(kPlaces, kPlaces.at(0), Side::Right), 1);
        QCOMPARE(nextTo(kPlaces, kPlaces.at(1), Side::Down), 2);
        QCOMPARE(nextTo(kPlaces, kPlaces.at(2), Side::Left), 0);
        QCOMPARE(nextTo(kPlaces, kPlaces.at(0), Side::Left), -1);
        QCOMPARE(nextTo(kPlaces, kPlaces.at(0), Side::Down), -1);
        QVERIFY(isPlaced({10, 5, 490, 980}, kPlaces.at(0)));
        QVERIFY(!isPlaced(kPlaces.at(1), kPlaces.at(2)));
    }

    static void linesBetweenZones() {
        QCOMPARE(linesOf(kHalves),
                 (QList<ZoneLine>{{.vertical = true, .at = 0.5, .from = 0, .to = 1}}));
        QCOMPARE(linesOf(kStack),
                 (QList<ZoneLine>{{.vertical = true, .at = 0.5, .from = 0, .to = 1},
                                  {.vertical = false, .at = 0.5, .from = 0.5, .to = 1}}));
        // Four quarters: a line between each two that touch.
        const Zones quarters{
            {0, 0, 0.5, 0.5}, {0.5, 0, 0.5, 0.5}, {0, 0.5, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}};
        QCOMPARE(linesOf(quarters).size(), 4);
        QVERIFY(linesOf({{0, 0, 1, 1}}).isEmpty());
    }

    static void splittingAndMerging() {
        const auto parts = split(kHalves, 1, false);
        QCOMPARE(parts, std::optional(kStack));
        QCOMPARE(merged(kStack, {2, 1}), std::optional(kHalves));
        QVERIFY(!merged(kStack, {0, 1})); // No rectangle.
        QVERIFY(!merged(kStack, {1}));
        QVERIFY(!merged(kStack, {1, 1}));
        QVERIFY(!split(kHalves, 2, true));
        QVERIFY(!split({{0, 0, 0.08, 1}}, 0, true)); // Too narrow.
    }

    static void movingALine() {
        const ZoneLine down = linesOf(kStack).constFirst();
        const Zones moved = withLineAt(kStack, down, 0.7, false).value_or(Zones());
        QCOMPARE(moved.value(0), QRectF(0, 0, 0.7, 1));
        QCOMPARE(moved.value(1).left(), 0.7);
        QCOMPARE(moved.value(2).right(), 1.0);
        const auto width = [&down](double to, bool snap) {
            return withLineAt(kStack, down, to, snap).value_or(Zones()).value(0).width();
        };
        QCOMPARE(width(0.745, true), 0.75);
        QCOMPARE(width(2, false), 0.95);
        QVERIFY(!withLineAt(kStack, {.vertical = true, .at = 0.2, .from = 0, .to = 1}, 0.3, false));
    }

    static void deletingALine() {
        const QList<ZoneLine> lines = linesOf(kStack);
        QCOMPARE(withoutLine(kStack, lines.at(1)), std::optional(kHalves));
        // The left zone gives its room to the two on the right.
        QCOMPARE(withoutLine(kStack, lines.at(0)),
                 std::optional(Zones{{0, 0, 1, 0.5}, {0, 0.5, 1, 0.5}}));
        QCOMPARE(withoutLine(kHalves, linesOf(kHalves).constFirst()),
                 std::optional(Zones{{0, 0, 1, 1}}));
    }

    static void windowsComeBackToTheirScreen() {
        using Spot = MonitorMemory::Spot;
        const Spot onA{.window = 1, .screen = u"A"_s, .place = {0, 0, 1, 1}};
        const Spot onB{.window = 2, .screen = u"B"_s, .place = {0, 0, 0.5, 1}};
        const Spot other{.window = 3, .screen = u"B"_s, .place = {0.5, 0, 0.5, 1}};
        const auto moved = [](Spot spot) {
            spot.screen = u"A"_s;
            return spot;
        };
        MonitorMemory memory;
        QVERIFY(memory.update({u"A"_s, u"B"_s}, {onA, onB, other}).isEmpty());
        QVERIFY(memory.update({u"A"_s}, {onA, moved(onB), moved(other)}).isEmpty());
        QVERIFY(memory.update({u"A"_s}, {onA, moved(onB), moved(other)}).isEmpty());
        memory.moved(3); // By the user.
        const auto back = memory.update({u"A"_s, u"B"_s}, {onA, moved(onB), moved(other)});
        QCOMPARE(back.size(), 1);
        QCOMPARE(back.constFirst().window, 2U);
        QCOMPARE(back.constFirst().place, onB.place);
        QVERIFY(memory.update({u"A"_s, u"B"_s}, {onA, onB, other}).isEmpty());
    }

    static void closedWindowsAreForgotten() {
        const MonitorMemory::Spot spot{.window = 2, .screen = u"B"_s, .place = {}};
        MonitorMemory memory;
        (void)memory.update({u"A"_s, u"B"_s}, {spot});
        QVERIFY(memory.update({u"A"_s}, {}).isEmpty());
        QVERIFY(memory.update({u"A"_s, u"B"_s}, {}).isEmpty());
    }

    static void rules() {
        const QList<AppRule> all =
            appRules(u"Firefox: place 2\n\nfiles : Desktop 3, place 1\nnothing\nx: place\n"_s);
        QCOMPARE(all, (QList<AppRule>{{.app = u"Firefox"_s, .place = 2, .desktop = 0},
                                      {.app = u"files"_s, .place = 1, .desktop = 3}}));
    }

    static void automaticTiles() {
        QCOMPARE(tiles(1), Zones{QRectF(0, 0, 1, 1)});
        QCOMPARE(tiles(2), kHalves);
        QCOMPARE(tiles(3), kStack);
        QCOMPARE(tiles(0).size(), 0);
        for (int count = 1; count < 40; ++count) {
            const Zones all = tiles(count);
            QCOMPARE(all.size(), count);
            QVERIFY(std::ranges::all_of(all, [](const QRectF& zone) { return zone.isValid(); }));
        }
    }
};

QTEST_APPLESS_MAIN(TestZones)
#include "test_zones.moc"
