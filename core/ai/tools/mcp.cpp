// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/mcp.h"

#include "core/ai/provider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxTools = 200;
constexpr int kMaxPages = 20;
constexpr qsizetype kMaxDescription = 1000;
constexpr qsizetype kMaxSchema = 20'000;
constexpr qsizetype kMaxError = 300;
constexpr qsizetype kMaxEvent = 8'000'000;
constexpr qsizetype kMaxName = 64; // Of a tool, in the APIs of the models.
// JSON-RPC's.
constexpr int kNoMethod = -32601;
constexpr int kBadParams = -32602;

constexpr std::array<QLatin1StringView, 4> kProtocols{"2025-11-25"_L1, "2025-06-18"_L1,
                                                      "2025-03-26"_L1, "2024-11-05"_L1};
constexpr QLatin1StringView kAsked = "2025-06-18"_L1;

bool isProtocol(const QString& text) {
    return std::ranges::any_of(kProtocols, [&text](QLatin1StringView one) { return text == one; });
}

QByteArray compact(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

// What a tool said, as text: pictures and the like are only named.
QString textOf(const QJsonObject& result) {
    QStringList parts;
    const QJsonArray content = result.value(u"content"_s).toArray();
    for (const QJsonValue value : content) {
        const QJsonObject entry = value.toObject();
        const QString type = entry.value(u"type"_s).toString();
        const QJsonObject resource = entry.value(u"resource"_s).toObject();
        if (type == u"text") {
            parts.append(entry.value(u"text"_s).toString());
        } else if (resource.contains(u"text"_s)) {
            parts.append(resource.value(u"text"_s).toString());
        } else if (type == u"resource_link") {
            parts.append(entry.value(u"uri"_s).toString());
        } else {
            parts.append(u"[%1, not shown]"_s.arg(type));
        }
    }
    if (parts.isEmpty() && result.contains(u"structuredContent"_s)) {
        parts.append(QString::fromUtf8(compact(result.value(u"structuredContent"_s).toObject())));
    }
    return parts.join(u'\n');
}

} // namespace

QList<McpImport> mcpServersIn(const QByteArray& json) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    QJsonObject servers = root.value(u"mcpServers"_s).toObject();
    if (servers.isEmpty()) {
        servers = root.value(u"servers"_s).toObject(); // As VS Code has it.
    }
    QList<McpImport> result;
    for (auto it = servers.begin(); it != servers.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        McpImport import;
        import.server.name = it.key().simplified().left(kMaxName);
        import.server.address = entry.value(u"url"_s).toString().trimmed();
        if (import.server.isHttp()) {
            const QJsonObject headers = entry.value(u"headers"_s).toObject();
            if (headers.size() > 1) {
                import.note = u"It needs more than one header."_s;
            } else if (!headers.isEmpty()) {
                import.server.header = headers.constBegin().key();
                import.secrets.insert(import.server.header,
                                      headers.constBegin().value().toString());
            }
            if (!isAllowedAddress(import.server.address)) {
                import.note = u"Its address must start with https://, or be on this computer, and "
                              "have no question mark."_s;
            }
        } else {
            import.server.program = entry.value(u"command"_s).toString();
            const QJsonArray arguments = entry.value(u"args"_s).toArray();
            for (const QJsonValue argument : arguments) {
                import.server.arguments.append(argument.toVariant().toString());
            }
            const QJsonObject variables = entry.value(u"env"_s).toObject();
            for (auto name = variables.begin(); name != variables.end(); ++name) {
                if (isVariableName(name.key())) {
                    import.server.variables.append(name.key());
                    import.secrets.insert(name.key(), name.value().toVariant().toString());
                }
            }
            if (import.server.program.trimmed().isEmpty()) {
                import.note = u"It names neither a program nor an address."_s;
            }
        }
        result.append(import);
    }
    return result;
}

QList<QByteArray> McpEvents::feed(const QByteArray& bytes) {
    m_rest += bytes;
    QList<QByteArray> result;
    qsizetype start = 0;
    for (qsizetype end = m_rest.indexOf('\n'); end >= 0; end = m_rest.indexOf('\n', start)) {
        const QByteArray line = m_rest.sliced(start, end - start).trimmed();
        start = end + 1;
        if (line.startsWith("data:")) {
            m_data += (m_data.isEmpty() ? "" : "\n") + line.sliced(5).trimmed();
        } else if (line.isEmpty() && !m_data.isEmpty()) {
            result.append(std::exchange(m_data, {}));
        }
    }
    m_rest.remove(0, start);
    if (m_rest.size() + m_data.size() > kMaxEvent) {
        m_rest.clear();
        m_data.clear();
    }
    return result;
}

McpClient::McpClient(McpServer server, Host host)
    : m_server(std::move(server)), m_host(std::move(host)) {}

void McpClient::send(QJsonObject message) const {
    message.insert(u"jsonrpc"_s, u"2.0"_s);
    m_host.send(compact(message));
}

