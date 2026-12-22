// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/tools/built_in_tools.h"
#include "ai/tools/mcp_connection.h"
#include "ai/tools/mcp_sign_in.h"
#include "ai/tools/tool_run.h"
#include "core/ai/tools/mcp.h"
#include "core/ai/tools/tool.h"
#include "core/ai/tools/tool_settings.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>

namespace daylayer::app {

// The tools of the AI (AI-110 to AI-134, ADR 0026): what is on, what the user is asked, the MCP
// servers, skills, projects and the log. Which chat may use what is decided here and in core, and
// never by the model.
class AiTools : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(AiToolsBackend)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // The switch for tools, servers, automations and `daylayer mcp`.
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    // Whether `daylayer mcp` is answered (AI-132).
    Q_PROPERTY(bool shares READ shares WRITE setShares NOTIFY changed)
    // [{name, title, description, group, kind, on, always, canAlways, shared, canShare, server}],
    // `kind` being "reads", "changes", "sends" or "runs".
    Q_PROPERTY(QVariantList tools READ toolRows NOTIFY changed)
    Q_PROPERTY(QStringList folders READ folders NOTIFY changed)
    // {kind, address, hasKey}
    Q_PROPERTY(QVariantMap search READ search NOTIFY changed)
    // [{id, name, what, on, state, problem, log, variables, header, program, arguments, address,
    //   instructions, clientId, signedIn, canSignIn}]
    Q_PROPERTY(QVariantList servers READ serverRows NOTIFY changed)
    // The sign-in in the browser that is on its way, as McpSignIn::row() gives it, with the
    // `problem` of the last one; without an `id` there is none (AI-190).
    Q_PROPERTY(QVariantMap signIn READ signIn NOTIFY changed)
    // What a chat can be kept from: [{group, name}] (AI-192).
    Q_PROPERTY(QVariantList groups READ groups NOTIFY changed)
    // Servers of an imported file, to look at before one is added: [{name, what, variables, note}]
    Q_PROPERTY(QVariantList imports READ importRows NOTIFY changed)
    Q_PROPERTY(QStringList skillFolders READ skillFolders NOTIFY changed)
    // [{name, description, folder, on}]
    Q_PROPERTY(QVariantList skills READ skillRows NOTIFY changed)
    // [{id, name, instructions, files, memory, memoryModel}]
    Q_PROPERTY(QVariantList projects READ projectRows NOTIFY changed)
    // Every call, the newest first: [{time, from, tool, arguments, outcome}] (AI-116).
    Q_PROPERTY(QVariantList calls READ calls NOTIFY logged)

public:
    explicit AiTools(const QString& folder, QObject* parent = nullptr);

    void setSources(const ToolSources& sources) { m_builtIn.setSources(sources); }
    [[nodiscard]] core::ToolSettings& settings() { return m_settings; }

    // For ToolRun.
    using Offered = std::function<void(const QList<core::AiTool>&)>;
    // The tools that this chat may use, after the servers they come from have started.
    void offer(const ToolChat& chat, QObject* context, const Offered& done);
    [[nodiscard]] core::Verdict verdict(const core::AiTool& tool, bool outside) const;
    [[nodiscard]] PreparedCall prepare(const core::AiTool& tool, const QJsonObject& arguments);
    struct Question {
        QString chat;
        bool automated = false;
        core::AiTool tool;
        QString effect;
        QJsonObject arguments;
        bool canAlways = false;
        QPointer<QObject> context; // Who asks; without it, the question goes.
        std::function<void(bool)> done;
        QString id{};
        // For a question of the model's: `effect` is the question, and `answered` gets what the
        // user says, or nothing.
        QStringList options{};
        std::function<void(const QString&)> answered{};
    };
    void askUser(Question question);
    // Takes back what `context` asked.
    void forget(const QObject* context);
    void log(const QString& from, const core::AiTool& tool, const QJsonObject& arguments,
             const QString& outcome);

    // For `daylayer mcp`.
    [[nodiscard]] QList<core::AiTool> sharedTools() const;
    void callShared(const core::AiTool& tool, const QJsonObject& arguments, const QString& client,
                    const PreparedCall::Done& done);

