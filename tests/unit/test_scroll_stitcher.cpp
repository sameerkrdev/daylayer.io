// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/capture/scroll_stitcher.h"

#include <QTest>

#include <algorithm>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

using daylayer::core::ScrollStitcher;
using Result = ScrollStitcher::Result;

namespace {

constexpr int kWidth = 320;
constexpr int kView = 240;
constexpr int kPage = 2000;

struct Picture {
    int height = 0;
    std::vector<std::uint8_t> bytes;

    explicit Picture(int rows)
        : height(rows), bytes(static_cast<std::size_t>(rows) * kWidth * 4, 255) {}

    void fill(int x, int y, int w, int h, std::uint8_t grey) {
        for (int row = y; row < y + h; ++row) {
            const auto at = (static_cast<std::ptrdiff_t>(row) * kWidth + x) * 4;
            std::fill_n(bytes.begin() + at, w * 4, grey);
        }
    }
    [[nodiscard]] bool hasRowsOf(const Picture& other, int from, int to) const {
        const auto at = static_cast<std::ptrdiff_t>(from) * kWidth * 4;
        const auto end = static_cast<std::ptrdiff_t>(to) * kWidth * 4;
        return std::equal(bytes.begin() + at, bytes.begin() + end, other.bytes.begin() + at);
    }
};

// Lines of made-up words on white.
Picture page() {
    Picture result(kPage);
    std::mt19937 random(7); // NOLINT(cert-msc32-c,cert-msc51-cpp): the same page each time.
    for (int line = 10; line + 10 < kPage; line += 18) {
        const int end = 60 + static_cast<int>(random() % 240);
        for (int x = 12; x < end;) {
            const int word = 4 + static_cast<int>(random() % 30);
            for (int row = 0; row < 10; ++row) {
                for (int i = x; i < std::min(x + word, end); ++i) {
                    if (random() % 3 == 0) {
                        result.fill(i, line + row, 1, 1, 40);
                    }
                }
            }
            x += word + 5;
        }
    }
    return result;
}

Picture viewOf(const Picture& from, int top) {
    Picture result(kView);
    std::copy_n(from.bytes.begin() + (static_cast<std::ptrdiff_t>(top) * kWidth * 4),
                result.bytes.size(), result.bytes.begin());
    return result;
}

Result add(ScrollStitcher& stitcher, const Picture& picture) {
    return stitcher.add(picture.bytes, kWidth, picture.height);
}

Picture resultOf(ScrollStitcher& stitcher) {
    Picture result(stitcher.height());
    std::ranges::copy(stitcher.bytes(), result.bytes.begin());
    return result;
}

} // namespace

