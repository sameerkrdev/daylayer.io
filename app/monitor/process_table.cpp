// SPDX-License-Identifier: GPL-3.0-or-later
#include "process_table.h"

#include "launcher/launch.h"
#include "launcher/sources.h"
#include "readings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QVariantMap>

#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kEntry = Qt::UserRole + 1;
constexpr qsizetype kLongestName = 15; // Of the kernel, which cuts longer ones.

QString folderOf(qint64 pid) {
    return u"/proc/%1/"_s.arg(pid);
}

QString keyOf(const core::ProcessStat& process) {
    return u"%1:%2"_s.arg(process.pid).arg(process.started);
}

// Without these, the desktop goes too.
bool isVital(const QString& name) {
    static const QSet<QString> names{
        u"gnome-shell"_s,   u"systemd"_s,  u"dbus-daemon"_s, u"dbus-broker"_s,
        u"gnome-session"_s, u"Xwayland"_s, u"pipewire"_s,    u"gnome-session-binary"_s};
    return names.contains(name);
}

} // namespace

int ProcessTable::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant ProcessTable::data(const QModelIndex& index, int role) const {
    if (role != kEntry || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    const Row& row = m_rows.at(index.row());
    return QVariantMap{
        {u"key"_s, row.key},
        {u"name"_s, row.name},
        {u"icon"_s, row.icon},
        {u"pid"_s, row.members.isEmpty() ? QString::number(row.process.pid) : QString()},
        {u"count"_s, row.members.size()},
        {u"processor"_s, QLocale().toString(row.processor * 100, 'f', 1) + u" %"_s},
        {u"memory"_s, Readings::sizeText(static_cast<double>(row.memory))},
        {u"own"_s, row.own},
        {u"depth"_s, row.depth}};
}

QHash<int, QByteArray> ProcessTable::roleNames() const {
    return {{kEntry, "entry"}};
}

void ProcessTable::setSearch(const QString& search) {
    m_search = search;
    emit viewChanged();
    show();
}

void ProcessTable::setShape(const QString& shape) {
    m_shape = shape;
    emit viewChanged();
    show();
}

void ProcessTable::setEveryone(bool everyone) {
    m_everyone = everyone;
    emit viewChanged();
    show();
}

void ProcessTable::sortWith(const QString& what) {
    // Numbers start with the most, names with A.
    m_upwards = m_sortBy == what ? !m_upwards : what == u"name" || what == u"id";
    m_sortBy = what;
    emit viewChanged();
    show();
}

ProcessTable::Known ProcessTable::learn(const core::ProcessStat& process) {
    const QString folder = folderOf(process.pid);
    Known known{.name = process.name,
                .app = core::appIn(Readings::fileText(folder + u"cgroup"_s)),
                .own = QFileInfo(folder).ownerId() == ::getuid()};
    if (process.name.size() >= kLongestName) {
        const QString file = QFileInfo(QFile::symLinkTarget(folder + u"exe"_s)).fileName();
        if (file.startsWith(process.name)) {
            known.name = file;
        }
    }
    return known;
}

void ProcessTable::refresh() {
    if (m_apps.isEmpty()) {
        const QList<sources::InstalledEntry> entries = sources::desktopEntries();
        for (const sources::InstalledEntry& entry : entries) {
            QString id = entry.id;
            if (id.endsWith(u".desktop")) {
                id.chop(8);
            }
            m_apps.insert(id.toLower(), {.name = entry.entry.name, .icon = entry.entry.icon});
        }
    }
    const qint64 ticks = core::cpuTimes(Readings::fileText(u"/proc/stat"_s)).value(0).all;
    const qint64 passed = m_ticks > 0 ? ticks - m_ticks : 0;
    m_ticks = ticks;
    const qint64 pageSize = ::sysconf(_SC_PAGESIZE);
    QHash<QString, Known> known;
    QList<Row> all;
    const QStringList ids = QDir(u"/proc"_s).entryList({u"[0-9]*"_s}, QDir::Dirs);
    all.reserve(ids.size());
    for (const QString& id : ids) {
        const auto process =
            core::processStat(Readings::fileText(folderOf(id.toLongLong()) + u"stat"_s));
        if (!process) {
            continue; // It has ended meanwhile.
        }
        constexpr qint64 kKernel = 2; // The parent of the kernel's own threads.
        if (process->pid == kKernel || process->parent == kKernel) {
            continue;
        }
        const QString key = keyOf(*process);
        const auto before = m_known.constFind(key);
        Known now = before == m_known.cend() ? learn(*process) : *before;
        const qint64 used = before == m_known.cend() ? 0 : process->ticks - now.ticks;
        now.ticks = process->ticks;
        all.append(
            {.key = key,
             .name = now.name,
             .icon = m_apps.value(now.app.toLower()).icon,
             .process = *process,
             .processor = passed > 0 ? static_cast<double>(used) / static_cast<double>(passed) : 0,
             .memory = process->pages * pageSize,
             .own = now.own});
        known.insert(key, now);
    }
    m_known = std::move(known);
    m_all = std::move(all);
    show();
}

void ProcessTable::clear() {
    beginResetModel();
    m_all.clear();
    m_rows.clear();
    m_known.clear();
    m_apps.clear();
    m_ticks = 0;
    endResetModel();
}

void ProcessTable::sort(QList<Row>& rows) const {
    const auto less = [this](const Row& a, const Row& b) {
        if (m_sortBy == u"name") {
            return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
        }
        if (m_sortBy == u"memory") {
            return a.memory < b.memory;
        }
        if (m_sortBy == u"id") {
            return a.process.pid < b.process.pid;
        }
        return a.processor < b.processor;
    };
    // Stable, so that rows with the same number do not change places all the time.
    std::ranges::stable_sort(rows, [this, &less](const Row& a, const Row& b) {
        return m_upwards ? less(a, b) : less(b, a);
    });
}

QList<ProcessTable::Row> ProcessTable::asTree(const QList<Row>& rows) {
    QList<core::ProcessStat> processes;
    processes.reserve(rows.size());
    for (const Row& row : rows) {
        processes.append(row.process);
    }
    QList<Row> result;
    result.reserve(rows.size());
    const QList<core::TreeRow> order = core::treeOf(processes);
    for (const core::TreeRow& place : order) {
        Row row = rows.at(place.index);
        row.depth = place.depth;
        result.append(row);
    }
    return result;
}

QString ProcessTable::appName(const QString& app) const {
    const QString name = m_apps.value(app.toLower()).name;
    return name.isEmpty() ? app : name;
}

QList<ProcessTable::Row> ProcessTable::byApp(const QList<Row>& rows) const {
    QHash<QString, qsizetype> places;
    QList<Row> result;
    for (const Row& row : rows) {
        const QString app = m_known.value(row.key).app;
        const QString name = app.isEmpty() ? row.name : appName(app);
        // Own ones and others apart: only the own ones can be ended.
        const QString key = (row.own ? u"app:"_s : u"other:"_s) + name;
        const auto place = places.constFind(key);
        if (place == places.cend()) {
            places.insert(key, result.size());
            Row group = row;
            group.key = key;
            group.name = name;
            group.members = {row.key};
            result.append(group);
            continue;
        }
        Row& group = result[*place];
        group.processor += row.processor;
        group.memory += row.memory;
        group.members.append(row.key);
    }
    return result;
}

QVariantList ProcessTable::busiest(int count) const {
    QList<Row> rows = byApp(m_all);
    std::ranges::sort(rows, std::ranges::greater{}, &Row::processor);
    QVariantList result;
    for (const Row& row : std::as_const(rows).first(std::min<qsizetype>(count, rows.size()))) {
        result << QVariantMap{{u"name"_s, row.name}, {u"processor"_s, row.processor}};
    }
    return result;
}

void ProcessTable::show() {
    QList<Row> rows;
    for (const Row& row : std::as_const(m_all)) {
        if (row.own || m_everyone) {
            rows.append(row);
        }
    }
    if (m_shape == u"apps") {
        rows = byApp(rows);
    }
    const QString search = m_search.trimmed();
    if (!search.isEmpty()) {
        rows.removeIf([this, &search](const Row& row) {
            return !row.name.contains(search, Qt::CaseInsensitive) &&
                   !m_known.value(row.key).app.contains(search, Qt::CaseInsensitive) &&
                   QString::number(row.process.pid) != search;
        });
    }
    sort(rows);
    if (m_shape == u"tree") {
        rows = asTree(rows);
    }
    // Rows come and go at the end and the others change in place: a reset would lose the place
    // that the user has scrolled to.
    const auto before = static_cast<int>(m_rows.size());
    const auto now = static_cast<int>(rows.size());
    if (now > before) {
        beginInsertRows({}, before, now - 1);
        m_rows = std::move(rows);
        endInsertRows();
    } else if (now < before) {
        beginRemoveRows({}, now, before - 1);
        m_rows = std::move(rows);
        endRemoveRows();
    } else {
        m_rows = std::move(rows);
    }
    if (std::min(before, now) > 0) {
        emit dataChanged(index(0), index(std::min(before, now) - 1));
    }
}

const ProcessTable::Row* ProcessTable::find(const QString& key) const {
    const auto row = std::ranges::find(m_rows, key, &Row::key);
    return row == m_rows.cend() ? nullptr : &*row;
}

QStringList ProcessTable::keysOf(const QString& key) const {
    const Row* row = find(key);
    if (row == nullptr) {
        return {};
    }
    return row->members.isEmpty() ? QStringList{key} : row->members;
}

QVariantList ProcessTable::details(const QString& key) const {
    const Row* row = find(key);
    if (row == nullptr) {
        return {};
    }
    QVariantList result;
    const auto add = [&result](const QString& name, const QString& value) {
        if (!value.isEmpty()) {
            result.append(QVariantMap{{u"name"_s, name}, {u"value"_s, value}});
        }
    };
    if (row->members.size() > 1) {
        add(tr("Processes"), QString::number(row->members.size()));
        return result;
    }
    const core::ProcessStat& process = row->process;
    const QString folder = folderOf(process.pid);
    const qint64 perSecond = ::sysconf(_SC_CLK_TCK);
    const qint64 age = Readings::uptime() - (process.started / std::max<qint64>(perSecond, 1));
    // It may hold anything, passwords too: it is only shown, never kept.
    constexpr qsizetype kMost = 2000;
    add(tr("Program"), QFile::symLinkTarget(folder + u"exe"_s));
    add(tr("Command"),
        QString::fromUtf8(Readings::fileText(folder + u"cmdline"_s).replace('\0', ' '))
            .trimmed()
            .left(kMost));
    add(tr("Process number"), QString::number(process.pid));
    add(tr("Started by"), QString::number(process.parent));
    add(tr("User"), QFileInfo(folder).owner());
    add(tr("Running since"),
        QLocale().toString(QDateTime::currentDateTime().addSecs(-age), QLocale::ShortFormat));
    add(tr("Threads"), QString::number(process.threads));
    return result;
}

QString ProcessTable::warning(const QString& key, bool force) const {
    const Row* row = find(key);
    if (row == nullptr) {
        return {};
    }
    if (isVital(row->name)) {
        return tr("%1 is part of your desktop. Ending it can close every app and log you out.")
            .arg(row->name);
    }
    return force ? tr("%1 ends at once. What is not saved in it is lost.").arg(row->name)
                 : tr("%1 is asked to end. It may ask you to save, or lose what is not saved.")
                       .arg(row->name);
}

QString ProcessTable::end(const QString& key, bool force) {
    QString problem;
    const QStringList keys = keysOf(key);
    for (const QString& member : keys) {
        const QString said =
            sources::stopProcess(member.section(u':', 0, 0).toInt(),
                                 member.section(u':', 1).toLongLong(), force ? SIGKILL : SIGTERM);
        problem = problem.isEmpty() ? said : problem;
    }
    return keys.isEmpty() ? tr("It has ended already.") : problem;
}

QString ProcessTable::openFolder(const QString& key) const {
    const QStringList keys = keysOf(key);
    const QString program =
        keys.isEmpty()
            ? QString()
            : QFile::symLinkTarget(folderOf(keys.constFirst().section(u':', 0, 0).toLongLong()) +
                                   u"exe"_s);
    return program.isEmpty() || !QFileInfo::exists(program)
               ? tr("Where this program is cannot be seen.")
               : launch::showInFolder(program);
}

} // namespace daylayer::app
