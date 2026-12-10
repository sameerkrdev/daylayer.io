// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"

#include "bench_stats.h"
#include "palette.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSysInfo>
#include <QTextStream>
#include <QTimer>

#include <ctime>
#include <memory>
#include <utility>
#include <vector>

namespace daylayer::app {

namespace {

constexpr int kSettleMs = 500;
constexpr int kStepMs = 150;
constexpr int kIdleSampleMs = 5000;

double processCpuMs() {
    timespec ts{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (static_cast<double>(ts.tv_sec) * 1000.0) + (static_cast<double>(ts.tv_nsec) / 1.0e6);
}

QString mib(std::optional<long long> kb) {
    return kb ? QString::number(static_cast<double>(*kb) / 1024.0, 'f', 1) + QStringLiteral(" MiB")
              : QStringLiteral("unavailable");
}

QString ms(std::optional<double> value) {
    return value ? QString::number(*value, 'f', 1) + QStringLiteral(" ms")
                 : QStringLiteral("unavailable");
}

QString graphicsApiName(QSGRendererInterface::GraphicsApi api) {
    switch (api) {
    case QSGRendererInterface::Software:
        return QStringLiteral("software");
    case QSGRendererInterface::OpenGL:
        return QStringLiteral("OpenGL");
    case QSGRendererInterface::Vulkan:
        return QStringLiteral("Vulkan");
    default:
        return QStringLiteral("other (%1)").arg(static_cast<int>(api));
    }
}

struct State {
    Palette* palette = nullptr;
    int rounds = 0;
    double startupMs = 0;
    std::vector<double> latenciesMs; // first entry is the first show, not warm
};

void report(const State& state, double idleCpuPercent) {
    QFile smaps(QStringLiteral("/proc/self/smaps_rollup"));
    const QByteArray text = smaps.open(QIODevice::ReadOnly) ? smaps.readAll() : QByteArray();
    const std::vector<double> warm(state.latenciesMs.begin() + 1, state.latenciesMs.end());

    QTextStream out(stdout);
    out << "Daylayer M0 palette benchmark\n"
        << "Qt " << qVersion() << ", platform " << QGuiApplication::platformName() << ", "
        << QSysInfo::prettyProductName() << '\n'
        << "Graphics API: "
        << graphicsApiName(state.palette->window()->rendererInterface()->graphicsApi()) << '\n'
        << "Startup to palette built (from main): " << ms(state.startupMs) << '\n'
        << "First show to frame: " << ms(state.latenciesMs.front()) << '\n'
        << "Warm show to frame, " << warm.size() << " rounds: P50 " << ms(percentile(warm, 50))
        << ", P95 " << ms(percentile(warm, 95)) << ", max " << ms(percentile(warm, 100)) << '\n'
        << "Idle, palette hidden: RSS " << mib(smapsFieldKb(text, "Rss")) << ", PSS "
        << mib(smapsFieldKb(text, "Pss")) << ", CPU " << QString::number(idleCpuPercent, 'f', 2)
        << " % over " << kIdleSampleMs / 1000 << " s\n";
}

void measureIdle(const std::shared_ptr<State>& state) {
    QTimer::singleShot(kSettleMs, [state] {
        const double cpuStart = processCpuMs();
        auto wall = std::make_shared<QElapsedTimer>();
        wall->start();
        QTimer::singleShot(kIdleSampleMs, [state, cpuStart, wall] {
            const double cpuMs = processCpuMs() - cpuStart;
            report(*state, 100.0 * cpuMs / static_cast<double>(wall->elapsed()));
            QCoreApplication::exit(0);
        });
    });
}

} // namespace

void startBenchmark(Palette& palette, int rounds, double startupMs) {
    auto state = std::make_shared<State>();
    state->palette = &palette;
    state->rounds = rounds;
    state->startupMs = startupMs;

    QObject::connect(&palette, &Palette::shown, &palette,
                     [state](std::chrono::nanoseconds latency) {
                         state->latenciesMs.push_back(static_cast<double>(latency.count()) / 1.0e6);
                         QTimer::singleShot(kStepMs, [state] {
                             state->palette->hide();
                             if (std::cmp_greater(state->latenciesMs.size(), state->rounds)) {
                                 measureIdle(state);
                                 return;
                             }
                             QTimer::singleShot(kStepMs, [state] { state->palette->show({}); });
                         });
                     });
    QTimer::singleShot(kSettleMs, [state] { state->palette->show({}); });
}

} // namespace daylayer::app
