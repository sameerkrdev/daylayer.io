// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/window/tiling.h"

#include <QTest>

using daylayer::core::isHalf;
using daylayer::core::movedFrame;
using daylayer::core::resizedFrame;
using daylayer::core::twoNumbers;
using daylayer::core::windowFrame;
using daylayer::core::windowPart;
using daylayer::core::zoneFrame;

using namespace Qt::StringLiterals;

namespace {

// A 1920×1080 screen with a 40 pixel top bar.
const QRect kArea(0, 40, 1920, 1040);
const QRect kWindow(300, 200, 800, 600);

QRect place(const QString& what, const QRect& frame = kWindow, int gap = 0, bool cycle = true) {
    return windowFrame(what, frame, kArea, gap, cycle).value_or(QRect());
}

} // namespace

class TestTiling : public QObject {
    Q_OBJECT

private slots:
    static void halvesAndQuarters() {
        QCOMPARE(place(u"left"_s), QRect(0, 40, 960, 1040));
        QCOMPARE(place(u"right"_s), QRect(960, 40, 960, 1040));
        QCOMPARE(place(u"bottom"_s), QRect(0, 560, 1920, 520));
        QCOMPARE(place(u"top-right"_s), QRect(960, 40, 960, 520));
    }

    static void thirdsFourthsAndSixths() {
        QCOMPARE(place(u"center-third"_s), QRect(640, 40, 640, 1040));
        QCOMPARE(place(u"right-two-thirds"_s), QRect(640, 40, 1280, 1040));
        QCOMPARE(place(u"second-fourth"_s), QRect(480, 40, 480, 1040));
        QCOMPARE(place(u"right-three-fourths"_s), QRect(480, 40, 1440, 1040));
        QCOMPARE(place(u"bottom-center-sixth"_s), QRect(640, 560, 640, 520));
        QCOMPARE(place(u"reasonable"_s), QRect(384, 248, 1152, 624));
        QCOMPARE(place(u"center-half"_s), QRect(480, 40, 960, 1040));
        QCOMPARE(place(u"almost-maximize"_s), QRect(96, 92, 1728, 936));
        QCOMPARE(place(u"bottom-two-thirds"_s), QRect(0, 387, 1920, 693));
    }

    // Running a half again makes it two thirds, then one third, then a half again.
    static void halvesCycle() {
        const QRect half = place(u"left"_s);
        const QRect twoThirds = place(u"left"_s, half);
        QCOMPARE(twoThirds, QRect(0, 40, 1280, 1040));
        const QRect third = place(u"left"_s, twoThirds);
        QCOMPARE(third, QRect(0, 40, 640, 1040));
        QCOMPARE(place(u"left"_s, third), half);
        // A terminal a few pixels short of the half still counts as filling it.
        QCOMPARE(place(u"left"_s, half.adjusted(0, 0, -9, -7)), twoThirds);
        // Without cycling, it stays a half.
        QCOMPARE(place(u"left"_s, half, 0, false), half);
        QCOMPARE(place(u"right"_s, place(u"right"_s)), QRect(640, 40, 1280, 1040));
    }

    // The gap goes around the screen's edges and, split in two, between windows.
    static void gaps() {
        const QRect left = place(u"left"_s, kWindow, 10);
        const QRect right = place(u"right"_s, kWindow, 10);
        QCOMPARE(left, QRect(10, 50, 945, 1020));
        QCOMPARE(right.x() - (left.x() + left.width()), 10);
        QCOMPARE(right.x() + right.width(), 1910);
        QCOMPARE(place(u"left"_s, left, 10), QRect(10, 50, 1265, 1020));
        const QRect first = place(u"first-fourth"_s, kWindow, 9);
        const QRect second = place(u"second-fourth"_s, kWindow, 9);
        QCOMPARE(second.x() - (first.x() + first.width()), 9);
    }

