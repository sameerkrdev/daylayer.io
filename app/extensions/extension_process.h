// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/manifest.h"
#include "core/extensions/protocol.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class QProcess;

namespace daylayer::app {

// The running program of one extension (ADR 0033, ADR 0034). It is started by the first message,
// told to quit when it is idle, and killed when it hangs, floods or says something that is not in
// the protocol.
class ExtensionProcess : public QObject {
    Q_OBJECT

public:
    struct Setup {
        core::ExtensionManifest manifest;
        QString folder;
        QString data;
        bool boxed = true;
    };

    explicit ExtensionProcess(Setup setup, QObject* parent = nullptr);
    ~ExtensionProcess() override;
    Q_DISABLE_COPY_MOVE(ExtensionProcess)

    // The number for the next message, which the answer names. They only go up.
    [[nodiscard]] int nextNumber() { return ++m_number; }
    // Sends a message that waits for an answer; starts the program when it does not run.
    void ask(const QByteArray& message);
    // Lets it end by itself, then ends it.
    void stop();
    // While something of it shows, it is not idle.
    void setInUse(bool inUse);
    [[nodiscard]] bool isRunning() const { return m_process != nullptr; }

    // What it wrote to its standard error and what went wrong, the last lines. In memory only.
    // Never what was said, which may hold the user's texts and passwords.
    [[nodiscard]] const QStringList& log() const { return m_log; }

signals:
    void said(const daylayer::core::ExtensionMessage& message);
    // It ended, or could not be started. `problem` is for the user; empty when it just ended.
    void ended(const QString& problem);
    void logChanged();

private:
    void start();
    void readAnswers();
    void readComplaints();
    // Kills it, with everything it started.
    void fail(const QString& problem);
    // Forgets the process, which then ends by itself or is killed.
    void letGo(bool now);
    void note(const QString& line);
    [[nodiscard]] bool isFlood(int messages, qint64 bytes);

    Setup m_setup;
    QProcess* m_process = nullptr;
    QByteArray m_rest; // The start of a message.
    core::FloodGuard m_guard;
    QElapsedTimer m_clock;
    QTimer m_patience; // For an answer.
    QTimer m_idle;
    QStringList m_log;
    int m_number = 0;
    bool m_inUse = false;
};

} // namespace daylayer::app
