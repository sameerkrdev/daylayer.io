// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/ai_library.h"

#include "core/ai/private_file.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUuid>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxName = 100;
constexpr qsizetype kMaxPrompt = 20'000;

QString outputOf(const QJsonObject& entry) {
    const QString output = entry.value(u"output"_s).toString();
    return output == u"copy" || output == u"type" ? output : u"show"_s;
}

// A name of Icon.qml's and nothing else: a file from elsewhere may say anything.
QString iconOf(const QJsonObject& entry) {
    static const QRegularExpression kName(u"^[a-z]{1,20}$"_s);
    const QString icon = entry.value(u"icon"_s).toString();
    return kName.match(icon).hasMatch() ? icon : QString();
}

QString tagsOf(const QJsonObject& entry) {
    return entry.value(u"tags"_s).toString().simplified().left(kMaxName);
}

// One of the levels of AiOptions, or nothing.
QString levelOf(const QJsonObject& entry, const QString& key) {
    constexpr std::array kLevels{"none"_L1, "low"_L1, "medium"_L1, "high"_L1};
    const QString level = entry.value(key).toString();
    return std::ranges::any_of(kLevels, [&level](QLatin1StringView one) { return level == one; })
               ? level
               : QString();
}

template <typename T> QString put(QList<T>& list, T entry) {
    if (entry.id.isEmpty()) {
        entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    const auto old = std::ranges::find(list, entry.id, &T::id);
    const QString id = entry.id;
    if (old == list.end()) {
        list.append(std::move(entry));
    } else {
        *old = std::move(entry);
    }
    return id;
}

QHash<QString, AiModelInfo> infosFrom(const QJsonObject& json) {
    QHash<QString, AiModelInfo> infos;
    for (auto it = json.begin(); it != json.end(); ++it) {
        infos.insert(it.key(), modelInfoFrom(it.value().toObject()));
    }
    return infos;
}

QJsonArray toJson(const QList<AiCommand>& commands, bool own) {
    QJsonArray list;
    for (const AiCommand& command : commands) {
        QJsonObject entry{{u"name"_s, command.name},
                          {u"prompt"_s, command.prompt},
                          {u"output"_s, command.output},
                          {u"icon"_s, command.icon},
                          {u"tags"_s, command.tags},
                          {u"effort"_s, command.effort},
                          {u"creativity"_s, command.creativity}};
        if (own) {
            entry.insert(u"id"_s, command.id);
            entry.insert(u"model"_s, command.model);
        }
        list.append(entry);
    }
    return list;
}

QJsonArray toJson(const QList<AiPreset>& presets, bool own) {
    QJsonArray list;
    for (const AiPreset& preset : presets) {
        QJsonObject entry{{u"name"_s, preset.name},
                          {u"instructions"_s, preset.instructions},
                          {u"icon"_s, preset.icon},
                          {u"tags"_s, preset.tags}};
        if (own) {
            entry.insert(u"id"_s, preset.id);
            entry.insert(u"model"_s, preset.model);
            entry.insert(u"locked"_s, preset.locked);
        }
        list.append(entry);
    }
    return list;
}

} // namespace

AiLibrary::AiLibrary(QString path) : m_path(std::move(path)) {
    load();
}

QString AiLibrary::setProvider(AiProvider provider) {
    const QString id = put(m_providers, std::move(provider));
    save();
    return id;
}

QString AiLibrary::setCommand(AiCommand command) {
    const QString id = put(m_commands, std::move(command));
    save();
    return id;
}

QString AiLibrary::setPreset(AiPreset preset) {
    const QString id = put(m_presets, std::move(preset));
    save();
    return id;
}

void AiLibrary::remove(const QString& id) {
    m_providers.removeIf([&id](const AiProvider& entry) { return entry.id == id; });
    m_commands.removeIf([&id](const AiCommand& entry) { return entry.id == id; });
    m_presets.removeIf([&id](const AiPreset& entry) { return entry.id == id; });
    save();
}

void AiLibrary::setProfile(const QString& profile) {
    m_profile = profile;
    save();
}

void AiLibrary::setRemembered(const QStringList& facts) {
    m_remembered = facts;
    save();
}

void AiLibrary::setMemory(const AiMemory& memory) {
    m_memory = memory;
    save();
}

void AiLibrary::setHidden(const QString& model, bool hidden) {
    m_hidden.removeAll(model);
    if (hidden) {
        m_hidden.append(model);
    }
    save();
}

void AiLibrary::setSees(const QString& model, bool sees) {
    m_sees.insert(model, sees);
    save();
}

QByteArray AiLibrary::exported() const {
    return QJsonDocument(QJsonObject{{u"commands"_s, toJson(m_commands, false)},
                                     {u"presets"_s, toJson(m_presets, false)}})
        .toJson();
}

