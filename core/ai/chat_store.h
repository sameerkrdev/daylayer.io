// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/attachment.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <utility>

namespace daylayer::core {

struct ChatTurn {
    QString role; // "user" or "assistant".
    QString text;
    QString model;                     // Who answered, to show.
    QString problem;                   // Why the answer is not whole; to show, never sent.
    QList<AiAttachment> attachments{}; // Of the user's message.
    QStringList steps{};               // What tools did for the answer; to show, never sent.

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
    bool archived = false;
    bool unread = false;
    QDateTime deleted{}; // When it went to the recently deleted ones; otherwise not valid.
    QString effort{};    // As in AiOptions; empty leaves it to the model.
    QString creativity{};
    // What the first `summarised` turns came to, sent in their place (AI-089).
    QString summary{};
    qsizetype summarised = 0;
    QString project{};    // An AiProject's id, or empty.
    bool noTools = false; // The user turned tools off for it.
    bool outside = false; // It holds text that is not the user's, such as a file (ADR 0026).
    // The groups of tools that the user took from this chat (AI-192).
    QStringList toolsOff{};

    bool operator==(const Chat&) const = default;
};

// Whether every word of `query` is in the chat's title or messages.
[[nodiscard]] bool chatMatches(const Chat& chat, const QString& query);
[[nodiscard]] QString chatAsText(const Chat& chat);

// The saved chats (AI-046): a private folder with one private JSON file for each.
class ChatStore {
public:
    explicit ChatStore(QString folder) : m_folder(std::move(folder)) {}

    // Pictures, and all that was taken from the screen, are only there by name: they are not saved.
    [[nodiscard]] QList<Chat> load() const;
    [[nodiscard]] bool save(const Chat& chat) const;
    // Whether the chat is gone from the disk.
    [[nodiscard]] bool remove(const QString& id) const;

private:
    [[nodiscard]] QString pathOf(const QString& id) const;

    QString m_folder;
};

} // namespace daylayer::core
