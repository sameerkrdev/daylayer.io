// SPDX-License-Identifier: GPL-3.0-or-later
#include "monitor.h"

#include "app_identity.h"
#include "launcher/companion.h"
#include "launcher/launch.h"
#include "preferences.h"

#include <QDateTime>
#include <QNetworkInterface>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QStorageInfo>
#include <QSysInfo>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kFront = 1000; // Milliseconds between two readings.
constexpr int kBehind = 2000;
constexpr int kBar = 3000;
constexpr int kUnseen = 15'000;
constexpr int kLimits = 10'000;

QString percent(double part) {
    return u"%1 %"_s.arg(qRound(part * 100));
}

QString degrees(double value) {
    return u"%1 °C"_s.arg(qRound(value));
}

QVariantMap pair(const QString& name, const QString& value) {
    return {{u"name"_s, name}, {u"value"_s, value}};
}

QString size(double bytes) {
    return Readings::sizeText(bytes);
}

QString modelOf(const QString& disk) {
    const QString folder = u"/sys/block/"_s + disk + u"/device/"_s;
    const QString model = QString::fromUtf8(Readings::fileText(folder + u"model"_s)).trimmed();
    return model.isEmpty() ? disk : model;
}

QString processorName() {
    const QList<QByteArray> lines = Readings::fileText(u"/proc/cpuinfo"_s).split('\n');
    for (const QByteArray& line : lines) {
        if (line.startsWith("model name")) {
            return QString::fromUtf8(line.sliced(line.indexOf(':') + 1)).trimmed();
        }
    }
    return QSysInfo::currentCpuArchitecture();
}

} // namespace

Monitor::Monitor(QQmlEngine& engine, Companion& companion)
    : m_engine(engine), m_companion(companion) {
    connect(&m_timer, &QTimer::timeout, this, &Monitor::tick);
    connect(&m_readings, &Readings::nvidiaRead, this, &Monitor::read);
    connect(&companion, &Companion::came, this, [this] {
        m_shown.clear(); // It has forgotten it.
        m_barSeen = true;
        setPace();
        if (isInBar()) {
            tick();
        }
    });
    if (auto* preferences = engine.singletonInstance<QObject*>("Daylayer", "Preferences")) {
        for (const char* signal :
             {SIGNAL(monitorEnabledChanged()), SIGNAL(monitorBarProcessorChanged()),
              SIGNAL(monitorBarMemoryChanged()), SIGNAL(monitorBarTemperatureChanged()),
              SIGNAL(monitorBarNetworkChanged()), SIGNAL(monitorLimitProcessorChanged()),
              SIGNAL(monitorLimitMemoryChanged()), SIGNAL(monitorLimitTemperatureChanged())}) {
            connect(preferences, signal, this, SLOT(onSettings()));
        }
    }
    setPace();
}

// They are saved a moment after they change.
void Monitor::onSettings() {
    constexpr int kSaved = 1000;
    QTimer::singleShot(kSaved, this, [this] {
        setPace();
        if (isInBar() || !m_shown.isEmpty()) {
            tick();
        }
    });
}

void Monitor::open(const QString& page, const QString& activationToken) {
    if (!page.isEmpty()) {
        setPage(page);
    }
    if (m_window.isNull()) {
        QQmlComponent component(&m_engine, "Daylayer", "MonitorWindow");
        QObject* object =
            component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
        m_window = qobject_cast<QQuickWindow*>(object);
        if (m_window.isNull()) {
            qWarning().noquote() << "Could not load the monitor:" << component.errorString();
            delete object;
            return;
        }
        connect(m_window, &QQuickWindow::closing, this, [this] {
            m_window->deleteLater();
            m_window = nullptr;
            m_processes.clear();
            setPace();
        });
        connect(m_window, &QWindow::activeChanged, this, &Monitor::setPace);
        m_ticks = 0; // Read at once.
    }
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    }
    const AppIdentity identity(QStringLiteral("Monitor"));
    m_window->show();
    m_window->requestActivate();
    setPace();
    tick();
}

