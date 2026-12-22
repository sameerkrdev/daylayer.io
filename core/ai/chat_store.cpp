// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/chat_store.h"

#include "core/ai/private_file.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

bool isChatId(const QString& id) {
    return !QUuid::fromString(id).isNull() &&
           id == QUuid::fromString(id).toString(QUuid::WithoutBraces);
}

QJsonArray toJson(const QList<AiAttachment>& attachments) {
    QJsonArray list;
    for (const AiAttachment& attachment : attachments) {
        list.append(QJsonObject{{u"kind"_s, attachment.kind},
                                {u"title"_s, attachment.title},
                                {u"text"_s, attachment.keep ? attachment.text : QString()},
                                {u"keep"_s, attachment.keep}});
    }
    return list;
}

QList<AiAttachment> attachmentsFrom(const QJsonArray& list) {
    QList<AiAttachment> attachments;
    for (const QJsonValue value : list) {
        const QJsonObject entry = value.toObject();
        attachments.append({.kind = entry.value(u"kind"_s).toString(),
                            .title = entry.value(u"title"_s).toString(),
                            .text = entry.value(u"text"_s).toString(),
                            .keep = entry.value(u"keep"_s).toBool(true)});
    }
    return attachments;
}

} // namespace

bool chatMatches(const Chat& chat, const QString& query) {
    const QStringList words = query.split(u' ', Qt::SkipEmptyParts);
    return std::ranges::all_of(words, [&chat](const QString& word) {
        return chat.title.contains(word, Qt::CaseInsensitive) ||
               std::ranges::any_of(chat.turns, [&word](const ChatTurn& turn) {
                   return turn.text.contains(word, Qt::CaseInsensitive);
               });
    });
}

QString chatAsText(const Chat& chat) {
    QString text = u"# "_s + chat.title + u'\n';
    for (const ChatTurn& turn : chat.turns) {
        text += u"\n## "_s + (turn.role == u"user" ? u"You"_s : turn.model) + u"\n\n"_s;
        for (const AiAttachment& attachment : turn.attachments) {
            text += u"["_s + attachment.title + u"]\n"_s;
        }
        text += turn.text + u'\n';
    }
    return text;
}

QString ChatStore::pathOf(const QString& id) const {
    return m_folder + u'/' + id + u".json"_s;
}

QList<Chat> ChatStore::load() const {
    QList<Chat> chats;
    const QFileInfoList files = QDir(m_folder).entryInfoList({u"*.json"_s}, QDir::Files);
    for (const QFileInfo& info : files) {
        const QString id = info.completeBaseName();
        QFile file(info.filePath());
        if (!isChatId(id) || !file.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        Chat chat{.id = id,
                  .title = root.value(u"title"_s).toString(),
                  .pinned = root.value(u"pinned"_s).toBool(),
                  .updated =
                      QDateTime::fromString(root.value(u"updated"_s).toString(), Qt::ISODateWithMs),
                  .model = root.value(u"model"_s).toString(),
                  .preset = root.value(u"preset"_s).toString(),
                  .turns = {},
                  .archived = root.value(u"archived"_s).toBool(),
                  .unread = root.value(u"unread"_s).toBool(),
                  .deleted =
                      QDateTime::fromString(root.value(u"deleted"_s).toString(), Qt::ISODateWithMs),
                  .effort = root.value(u"effort"_s).toString(),
                  .creativity = root.value(u"creativity"_s).toString(),
                  .summary = root.value(u"summary"_s).toString(),
                  .project = root.value(u"project"_s).toString(),
                  .noTools = root.value(u"noTools"_s).toBool(),
                  .outside = root.value(u"outside"_s).toBool(),
                  .toolsOff = root.value(u"toolsOff"_s).toVariant().toStringList()};
        const QJsonArray turns = root.value(u"turns"_s).toArray();
        for (const QJsonValue value : turns) {
            const QJsonObject turn = value.toObject();
            chat.turns.append(
                {.role = turn.value(u"role"_s) == u"user"_s ? u"user"_s : u"assistant"_s,
                 .text = turn.value(u"text"_s).toString(),
                 .model = turn.value(u"model"_s).toString(),
                 .problem = turn.value(u"problem"_s).toString(),
                 .attachments = attachmentsFrom(turn.value(u"attachments"_s).toArray()),
                 .steps = turn.value(u"steps"_s).toVariant().toStringList()});
        }
        chat.summarised =
            std::clamp(root.value(u"summarised"_s).toInteger(), qsizetype{0}, chat.turns.size());
        if (!chat.turns.isEmpty()) { // A broken file is left as it is, and not shown.
            chats.append(chat);
        }
    }
    return chats;
}

bool ChatStore::save(const Chat& chat) const {
    if (!isChatId(chat.id)) {
        return false;
    }
    QJsonArray turns;
    for (const ChatTurn& turn : chat.turns) {
        QJsonObject entry{{u"role"_s, turn.role},
                          {u"text"_s, turn.text},
                          {u"model"_s, turn.model},
                          {u"problem"_s, turn.problem}};
        if (!turn.attachments.isEmpty()) {
            entry.insert(u"attachments"_s, toJson(turn.attachments));
        }
        if (!turn.steps.isEmpty()) {
            entry.insert(u"steps"_s, QJsonArray::fromStringList(turn.steps));
        }
        turns.append(entry);
    }
    makePrivateFolder(m_folder);
    return writePrivateFile(
        pathOf(chat.id),
        QJsonDocument(QJsonObject{{u"title"_s, chat.title},
                                  {u"pinned"_s, chat.pinned},
                                  {u"updated"_s, chat.updated.toString(Qt::ISODateWithMs)},
                                  {u"model"_s, chat.model},
                                  {u"preset"_s, chat.preset},
                                  {u"archived"_s, chat.archived},
                                  {u"unread"_s, chat.unread},
                                  {u"deleted"_s, chat.deleted.toString(Qt::ISODateWithMs)},
                                  {u"effort"_s, chat.effort},
                                  {u"creativity"_s, chat.creativity},
                                  {u"summary"_s, chat.summary},
                                  {u"summarised"_s, chat.summarised},
                                  {u"project"_s, chat.project},
                                  {u"noTools"_s, chat.noTools},
                                  {u"outside"_s, chat.outside},
                                  {u"toolsOff"_s, QJsonArray::fromStringList(chat.toolsOff)},
                                  {u"turns"_s, turns}})
            .toJson(QJsonDocument::Compact));
}

bool ChatStore::remove(const QString& id) const {
    return isChatId(id) && (!QFile::exists(pathOf(id)) || QFile::remove(pathOf(id)));
}

} // namespace daylayer::core
