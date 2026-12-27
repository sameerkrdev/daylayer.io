// SPDX-License-Identifier: GPL-3.0-or-later
#include "dev/containers.h"

#include "launcher/launch.h"
#include "program_job.h"

#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qsizetype kMostLines = 5000;
constexpr qsizetype kMostWaiting = 4'000'000;

// Without the colours that programs put in their logs.
QString plain(QString text) {
    static const QRegularExpression codes(u"\x1b\\[[0-9;?]*[A-Za-z]|\r"_s);
    return text.remove(codes);
}

QStringList dockerKeys(const QString& kind) {
    if (kind == u"images") {
        return {u"Repository"_s, u"Tag"_s, u"ID"_s, u"CreatedSince"_s, u"Size"_s};
    }
    if (kind == u"volumes") {
        return {u"Name"_s, u"Driver"_s, u"Mountpoint"_s};
    }
    if (kind == u"networks") {
        return {u"Name"_s, u"Driver"_s, u"Scope"_s, u"ID"_s};
    }
    return {u"Names"_s, u"Image"_s, u"State"_s, u"Status"_s, u"Ports"_s, u"ID"_s};
}

} // namespace

Containers::Containers(bool cluster, QObject* parent)
    : QObject(parent), m_cluster(cluster), m_kind(cluster ? u"pods"_s : u"containers"_s) {
    m_rows.setNames({u"Names"_s, u"NAMESPACE"_s, u"NAME"_s});
    m_soon.setSingleShot(true);
    m_soon.setInterval(150ms);
    connect(&m_soon, &QTimer::timeout, this, &Containers::takeLines);
}

QStringList Containers::command(const QStringList& arguments, const QString& space) const {
    if (!m_cluster) {
        return QStringList{u"docker"_s} + arguments;
    }
    QStringList command{u"kubectl"_s, u"--request-timeout=8s"_s};
    if (!m_context.isEmpty()) {
        command << u"--context="_s + m_context;
    }
    if (!space.isEmpty()) {
        command << u"--namespace="_s + space;
    }
    return command + arguments;
}

void Containers::start() {
    delete m_reading;
    delete m_readingUse;
    m_use.clear();
    m_plain = {};
    m_rows.show({});
    m_problem.clear();
    emit placeChanged();
    refresh();
}

void Containers::setKind(const QString& kind) {
    if (kind != m_kind) {
        m_kind = kind;
        start();
    }
}

void Containers::setContext(const QString& context) {
    if (context != m_context) {
        m_context = context;
        m_space.clear();
        m_namespaces.clear();
        emit placesChanged();
        start();
    }
}

void Containers::setSpace(const QString& space) {
    if (space != m_space) {
        m_space = space;
        start();
    }
}

