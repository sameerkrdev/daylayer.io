// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/ai_library.h"
#include "core/ai/tools/mcp.h"
#include "core/ai/tools/schedule.h"
#include "core/ai/tools/tool.h"
#include "core/ai/tools/web_search.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// Chats that belong together (AI-134).
struct AiProject {
    QString id;
    QString name;
    QString instructions;
    QStringList files; // Paths; their text goes along with every message.
    AiMemory memory{}; // What a model noted in its chats (AI-168); off without a model.

    bool operator==(const AiProject&) const = default;
};

// A prompt on a schedule (AI-135).
struct Automation {
    QString id;
    QString name;
    QString prompt;
    QString model; // "provider/model"; empty for the one in Settings.
    QString where; // Where its text went when the user saved it. Elsewhere, it does not run.
    Schedule schedule;
    QStringList tools; // Those that may do more than read.
    bool on = true;
    QDateTime last; // When it last ran, or was made.
    QString chat{}; // The one it goes on in; empty for a new one each time (AI-197).

    bool operator==(const Automation&) const = default;
};

// What the user set for tools, in one private file (ADR 0026). Never keys or values of variables.
// Every change is saved at once.
class ToolSettings {
public:
    explicit ToolSettings(QString path);

    // The switch for everything here.
    [[nodiscard]] bool on() const { return m_on; }
    void setOn(bool on);
    // Whether `daylayer mcp` is answered.
    [[nodiscard]] bool shares() const { return m_shares; }
    void setShares(bool shares);

    [[nodiscard]] ToolRule rule(const QString& tool) const { return m_rules.value(tool); }
    void setRule(const QString& tool, const ToolRule& rule);

    [[nodiscard]] const QStringList& folders() const { return m_folders; }
    void setFolders(const QStringList& folders);
    [[nodiscard]] const SearchService& search() const { return m_search; }
    void setSearch(const SearchService& search);
    [[nodiscard]] const QStringList& skillFolders() const { return m_skillFolders; }
    void setSkillFolders(const QStringList& folders);
    // The skills that are on, by folder.
    [[nodiscard]] const QStringList& skills() const { return m_skills; }
    void setSkill(const QString& folder, bool on);

    [[nodiscard]] const QList<McpServer>& servers() const { return m_servers; }
    // Replaces the one with the same id or adds it. When it became another program or address,
    // what was allowed to its tools is forgotten.
    void setServer(const McpServer& server);
    void removeServer(const QString& id);
    [[nodiscard]] const QList<AiProject>& projects() const { return m_projects; }
    void setProject(const AiProject& project);
    void removeProject(const QString& id);
    [[nodiscard]] const QList<Automation>& automations() const { return m_automations; }
    void setAutomation(const Automation& automation);
    void removeAutomation(const QString& id);

private:
    void load();
    void save() const;
    void forgetRules(const McpServer& server);

    QString m_path;
    bool m_on = false;
    bool m_shares = false;
    QHash<QString, ToolRule> m_rules;
    QStringList m_folders;
    SearchService m_search;
    QStringList m_skillFolders;
    QStringList m_skills;
    QList<McpServer> m_servers;
    QList<AiProject> m_projects;
    QList<Automation> m_automations;
};

} // namespace daylayer::core
