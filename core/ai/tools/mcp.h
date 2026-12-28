// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/tools/tool.h"

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

// The Model Context Protocol, as JSON-RPC messages without the way they travel (AI-128 to AI-132).
namespace daylayer::core {

// A server the user added. Values of `variables` and of `header` are in the keyring, never here.
struct McpServer {
    QString id;
    QString name;
    QString program; // Empty for a server that is reached over HTTP.
    QStringList arguments;
    QStringList variables; // Names.
    QString address;
    QString header; // Its name, such as "Authorization", or several with spaces between.
    bool on = false;
    QString instructions{}; // The user's, for the model, while its tools are offered (AI-191).
    QString clientId{};     // For a sign-in where Daylayer cannot register itself.
    bool signedIn = false;  // Its token is in the keyring (AI-190).

    [[nodiscard]] QStringList headers() const { return header.split(u' ', Qt::SkipEmptyParts); }
    [[nodiscard]] bool isHttp() const { return !address.isEmpty(); }
    bool operator==(const McpServer&) const = default;
};

// One to add, with the values that go to the keyring.
struct McpImport {
    McpServer server;
    QHash<QString, QString> secrets; // Values by the name of the variable or header.
    QString note;                    // Why it cannot be added; empty when it can.
};
// Those in the "mcpServers" of Claude Desktop, Cursor and others (AI-130).
[[nodiscard]] QList<McpImport> mcpServersIn(const QByteArray& json);

// Messages out of a stream of server-sent events, in pieces that end anywhere.
class McpEvents {
public:
    [[nodiscard]] QList<QByteArray> feed(const QByteArray& bytes);

private:
    QByteArray m_rest;
    QByteArray m_data;
};

// Daylayer's side of a talk with a server.
class McpClient {
public:
    // `text` is what the tool said; `ok` is false when it failed.
    using Done = std::function<void(const QString& text, bool ok)>;
    struct Host {
        std::function<void(const QByteArray& message)> send;
        std::function<void()> toolsChanged; // The tools were read, the first time or again.
        std::function<void(const QString& problem)> failed; // It cannot be used.
        std::function<void(const QString& line)> log;
    };

    McpClient(McpServer server, Host host);

    void start(const QString& version);
    // One message from the server.
    void receive(const QByteArray& message);
    void call(const QString& tool, const QJsonObject& arguments, const Done& done);
    // Everything that still waits fails with `problem`, and the host hears nothing more.
    void end(const QString& problem);
    [[nodiscard]] bool isReady() const { return m_ready; }
    // What was agreed on, for the header of HTTP requests.
    [[nodiscard]] const QString& protocol() const { return m_protocol; }
    [[nodiscard]] const QList<AiTool>& tools() const { return m_tools; }

private:
    using Reply = std::function<void(const QJsonObject& result, const QString& error)>;

    void ask(const QString& method, const QJsonObject& params, const Reply& reply);
    void send(QJsonObject message) const;
    void readTools(const QString& cursor);
    void addTool(const QJsonObject& entry);

    McpServer m_server;
    Host m_host;
    QHash<int, Reply> m_waiting;
    QList<AiTool> m_tools;
    QList<AiTool> m_reading; // The list while it arrives in pages.
    QString m_protocol;
    int m_last = 0;
    int m_pages = 0;
    bool m_ready = false;
};

// The other side: Daylayer as a server, for one client (AI-132).
class McpHost {
public:
    using Answer = std::function<void(const QString& text, bool ok)>;
    struct Offer {
        std::function<QList<AiTool>()> tools;
        // Calls a tool that is in tools(); `client` is what the other program calls itself.
        std::function<void(const AiTool& tool, const QJsonObject& arguments, const QString& client,
                           const Answer& answer)>
            call;
        std::function<void(const QByteArray& message)> send;
    };

    McpHost(Offer offer, QString version);
    void receive(const QByteArray& message);

private:
    void reply(const QJsonValue& id, const QJsonObject& result) const;
    void refuse(const QJsonValue& id, int code, const QString& why) const;
    void call(const QJsonValue& id, const QJsonObject& params);

    Offer m_offer;
    QString m_version;
    QString m_client;
    bool m_started = false;
};

} // namespace daylayer::core
