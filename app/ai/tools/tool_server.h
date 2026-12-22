// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLocalServer>
#include <QObject>

namespace daylayer::app {

class AiTools;

// Daylayer as an MCP server (AI-132, ADR 0027): a socket that exists only while the user has it on,
// for `daylayer mcp`, which other programs start. It offers tools that read, each if shared.
class ToolServer : public QObject {
    Q_OBJECT

public:
    explicit ToolServer(AiTools& tools, QObject* parent = nullptr);

private:
    void update();
    void welcome();

    AiTools& m_tools;
    QLocalServer m_server;
};

// `daylayer mcp`: passes lines between standard input and output and the running app. Needs a
// QCoreApplication; returns the exit code.
int runToolProxy();

// Passes bytes between standard input and output and the running app's socket at `path`, until one
// side ends. Writes `unreachable` to standard error when nobody listens there.
int passStandardIo(const QString& path, const QString& unreachable);

} // namespace daylayer::app