void Monitor::setPage(const QString& page) {
    if (page == m_page) {
        return;
    }
    m_page = page;
    emit pageChanged();
    if (page != u"processes") {
        m_processes.clear();
    }
    m_ticks = 0; // What this page shows is read at once.
    if (!m_window.isNull()) {
        tick();
    }
}

bool Monitor::isInSight() const {
    return !m_window.isNull() && m_window->isExposed();
}

bool Monitor::isInBar() {
    return preferences::extensionOn(u"monitor"_s) &&
           (preferences::monitorBar("Processor") || preferences::monitorBar("Memory") ||
            preferences::monitorBar("Temperature") || preferences::monitorBar("Network"));
}

bool Monitor::hasLimit() {
    return preferences::extensionOn(u"monitor"_s) &&
           (preferences::monitorLimit("Processor") > 0 || preferences::monitorLimit("Memory") > 0 ||
            preferences::monitorLimit("Temperature") > 0);
}

int Monitor::pace() const {
    int pace = 0;
    const auto atLeast = [&pace](int wanted) {
        pace = pace == 0 ? wanted : std::min(pace, wanted);
    };
    // Also while it is minimised: nothing tells when it is there again, and that costs nothing
    // as nothing is read then.
    if (!m_window.isNull()) {
        atLeast(m_window->isActive() ? kFront : kBehind);
    }
    if (isInBar() && Companion::isRunning()) {
        atLeast(m_barSeen ? kBar : kUnseen);
    }
    if (hasLimit()) {
        atLeast(kLimits);
    }
    return pace;
}

void Monitor::setPace() {
    const int wanted = pace();
    if (wanted == 0) {
        m_timer.stop();
    } else if (!m_timer.isActive() || m_timer.interval() != wanted) {
        m_timer.start(wanted);
    }
    if (!isInBar() && !m_barProblem.isEmpty()) {
        m_barProblem.clear();
        emit barChanged();
    }
}

const Readings::Now& Monitor::readNow() {
    const Readings::Now& now = m_readings.read(false);
    record();
    return now;
}

void Monitor::tick() {
    const bool seen = isInSight() || (m_ticks == 0 && !m_window.isNull());
    if (!seen && !isInBar() && !hasLimit() && m_shown.isEmpty()) {
        return;
    }
    m_readings.read(seen);
    record();
    if (seen) {
        constexpr int kNvidia = 5; // Asking it is slow, and keeps the card awake.
        if ((m_page == u"graphics" || m_page == u"overview") && m_ticks % kNvidia == 0 &&
            (m_page == u"graphics" || m_ticks == 0)) {
            m_readings.readNvidia();
        }
        if (m_page == u"processes" || m_page == u"overview") {
            m_processes.refresh();
        }
        ++m_ticks;
        ++m_reading;
        emit read();
    }
    showInBar();
    warn();
}

void Monitor::record() {
    const Readings::Now& now = m_readings.now();
    const qint64 at = QDateTime::currentMSecsSinceEpoch();
    m_history[u"processor"_s].add(at, now.processor);
    m_history[u"memory"_s].add(at, now.memory.usedShare());
    m_history[u"swap"_s].add(at, now.memory.swapShare());
    m_history[u"down"_s].add(at, now.network.in);
    m_history[u"up"_s].add(at, now.network.out);
    m_history[u"read"_s].add(at, now.disk.in);
    m_history[u"write"_s].add(at, now.disk.out);
    if (now.temperature) {
        m_history[u"temperature"_s].add(at, *now.temperature);
    }
    if (isInSight() && !now.graphics.isEmpty() && now.graphics.constFirst().busy) {
        m_history[u"graphics"_s].add(at, *now.graphics.constFirst().busy);
    }
}

