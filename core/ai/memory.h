// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/chat_store.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

// Facts about the user that a model finds in their chats (AI-095). The user turns this on, picks
// the model, and sees, changes and deletes what it wrote.
namespace daylayer::core {

// Asks for the facts in `known` and in what the user wrote after `since`, newest chats first.
// Only the user's own words: no answers and no attachments. Empty when they wrote nothing new.
[[nodiscard]] QString memoryRequest(QList<Chat> chats, const QStringList& known,
                                    const QDateTime& since);
// The facts in a model's answer: one a line, without bullets, not too many and not too long.
[[nodiscard]] QStringList factsIn(const QString& answer);

} // namespace daylayer::core