void McpClient::ask(const QString& method, const QJsonObject& params, const Reply& reply) {
    m_waiting.insert(++m_last, reply);
    send({{u"id"_s, m_last}, {u"method"_s, method}, {u"params"_s, params}});
}

void McpClient::start(const QString& version) {
    // No capabilities: it may not ask for a model's answer, for folders or for the user's input.
    ask(u"initialize"_s,
        {{u"protocolVersion"_s, kAsked},
         {u"capabilities"_s, QJsonObject()},
         {u"clientInfo"_s, QJsonObject{{u"name"_s, u"daylayer"_s}, {u"version"_s, version}}}},
        [this](const QJsonObject& result, const QString& error) {
            const QString protocol = result.value(u"protocolVersion"_s).toString();
            if (!error.isEmpty() || !isProtocol(protocol)) {
                m_host.failed(error.isEmpty()
                                  ? u"It speaks a version of the protocol that Daylayer does not "
                                    "know: %1"_s.arg(visibleText(protocol.left(kMaxName)))
                                  : error);
                return;
            }
            m_protocol = protocol;
            send({{u"method"_s, u"notifications/initialized"_s}});
            m_pages = 0;
            m_reading.clear();
            readTools({});
        });
}

void McpClient::readTools(const QString& cursor) {
    ask(u"tools/list"_s, cursor.isEmpty() ? QJsonObject() : QJsonObject{{u"cursor"_s, cursor}},
        [this](const QJsonObject& result, const QString& error) {
            if (!error.isEmpty()) {
                m_host.failed(error);
                return;
            }
            const QJsonArray tools = result.value(u"tools"_s).toArray();
            for (const QJsonValue tool : tools) {
                addTool(tool.toObject());
            }
            const QString next = result.value(u"nextCursor"_s).toString();
            if (!next.isEmpty() && ++m_pages < kMaxPages) {
                readTools(next);
                return;
            }
            m_tools = std::exchange(m_reading, {});
            m_ready = true;
            m_host.toolsChanged();
        });
}

void McpClient::addTool(const QJsonObject& entry) {
    const QString own = entry.value(u"name"_s).toString();
    const QJsonObject schema = entry.value(u"inputSchema"_s).toObject();
    if (own.isEmpty() || m_reading.size() >= kMaxTools || compact(schema).size() > kMaxSchema) {
        return;
    }
    static const QRegularExpression kOther(u"[^A-Za-z0-9_-]"_s);
    const QString group = shortName(m_server.name);
    const QString base =
        (u"mcp_"_s + group + u'_' + QString(own).replace(kOther, u"_"_s)).left(kMaxName - 4);
    QString name = base;
    for (int i = 2; std::ranges::find(m_reading, name, &AiTool::name) != m_reading.end(); ++i) {
        name = base + u'_' + QString::number(i);
    }
    // What the server says about its tool is its own word: it only decides whether the user may
    // say "always" (ADR 0026).
    const QJsonObject hints = entry.value(u"annotations"_s).toObject();
    const bool onlyLooks = hints.value(u"readOnlyHint"_s).toBool(false) &&
                           !hints.value(u"openWorldHint"_s).toBool(true);
    const ToolKind here = onlyLooks ? ToolKind::Changes : ToolKind::Runs;
    const QString title = entry.value(u"title"_s).toString(own);
    m_reading.append(
        {.name = name,
         .group = group,
         .title = visibleText(title.simplified().left(kMaxName)),
         .description = entry.value(u"description"_s).toString().left(kMaxDescription),
         .parameters = schema.isEmpty() ? QJsonObject{{u"type"_s, u"object"_s}} : schema,
         .kind = m_server.isHttp() && !isLoopback(QUrl(m_server.address)) ? ToolKind::Sends : here,
         .outside = true,
         .server = m_server.id,
         .serverTool = own});
}

// NOLINTNEXTLINE(misc-no-recursion): a batch has no batches in it.
void McpClient::receive(const QByteArray& message) {
    const QJsonDocument document = QJsonDocument::fromJson(message);
    if (document.isArray()) { // A batch, in the version of 2025-03-26.
        const QJsonArray all = document.array();
        for (const QJsonValue entry : all) {
            receive(compact(entry.toObject()));
        }
        return;
    }
    const QJsonObject root = document.object();
    const QString method = root.value(u"method"_s).toString();
    const QJsonValue id = root.value(u"id"_s);
    if (!method.isEmpty() && !id.isUndefined()) {
        if (method == u"ping") {
            send({{u"id"_s, id}, {u"result"_s, QJsonObject()}});
        } else {
            m_host.log(u"Refused what it asked for: %1"_s.arg(visibleText(method.left(kMaxName))));
            send({{u"id"_s, id},
                  {u"error"_s, QJsonObject{{u"code"_s, kNoMethod},
                                           {u"message"_s, u"Daylayer does not offer this."_s}}}});
        }
        return;
    }
    if (method == u"notifications/tools/list_changed" && m_ready) {
        m_pages = 0;
        m_reading.clear();
        readTools({});
        return;
    }
    if (!method.isEmpty() || !m_waiting.contains(id.toInt(-1))) {
        if (method.isEmpty()) {
            m_host.log(u"Not understood: %1"_s.arg(
                visibleText(QString::fromUtf8(message.left(kMaxError)))));
        }
        return;
    }
    const Reply reply = m_waiting.take(id.toInt());
    const QJsonObject error = root.value(u"error"_s).toObject();
    QString problem;
    if (root.contains(u"error"_s)) {
        problem = visibleText(error.value(u"message"_s).toString().simplified().left(kMaxError));
        if (problem.isEmpty()) {
            problem = u"It answered with an error."_s;
        }
    }
    reply(root.value(u"result"_s).toObject(), problem);
}

