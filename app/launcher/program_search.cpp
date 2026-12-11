// SPDX-License-Identifier: GPL-3.0-or-later
#include "program_search.h"

#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kTypingPause = 250ms;
constexpr qsizetype kMinQuery = 3;
constexpr qsizetype kMaxLines = 60;

} // namespace

ProgramSearch::ProgramSearch(QStringList command) : m_command(std::move(command)) {
    m_delay.setSingleShot(true);
    m_delay.setInterval(kTypingPause);
    connect(&m_delay, &QTimer::timeout, this, &ProgramSearch::start);
}

bool ProgramSearch::isAvailable() const {
    return !QStandardPaths::findExecutable(m_command.constFirst()).isEmpty();
}

QStringList ProgramSearch::search(const QString& query) {
    if (query != m_query) {
        m_query = query;
        m_lines.clear();
        if (query.size() >= kMinQuery) {
            m_delay.start();
        } else {
            m_delay.stop();
        }
    }
    return m_lines;
}

void ProgramSearch::start() {
    if (m_process != nullptr) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->deleteLater();
    }
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, [this, process = m_process.data()] {
        const QStringList lines =
            QString::fromUtf8(process->readAllStandardOutput()).split(u'\n', Qt::SkipEmptyParts);
        for (const QString& line : lines.first(std::min(lines.size(), kMaxLines))) {
            m_lines.append(line.trimmed());
        }
        process->deleteLater();
        emit found();
    });
    m_process->start(m_command.constFirst(), m_command.sliced(1) + QStringList{m_query},
                     QIODevice::ReadOnly);
}

} // namespace daylayer::app