void Containers::readPlaces() {
    if (m_contexts.isEmpty()) {
        runProgram({.command = {u"kubectl"_s, u"config"_s, u"get-contexts"_s, u"--output=name"_s},
                    .input = {},
                    .limit = 10s},
                   this, [this](const ProgramResult& result) {
                       m_contexts =
                           QString::fromUtf8(result.output).split(u'\n', Qt::SkipEmptyParts);
                       emit placesChanged();
                   });
        if (m_context.isEmpty()) {
            runProgram({.command = {u"kubectl"_s, u"config"_s, u"current-context"_s},
                        .input = {},
                        .limit = 10s},
                       this, [this](const ProgramResult& result) {
                           if (result.ok && m_context.isEmpty()) {
                               m_context = QString::fromUtf8(result.output).trimmed();
                               emit placeChanged();
                           }
                       });
        }
    }
    if (m_namespaces.isEmpty()) {
        runProgram({.command = command({u"get"_s, u"namespaces"_s, u"--output=name"_s}, {}),
                    .input = {},
                    .limit = 10s},
                   this, [this, context = m_context](const ProgramResult& result) {
                       if (!result.ok || (context != m_context && !context.isEmpty())) {
                           return;
                       }
                       m_namespaces =
                           QString::fromUtf8(result.output).split(u'\n', Qt::SkipEmptyParts);
                       for (QString& name : m_namespaces) {
                           name = name.section(u'/', 1);
                       }
                       emit placesChanged();
                   });
    }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of question after the other.
void Containers::refresh() {
    if (!m_reading.isNull()) {
        return; // The one before is still at it.
    }
    const QString program = m_cluster ? u"kubectl"_s : u"docker"_s;
    if (QStandardPaths::findExecutable(program).isEmpty()) {
        m_problem = tr("Needs the program %1, which is not installed.").arg(program);
        emit changed();
        return;
    }
    QStringList arguments;
    if (m_cluster) {
        readPlaces();
        arguments = {u"get"_s, m_kind, u"--output=wide"_s};
        if (m_kind == u"events") {
            arguments << u"--sort-by=.lastTimestamp"_s;
        }
        if (m_space.isEmpty()) {
            arguments << u"--all-namespaces"_s;
        }
    } else {
        static const QHash<QString, QStringList> kLists{{u"images"_s, {u"images"_s}},
                                                        {u"volumes"_s, {u"volume"_s, u"ls"_s}},
                                                        {u"networks"_s, {u"network"_s, u"ls"_s}}};
        arguments = kLists.value(m_kind, {u"ps"_s, u"--all"_s}) << u"--format={{json .}}"_s;
    }
    m_reading =
        runProgram({.command = command(arguments, m_space), .input = {}, .limit = 15s}, this,
                   [this](const ProgramResult& result) {
                       m_reading = nullptr;
                       if (result.ok) {
                           m_problem.clear();
                           show(m_cluster ? core::columnsTable(QString::fromUtf8(result.output))
                                          : core::jsonLines(result.output, dockerKeys(m_kind)));
                       } else {
                           const QString said =
                               QString::fromUtf8(result.error).trimmed().section(u'\n', -1);
                           m_problem = said.isEmpty() ? tr("No answer.") : said;
                       }
                       emit changed();
                   });
    if (m_kind == u"containers" || m_kind == u"pods") {
        readUse();
    }
    emit changed();
}

void Containers::readUse() {
    if (!m_readingUse.isNull()) {
        return;
    }
    QStringList arguments{u"stats"_s, u"--no-stream"_s, u"--format={{json .}}"_s};
    if (m_cluster) {
        arguments = {u"top"_s, u"pods"_s, u"--no-headers"_s};
        if (m_space.isEmpty()) {
            arguments << u"--all-namespaces"_s;
        }
    }
    m_readingUse = runProgram(
        {.command = command(arguments, m_space), .input = {}, .limit = 15s}, this,
        [this](const ProgramResult& result) {
            m_readingUse = nullptr;
            m_use.clear();
            if (m_cluster) { // Needs the metrics server; without it there is no use to show.
                for (const QString& line :
                     QString::fromUtf8(result.output).split(u'\n', Qt::SkipEmptyParts)) {
                    QStringList words = line.simplified().split(u' ');
                    if (!m_space.isEmpty()) {
                        words.prepend(m_space);
                    }
                    if (words.size() == 4) {
                        m_use.insert(words.at(0) + u'/' + words.at(1), words.sliced(2));
                    }
                }
            } else {
                const core::Table table =
                    core::jsonLines(result.output, {u"Name"_s, u"CPUPerc"_s, u"MemUsage"_s});
                for (const QStringList& row : table.rows) {
                    m_use.insert(row.at(0), row.sliced(1));
                }
            }
            if (!m_plain.columns.isEmpty()) {
                show(m_plain);
            }
        });
}

void Containers::show(core::Table table) {
    m_plain = table;
    // In kubectl's table the namespace is only there for all of them.
    const qsizetype name = table.columns.indexOf(m_cluster ? u"NAME"_s : u"Names"_s);
    const qsizetype space = table.columns.indexOf(u"NAMESPACE"_s);
    if (name >= 0 && (m_kind == u"containers" || m_kind == u"pods") &&
        (!m_cluster || !m_use.isEmpty())) {
        table.columns.insert(name + 1, m_cluster ? u"CPU"_s : u"Processor"_s);
        table.columns.insert(name + 2, m_cluster ? u"MEMORY"_s : u"Memory"_s);
        for (QStringList& row : table.rows) {
            const QString key = m_cluster
                                    ? (space >= 0 ? row.at(space) : m_space) + u'/' + row.at(name)
                                    : row.at(name);
            const QStringList use = m_use.value(key, {QString(), QString()});
            row.insert(name + 1, use.at(0));
            row.insert(name + 2, use.at(1));
        }
    }
    m_rows.show(std::move(table));
}

QVariantList Containers::actions(int row) const {
    if (row < 0 || row >= m_rows.count()) {
        return {};
    }
    const auto action = [](const QString& id, const QString& title, const QString& icon,
                           const QString& asks = {}) {
        return QVariantMap{
            {u"id"_s, id}, {u"title"_s, title}, {u"icon"_s, icon}, {u"asks"_s, asks}};
    };
    const QVariantMap entry = m_rows.entry(row);
    const QString name = entry.value(m_cluster ? u"NAME"_s : u"Names"_s).toString();
    QVariantList result;
    if (m_cluster) {
        static const QStringList kRestarts{u"deployments"_s, u"statefulsets"_s, u"daemonsets"_s};
        const bool pod = m_kind == u"pods";
        if (pod || kRestarts.contains(m_kind) || m_kind == u"jobs") {
            result << action(u"log"_s, tr("Log"), u"text"_s);
        }
        if (pod) {
            result << action(u"shell"_s, tr("Shell"), u"code"_s);
        }
        if (m_kind != u"events") {
            result << action(u"about"_s, tr("Details"), u"info"_s);
        }
        if (kRestarts.contains(m_kind)) {
            result << action(u"restart"_s, tr("Restart"), u"play"_s,
                             tr("Restart %1 in %2? Its pods are replaced one after another.")
                                 .arg(name, m_context));
        }
        if (pod) {
            result << action(u"delete"_s, tr("Delete"), u"trash"_s,
                             tr("Delete the pod %1 in %2? What made it usually starts another.")
                                 .arg(name, m_context));
        }
        return result;
    }
    if (m_kind == u"containers") {
        const bool runs = entry.value(u"State"_s).toString() == u"running";
        result << action(u"log"_s, tr("Log"), u"text"_s);
        if (runs) {
            result << action(u"shell"_s, tr("Shell"), u"code"_s)
                   << action(u"restart"_s, tr("Restart"), u"play"_s, tr("Restart %1?").arg(name))
                   << action(u"stop"_s, tr("Stop"), u"close"_s, tr("Stop %1?").arg(name));
        } else {
            result << action(u"start"_s, tr("Start"), u"play"_s)
                   << action(u"delete"_s, tr("Delete"), u"trash"_s,
                             tr("Delete the container %1? What it wrote outside its volumes is "
                                "lost.")
                                 .arg(name));
        }
    }
    result << action(u"about"_s, tr("Details"), u"info"_s);
    return result;
}

void Containers::act(int row, const QString& action) {
    const QVariantMap entry = m_rows.entry(row);
    const bool known = std::ranges::any_of(actions(row), [&action](const QVariant& one) {
        return one.toMap().value(u"id"_s) == action;
    });
    if (!known) {
        return;
    }
    QString name = entry.value(m_cluster ? u"NAME"_s : u"Names"_s).toString();
    if (!m_cluster && m_kind != u"containers") {
        name = entry.value(m_kind == u"images" ? u"ID"_s : u"Name"_s).toString();
    }
    const QString space = m_space.isEmpty() ? entry.value(u"NAMESPACE"_s).toString() : m_space;
    const QString what = m_kind + u'/' + name;
    if (action == u"log") {
        follow(name,
               command(m_cluster ? QStringList{u"logs"_s, u"--follow"_s, u"--tail=500"_s,
                                               u"--all-containers"_s, what}
                                 : QStringList{u"logs"_s, u"--follow"_s, u"--tail=500"_s, name},
                       space));
        return;
    }
    if (action == u"about") {
        follow(name, command(m_cluster ? QStringList{u"describe"_s, what}
                                       : QStringList{u"inspect"_s, name},
                             space));
        return;
    }
    if (action == u"shell") {
        const QStringList shell = m_cluster
                                      ? QStringList{u"exec"_s, u"-it"_s, what, u"--"_s, u"sh"_s}
                                      : QStringList{u"exec"_s, u"-it"_s, name, u"sh"_s};
        QStringList full = command(shell, space);
        full.removeAll(u"--request-timeout=8s"_s); // It would end the shell.
        m_problem = launch::inTerminal(full, true);
        emit changed();
        return;
    }
    QStringList arguments{action, name};
    if (m_cluster) {
        arguments = action == u"restart" ? QStringList{u"rollout"_s, u"restart"_s, what}
                                         : QStringList{u"delete"_s, what, u"--wait=false"_s};
    } else if (action == u"delete") {
        arguments = {u"rm"_s, name}; // Not of one that runs.
    }
    runProgram({.command = command(arguments, space), .input = {}, .limit = 40s}, this,
               [this](const ProgramResult& result) {
                   refresh();
                   if (!result.ok) {
                       m_problem = QString::fromUtf8(result.error).trimmed().section(u'\n', -1);
                       emit changed();
                   }
               });
}

void Containers::follow(const QString& title, const QStringList& command) {
    closeLines();
    m_linesTitle = title;
    auto* process = new QProcess(this);
    m_follower = process;
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QIODevice::readyRead, this, [this, process] {
        m_waiting += process->readAll();
        if (m_waiting.size() > kMostWaiting) { // It talks faster than anyone reads.
            m_waiting = m_waiting.last(kMostWaiting);
        }
        if (!m_soon.isActive()) {
            m_soon.start();
        }
    });
    connect(process, &QProcess::finished, this, [this, process] {
        process->deleteLater();
        m_follower = nullptr;
        m_waiting += '\n';
        takeLines();
        emit linesChanged();
    });
    QStringList arguments = command.sliced(1);
    arguments.removeAll(u"--request-timeout=8s"_s); // A log goes on for longer.
    process->start(command.constFirst(), arguments, QIODevice::ReadOnly);
    emit linesChanged();
}

void Containers::takeLines() {
    const qsizetype end = m_waiting.lastIndexOf('\n');
    if (end < 0) {
        return;
    }
    QStringList fresh = plain(QString::fromUtf8(m_waiting.first(end))).split(u'\n');
    m_waiting = m_waiting.sliced(end + 1);
    if (fresh.size() > kMostLines) {
        fresh = fresh.last(kMostLines);
    }
    const auto before = m_lines.rowCount();
    const auto size = static_cast<int>(fresh.size());
    if (const int over = before + size - static_cast<int>(kMostLines); over > 0) {
        m_lines.removeRows(0, over);
    }
    const int at = m_lines.rowCount();
    m_lines.insertRows(at, size);
    for (int i = 0; i < size; ++i) {
        m_lines.setData(m_lines.index(at + i), fresh.at(i));
    }
}

void Containers::closeLines() {
    if (QProcess* process = m_follower) {
        m_follower = nullptr;
        process->disconnect(this);
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        process->kill();
    }
    m_soon.stop();
    m_waiting.clear();
    m_lines.setStringList({});
    m_linesTitle.clear();
    emit linesChanged();
}

void Containers::copyLines() const {
    launch::copy(m_lines.stringList().join(u'\n'));
}

} // namespace daylayer::app