    // As zoneRect() in the companion's tiling.js, which was checked in a running GNOME Shell.
    static void zonesAndGapsAtTheEdges() {
        const QRect area(0, 32, 1600, 868);
        QCOMPARE(zoneFrame({0, 0, 0.5, 1}, area, 8, 8), QRect(8, 40, 788, 852));
        QCOMPARE(zoneFrame({0.5, 0.5, 0.5, 0.5}, area, 8, 8), QRect(804, 470, 788, 422));
        QCOMPARE(zoneFrame({0, 0, 0.5, 1}, area, 8, 0), QRect(0, 32, 796, 868));
        QCOMPARE(windowFrame(u"left"_s, kWindow, area, 8, false, 0), QRect(0, 32, 796, 868));
        QCOMPARE(windowFrame(u"move-left"_s, kWindow, area, 8, false, 0), QRect(0, 200, 800, 600));
        // A gap of its own at the edges.
        QCOMPARE(windowFrame(u"left"_s, kWindow, area, 8, false, 20), QRect(20, 52, 776, 828));
    }

    static void largerAndSmaller() {
        QCOMPARE(place(u"larger"_s), QRect(204, 148, 992, 704));
        QCOMPARE(place(u"smaller"_s), QRect(396, 252, 608, 496));
        QCOMPARE(place(u"larger"_s, kArea), kArea);
        QCOMPARE(place(u"smaller"_s, {0, 40, 384, 208}), QRect(0, 40, 384, 208));
        QCOMPARE(place(u"center-two-thirds"_s), QRect(320, 40, 1280, 1040));
    }

    static void keepingTheSize() {
        QCOMPARE(place(u"maximize-height"_s), QRect(300, 40, 800, 1040));
        QCOMPARE(place(u"maximize-width"_s), QRect(0, 200, 1920, 600));
        QCOMPARE(place(u"move-left"_s), QRect(0, 200, 800, 600));
        QCOMPARE(place(u"move-right"_s), QRect(1120, 200, 800, 600));
        QCOMPARE(place(u"move-up"_s), QRect(300, 40, 800, 600));
        QCOMPARE(place(u"move-down"_s), QRect(300, 480, 800, 600));
        QCOMPARE(place(u"move-center"_s), QRect(560, 260, 800, 600));
        QCOMPARE(place(u"move-right"_s, kWindow, 8), QRect(1112, 200, 800, 600));
    }

    static void partsForPictures() {
        QCOMPARE(windowPart(u"right"_s), QRectF(0.5, 0, 0.5, 1));
        QCOMPARE(windowPart(u"top-right"_s), QRectF(0.5, 0, 0.5, 0.5));
        QVERIFY(!windowPart(u"larger"_s));
        QVERIFY(isHalf(u"top"_s));
        QVERIFY(!isHalf(u"center-half"_s));
    }

    static void unknownName() { QVERIFY(!windowFrame(u"sideways"_s, kWindow, kArea, 0, true)); }

    static void exactSizeAndPlace() {
        QCOMPARE(resizedFrame(kWindow, kArea, {1280, 720}), QRect(300, 200, 1280, 720));
        // Too far right: moved back onto the screen.
        QCOMPARE(resizedFrame(QRect(1500, 900, 300, 100), kArea, {1000, 500}),
                 QRect(920, 580, 1000, 500));
        QCOMPARE(resizedFrame(kWindow, kArea, {5000, 5000}), kArea);
        QCOMPARE(movedFrame(kWindow, kArea, {100, 50}), QRect(100, 90, 800, 600));
        QCOMPARE(movedFrame(kWindow, kArea, {3000, 3000}), QRect(1120, 480, 800, 600));
    }

    static void numbers() {
        QCOMPARE(twoNumbers(u"1280x720"_s), QPoint(1280, 720));
        QCOMPARE(twoNumbers(u" 1280 × 720 "_s), QPoint(1280, 720));
        QCOMPARE(twoNumbers(u"100, 50"_s), QPoint(100, 50));
        QCOMPARE(twoNumbers(u"100 50"_s), QPoint(100, 50));
        QVERIFY(!twoNumbers(u"1280"_s));
        QVERIFY(!twoNumbers(u"-5 10"_s));
        QVERIFY(!twoNumbers(u"wide"_s));
    }
};

QTEST_GUILESS_MAIN(TestTiling)
#include "test_tiling.moc"
