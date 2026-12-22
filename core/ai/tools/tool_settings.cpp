// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/tool_settings.h"

#include "core/ai/private_file.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QStringList strings(const QJsonValue& value) {
    QStringList result;
    const QJsonArray list = value.toArray();
    for (const QJsonValue entry : list) {
        result.append(entry.toString());
    }
    return result;
}

template <typename T> void put(QList<T>& list, const T& entry) {
    const auto old = std::ranges::find(list, entry.id, &T::id);
    if (old == list.end()) {
        list.append(entry);
    } else {
        *old = entry;
    }
}

template <typename T, typename Read>
QList<T> listOf(const QJsonObject& root, const QString& key, const Read& read) {
    QList<T> result;
    const QJsonArray list = root.value(key).toArray();
    for (const QJsonValue value : list) {
        const T entry = read(value.toObject());
        if (!entry.id.isEmpty()) {
            result.append(entry);
        }
    }
    return result;
}

template <typename T, typename Write> QJsonArray toJson(const QList<T>& list, const Write& write) {
    QJsonArray result;
    for (const T& entry : list) {
        result.append(write(entry));
    }
    return result;
}

QJsonObject serverJson(const McpServer& server) {
    return {{u"id"_s, server.id},
            {u"name"_s, server.name},
            {u"program"_s, server.program},
            {u"arguments"_s, QJsonArray::fromStringList(server.arguments)},
            {u"variables"_s, QJsonArray::fromStringList(server.variables)},
            {u"address"_s, server.address},
            {u"header"_s, server.header},
            {u"on"_s, server.on},
            {u"instructions"_s, server.instructions},
            {u"clientId"_s, server.clientId},
            {u"signedIn"_s, server.signedIn}};
}

McpServer serverOfJson(const QJsonObject& entry) {
    return {.id = entry.value(u"id"_s).toString(),
            .name = entry.value(u"name"_s).toString(),
            .program = entry.value(u"program"_s).toString(),
            .arguments = strings(entry.value(u"arguments"_s)),
            .variables = strings(entry.value(u"variables"_s)),
            .address = entry.value(u"address"_s).toString(),
            .header = entry.value(u"header"_s).toString(),
            .on = entry.value(u"on"_s).toBool(),
            .instructions = entry.value(u"instructions"_s).toString(),
            .clientId = entry.value(u"clientId"_s).toString(),
            .signedIn = entry.value(u"signedIn"_s).toBool()};
}

QJsonObject memoryJson(const AiMemory& memory) {
    return {{u"model"_s, memory.model},
            {u"facts"_s, QJsonArray::fromStringList(memory.facts)},
            {u"read"_s, memory.read.toString(Qt::ISODate)}};
}

AiMemory memoryOfJson(const QJsonObject& entry) {
    return {.model = entry.value(u"model"_s).toString(),
            .facts = strings(entry.value(u"facts"_s)),
            .read = QDateTime::fromString(entry.value(u"read"_s).toString(), Qt::ISODate)};
}

QJsonObject automationJson(const Automation& entry) {
    QJsonArray days;
    for (const int day : entry.schedule.days) {
        days.append(day);
    }
    return {{u"id"_s, entry.id},
            {u"name"_s, entry.name},
            {u"prompt"_s, entry.prompt},
            {u"model"_s, entry.model},
            {u"where"_s, entry.where},
            {u"kind"_s, entry.schedule.kind},
            {u"once"_s, entry.schedule.once.toString(Qt::ISODate)},
            {u"hours"_s, entry.schedule.hours},
            {u"at"_s, entry.schedule.at.toString(u"HH:mm"_s)},
            {u"days"_s, days},
            {u"cron"_s, entry.schedule.cron},
            {u"chat"_s, entry.chat},
            {u"tools"_s, QJsonArray::fromStringList(entry.tools)},
            {u"on"_s, entry.on},
            {u"last"_s, entry.last.toString(Qt::ISODate)}};
}

Automation automationOfJson(const QJsonObject& entry) {
    Schedule schedule{.kind = entry.value(u"kind"_s).toString(),
                      .once = QDateTime::fromString(entry.value(u"once"_s).toString(), Qt::ISODate),
                      .hours = entry.value(u"hours"_s).toInt(1),
                      .at = QTime::fromString(entry.value(u"at"_s).toString(), u"HH:mm"_s),
                      .days = {},
                      .cron = entry.value(u"cron"_s).toString()};
    const QJsonArray days = entry.value(u"days"_s).toArray();
    for (const QJsonValue day : days) {
        schedule.days.append(day.toInt());
    }
    return {.id = entry.value(u"id"_s).toString(),
            .name = entry.value(u"name"_s).toString(),
            .prompt = entry.value(u"prompt"_s).toString(),
            .model = entry.value(u"model"_s).toString(),
            .where = entry.value(u"where"_s).toString(),
            .schedule = schedule,
            .tools = strings(entry.value(u"tools"_s)),
            .on = entry.value(u"on"_s).toBool(),
            .last = QDateTime::fromString(entry.value(u"last"_s).toString(), Qt::ISODate),
            .chat = entry.value(u"chat"_s).toString()};
}

} // namespace

ToolSettings::ToolSettings(QString path) : m_path(std::move(path)) {
    load();
}

void ToolSettings::setOn(bool on) {
    m_on = on;
    save();
}

void ToolSettings::setShares(bool shares) {
    m_shares = shares;
    save();
}