QList<double> Monitor::history(const QString& name, int minutes, int parts) const {
    constexpr qint64 kMinute = 60'000;
    return m_history.value(name).points(QDateTime::currentMSecsSinceEpoch(), minutes * kMinute,
                                        std::clamp(parts, 1, 600));
}

QString Monitor::rateText(double bytes) {
    return tr("%1/s").arg(size(bytes));
}

QJsonArray Monitor::barReadings() const {
    const Readings::Now& now = m_readings.now();
    QJsonArray result;
    const auto add = [&result](const QString& icon, const QString& text, const QString& words) {
        result.append(QJsonObject{{u"icon"_s, icon}, {u"text"_s, text}, {u"words"_s, words}});
    };
    if (preferences::monitorBar("Processor")) {
        const QString text = percent(now.processor);
        add(u"processor"_s, text, tr("CPU %1").arg(text));
    }
    if (preferences::monitorBar("Memory")) {
        const QString text = percent(now.memory.usedShare());
        add(u"memory"_s, text, tr("RAM %1").arg(text));
    }
    if (preferences::monitorBar("Temperature") && now.temperature) {
        const QString text = degrees(*now.temperature);
        add(u"temperature"_s, text, text);
    }
    if (preferences::monitorBar("Network")) {
        const QString text =
            u"↓ %1  ↑ %2"_s.arg(rateText(now.network.in), rateText(now.network.out));
        add({}, text, text);
    }
    return result;
}

void Monitor::showInBar() {
    const auto problem = [this](const QString& text) {
        if (std::exchange(m_barProblem, text) != text) {
            emit barChanged();
        }
    };
    const bool on = isInBar();
    if (!Companion::isRunning()) {
        m_shown.clear();
        problem(on ? tr("Not shown: Daylayer's GNOME extension is not running.") : QString());
        return;
    }
    const QJsonArray readings = on ? barReadings() : QJsonArray();
    QStringList parts;
    for (const QJsonValue reading : readings) {
        parts << reading[u"words"].toString();
    }
    const QString words = parts.join(u"   "_s);
    // While it is not in sight the answer matters too: that is how Daylayer knows it is again.
    if (words == m_shown && m_barSeen) {
        return;
    }
    m_shown = words;
    m_companion.setNumbers(words, readings, [this, on, problem](bool known, bool seen) {
        problem(known || !on ? QString()
                             : tr("Not shown yet: log out and in once, so that GNOME loads the "
                                  "new Daylayer extension."));
        m_barSeen = known && seen;
        setPace();
    });
}

void Monitor::warn() {
    if (!preferences::extensionOn(u"monitor"_s)) {
        return;
    }
    const Readings::Now& now = m_readings.now();
    const qint64 at = QDateTime::currentMSecsSinceEpoch();
    struct Number {
        const char* name;
        double value;
        QString text;
    };
    const std::initializer_list<Number> numbers{
        {.name = "Processor",
         .value = now.processor * 100,
         .text = tr("The processor has been at %1 for a minute.").arg(percent(now.processor))},
        {.name = "Memory",
         .value = now.memory.usedShare() * 100,
         .text = tr("Memory has been at %1 for a minute.").arg(percent(now.memory.usedShare()))},
        {.name = "Temperature",
         .value = now.temperature.value_or(0),
         .text = tr("The processor has been at %1 for a minute.")
                     .arg(degrees(now.temperature.value_or(0)))}};
    for (const Number& number : numbers) {
        if (m_limits[QLatin1StringView(number.name)].isOver(
                number.value, preferences::monitorLimit(number.name), at)) {
            launch::notify(tr("Your computer is busy"),
                           number.text + u' ' + tr("Open the monitor to see why."));
        }
    }
}

