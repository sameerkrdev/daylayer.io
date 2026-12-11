// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/capture/audio_mixer.h"
#include "core/capture/earlier.h"
#include "core/capture/record_clock.h"
#include "core/capture/webcam.h"

#include <QTest>

#include <algorithm>
#include <cstdint>
#include <vector>

using daylayer::core::AudioMixer;
using daylayer::core::Earlier;
using daylayer::core::layerRect;
using daylayer::core::PixelRect;
using daylayer::core::RecordClock;
using daylayer::core::roundedCoverage;
using daylayer::core::webcamRect;

namespace {

// `count` stereo samples, all `value`.
std::vector<float> sound(int count, float value) {
    return std::vector<float>(static_cast<std::size_t>(count) * AudioMixer::kChannels, value);
}

std::vector<float> take(AudioMixer& mixer, int count) {
    std::vector<float> out = sound(count, -9);
    mixer.take(out);
    return out;
}

} // namespace

class TestRecording : public QObject {
    Q_OBJECT

private slots:
    // NOLINTBEGIN(readability-convert-member-functions-to-static): Qt Test needs slots.
    void goesBackAtLeastASecond() {
        constexpr std::int64_t kMs = 1000;
        Earlier<std::int64_t> earlier;
        QVERIFY(earlier.goBack() == nullptr);
        for (std::int64_t ms = 0; ms <= 5000; ms += 10) {
            earlier.keep(ms * kMs, ms);
        }
        const std::int64_t* before = earlier.goBack();
        QVERIFY(before != nullptr);
        QVERIFY(*before <= 4000 && *before >= 3000);
        // What came after it is gone, also once there is something new.
        earlier.keep(9000 * kMs, 9000);
        QCOMPARE(*earlier.goBack(), 4000);
    }

    void goesBackToTheFirst() {
        Earlier<int> earlier;
        earlier.keep(0, 1);
        earlier.keep(600000, 2);
        QCOMPARE(*earlier.goBack(), 1);
    }

    void clockLeavesOutPauses() {
        RecordClock clock;
        QVERIFY(!clock.placeOf(50));
        QCOMPARE(clock.length(50), 0);
        clock.pause(60); // Not started: nothing to pause.
        QVERIFY(!clock.isPaused());
        clock.start(100);
        QCOMPARE(clock.placeOf(100).value_or(-1), 0);
        QVERIFY(!clock.placeOf(99));
    }
    void clockIsShorterByPauses() {
        RecordClock clock;
        clock.start(100);
        clock.pause(150);
        clock.pause(160); // Already paused.
        QCOMPARE(clock.length(999), 50);
        QVERIFY(!clock.placeOf(170));
        clock.resume(200);
        QVERIFY(!clock.placeOf(180)); // It happened during the pause.
        QCOMPARE(clock.placeOf(200).value_or(-1), 50);
        QCOMPARE(clock.length(230), 80);
        clock.resume(300); // Not paused.
        QCOMPARE(clock.length(300), 150);
    }

    void mixerAddsSources() {
        AudioMixer mixer;
        mixer.add(0, 0, sound(10, 0.25F));
        mixer.add(1, 0, sound(10, 0.5F));
        QCOMPARE(take(mixer, 10), sound(10, 0.75F));
        QCOMPARE(mixer.taken(), 10);
        mixer.add(0, 10, sound(1, 0.9F));
        mixer.add(1, 10, sound(1, 0.9F));
        QCOMPARE(take(mixer, 1), sound(1, 1)); // Never louder than the loudest.
    }

    void mixerFillsGapsWithSilence() {
        AudioMixer mixer;
        QCOMPARE(take(mixer, 4), sound(4, 0)); // No source yet.
        mixer.add(0, AudioMixer::kRate, sound(2, 0.5F));
        take(mixer, AudioMixer::kRate - 5);
        const std::vector<float> end = take(mixer, 3);
        QCOMPARE(end.at(0), 0);   // Before the sound,
        QCOMPARE(end.at(2), 0.5); // the sound,
        QCOMPARE(end.at(4), 0.5);
        QCOMPARE(take(mixer, 1), sound(1, 0)); // and after it.
    }

    void mixerIgnoresJitterAndLateSound() {
        AudioMixer mixer;
        mixer.add(0, 100, sound(100, 0.5F));
        mixer.add(0, 220, sound(100, 0.25F)); // 20 late: it follows the first at once.
        take(mixer, 100);
        QCOMPARE(take(mixer, 100), sound(100, 0.5F));
        QCOMPARE(take(mixer, 100), sound(100, 0.25F));
        mixer.add(1, 250, sound(100, 0.5F)); // The first 50 are too late.
        QCOMPARE(take(mixer, 50), sound(50, 0.5F));
        QCOMPARE(take(mixer, 1), sound(1, 0));
    }

