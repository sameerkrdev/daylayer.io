// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/chat_store.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

// Which chats come up again and which are put away by themselves (AI-160, AI-161, AI-171).
namespace daylayer::core {

// Neither archived nor deleted, and something was asked; the latest first.
[[nodiscard]] QList<Chat> recentChats(QList<Chat> chats);

// Whether the chat was used in the last `minutes`; always when they are negative.
[[nodiscard]] bool isInUse(const Chat& chat, const QDateTime& now, int minutes);

// The id of the chat to go on with when the AI opens: the latest, if it is in use. Empty when a
// new one is to start.
[[nodiscard]] QString chatToGoOnWith(const QList<Chat>& chats, const QDateTime& now, int minutes);

// The ids of the chats that nobody used for `days`; none with 0. Pinned ones and those with an
// answer that was not read stay.
[[nodiscard]] QStringList chatsToArchive(const QList<Chat>& chats, const QDateTime& now, int days);

// The chat `step` places older (or newer, when negative) than `current` among the recent ones.
// From a chat that is not among them, the first step leads to the latest. Empty when there is
// none.
[[nodiscard]] QString chatBeside(const QList<Chat>& chats, const QString& current, int step);

} // namespace daylayer::core