QVariantMap Monitor::now() const {
    static const QString name = processorName();
    const Readings::Now& now = m_readings.now();
    const double clock = now.clocks.isEmpty() ? 0 : std::ranges::max(now.clocks);
    QVariantMap result{
        {u"name"_s, name},
        {u"processor"_s, percent(now.processor)},
        {u"processorPart"_s, now.processor},
        {u"temperature"_s, now.temperature ? degrees(*now.temperature) : QString()},
        {u"memory"_s, percent(now.memory.usedShare())},
        {u"memoryPart"_s, now.memory.usedShare()},
        {u"memoryText"_s,
         tr("%1 of %2")
             .arg(size(static_cast<double>(now.memory.total - now.memory.available)),
                  size(static_cast<double>(now.memory.total)))},
        {u"swap"_s, percent(now.memory.swapShare())},
        {u"hasSwap"_s, now.memory.swapTotal > 0},
        {u"disk"_s, tr("Reads %1, writes %2").arg(rateText(now.disk.in), rateText(now.disk.out))},
        {u"network"_s, u"↓ %1  ↑ %2"_s.arg(rateText(now.network.in), rateText(now.network.out))},
        {u"load"_s, now.load},
        {u"uptime"_s, core::uptimeText(now.uptime)},
        {u"clock"_s, clock > 0 ? tr("%1 GHz").arg(clock / 1000, 0, 'f', 2) : QString()}};
    if (!now.graphics.isEmpty() && now.graphics.constFirst().busy) {
        result.insert(u"graphics"_s, percent(*now.graphics.constFirst().busy));
    }
    return result;
}

QVariantList Monitor::cores() const {
    const Readings::Now& now = m_readings.now();
    QVariantList result;
    for (qsizetype i = 0; i < now.cores.size(); ++i) {
        const double clock = now.clocks.value(i);
        result.append(QVariantMap{
            {u"name"_s, QString::number(i + 1)},
            {u"part"_s, now.cores.at(i)},
            {u"text"_s, percent(now.cores.at(i))},
            {u"clock"_s, clock > 0 ? tr("%1 GHz").arg(clock / 1000, 0, 'f', 1) : QString()}});
    }
    return result;
}

QVariantList Monitor::memory() const {
    const Readings::Now& now = m_readings.now();
    const auto bytes = [](qint64 value) { return size(static_cast<double>(value)); };
    QVariantList result{
        pair(tr("In use"), bytes(now.memory.total - now.memory.available)),
        pair(tr("Free for programs"), bytes(now.memory.available)),
        pair(tr("Files kept ready, given up when needed"), bytes(now.memory.cached)),
        pair(tr("Installed"), bytes(now.memory.total))};
    if (now.memory.swapTotal > 0) {
        result << pair(tr("Moved to the disk (swap)"),
                       tr("%1 of %2")
                           .arg(bytes(now.memory.swapTotal - now.memory.swapFree),
                                bytes(now.memory.swapTotal)));
    }
    if (now.pressure) {
        result << pair(tr("Pressure: time spent waiting for memory"),
                       tr("%1 % of the last 10 seconds").arg(*now.pressure * 100, 0, 'f', 1));
    }
    return result;
}

QVariantList Monitor::graphics() const {
    QVariantList result;
    for (const core::Graphics& card : m_readings.now().graphics) {
        QVariantList facts;
        if (card.busy) {
            facts << pair(tr("Busy"), percent(*card.busy));
        }
        if (card.memoryTotal > 0) {
            facts << pair(tr("Memory"), tr("%1 of %2")
                                            .arg(size(static_cast<double>(card.memoryUsed)),
                                                 size(static_cast<double>(card.memoryTotal))));
        }
        if (card.temperature) {
            facts << pair(tr("Temperature"), degrees(*card.temperature));
        }
        if (card.watts) {
            facts << pair(tr("Power"), tr("%1 W").arg(*card.watts, 0, 'f', 1));
        }
        if (card.clock) {
            facts << pair(tr("Speed"), tr("%1 MHz").arg(qRound(*card.clock)));
        }
        result.append(QVariantMap{{u"name"_s, card.name}, {u"facts"_s, facts}});
    }
    return result;
}