qsizetype AiLibrary::import(const QByteArray& data) {
    const QJsonDocument document = QJsonDocument::fromJson(data);
    QJsonArray entries = document.array();
    for (const QString& part : {u"commands"_s, u"presets"_s}) {
        const QJsonArray list = document.object().value(part).toArray();
        for (const QJsonValue entry : list) {
            entries.append(entry);
        }
    }
    qsizetype added = 0;
    for (const QJsonValue value : std::as_const(entries)) {
        const QJsonObject entry = value.toObject();
        const QString name =
            entry.value(entry.contains(u"name"_s) ? u"name"_s : u"title"_s).toString().simplified();
        const QString prompt = entry.value(u"prompt"_s).toString();
        const QString instructions = entry.value(u"instructions"_s).toString();
        if (name.isEmpty() || name.size() > kMaxName ||
            prompt.size() + instructions.size() > kMaxPrompt) {
            continue;
        }
        if (!prompt.isEmpty()) {
            put(m_commands, AiCommand{.id = {},
                                      .name = name,
                                      .prompt = prompt,
                                      .model = {},
                                      .output = outputOf(entry),
                                      .icon = iconOf(entry),
                                      .tags = tagsOf(entry),
                                      .effort = levelOf(entry, u"effort"_s),
                                      .creativity = levelOf(entry, u"creativity"_s)});
            ++added;
        } else if (!instructions.isEmpty()) {
            put(m_presets, AiPreset{.id = {},
                                    .name = name,
                                    .instructions = instructions,
                                    .model = {},
                                    .icon = iconOf(entry),
                                    .tags = tagsOf(entry)});
            ++added;
        }
    }
    save();
    return added;
}

void AiLibrary::load() {
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!document.isObject()) {
        // Kept aside, as the next change writes a new file.
        QFile::remove(m_path + u".broken"_s);
        QFile::rename(m_path, m_path + u".broken"_s);
        return;
    }
    const QJsonObject root = document.object();
    const QJsonArray providers = root.value(u"providers"_s).toArray();
    for (const QJsonValue value : providers) {
        const QJsonObject entry = value.toObject();
        m_providers.append({.id = entry.value(u"id"_s).toString(),
                            .name = entry.value(u"name"_s).toString(),
                            .api = AiApi::OpenAi,
                            .address = entry.value(u"address"_s).toString(),
                            .keyVariable = entry.value(u"keyVariable"_s).toString(),
                            .models = entry.value(u"models"_s).toVariant().toStringList(),
                            .infos = infosFrom(entry.value(u"infos"_s).toObject())});
    }
    const QJsonArray commands = root.value(u"commands"_s).toArray();
    for (const QJsonValue value : commands) {
        const QJsonObject entry = value.toObject();
        m_commands.append({.id = entry.value(u"id"_s).toString(),
                           .name = entry.value(u"name"_s).toString(),
                           .prompt = entry.value(u"prompt"_s).toString(),
                           .model = entry.value(u"model"_s).toString(),
                           .output = outputOf(entry),
                           .icon = iconOf(entry),
                           .tags = tagsOf(entry),
                           .effort = levelOf(entry, u"effort"_s),
                           .creativity = levelOf(entry, u"creativity"_s)});
    }
    const QJsonArray presets = root.value(u"presets"_s).toArray();
    for (const QJsonValue value : presets) {
        const QJsonObject entry = value.toObject();
        m_presets.append({.id = entry.value(u"id"_s).toString(),
                          .name = entry.value(u"name"_s).toString(),
                          .instructions = entry.value(u"instructions"_s).toString(),
                          .model = entry.value(u"model"_s).toString(),
                          .icon = iconOf(entry),
                          .tags = tagsOf(entry),
                          .locked = entry.value(u"locked"_s).toBool()});
    }
    m_profile = root.value(u"profile"_s).toString();
    m_remembered = root.value(u"remembered"_s).toVariant().toStringList();
    const QJsonObject memory = root.value(u"memory"_s).toObject();
    m_memory = {.model = memory.value(u"model"_s).toString(),
                .facts = memory.value(u"facts"_s).toVariant().toStringList(),
                .read = QDateTime::fromString(memory.value(u"read"_s).toString(), Qt::ISODate)};
    m_hidden = root.value(u"hidden"_s).toVariant().toStringList();
    const QJsonObject sees = root.value(u"sees"_s).toObject();
    for (auto it = sees.begin(); it != sees.end(); ++it) {
        m_sees.insert(it.key(), it.value().toBool());
    }
}

void AiLibrary::save() const {
    QJsonArray providers;
    for (const AiProvider& provider : m_providers) {
        QJsonObject infos;
        for (auto it = provider.infos.begin(); it != provider.infos.end(); ++it) {
            infos.insert(it.key(), toJson(it.value()));
        }
        providers.append(QJsonObject{{u"id"_s, provider.id},
                                     {u"name"_s, provider.name},
                                     {u"address"_s, provider.address},
                                     {u"keyVariable"_s, provider.keyVariable},
                                     {u"models"_s, QJsonArray::fromStringList(provider.models)},
                                     {u"infos"_s, infos}});
    }
    QJsonObject sees;
    for (auto it = m_sees.begin(); it != m_sees.end(); ++it) {
        sees.insert(it.key(), it.value());
    }
    makePrivateFolder(QFileInfo(m_path).path());
    const QJsonObject root{
        {u"providers"_s, providers},
        {u"commands"_s, toJson(m_commands, true)},
        {u"presets"_s, toJson(m_presets, true)},
        {u"profile"_s, m_profile},
        {u"remembered"_s, QJsonArray::fromStringList(m_remembered)},
        {u"memory"_s, QJsonObject{{u"model"_s, m_memory.model},
                                  {u"facts"_s, QJsonArray::fromStringList(m_memory.facts)},
                                  {u"read"_s, m_memory.read.toString(Qt::ISODate)}}},
        {u"hidden"_s, QJsonArray::fromStringList(m_hidden)},
        {u"sees"_s, sees}};
    if (!writePrivateFile(m_path, QJsonDocument(root).toJson())) {
        qWarning("Could not save the AI settings.");
    }
}

} // namespace daylayer::core
