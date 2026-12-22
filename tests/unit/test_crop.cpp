// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/capture/crop.h"
#include "core/capture/measure.h"

#include <QTest>

#include <cstdint>
#include <vector>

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
    void rulerStopsWhereTheColourChanges() {
        // 6 x 4 pixels, all 100 but for a line of 200 at x = 4 and a slightly different y = 0.
        constexpr int kWidth = 6;
        constexpr int kHeight = 4;
        std::vector<std::uint8_t> pixels(std::size_t{kWidth} * kHeight * 4, 100);
        for (std::size_t y = 0; y < kHeight; ++y) {
            pixels[(((y * kWidth) + 4) * 4) + 1] = 200;
        }
        for (std::size_t x = 0; x < 4; ++x) {
            pixels[x * 4] = 110;
        }
        const auto space = [&pixels](int x, int y, int tolerance) {
            return daylayer::core::spaceAround(pixels, std::size_t{kWidth} * 4, kWidth, kHeight, x,
                                               y, tolerance);
        };
        QVERIFY(same(space(1, 2, 5), {0, 1, 4, 3}));
        QVERIFY(same(space(1, 2, 20), {0, 0, 4, 4}));
        QVERIFY(same(space(5, 3, 0), {5, 0, 1, 4}));
        QVERIFY(space(6, 0, 0).isEmpty());
    }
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
