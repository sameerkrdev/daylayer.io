// SPDX-License-Identifier: GPL-3.0-or-later
#include "readings.h"

#include "launcher/launch.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kSoonest = 900ms;
constexpr double kMilli = 1000;
constexpr double kMicro = 1e6;

QString tr(const char* text) {
    return QCoreApplication::translate("daylayer::app::Readings", text);
}

QString line(const QString& path) {
    return QString::fromUtf8(Readings::fileText(path)).trimmed();
}

std::optional<double> number(const QString& path) {
    bool ok = false;
    const double value = line(path).toDouble(&ok);
    return ok ? std::optional(value) : std::nullopt;
}

std::optional<double> scaled(const QString& path, double by) {
    const std::optional<double> value = number(path);
    return value ? std::optional(*value / by) : std::nullopt;
}

QStringList folders(const QString& path) {
    return QDir(path).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
}

// Whole disks, without the ones that are only in memory or another disk's other face.
bool isDisk(const QString& name) {
    static constexpr std::array<QLatin1StringView, 5> kOthers{"loop"_L1, "ram"_L1, "zram"_L1,
                                                              "dm-"_L1, "md"_L1};
    return QFileInfo::exists(u"/sys/block/"_s + name) &&
           std::ranges::none_of(
               kOthers, [&name](QLatin1StringView start) { return name.startsWith(start); });
}

// Whether it is a network card, not something a program made.
bool isCard(const QString& name) {
    return QFileInfo::exists(u"/sys/class/net/"_s + name + u"/device"_s);
}

template <typename Wanted>
QList<Readings::Rate> ratesOf(const QList<core::Counts>& before, const QList<core::Counts>& now,
                              double seconds, const Wanted& wanted) {
    QList<Readings::Rate> result;
    for (const core::Counts& counts : now) {
        if (!wanted(counts.name)) {
            continue;
        }
        const auto old = std::ranges::find(before, counts.name, &core::Counts::name);
        const bool known = old != before.cend();
        result.append({.name = counts.name,
                       .in = known ? core::perSecond(old->in, counts.in, seconds) : 0,
                       .out = known ? core::perSecond(old->out, counts.out, seconds) : 0});
    }
    return result;
}

template <typename Counted>
Readings::Rate sumOf(const QList<Readings::Rate>& rates, const Counted& counted) {
    Readings::Rate all;
    for (const Readings::Rate& rate : rates) {
        if (counted(rate.name)) {
            all.in += rate.in;
            all.out += rate.out;
        }
    }
    return all;
}

QString degrees(double value) {
    return u"%1 °C"_s.arg(qRound(value));
}

// "nvme: Composite" and so on, from the folders in /sys/class/hwmon.
QList<Readings::Sensor> readSensors() {
    const QString root = u"/sys/class/hwmon/"_s;
    QList<Readings::Sensor> result;
    const QStringList chips = folders(root);
    for (const QString& chip : chips) {
        const QString folder = root + chip + u'/';
        const QString name = line(folder + u"name"_s);
        const QStringList files =
            QDir(folder).entryList({u"temp*_input"_s, u"fan*_input"_s}, QDir::Files | QDir::System);
        for (const QString& file : files) {
            const std::optional<double> value = number(folder + file);
            const QString label = line(folder + file.chopped(5) + u"label"_s);
            const bool fan = file.startsWith(u"fan");
            if (!value || (!fan && *value <= 0)) {
                continue; // A sensor that is asleep or not there.
            }
            QString shown = name;
            if (!label.isEmpty()) {
                shown += u": "_s + label;
            } else if (files.size() > 1) {
                shown += u' ' + file.chopped(6);
            }
            result.append({.name = shown,
                           .value = fan ? tr("%1 turns a minute").arg(qRound(*value))
                                        : degrees(*value / kMilli)});
        }
    }
    return result;
}

QList<core::Battery> readBatteries() {
    const QString root = u"/sys/class/power_supply/"_s;
    QList<core::Battery> result;
    const QStringList supplies = folders(root);
    for (const QString& supply : supplies) {
        if (const auto battery =
                core::batteryIn(Readings::fileText(root + supply + u"/uevent"_s))) {
            result.append(*battery);
        }
    }
    return result;
}