QVariantList Monitor::disks() const {
    QVariantList result;
    for (const Readings::Rate& disk : m_readings.now().disks) {
        result.append(QVariantMap{{u"name"_s, modelOf(disk.name)},
                                  {u"device"_s, disk.name},
                                  {u"read"_s, rateText(disk.in)},
                                  {u"write"_s, rateText(disk.out)}});
    }
    return result;
}

QVariantList Monitor::volumes() {
    QVariantList result;
    QStringList seen;
    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo& volume : volumes) {
        const QString device = QString::fromUtf8(volume.device());
        // Snaps are mounted from loop devices and always full; a Btrfs disk is there many times.
        if (!volume.isValid() || !volume.isReady() || volume.bytesTotal() <= 0 ||
            !device.startsWith(u"/dev/") || device.startsWith(u"/dev/loop") ||
            seen.contains(device)) {
            continue;
        }
        seen.append(device);
        const auto used = static_cast<double>(volume.bytesTotal() - volume.bytesFree());
        const double part = used / static_cast<double>(volume.bytesTotal());
        result.append(
            QVariantMap{{u"name"_s, volume.isRoot() ? tr("This computer") : volume.displayName()},
                        {u"path"_s, volume.rootPath()},
                        {u"part"_s, part},
                        {u"text"_s, tr("%1 free of %2")
                                        .arg(size(static_cast<double>(volume.bytesAvailable())),
                                             size(static_cast<double>(volume.bytesTotal())))}});
    }
    return result;
}

QVariantList Monitor::networks() const {
    QVariantList result;
    for (const Readings::Rate& network : m_readings.now().networks) {
        const QNetworkInterface card = QNetworkInterface::interfaceFromName(network.name);
        QStringList addresses;
        const QList<QNetworkAddressEntry> entries = card.addressEntries();
        for (const QNetworkAddressEntry& entry : entries) {
            if (!entry.ip().isLinkLocal()) {
                addresses << entry.ip().toString();
            }
        }
        if (addresses.isEmpty() && network.in <= 0 && network.out <= 0) {
            continue; // Not connected.
        }
        QString kind = tr("Network");
        if (card.type() == QNetworkInterface::Wifi) {
            kind = tr("Wi-Fi");
        } else if (card.type() == QNetworkInterface::Ethernet) {
            kind = tr("Cable");
        }
        result.append(QVariantMap{{u"name"_s, network.name},
                                  {u"kind"_s, kind},
                                  {u"down"_s, rateText(network.in)},
                                  {u"up"_s, rateText(network.out)},
                                  {u"address"_s, addresses.join(u", "_s)}});
    }
    return result;
}

QVariantList Monitor::batteries() const {
    QVariantList result;
    for (const core::Battery& battery : m_readings.now().batteries) {
        static const QHash<QString, const char*> states{{u"Charging"_s, QT_TR_NOOP("Charging")},
                                                        {u"Full"_s, QT_TR_NOOP("Full")},
                                                        {u"Discharging"_s, QT_TR_NOOP("In use")}};
        QVariantList facts{
            pair(tr("State"), tr(states.value(battery.status, QT_TR_NOOP("Not charging"))))};
        if (battery.watts > 0) {
            facts << pair(tr("Power"), tr("%1 W").arg(battery.watts, 0, 'f', 1));
        }
        if (battery.health) {
            facts << pair(tr("Health: what it still holds"), percent(*battery.health));
        }
        if (battery.cycles > 0) {
            facts << pair(tr("Charged and emptied"), tr("%1 times").arg(battery.cycles));
        }
        result.append(QVariantMap{{u"name"_s, battery.ofDevice ? battery.name : tr("Battery")},
                                  {u"part"_s, battery.part},
                                  {u"text"_s, percent(battery.part)},
                                  {u"facts"_s, facts}});
    }
    return result;
}

QVariantList Monitor::sensors() const {
    QVariantList result;
    for (const Readings::Sensor& sensor : m_readings.now().sensors) {
        result.append(pair(sensor.name, sensor.value));
    }
    return result;
}

} // namespace daylayer::app
