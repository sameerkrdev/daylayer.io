// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

#include <chrono>
#include <functional>

class QObject;
class QProcess;

namespace daylayer::app {

// An optional program on this computer that works on data and answers with data, such as Tesseract.
// Unlike launch::run(), what it answers and what it complains about stay apart.
struct ProgramJob {
    QStringList command; // The program, then its arguments; no shell reads them.
    QByteArray input;
    std::chrono::seconds limit{60};
    bool gentle = false; // One thread only, for work that nobody waits for.
    // Added to its environment; for a password, which others could read in the arguments.
    QHash<QString, QString> environment{};
};

struct ProgramResult {
    bool ok = false; // It ran to its end and said that it worked.
    QByteArray output;
    QByteArray error;
};

// Runs in the background; `done` follows once, unless `context` or the returned process is
// deleted before. Deleting the process stops the program.
QProcess* runProgram(const ProgramJob& job, QObject* context,
                     const std::function<void(const ProgramResult&)>& done);

} // namespace daylayer::app
