// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/extension_process.h"

#include "core/ai/private_file.h"
#include "core/ai/tools/tool.h"
#include "extensions/sandbox.h"

#include <QProcess>

#include <sys/types.h>

#include <chrono>
#include <csignal>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr std::chrono::seconds kPatience{30};
constexpr std::chrono::minutes kIdle{2};
constexpr std::chrono::seconds kGoodbye{2};
constexpr qsizetype kMostLines = 300;
constexpr qsizetype kLongestLine = 500;
constexpr qint64 kMostUnsent = 2'000'000;

QString nameOf(core::ExtensionMessage::Kind kind) {
    using Kind = core::ExtensionMessage::Kind;
    switch (kind) {
    case Kind::Page:
        return u"page"_s;
    case Kind::Error:
        return u"error"_s;
    case Kind::Toast:
        return u"toast"_s;
    case Kind::Notify:
        return u"notify"_s;
    case Kind::Card:
        return u"card"_s;
    case Kind::Close:
        return u"close"_s;
    }
    return {};
}

// The program and all it started: it leads a session, and so a group, of its own.
void killAll(const QProcess& process) {
    if (const auto id = static_cast<pid_t>(process.processId()); id > 0) {
        ::kill(-id, SIGKILL);
    }
}

} // namespace

ExtensionProcess::ExtensionProcess(Setup setup, QObject* parent)
    : QObject(parent), m_setup(std::move(setup)) {
    m_clock.start();
    m_patience.setSingleShot(true);
    m_patience.setInterval(kPatience);
    connect(&m_patience, &QTimer::timeout, this,
            [this] { fail(tr("It did not answer in time, so it was stopped.")); });
    m_idle.setSingleShot(true);
    m_idle.setInterval(kIdle);
    connect(&m_idle, &QTimer::timeout, this, &ExtensionProcess::stop);
}

ExtensionProcess::~ExtensionProcess() {
    if (m_process != nullptr) {
        m_process->disconnect(this);
        killAll(*m_process);
        m_process->waitForFinished(1000);
    }
}

void ExtensionProcess::note(const QString& line) {
    m_log.append(core::visibleText(line.left(kLongestLine)));
    if (m_log.size() > kMostLines) {
        m_log.removeFirst();
    }
    emit logChanged();
}

void ExtensionProcess::setInUse(bool inUse) {
    m_inUse = inUse;
    if (inUse) {
        m_idle.stop();
    } else if (m_process != nullptr) {
        m_idle.start();
    }
}

void ExtensionProcess::ask(const QByteArray& message) {
    if (m_process == nullptr) {
        start();
    }
    if (m_process == nullptr) {
        return; // ended() says why.
    }
    if (m_process->bytesToWrite() > kMostUnsent) {
        fail(tr("It does not read what it is asked, so it was stopped."));
        return;
    }
    m_process->write(message);
    m_patience.start();
    if (!m_inUse) {
        m_idle.start();
    }
}

void ExtensionProcess::start() {
    core::makePrivateFolder(m_setup.data);
    const sandbox::Start start =
        sandbox::prepare(m_setup.manifest, m_setup.folder, m_setup.data, m_setup.boxed);
    if (!start.problem.isEmpty()) {
        note(start.problem);
        // Later: the one who asks is not ready to hear it.
        QMetaObject::invokeMethod(
            this, [this, problem = start.problem] { emit ended(problem); }, Qt::QueuedConnection);
        return;
    }
    m_rest.clear();
    m_guard = {};
    m_process = new QProcess(this);
    m_process->setProcessEnvironment(start.environment);
    m_process->setWorkingDirectory(m_setup.folder);
    // Nothing of Daylayer's own, such as its connection to the desktop, stays open in it.
    m_process->setUnixProcessParameters(QProcess::UnixProcessFlag::CloseFileDescriptors |
                                        QProcess::UnixProcessFlag::CreateNewSession |
                                        QProcess::UnixProcessFlag::ResetSignalHandlers);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &ExtensionProcess::readAnswers);
    connect(m_process, &QProcess::readyReadStandardError, this, &ExtensionProcess::readComplaints);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            fail(tr("Its program could not be started."));
        }
    });
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const bool well = status == QProcess::NormalExit && code == 0 && !m_patience.isActive();
        const QString problem = well ? QString() : tr("It ended by itself (%1).").arg(code);
        note(tr("Ended (%1).").arg(code));
        letGo(true);
        emit ended(problem);
    });
    note(tr("Started."));
    m_process->start(start.command.constFirst(), start.command.sliced(1));
}

bool ExtensionProcess::isFlood(int messages, qint64 bytes) {
    if (m_guard.take(m_clock.elapsed(), messages, bytes)) {
        return false;
    }
    fail(tr("It sent far too much, so it was stopped."));
    return true;
}

void ExtensionProcess::readComplaints() {
    const QByteArray all = m_process->readAllStandardError();
    constexpr qsizetype kShown = 20'000;
    const QStringList lines = QString::fromUtf8(all.left(kShown)).split(u'\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        note(line.trimmed());
    }
    (void)isFlood(0, all.size());
}

void ExtensionProcess::readAnswers() {
    const QByteArray more = m_process->readAllStandardOutput();
    if (isFlood(0, more.size())) {
        return;
    }
    m_rest += more;
    qsizetype start = 0;
    for (qsizetype end = m_rest.indexOf('\n'); end >= 0; end = m_rest.indexOf('\n', start)) {
        const QByteArray line = m_rest.sliced(start, end - start).trimmed();
        start = end + 1;
        if (line.isEmpty()) {
            continue;
        }
        if (isFlood(1, 0)) {
            return;
        }
        QString problem;
        const auto message = core::parseExtensionMessage(line, problem);
        if (!message) {
            fail(tr("It said something that Daylayer does not understand: %1").arg(problem));
            return;
        }
        note(message->answers > 0
                 ? u"← %1, for %2"_s.arg(nameOf(message->kind)).arg(message->answers)
                 : u"← "_s + nameOf(message->kind));
        if (message->answers == m_number) {
            m_patience.stop();
        }
        emit said(*message);
        if (m_process == nullptr) {
            return; // What it said ended it.
        }
    }
    m_rest.remove(0, start);
    if (m_rest.size() > core::kLongestMessage) {
        fail(tr("It sent far too much, so it was stopped."));
    }
}

void ExtensionProcess::fail(const QString& problem) {
    if (m_process == nullptr) {
        return;
    }
    note(problem);
    letGo(true);
    emit ended(problem);
}

void ExtensionProcess::stop() {
    if (m_process != nullptr) {
        m_process->write(core::quitMessage());
        note(tr("Asked to quit."));
        letGo(false);
        emit ended({});
    }
}

void ExtensionProcess::letGo(bool now) {
    m_patience.stop();
    m_idle.stop();
    m_rest.clear();
    QProcess* process = std::exchange(m_process, nullptr);
    if (process == nullptr) {
        return;
    }
    process->disconnect(this);
    if (process->state() == QProcess::NotRunning) {
        process->deleteLater();
        return;
    }
    connect(process, &QProcess::finished, process, &QObject::deleteLater);
    if (now) {
        killAll(*process);
        return;
    }
    process->closeReadChannel(QProcess::StandardOutput); // Nobody listens any more.
    process->closeReadChannel(QProcess::StandardError);
    process->closeWriteChannel(); // After what is still to be written.
    QTimer::singleShot(kGoodbye, process, [process] { killAll(*process); });
}

} // namespace daylayer::app
