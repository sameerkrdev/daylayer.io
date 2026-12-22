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
        text += u"\n## "_s + (turn.role == u"user" ? u"You"_s : turn.model) + u"\n\n"_s +
                turn.text + u'\n';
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
                  .turns = {}};
        const QJsonArray turns = root.value(u"turns"_s).toArray();
        for (const QJsonValue value : turns) {
            const QJsonObject turn = value.toObject();
            chat.turns.append(
                {.role = turn.value(u"role"_s) == u"user"_s ? u"user"_s : u"assistant"_s,
                 .text = turn.value(u"text"_s).toString(),
                 .model = turn.value(u"model"_s).toString(),
                 .problem = turn.value(u"problem"_s).toString()});
        }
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
        turns.append(QJsonObject{{u"role"_s, turn.role},
                                 {u"text"_s, turn.text},
                                 {u"model"_s, turn.model},
                                 {u"problem"_s, turn.problem}});
    }
    makePrivateFolder(m_folder);
    return writePrivateFile(
        pathOf(chat.id),
        QJsonDocument(QJsonObject{{u"title"_s, chat.title},
                                  {u"pinned"_s, chat.pinned},
                                  {u"updated"_s, chat.updated.toString(Qt::ISODateWithMs)},
                                  {u"model"_s, chat.model},
                                  {u"preset"_s, chat.preset},
                                  {u"turns"_s, turns}})
            .toJson(QJsonDocument::Compact));
}

bool ChatStore::remove(const QString& id) const {
    return isChatId(id) && (!QFile::exists(pathOf(id)) || QFile::remove(pathOf(id)));
}

} // namespace daylayer::core