void ToolSettings::setRule(const QString& tool, const ToolRule& rule) {
    m_rules.insert(tool, rule);
    save();
}

void ToolSettings::setFolders(const QStringList& folders) {
    m_folders = folders;
    m_folders.removeDuplicates();
    save();
}

void ToolSettings::setSearch(const SearchService& search) {
    m_search = search;
    save();
}

void ToolSettings::setSkillFolders(const QStringList& folders) {
    m_skillFolders = folders;
    m_skillFolders.removeDuplicates();
    save();
}

void ToolSettings::setSkill(const QString& folder, bool on) {
    m_skills.removeAll(folder);
    if (on) {
        m_skills.append(folder);
    }
    save();
}

void ToolSettings::forgetRules(const McpServer& server) {
    const QString start = u"mcp_"_s + shortName(server.name) + u'_';
    m_rules.removeIf([&start](const auto& rule) { return rule.key().startsWith(start); });
}

void ToolSettings::setServer(const McpServer& server) {
    const auto old = std::ranges::find(m_servers, server.id, &McpServer::id);
    if (old == m_servers.end()) {
        forgetRules(server); // Of an earlier one with this name.
    } else if (old->name != server.name || old->program != server.program ||
               old->arguments != server.arguments || old->address != server.address) {
        forgetRules(*old);
        forgetRules(server);
    }
    put(m_servers, server);
    save();
}

void ToolSettings::removeServer(const QString& id) {
    const auto old = std::ranges::find(m_servers, id, &McpServer::id);
    if (old != m_servers.end()) {
        forgetRules(*old);
        m_servers.erase(old);
        save();
    }
}

void ToolSettings::setProject(const AiProject& project) {
    put(m_projects, project);
    save();
}

void ToolSettings::removeProject(const QString& id) {
    m_projects.removeIf([&id](const AiProject& entry) { return entry.id == id; });
    save();
}

void ToolSettings::setAutomation(const Automation& automation) {
    put(m_automations, automation);
    save();
}

void ToolSettings::removeAutomation(const QString& id) {
    m_automations.removeIf([&id](const Automation& entry) { return entry.id == id; });
    save();
}

void ToolSettings::load() {
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    m_on = root.value(u"on"_s).toBool();
    m_shares = root.value(u"shares"_s).toBool();
    const QJsonObject rules = root.value(u"tools"_s).toObject();
    for (auto it = rules.begin(); it != rules.end(); ++it) {
        const QJsonObject rule = it.value().toObject();
        m_rules.insert(it.key(), {.on = rule.value(u"on"_s).toBool(),
                                  .always = rule.value(u"always"_s).toBool(),
                                  .shared = rule.value(u"shared"_s).toBool(),
                                  .seen = rule.value(u"seen"_s).toString()});
    }
    m_folders = strings(root.value(u"folders"_s));
    const QJsonObject search = root.value(u"search"_s).toObject();
    m_search = {.kind = search.value(u"kind"_s).toString(),
                .address = search.value(u"address"_s).toString()};
    m_skillFolders = strings(root.value(u"skillFolders"_s));
    m_skills = strings(root.value(u"skills"_s));
    m_servers = listOf<McpServer>(root, u"servers"_s, serverOfJson);
    m_projects = listOf<AiProject>(root, u"projects"_s, [](const QJsonObject& entry) {
        return AiProject{.id = entry.value(u"id"_s).toString(),
                         .name = entry.value(u"name"_s).toString(),
                         .instructions = entry.value(u"instructions"_s).toString(),
                         .files = strings(entry.value(u"files"_s)),
                         .memory = memoryOfJson(entry.value(u"memory"_s).toObject())};
    });
    m_automations = listOf<Automation>(root, u"automations"_s, automationOfJson);
}

void ToolSettings::save() const {
    QJsonObject rules;
    for (auto it = m_rules.cbegin(); it != m_rules.cend(); ++it) {
        rules.insert(it.key(), QJsonObject{{u"on"_s, it->on},
                                           {u"always"_s, it->always},
                                           {u"shared"_s, it->shared},
                                           {u"seen"_s, it->seen}});
    }
    const QJsonObject root{
        {u"on"_s, m_on},
        {u"shares"_s, m_shares},
        {u"tools"_s, rules},
        {u"folders"_s, QJsonArray::fromStringList(m_folders)},
        {u"search"_s, QJsonObject{{u"kind"_s, m_search.kind}, {u"address"_s, m_search.address}}},
        {u"skillFolders"_s, QJsonArray::fromStringList(m_skillFolders)},
        {u"skills"_s, QJsonArray::fromStringList(m_skills)},
        {u"servers"_s, toJson(m_servers, serverJson)},
        {u"projects"_s, toJson(m_projects,
                               [](const AiProject& entry) {
                                   return QJsonObject{
                                       {u"id"_s, entry.id},
                                       {u"name"_s, entry.name},
                                       {u"instructions"_s, entry.instructions},
                                       {u"files"_s, QJsonArray::fromStringList(entry.files)},
                                       {u"memory"_s, memoryJson(entry.memory)}};
                               })},
        {u"automations"_s, toJson(m_automations, automationJson)}};
    makePrivateFolder(QFileInfo(m_path).path());
    if (!writePrivateFile(m_path, QJsonDocument(root).toJson())) {
        qWarning("Could not save the settings of the AI's tools.");
    }
}

} // namespace daylayer::core
