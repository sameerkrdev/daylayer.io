// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/chat_store.h"
#include "core/ai/provider.h"

#include <QList>
#include <QString>

// What a model gets of a chat, and how a long chat is made to fit (AI-089).
namespace daylayer::core {

// The messages to send: `system`, the summary of the turns before chat.summarised, and the rest.
// `sees` says whether the model takes pictures.
[[nodiscard]] QList<AiMessage> chatMessages(const Chat& chat, const QString& system, bool sees);

// How many turns have to be summarised so that the chat fits into `room` tokens; 0 when it does
// as it is, or when there is nothing old enough to summarise. What stays begins with a message of
// the user's. `atOnce` summarises all but the last question and its answer, whether it fits or not.
[[nodiscard]] qsizetype turnsToSummarise(const Chat& chat, const QString& system, bool sees,
                                         int room, bool atOnce = false);
// Asks for a summary of the first `count` turns, and of the summary there is.
[[nodiscard]] QList<AiMessage> summaryRequest(const Chat& chat, qsizetype count, int room);

} // namespace daylayer::core
