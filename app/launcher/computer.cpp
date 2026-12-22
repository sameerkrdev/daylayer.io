// SPDX-License-Identifier: GPL-3.0-or-later
// What goes on in this computer: running programs, the network ports they listen on, and facts
// about the machine.
#include "core/system/proc.h"
#include "launch.h"
#include "sources.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QNetworkInterface>
#include <QStorageInfo>
#include <QSysInfo>
#include <QUrl>

#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <filesystem>
#include <system_error>
#include <utility>

namespace daylayer::app::sources {

using namespace Qt::StringLiterals;

namespace {

QByteArray contentsOf(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The user's own processes, without this one.
QList<pid_t> ownProcesses() {
    QList<pid_t> result;
    const QStringList ids = QDir(u"/proc"_s).entryList({u"[0-9]*"_s}, QDir::Dirs);
    for (const QString& id : ids) {
        const pid_t pid = id.toInt();
        if (QFileInfo(u"/proc/"_s + id).ownerId() == ::getuid() && pid != ::getpid()) {
            result.append(pid);
        }
    }
    return result;
}

QString nameOf(pid_t pid) {
    const QString folder = u"/proc/"_s + QString::number(pid);
    const QString path = QFile::symLinkTarget(folder + u"/exe"_s);
    return path.isEmpty() ? QString::fromUtf8(contentsOf(folder + u"/comm"_s)).trimmed()
                          : QFileInfo(path).fileName();
}

// When it started, in ticks after the computer did; 0 when it is gone.
qint64 startOf(pid_t pid) {
    const auto process = core::processStat(contentsOf(u"/proc/%1/stat"_s.arg(pid)));
    return process ? process->started : 0;
}

QList<PaletteAction> stopActions(pid_t pid) {
    const auto stop = [pid, started = startOf(pid)](int signal) {
        return [pid, started, signal] { return stopProcess(pid, started, signal); };
    };
    return {{.title = tr("Quit"),
             .icon = u"close"_s,
             .run = stop(SIGTERM),
             .after = PaletteAction::After::Confirm},
            {.title = tr("Force to quit (unsaved work is lost)"),
             .icon = u"trash"_s,
             .run = stop(SIGKILL),
             .after = PaletteAction::After::Confirm},
            copyAction(tr("Copy the process number"), QString::number(pid))};
}

// Which of the user's processes has a socket open, by the socket's number.
QHash<QByteArray, pid_t> socketOwners() {
    QHash<QByteArray, pid_t> owners;
    const QList<pid_t> processes = ownProcesses();
    for (const pid_t pid : processes) {
        std::error_code error;
        const std::filesystem::path folder = "/proc/" + std::to_string(pid) + "/fd";
        for (auto it = std::filesystem::directory_iterator(folder, error);
             !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
            std::error_code ignored;
            const QByteArray target = QByteArray::fromStdString(
                std::filesystem::read_symlink(it->path(), ignored).string());
            if (target.startsWith("socket:[")) {
                owners.insert(target.sliced(8).chopped(1), pid);
            }
        }
    }
    return owners;
}

// A fact about the computer; Enter copies it.
PaletteItem fact(const QString& title, const QString& value, const QString& icon) {
    PaletteItem result = item({}, title, u"icon:"_s + icon, {copyAction(tr("Copy"), value)});
    result.subtitle = value;
    return result;
}

// A value in a file of lines such as "MemTotal:  123 kB".
QString valueIn(const QString& path, const QByteArray& key) {
    const QList<QByteArray> lines = contentsOf(path).split('\n');
    for (const QByteArray& line : lines) {
        if (line.startsWith(key)) {
            return QString::fromUtf8(line.sliced(line.indexOf(':') + 1)).trimmed();
        }
    }
    return {};
}

qint64 bytesIn(const QByteArray& key) {
    return valueIn(u"/proc/meminfo"_s, key).section(u' ', 0, 0).toLongLong() * 1024;
}

QString size(qint64 bytes) {
    return QLocale().formattedDataSize(bytes);
}

} // namespace

QString stopProcess(pid_t pid, qint64 started, int signal) {
    // Numbers are given out again: only this very process, only the user's own, and not Daylayer.
    // Not 1 or less, which would mean many processes.
    if (pid <= 1 || pid == ::getpid() || started <= 0 || startOf(pid) != started ||
        QFileInfo(u"/proc/%1"_s.arg(pid)).ownerId() != ::getuid()) {
        return tr("Could not stop it: it has ended, or it is not yours.");
    }
    return ::kill(pid, signal) == 0 ? QString() : tr("Could not stop it.");
}

QList<PaletteItem> processes() {
    struct Process {
        pid_t id;
        qint64 memory;
    };
    QList<Process> running;
    const qint64 pageSize = ::sysconf(_SC_PAGESIZE);
    const QList<pid_t> own = ownProcesses();
    for (const pid_t pid : own) {
        const QList<QByteArray> sizes =
            contentsOf(u"/proc/"_s + QString::number(pid) + u"/statm"_s).split(' ');
        running.append({.id = pid, .memory = sizes.value(1).toLongLong() * pageSize});
    }
    std::ranges::sort(running, std::ranges::greater(), &Process::memory);
    QList<PaletteItem> result;
    for (const Process& process : std::as_const(running)) {
        const QString name = nameOf(process.id);
        PaletteItem entry = item({}, name, u"app:"_s + name, stopActions(process.id));
        entry.subtitle = QString::number(process.id);
        entry.kind = tr("%1 MB").arg(process.memory / 1'000'000);
        entry.keywords = {entry.subtitle};
        result.append(entry);
    }
    return result;
}

QList<PaletteItem> ports() {
    const QHash<QByteArray, pid_t> owners = socketOwners();
    QMap<int, QByteArray> listening; // By port: the socket's number.
    for (const QString& table : {u"/proc/net/tcp"_s, u"/proc/net/tcp6"_s}) {
        const QList<QByteArray> lines = contentsOf(table).split('\n');
        for (const QByteArray& line : lines) {
            const QList<QByteArray> fields = line.simplified().split(' ');
            constexpr int kLocal = 1;
            constexpr int kState = 3;
            constexpr int kSocket = 9;
            if (fields.size() > kSocket && fields.at(kState) == "0A") {
                const QByteArray& local = fields.at(kLocal);
                listening.insert(local.sliced(local.indexOf(':') + 1).toInt(nullptr, 16),
                                 fields.at(kSocket));
            }
        }
    }
    QList<PaletteItem> result;
    for (auto it = listening.cbegin(); it != listening.cend(); ++it) {
        const pid_t pid = owners.value(it.value());
        const QUrl url(u"http://localhost:%1"_s.arg(it.key()));
        QList<PaletteAction> actions{{.title = tr("Open in the browser"),
                                      .icon = u"link"_s,
                                      .run = [url] { return launch::open(url); }}};
        if (pid > 0) {
            actions += stopActions(pid);
        }
        const QString program = pid > 0 ? nameOf(pid) : tr("the system or another user");
        PaletteItem entry = item({}, u":%1"_s.arg(it.key()), u"icon:link"_s, actions);
        entry.subtitle = program;
        entry.keywords = {QString::number(it.key()), program};
        result.append(entry);
    }
    return result;
}

QList<PaletteItem> systemInfo() {
    QList<PaletteItem> result;
    result << fact(tr("Computer"), QSysInfo::machineHostName(), u"grid"_s)
           << fact(tr("System"), QSysInfo::prettyProductName(), u"info"_s)
           << fact(tr("Kernel"), u"Linux "_s + QSysInfo::kernelVersion(), u"info"_s)
           << fact(tr("Processor"), valueIn(u"/proc/cpuinfo"_s, "model name"), u"quality"_s)
           << fact(tr("Load"),
                   QString::fromUtf8(contentsOf(u"/proc/loadavg"_s)).section(u' ', 0, 2),
                   u"quality"_s);
    const qint64 total = bytesIn("MemTotal");
    result << fact(tr("Memory"),
                   tr("%1 of %2 used").arg(size(total - bytesIn("MemAvailable")), size(total)),
                   u"layers"_s);
    const QStorageInfo disk(QDir::homePath());
    result << fact(tr("Disk"),
                   tr("%1 of %2 free").arg(size(disk.bytesAvailable()), size(disk.bytesTotal())),
                   u"folder"_s);
    const QString power = u"/sys/class/power_supply/"_s;
    const QStringList batteries = QDir(power).entryList({u"BAT*"_s}, QDir::Dirs);
    for (const QString& battery : batteries) {
        const auto read = [&](const QString& name) {
            return QString::fromUtf8(contentsOf(power + battery + u'/' + name)).trimmed();
        };
        result << fact(tr("Battery"), read(u"capacity"_s) + u"%, "_s + read(u"status"_s),
                       u"power"_s);
    }
    constexpr qint64 kMinute = 60;
    const qint64 minutes = static_cast<qint64>(
        QString::fromUtf8(contentsOf(u"/proc/uptime"_s)).section(u' ', 0, 0).toDouble() / kMinute);
    result << fact(tr("On since"), tr("%1 h %2 min").arg(minutes / kMinute).arg(minutes % kMinute),
                   u"timer"_s);
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& interface : interfaces) {
        const QList<QNetworkAddressEntry> addresses = interface.addressEntries();
        for (const QNetworkAddressEntry& address : addresses) {
            if (address.ip().protocol() == QAbstractSocket::IPv4Protocol &&
                !address.ip().isLoopback()) {
                result << fact(tr("IP address (%1)").arg(interface.name()), address.ip().toString(),
                               u"link"_s);
            }
        }
    }
    return result;
}

} // namespace daylayer::app::sources