    void webcamStaysInside_data() {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("height");
        QTest::addColumn<double>("part");
        QTest::addColumn<bool>("circle");
        QTest::newRow("full HD") << 1920 << 1080 << 0.25 << false;
        QTest::newRow("as large as it gets") << 1920 << 1080 << 1.0 << true;
        QTest::newRow("larger than the recording") << 1920 << 1080 << 3.0 << false;
        QTest::newRow("wide and low") << 2000 << 60 << 0.5 << false;
        QTest::newRow("narrow and high") << 60 << 2000 << 0.5 << true;
        QTest::newRow("tiny") << 4 << 4 << 0.1 << false;
    }
    void webcamStaysInside() {
        QFETCH(const int, width);
        QFETCH(const int, height);
        QFETCH(const double, part);
        QFETCH(const bool, circle);
        for (const double at : {-1.0, 0.0, 0.5, 1.0, 2.0}) {
            const PixelRect r = webcamRect(
                width, height,
                {.x = at, .y = at, .width = part, .height = part * 9 / 16, .circle = circle});
            QVERIFY(!r.isEmpty());
            QVERIFY(r.x >= 0 && r.y >= 0 && r.x + r.width <= width && r.y + r.height <= height);
        }
    }

    void webcamGoesWhereItIsPut() {
        const PixelRect corner = webcamRect(1920, 1080, {.x = 1, .y = 0});
        QCOMPARE(corner.width, 480);
        QCOMPARE(corner.height, 270);
        QCOMPARE(corner.x, 1920 - 480 - 32);
        QCOMPARE(corner.y, 32);
        QVERIFY(webcamRect(0, 0, {}).isEmpty());
    }
    void webcamKeepsItsShape() {
        const PixelRect circle = webcamRect(1920, 1080, {.circle = true});
        QCOMPARE(circle.width, 270);
        QCOMPARE(circle.height, 270);
        const PixelRect tall = webcamRect(1920, 1080, {.width = 0.1, .height = 0.2});
        QCOMPARE(tall.width, 192);
        QCOMPARE(tall.height, 384);
        // Too wide: smaller, with the same shape.
        const PixelRect wide = webcamRect(1920, 1080, {.width = 2, .height = 0.5});
        QCOMPARE(wide.width, 1856);
        QCOMPARE(wide.height, 464);
    }

    void layersGoWhereTheyArePut() {
        const PixelRect logo =
            layerRect(1920, 1080, {.x = 0.5, .y = 0.5, .width = 0.1, .height = 0.05});
        QCOMPARE(logo.x, 960);
        QCOMPARE(logo.y, 540);
        QCOMPARE(logo.width, 192);
        QCOMPARE(logo.height, 96);
        QCOMPARE(layerRect(100, 100, {}).width, 1);
    }

    void roundedCornersAreCutOff() {
        QCOMPARE(roundedCoverage(0, 0, 100, 100, 0), 1.0);
        QCOMPARE(roundedCoverage(0, 0, 100, 100, 50), 0.0);
        QCOMPARE(roundedCoverage(50, 50, 100, 100, 50), 1.0);
        const double edge = roundedCoverage(15, 14, 100, 100, 50);
        QVERIFY(edge > 0 && edge < 1);
    }
    void shadowIsCutOff() {
        constexpr int kWidth = 10;
        constexpr int kHeight = 8;
        constexpr std::size_t kStride = 48; // With padding.
        std::vector<std::uint8_t> pixels(kStride * kHeight, 40);
        for (std::size_t y = 2; y < 7; ++y) {
            for (std::size_t x = 1; x < 9; ++x) {
                pixels.at((y * kStride) + (x * 4) + 3) = 255;
            }
        }
        const PixelRect whole{.x = 0, .y = 0, .width = kWidth, .height = kHeight};
        const PixelRect part = daylayer::core::opaquePart(pixels, kStride, whole, true);
        QCOMPARE(part.x, 1);
        QCOMPARE(part.y, 2);
        QCOMPARE(part.width, 8);
        QCOMPARE(part.height, 4); // Five rows, made even.
        // Nothing opaque: all of it.
        std::ranges::fill(pixels, std::uint8_t{0});
        QCOMPARE(daylayer::core::opaquePart(pixels, kStride, whole, true).width, kWidth);
    }
    // NOLINTEND(readability-convert-member-functions-to-static)
};

QTEST_GUILESS_MAIN(TestRecording)
#include "test_recording.moc"