class TestScrollStitcher : public QObject {
    Q_OBJECT

private slots:
    void joinsUnevenSteps() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        int top = 0;
        QCOMPARE(add(stitcher, viewOf(whole, top)), Result::Grown);
        for (const int step : {1, 3, 40, 40, 0, 97, 18, 150, 60}) {
            top += step;
            QCOMPARE(add(stitcher, viewOf(whole, top)), step > 0 ? Result::Grown : Result::Still);
        }
        QCOMPARE(stitcher.height(), top + kView);
        QVERIFY(resultOf(stitcher).hasRowsOf(whole, 0, top + kView));
    }
    // Soft edges make the rows next to the right one look alike too.
    void softEdgesJoinExactly() {
        Picture soft(kPage);
        std::mt19937 random(3); // NOLINT(cert-msc32-c,cert-msc51-cpp): the same page each time.
        for (int line = 10; line + 16 < kPage; line += 22) {
            const int width = 20 + static_cast<int>(random() % 280);
            for (int row = 0; row < 16; ++row) {
                const int dark = std::min(row, 15 - row) * 20;
                soft.fill(10, line + row, width, 1, static_cast<std::uint8_t>(255 - dark));
            }
        }
        ScrollStitcher stitcher;
        int top = 0;
        add(stitcher, viewOf(soft, top));
        for (const int step : {20, 21, 23, 22, 25, 23, 24, 60, 59, 58, 61, 3, 2, 1, 2}) {
            top += step;
            QCOMPARE(add(stitcher, viewOf(soft, top)), Result::Grown);
            QCOMPARE(stitcher.height(), top + kView);
        }
        QVERIFY(resultOf(stitcher).hasRowsOf(soft, 0, top + kView));
    }
    void scrollingBackAddsNothing() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        for (const int top : {100, 160, 220, 150, 110, 180}) {
            add(stitcher, viewOf(whole, top));
        }
        QCOMPARE(stitcher.height(), 120 + kView);
        QCOMPARE(add(stitcher, viewOf(whole, 260)), Result::Grown);
        QCOMPARE(stitcher.height(), 160 + kView);
        const Picture result = resultOf(stitcher);
        QVERIFY(std::equal(result.bytes.begin(), result.bytes.end(),
                           whole.bytes.begin() + (std::ptrdiff_t{100} * kWidth * 4)));
    }
    void tooFarIsLostAndFoundAgain() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        add(stitcher, viewOf(whole, 0));
        QCOMPARE(add(stitcher, viewOf(whole, 700)), Result::Lost);
        QCOMPARE(stitcher.height(), kView);
        QCOMPARE(add(stitcher, viewOf(whole, 90)), Result::Grown);
        QVERIFY(resultOf(stitcher).hasRowsOf(whole, 0, 90 + kView));
    }
    // A header, a sidebar, a round button and a bar at the bottom that stay where they are.
    void floatingThingsShowOnce() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        int top = 0;
        for (; top <= 900; top += 30) {
            Picture view = viewOf(whole, top);
            view.fill(0, 0, kWidth, 30, 90);
            view.fill(290, 30, 30, kView - 30, 200);
            view.fill(250, 190, 24, 24, 10);
            view.fill(0, kView - 16, kWidth, 16, 60);
            QCOMPARE(add(stitcher, view), Result::Grown);
        }
        top -= 30;
        QCOMPARE(stitcher.height(), top + kView);
        Picture expected = whole;
        expected.fill(290, 30, 30, kPage - 30, 200);
        // The header is at the top only and the rest in the last view only.
        QVERIFY(resultOf(stitcher).hasRowsOf(expected, 30, top + 190));
    }
    // The Stop bar lies over the area's bottom until the last picture.
    void lastPictureReplacesTheBar() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        for (const int top : {0, 50, 100}) {
            Picture view = viewOf(whole, top);
            view.fill(100, 200, 120, 30, 20);
            add(stitcher, view);
        }
        QCOMPARE(add(stitcher, viewOf(whole, 100)), Result::Still);
        QVERIFY(resultOf(stitcher).hasRowsOf(whole, 0, 100 + kView));
    }
    void changesInPlaceAreNoMovement() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        add(stitcher, viewOf(whole, 0));
        Picture cursor = viewOf(whole, 0);
        cursor.fill(310, 100, 1, 12, 0);
        QCOMPARE(add(stitcher, cursor), Result::Still);
        Picture blank(kView);
        ScrollStitcher empty;
        add(empty, blank);
        blank.fill(20, 20, 1, 12, 0);
        QCOMPARE(add(empty, blank), Result::Still);
    }
    void refusesOtherSizes() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        add(stitcher, viewOf(whole, 0));
        QCOMPARE(stitcher.add(whole.bytes, kWidth, kView + 1), Result::Lost);
        QCOMPARE(stitcher.add(std::span(whole.bytes).first(100), kWidth, kView), Result::Lost);
        QCOMPARE(stitcher.height(), kView);
    }
    void stopsWhenFull() {
        const Picture whole = page();
        ScrollStitcher stitcher;
        Result result = add(stitcher, viewOf(whole, 0));
        // Round and round: the page's end is followed by its start.
        Picture endless(kPage + kView);
        std::ranges::copy(whole.bytes, endless.bytes.begin());
        std::copy_n(whole.bytes.begin(), kView * kWidth * 4,
                    endless.bytes.begin() + (std::ptrdiff_t{kPage} * kWidth * 4));
        for (int top = 150; result != Result::Full && top < 40000; top += 150) {
            result = add(stitcher, viewOf(endless, top % kPage));
            QVERIFY(result == Result::Grown || result == Result::Full);
        }
        QCOMPARE(result, Result::Full);
        QCOMPARE(stitcher.height(), ScrollStitcher::kMaxHeight);
    }
};

QTEST_APPLESS_MAIN(TestScrollStitcher)
#include "test_scroll_stitcher.moc"