QString driverOf(const QString& device) {
    return QFileInfo(QFile::symLinkTarget(device + u"driver"_s)).fileName();
}

// Reading from a card that sleeps to save power would wake it.
bool isAwake(const QString& device) {
    const QString state = line(device + u"power/runtime_status"_s);
    return state.isEmpty() || state == u"active" || state == u"unsupported";
}

QStringList graphicsCards() {
    QStringList cards =
        QDir(u"/sys/class/drm"_s).entryList({u"card?"_s, u"card??"_s}, QDir::Dirs | QDir::System);
    std::ranges::transform(cards, cards.begin(), [](const QString& card) -> QString {
        return u"/sys/class/drm/"_s + card + u"/device/"_s;
    });
    return cards;
}

core::Graphics amdCard(const QString& device) {
    core::Graphics card{
        .name = u"AMD Radeon"_s, .busy = {}, .temperature = {}, .watts = {}, .clock = {}};
    card.busy = scaled(device + u"gpu_busy_percent"_s, 100);
    card.memoryUsed = static_cast<qint64>(number(device + u"mem_info_vram_used"_s).value_or(0));
    card.memoryTotal = static_cast<qint64>(number(device + u"mem_info_vram_total"_s).value_or(0));
    const QStringList chips = folders(device + u"hwmon"_s);
    if (!chips.isEmpty()) {
        const QString chip = device + u"hwmon/"_s + chips.constFirst() + u'/';
        card.temperature = scaled(chip + u"temp1_input"_s, kMilli);
        card.watts = scaled(chip + u"power1_average"_s, kMicro);
        card.clock = scaled(chip + u"freq1_input"_s, kMicro);
    }
    return card;
}

core::Graphics intelCard(const QString& device) {
    core::Graphics card{
        .name = u"Intel"_s, .busy = {}, .temperature = {}, .watts = {}, .clock = {}};
    // How busy it is only root may ask; its speed anybody.
    const QString drm = device + u"drm/"_s;
    const QStringList names = folders(drm);
    for (const QString& name : names) {
        for (const QString& file : {u"/gt/gt0/rps_act_freq_mhz"_s, u"/gt_act_freq_mhz"_s}) {
            if (!card.clock) {
                card.clock = number(drm + name + file);
            }
        }
    }
    return card;
}

} // namespace

