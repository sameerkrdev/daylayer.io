// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <utility>

namespace daylayer::core {

struct ChatTurn {
    QString role; // "user" or "assistant".
    QString text;
    QString model;   // Who answered, to show.
    QString problem; // Why the answer is not whole; to show, never sent.

    bool operator==(const ChatTurn&) const = default;
};

struct Chat {
    QString id; // A UUID without braces, also the file's name.
    QString title;
    bool pinned = false;
    QDateTime updated;
    QString model;  // "provider/model"; empty for the one in Settings.
    QString preset; // An AiPreset's id, or empty.
    QList<ChatTurn> turns;

    bool operator==(const Chat&) const = default;
};

// Whether every word of `query` is in the chat's title or messages.
[[nodiscard]] bool chatMatches(const Chat& chat, const QString& query);
[[nodiscard]] QString chatAsText(const Chat& chat);

// The saved chats (AI-046): a private folder with one private JSON file for each.
class ChatStore {
public:
    explicit ChatStore(QString folder) : m_folder(std::move(folder)) {}

    [[nodiscard]] QList<Chat> load() const;
    [[nodiscard]] bool save(const Chat& chat) const;
    // Whether the chat is gone from the disk.
    [[nodiscard]] bool remove(const QString& id) const;

private:
    [[nodiscard]] QString pathOf(const QString& id) const;

    QString m_folder;
};

} // namespace daylayer::core