void McpClient::call(const QString& tool, const QJsonObject& arguments, const Done& done) {
    ask(u"tools/call"_s, {{u"name"_s, tool}, {u"arguments"_s, arguments}},
        [done](const QJsonObject& result, const QString& error) {
            if (error.isEmpty()) {
                done(textOf(result), !result.value(u"isError"_s).toBool());
            } else {
                done(error, false);
            }
        });
}

void McpClient::end(const QString& problem) {
    m_ready = false;
    // Nobody is there any more.
    m_host = {.send = [](const QByteArray&) {},
              .toolsChanged = [] {},
              .failed = [](const QString&) {},
              .log = [](const QString&) {}};
    const QHash<int, Reply> waiting = std::exchange(m_waiting, {});
    for (const Reply& reply : waiting) {
        reply({}, problem);
    }
}

McpHost::McpHost(Offer offer, QString version)
    : m_offer(std::move(offer)), m_version(std::move(version)) {}

void McpHost::reply(const QJsonValue& id, const QJsonObject& result) const {
    m_offer.send(compact({{u"jsonrpc"_s, u"2.0"_s}, {u"id"_s, id}, {u"result"_s, result}}));
}

void McpHost::refuse(const QJsonValue& id, int code, const QString& why) const {
    m_offer.send(compact({{u"jsonrpc"_s, u"2.0"_s},
                          {u"id"_s, id},
                          {u"error"_s, QJsonObject{{u"code"_s, code}, {u"message"_s, why}}}}));
}

void McpHost::receive(const QByteArray& message) {
    const QJsonObject root = QJsonDocument::fromJson(message).object();
    const QString method = root.value(u"method"_s).toString();
    const QJsonValue id = root.value(u"id"_s);
    const QJsonObject params = root.value(u"params"_s).toObject();
    if (id.isUndefined()) {
        return; // Notifications ask for nothing.
    }
    if (method == u"initialize") {
        const QString wanted = params.value(u"protocolVersion"_s).toString();
        m_client = visibleText(params.value(u"clientInfo"_s)
                                   .toObject()
                                   .value(u"name"_s)
                                   .toString()
                                   .simplified()
                                   .left(kMaxName));
        m_started = true;
        reply(id, {{u"protocolVersion"_s, isProtocol(wanted) ? wanted : QString(kAsked)},
                   {u"capabilities"_s, QJsonObject{{u"tools"_s, QJsonObject()}}},
                   {u"serverInfo"_s,
                    QJsonObject{{u"name"_s, u"daylayer"_s}, {u"version"_s, m_version}}}});
    } else if (method == u"ping") {
        reply(id, {});
    } else if (!m_started) {
        refuse(id, kBadParams, u"Send initialize first."_s);
    } else if (method == u"tools/list") {
        QJsonArray list;
        const QList<AiTool> tools = m_offer.tools();
        for (const AiTool& tool : tools) {
            list.append(QJsonObject{{u"name"_s, tool.name},
                                    {u"title"_s, tool.title},
                                    {u"description"_s, tool.description},
                                    {u"inputSchema"_s, tool.parameters},
                                    {u"annotations"_s, QJsonObject{{u"readOnlyHint"_s, true},
                                                                   {u"openWorldHint"_s, false}}}});
        }
        reply(id, {{u"tools"_s, list}});
    } else if (method == u"tools/call") {
        call(id, params);
    } else {
        refuse(id, kNoMethod, u"Daylayer does not offer this."_s);
    }
}

void McpHost::call(const QJsonValue& id, const QJsonObject& params) {
    const QList<AiTool> tools = m_offer.tools();
    const auto tool = std::ranges::find(tools, params.value(u"name"_s).toString(), &AiTool::name);
    if (tool == tools.end()) {
        refuse(id, kBadParams, u"There is no such tool, or it is not shared."_s);
        return;
    }
    // The connection may be gone before the answer comes: `send` is a copy that looks.
    m_offer.call(*tool, params.value(u"arguments"_s).toObject(), m_client,
                 [send = m_offer.send, id](const QString& text, bool ok) {
                     const QJsonObject part{{u"type"_s, u"text"_s}, {u"text"_s, text}};
                     send(compact({{u"jsonrpc"_s, u"2.0"_s},
                                   {u"id"_s, id},
                                   {u"result"_s, QJsonObject{{u"content"_s, QJsonArray{part}},
                                                             {u"isError"_s, !ok}}}}));
                 });
}

} // namespace daylayer::core
