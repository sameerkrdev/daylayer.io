// SPDX-License-Identifier: GPL-3.0-or-later
#include "script_lines.h"

#include "launch.h"

#include <QFileInfo>

#include <chrono>

namespace daylayer::app {

namespace {

constexpr auto kLook = std::chrono::seconds(5);
constexpr auto kLimit = std::chrono::seconds(30);
constexpr qsizetype kLongestLine = 200;

} // namespace

ScriptLines::ScriptLines() {
    m_timer.setInterval(kLook);
    connect(&m_timer, &QTimer::timeout, this, &ScriptLines::runDue);
}

QString ScriptLines::line(const sources::InlineScript& script) {
    Known& known = m_known[script.path];
    known.script = script;
    return known.line;
}

void ScriptLines::setActive(bool active) {
    if (!active) {
        m_timer.stop();
        return;
    }
    m_timer.start();
    runDue();
}

void ScriptLines::runDue() {
    const QDateTime now = QDateTime::currentDateTime();
    QList<sources::InlineScript> due;
    for (const Known& known : std::as_const(m_known)) {
        if (known.script.every > 0 && !known.running &&
            (!known.ran.isValid() || known.ran.secsTo(now) >= known.script.every)) {
            due.append(known.script);
        }
    }
    for (const sources::InlineScript& script : std::as_const(due)) {
        run(script);
    }
}

void ScriptLines::run(const sources::InlineScript& script) {
    Known& known = m_known[script.path];
    if (known.running) {
        return;
    }
    if (!QFileInfo(script.path).isExecutable()) {
        m_known.remove(script.path); // It was deleted.
        return;
    }
    known.running = true;
    launch::run(
        {.command = {script.path}, .input = {}, .directory = script.directory, .limit = kLimit},
        this, [this, path = script.path](const QString& text, bool ok) {
            Known& ran = m_known[path];
            ran.running = false;
            ran.ran = QDateTime::currentDateTime();
            const QString line = text.trimmed().section(u'\n', 0, 0).left(kLongestLine);
            ran.line = line.isEmpty() && !ok ? sources::tr("It failed.") : line;
            emit changed();
        });
}

} // namespace daylayer::app
