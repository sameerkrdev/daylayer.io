// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/capture/crop.h"

#include <QTest>

using daylayer::core::PixelRect;
using daylayer::core::toFramePixels;

namespace {
bool same(const PixelRect& a, const PixelRect& b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
} // namespace

class TestCrop : public QObject {
    Q_OBJECT

private slots:
    void identityAtScaleOne() {
        QVERIFY(same(toFramePixels({10, 20, 300, 200}, 1920, 1080, 1920, 1080, false),
                     {10, 20, 300, 200}));
    }
    void scalesLogicalToPhysical() {
        // 200% scale: a 1280x720 logical monitor delivers 2560x1440 frames.
        QVERIFY(same(toFramePixels({100, 50, 640, 360}, 1280, 720, 2560, 1440, false),
                     {200, 100, 1280, 720}));
    }
    void fractionalScaleRounds() {
        // 125%: 1536x864 logical, 1920x1080 frames.
        QVERIFY(
            same(toFramePixels({1, 1, 101, 51}, 1536, 864, 1920, 1080, false), {1, 1, 127, 64}));
    }
    void evenSizesForVideo() {
        QVERIFY(
            same(toFramePixels({0, 0, 301, 201}, 1920, 1080, 1920, 1080, true), {0, 0, 300, 200}));
    }
    void clampsToFrame() {
        QVERIFY(same(toFramePixels({-50, -50, 100, 100}, 1920, 1080, 1920, 1080, false),
                     {0, 0, 50, 50}));
        QVERIFY(same(toFramePixels({1900, 1000, 100, 100}, 1920, 1080, 1920, 1080, false),
                     {1900, 1000, 20, 80}));
    }
    void emptyWhenOutsideOrDegenerate() {
        QVERIFY(toFramePixels({2000, 0, 10, 10}, 1920, 1080, 1920, 1080, false).isEmpty());
        QVERIFY(toFramePixels({0, 0, 1, 1}, 1920, 1080, 1920, 1080, true).isEmpty());
        QVERIFY(toFramePixels({0, 0, 10, 10}, 0, 1080, 1920, 1080, false).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestCrop)
#include "test_crop.moc"