    // For Ai: what goes in front of a chat. `usesTools` is false for models without.
    [[nodiscard]] QString instructions(const ToolChat& chat, bool usesTools) const;
    [[nodiscard]] QString projectText(const QString& id) const;
    [[nodiscard]] bool projectHasFiles(const QString& id) const;
    // The project's name; empty when it is gone.
    [[nodiscard]] QString projectName(const QString& id) const;
    // What was noted in the project's chats (AI-168).
    [[nodiscard]] core::AiMemory projectMemory(const QString& id) const;
    void setProjectMemory(const QString& id, const core::AiMemory& memory);
    // Whether "@" in it names a tool, a server or a skill.
    [[nodiscard]] bool isMentioned(const QString& text) const;

    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] bool on() const { return m_settings.on(); }
    void setOn(bool on);
    [[nodiscard]] bool shares() const { return m_settings.shares(); }
    void setShares(bool shares);
    [[nodiscard]] QVariantList toolRows() const;
    [[nodiscard]] QStringList folders() const { return m_settings.folders(); }
    [[nodiscard]] QVariantMap search() const;
    [[nodiscard]] QVariantList serverRows() const;
    [[nodiscard]] QVariantMap signIn() const;
    [[nodiscard]] QVariantList groups() const;
    [[nodiscard]] QVariantList importRows() const;
    [[nodiscard]] QStringList skillFolders() const { return m_settings.skillFolders(); }
    [[nodiscard]] QVariantList skillRows() const;
    [[nodiscard]] QVariantList projectRows() const;
    [[nodiscard]] QVariantList calls() const { return m_log; }

    // What waits for the user in a chat: [{id, tool, server, kind, effect, arguments, canAlways,
    // asks, options}], `arguments` being [{name, value}] and `asks` whether it is a question.
    Q_INVOKABLE [[nodiscard]] QVariantList questions(const QString& chat) const;
    // `id` is the question's. `answer` is "yes", "always" or anything else for no; for a question
    // of the model's it is the answer.
    Q_INVOKABLE void reply(const QString& id, const QString& answer);
    // What "@" may name, of what starts with `typed`.
    Q_INVOKABLE [[nodiscard]] QVariantList mentions(const QString& typed) const;

    Q_INVOKABLE void setToolOn(const QString& name, bool on);
    Q_INVOKABLE void setToolShared(const QString& name, bool shared);
    Q_INVOKABLE void stopAlways(const QString& name);
    // Lets the user choose one.
    Q_INVOKABLE void addFolder();
    Q_INVOKABLE void removeFolder(const QString& folder);
    // Whether the keyring has a key for the search service; changed() follows.
    Q_INVOKABLE void lookForKey();
    // An empty `key` keeps the one there is.
    Q_INVOKABLE QString setSearch(const QString& kind, const QString& address, const QString& key);

    // {id, name, program, arguments: [], address, header, secrets: {name: value}}. An empty value
    // keeps the one there is. A problem, or nothing; it starts with the next chat that needs it.
    Q_INVOKABLE QString saveServer(const QVariantMap& entry);
    Q_INVOKABLE void removeServer(const QString& id);
    Q_INVOKABLE void setServerOn(const QString& id, bool on);
    Q_INVOKABLE void startServer(const QString& id);
    Q_INVOKABLE void stopServer(const QString& id);
    // Asks the server where it signs people in, which `signIn` then shows; the browser opens with
    // agreeToSignIn().
    Q_INVOKABLE void startSignIn(const QString& id);
    Q_INVOKABLE void agreeToSignIn();
    Q_INVOKABLE void cancelSignIn();
    // Deletes the tokens. The issuer is not told.
    Q_INVOKABLE void signOut(const QString& id);
    // Shows what a file with "mcpServers" has; nothing is added or started.
    Q_INVOKABLE void importServers();
    Q_INVOKABLE void readImport(const QString& json);
    Q_INVOKABLE QString addImport(int index);
    Q_INVOKABLE void dropImports();
    // How to set up another program for `daylayer mcp`, as "mcpServers".
    Q_INVOKABLE [[nodiscard]] static QString clientSetup();

    Q_INVOKABLE void addSkillFolder();
    Q_INVOKABLE void removeSkillFolder(const QString& folder);
    Q_INVOKABLE void setSkillOn(const QString& folder, bool on);

    // An empty `id` makes one. A problem, or nothing.
    Q_INVOKABLE QString saveProject(const QString& id, const QString& name,
                                    const QString& instructions, const QStringList& files);
    Q_INVOKABLE void removeProject(const QString& id);
    // Lets the user choose a file; fileChosen() follows.
    Q_INVOKABLE void chooseProjectFile();
    Q_INVOKABLE void clearLog();

signals:
    void changed();
    void logged();
    void questionsChanged();
    void fileChosen(const QString& path);
    void message(const QString& text);

private:
    // The only place that puts a card on the screen or, `settled`, takes it off again. The card's
    // id is the question's; its buttons are "no", "yes" and, with canAlways, "always", and a press
    // goes to reply(). Called only while the answer runs.
    void showCard(const Question& question, bool settled);
    [[nodiscard]] QVariantMap cardOf(const Question& question) const;
    void change();
    [[nodiscard]] QList<core::AiTool> allTools() const;
    [[nodiscard]] static const core::AiTool* find(const QList<core::AiTool>& all,
                                                  const QString& name);
    [[nodiscard]] bool isServerOn(const core::McpServer& server) const;
    // One that has not started yet; it is made from the settings.
    McpConnection* connection(const QString& id);
    void drop(const QString& id);
    [[nodiscard]] QStringList known() const;
    // Whether a server that is on is for this chat; `mentioned` as "@" names them.
    [[nodiscard]] bool isFor(const ToolChat& chat, const QStringList& mentioned,
                             const core::McpServer& server) const;
    void keepGrant(const QString& id, const core::oauth::Grant& grant);
    void setSignedIn(const QString& id, bool signedIn);
    void report(const QString& problem);
    [[nodiscard]] QList<core::AiTool> offeredNow(const ToolChat& chat) const;
    QString saveServer(core::McpServer server, const QHash<QString, QString>& secrets);
    [[nodiscard]] QString serverProblem(const core::McpServer& server) const;

    core::ToolSettings m_settings;
    QString m_logPath;
    BuiltInTools m_builtIn;
    QHash<QString, McpConnection*> m_connections; // By server.
    QList<Question> m_questions;
    QList<core::McpImport> m_imports;
    QPointer<McpSignIn> m_signIn;
    QVariantMap m_signInProblem; // {id, step, problem} of the last one.
    QVariantList m_log;
    bool m_hasKey = false; // For the search service.
    int m_revision = 0;
};

} // namespace daylayer::app