QByteArray Readings::fileText(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString Readings::sizeText(double bytes) {
    return QLocale().formattedDataSize(static_cast<qint64>(bytes), 1);
}

qint64 Readings::uptime() {
    return static_cast<qint64>(line(u"/proc/uptime"_s).section(u' ', 0, 0).toDouble());
}

const Readings::Now& Readings::read(bool all) {
    if (!m_age.isValid() || m_age.durationElapsed() >= kSoonest) {
        const double seconds = m_age.isValid() ? static_cast<double>(m_age.elapsed()) / kMilli : 0;
        m_age.start();
        const QList<core::CpuTimes> times = core::cpuTimes(fileText(u"/proc/stat"_s));
        m_now.cores.clear();
        for (qsizetype i = 0; i < times.size(); ++i) {
            // The first time, since the computer started: the only thing known then.
            const double busy = core::busyShare(m_times.value(i), times.at(i));
            if (i == 0) {
                m_now.processor = busy;
            } else {
                m_now.cores.append(busy);
            }
        }
        m_times = times;
        m_now.memory = core::memoryIn(fileText(u"/proc/meminfo"_s));
        const auto disks = core::diskCounts(fileText(u"/proc/diskstats"_s));
        m_now.disks = ratesOf(m_disks, disks, seconds, isDisk);
        m_disks = disks;
        m_now.disk = sumOf(m_now.disks, [](const QString&) { return true; });
        const auto networks = core::networkCounts(fileText(u"/proc/net/dev"_s));
        m_now.networks =
            ratesOf(m_networks, networks, seconds, [](const QString&) { return true; });
        m_networks = networks;
        m_now.network = sumOf(m_now.networks, isCard);
        m_now.temperature = processorTemperature();
    }
    if (all && (!m_details.isValid() || m_details.durationElapsed() >= kSoonest)) {
        m_details.start();
        readDetails();
    }
    return m_now;
}

void Readings::readDetails() {
    m_now.clocks.clear();
    for (qsizetype i = 0; i < m_now.cores.size(); ++i) {
        const auto clock =
            scaled(u"/sys/devices/system/cpu/cpu%1/cpufreq/scaling_cur_freq"_s.arg(i), kMilli);
        m_now.clocks.append(clock.value_or(0));
    }
    m_now.pressure = core::pressureIn(fileText(u"/proc/pressure/memory"_s));
    m_now.batteries = readBatteries();
    m_now.sensors = readSensors();
    m_now.graphics = readGraphics();
    m_now.load = line(u"/proc/loadavg"_s).section(u' ', 0, 2);
    m_now.uptime = uptime();
}

// Its own sensor, as the processors' drivers name it, or else the board's first.
std::optional<double> Readings::processorTemperature() {
    if (!m_looked) {
        m_looked = true;
        const QString root = u"/sys/class/hwmon/"_s;
        const QStringList chips = folders(root);
        for (const QString& chip : chips) {
            static const QSet<QString> names{u"k10temp"_s, u"zenpower"_s, u"coretemp"_s,
                                             u"cpu_thermal"_s};
            if (names.contains(line(root + chip + u"/name"_s))) {
                m_temperature = root + chip + u"/temp1_input"_s;
            }
        }
        if (m_temperature.isEmpty()) {
            m_temperature = u"/sys/class/thermal/thermal_zone0/temp"_s;
        }
    }
    const std::optional<double> value = scaled(m_temperature, kMilli);
    if (!value && m_temperature.contains(u"hwmon")) {
        m_looked = false; // Its number changes when its driver is loaded again.
        m_temperature.clear();
    }
    return value;
}

QList<core::Graphics> Readings::readGraphics() const {
    QList<core::Graphics> result;
    const QStringList cards = graphicsCards();
    for (const QString& device : cards) {
        const QString driver = driverOf(device);
        if (driver == u"nvidia") {
            continue; // Below.
        }
        if (!isAwake(device)) {
            result.append({.name = tr("%1 card, asleep to save power").arg(driver),
                           .busy = {},
                           .temperature = {},
                           .watts = {},
                           .clock = {}});
        } else if (driver == u"amdgpu") {
            result.append(amdCard(device));
        } else if (driver == u"i915" || driver == u"xe") {
            result.append(intelCard(device));
        }
    }
    return result + m_nvidia;
}

void Readings::readNvidia() {
    if (m_asking) {
        return;
    }
    const QStringList cards = graphicsCards();
    const auto card = std::ranges::find(cards, u"nvidia"_s, driverOf);
    if (card == cards.cend()) {
        return;
    }
    const auto show = [this](const QString& name) {
        m_nvidia = {{.name = name, .busy = {}, .temperature = {}, .watts = {}, .clock = {}}};
        emit nvidiaRead();
    };
    if (!isAwake(*card)) {
        show(tr("NVIDIA card, asleep to save power"));
        return;
    }
    const QString program = QStandardPaths::findExecutable(u"nvidia-smi"_s);
    if (program.isEmpty()) {
        show(tr("NVIDIA card: its numbers need the program nvidia-smi, which comes with its "
                "driver"));
        return;
    }
    m_asking = true;
    launch::run({.command = {program,
                             u"--query-gpu=name,utilization.gpu,memory.used,memory.total,"
                             "temperature.gpu,power.draw,clocks.gr"_s,
                             u"--format=csv,noheader,nounits"_s},
                 .input = {},
                 .directory = {},
                 .limit = 10s},
                this, [this, show](const QString& text, bool ok) {
                    m_asking = false;
                    if (!ok) {
                        show(tr("NVIDIA card: nvidia-smi did not answer"));
                        return;
                    }
                    m_nvidia = core::nvidiaIn(text);
                    emit nvidiaRead();
                });
}

} // namespace daylayer::app
