// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/capture/frame.h"

#include <QTest>

using daylayer::core::FrameLayout;
using daylayer::core::layoutFrame;

namespace {
bool same(const FrameLayout& f, int width, int height, int x, int y) {
    return f.width == width && f.height == height && f.picture.x == x && f.picture.y == y;
}
} // namespace

class TestFrame : public QObject {
    Q_OBJECT

private slots:
    void noPaddingNoRatioIsThePicture() {
        QVERIFY(same(layoutFrame(800, 600, 0, 0, 0), 800, 600, 0, 0));
    }
    void paddingIsAShareOfTheLongerSide() {
        // 10% of 800 is 80 on every side.
        QVERIFY(same(layoutFrame(800, 600, 10, 0, 0), 960, 760, 80, 80));
    }
    void ratioGrowsTheShorterDirection() {
        // 960x760 padded, made 16:9: the width grows to ceil(760 * 16 / 9) = 1352.
        const FrameLayout f = layoutFrame(800, 600, 10, 16, 9);
        QVERIFY(same(f, 1352, 760, 276, 80));
        // Square from a wide picture: the height grows.
        QVERIFY(same(layoutFrame(1000, 500, 0, 1, 1), 1000, 1000, 0, 250));
    }
    void ratioAlreadyMetChangesNothing() {
        QVERIFY(same(layoutFrame(1600, 900, 0, 16, 9), 1600, 900, 0, 0));
    }
    void emptyPictureGivesEmptyLayout() {
        QCOMPARE(layoutFrame(0, 600, 10, 1, 1).width, 0);
        QCOMPARE(layoutFrame(800, -1, 10, 1, 1).height, 0);
    }
    void paddingIsClamped() { QVERIFY(same(layoutFrame(100, 100, -5, 0, 0), 100, 100, 0, 0)); }
};

QTEST_APPLESS_MAIN(TestFrame)
#include "test_frame.moc"
