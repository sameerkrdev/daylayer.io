// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dev/table.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// What Redis answers (its protocol RESP 2).
struct RedisReply {
    enum class Kind : quint8 { Text, Number, Error, Null, List };
    Kind kind = Kind::Null;
    QString text;
    QList<RedisReply> items;
};
enum class RedisRead : quint8 { Done, More, Broken };

// Reads one answer of `data` from `at` on, and moves `at` behind it; More when it is not all there.
[[nodiscard]] RedisRead readRedis(const QByteArray& data, qsizetype& at, RedisReply& reply);
[[nodiscard]] QByteArray redisRequest(const QList<QByteArray>& words);
// The words of a line as the user types it; "" and '' keep spaces together. Empty if one of them
// is not closed.
[[nodiscard]] QStringList redisWords(const QString& line);
// Whether it is a command after which the server never stops to talk.
[[nodiscard]] bool isEndless(const QString& command);
// The answer to `words` as rows: pairs for commands that give names and values.
[[nodiscard]] Table redisTable(const QStringList& words, const RedisReply& reply);

} // namespace daylayer::core
