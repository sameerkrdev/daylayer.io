// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/chat_habits.h"

#include <algorithm>
#include <functional>

namespace daylayer::core {

QList<Chat> recentChats(QList<Chat> chats) {
    chats.removeIf([](const Chat& chat) {
        return chat.archived || chat.deleted.isValid() || chat.turns.isEmpty();
    });
    std::ranges::sort(chats, std::greater(), &Chat::updated);
    return chats;
}

bool isInUse(const Chat& chat, const QDateTime& now, int minutes) {
    constexpr qint64 kSeconds = 60;
    return minutes < 0 || (minutes > 0 && chat.updated.secsTo(now) < minutes * kSeconds);
}

QString chatToGoOnWith(const QList<Chat>& chats, const QDateTime& now, int minutes) {
    const QList<Chat> recent = recentChats(chats);
    return !recent.isEmpty() && isInUse(recent.constFirst(), now, minutes) ? recent.constFirst().id
                                                                           : QString();
}

QStringList chatsToArchive(const QList<Chat>& chats, const QDateTime& now, int days) {
    QStringList ids;
    if (days <= 0) {
        return ids;
    }
    for (const Chat& chat : recentChats(chats)) {
        if (!chat.pinned && !chat.unread && chat.updated.isValid() &&
            chat.updated.addDays(days) <= now) {
            ids.append(chat.id);
        }
    }
    return ids;
}

QString chatBeside(const QList<Chat>& chats, const QString& current, int step) {
    const QList<Chat> recent = recentChats(chats);
    const auto at = std::ranges::find(recent, current, &Chat::id);
    if (at == recent.end()) {
        return step > 0 && !recent.isEmpty() ? recent.constFirst().id : QString();
    }
    const qsizetype next = (at - recent.begin()) + step;
    return next >= 0 && next < recent.size() ? recent.at(next).id : QString();
}

} // namespace daylayer::core
