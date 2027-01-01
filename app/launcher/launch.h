// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <chrono>
#include <functional>

class QObject;

// Starting programs and opening files. Programs always get a list of arguments, never a command
// line for a shell to read. Each function returns a message for the user, empty on success.
namespace daylayer::app::launch {

[[nodiscard]] QString start(const QStringList& command, const QString& directory = {});
// `keepOpen` leaves the terminal window there when the program ends, to read what it said.
[[nodiscard]] QString inTerminal(const QStringList& command, bool keepOpen,
                                 const QString& directory = {});
// Runs to the end, waiting a few seconds at most, and gives what it wrote or an error.
[[nodiscard]] QString output(const QStringList& command, bool& ok);

struct Job {
    QStringList command;
    QByteArray input; // For its standard input.
    QString directory;
    std::chrono::seconds limit{60};
};
// Runs in the background; `done` gets what it wrote, or an error, unless `context` is gone.
void run(const Job& job, QObject* context, const std::function<void(const QString&, bool)>& done);
// A desktop notification. An urgent one stays until it is closed.
void notify(const QString& title, const QString& text, bool urgent = false);
// One that says that something is on or off now, for what cannot be seen by itself. It takes the
// place of the one before and does not stay in the list.
void tellState(const QString& title, const QString& text = {});

[[nodiscard]] QString open(const QUrl& url);
[[nodiscard]] QString showInFolder(const QString& path);
void copy(const QString& text);

} // namespace daylayer::app::launch
