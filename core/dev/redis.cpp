// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dev/redis.h"

#include <QSet>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kDeepest = 32;

QString textOf(const QByteArray& bytes) {
    const QString text = QString::fromUtf8(bytes);
    // Not text: as redis-cli shows it, more or less.
    return text.contains(QChar::ReplacementCharacter) ? u"0x"_s + QString::fromLatin1(bytes.toHex())
                                                      : text;
}

// NOLINTNEXTLINE(misc-no-recursion): lists in lists, kDeepest at most.
RedisRead read(const QByteArray& data, qsizetype& at, RedisReply& reply, int depth) {
    const qsizetype end = data.indexOf("\r\n", at);
    if (end < 0) {
        return RedisRead::More;
    }
    if (end == at || depth > kDeepest) {
        return RedisRead::Broken;
    }
    const char type = data.at(at);
    const QByteArray line = data.mid(at + 1, end - at - 1);
    qsizetype next = end + 2;
    if (type == '+' || type == '-' || type == ':') {
        reply.kind = type == '+' ? RedisReply::Kind::Text : RedisReply::Kind::Number;
        if (type == '-') {
            reply.kind = RedisReply::Kind::Error;
        }
        reply.text = textOf(line);
        at = next;
        return RedisRead::Done;
    }
    bool number = false;
    const qlonglong size = line.toLongLong(&number);
    constexpr qlonglong kMost = 512LL * 1024 * 1024; // What Redis allows itself.
    if (!number || size < -1 || size > kMost || (type != '$' && type != '*')) {
        return RedisRead::Broken;
    }
    if (size == -1) {
        reply.kind = RedisReply::Kind::Null;
    } else if (type == '$') {
        if (data.size() < next + size + 2) {
            return RedisRead::More;
        }
        reply.kind = RedisReply::Kind::Text;
        reply.text = textOf(data.mid(next, size));
        next += size + 2;
    } else {
        reply.kind = RedisReply::Kind::List;
        for (qlonglong i = 0; i < size; ++i) {
            RedisReply item;
            if (const RedisRead result = read(data, next, item, depth + 1);
                result != RedisRead::Done) {
                return result;
            }
            reply.items << item;
        }
    }
    at = next;
    return RedisRead::Done;
}

// What a letter means after a backslash.
QChar escaped(QChar letter) {
    if (letter == u'n') {
        return u'\n';
    }
    return letter == u't' ? QChar(u'\t') : letter;
}

// NOLINTNEXTLINE(misc-no-recursion): as deep as read() went.
QString shown(const RedisReply& reply) {
    if (reply.kind == RedisReply::Kind::Null) {
        return {};
    }
    if (reply.kind != RedisReply::Kind::List) {
        return reply.text.isNull() ? u""_s : reply.text;
    }
    QStringList parts;
    for (const RedisReply& item : reply.items) {
        parts << shown(item);
    }
    return u'[' + parts.join(u", "_s) + u']';
}

} // namespace

RedisRead readRedis(const QByteArray& data, qsizetype& at, RedisReply& reply) {
    reply = {};
    return read(data, at, reply, 0);
}

QByteArray redisRequest(const QList<QByteArray>& words) {
    QByteArray request = "*" + QByteArray::number(words.size()) + "\r\n";
    for (const QByteArray& word : words) {
        request += "$" + QByteArray::number(word.size()) + "\r\n" + word + "\r\n";
    }
    return request;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of letter after the other.
QStringList redisWords(const QString& line) {
    QStringList words;
    QString word;
    bool inWord = false;
    QChar quote;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar letter = line.at(i);
        if (!quote.isNull()) {
            if (letter == u'\\' && quote == u'"' && i + 1 < line.size()) {
                word += escaped(line.at(++i));
            } else if (letter == quote) {
                quote = {};
            } else {
                word += letter;
            }
        } else if (letter == u'"' || letter == u'\'') {
            quote = letter;
            inWord = true;
        } else if (letter.isSpace()) {
            if (inWord) {
                words << word;
            }
            word.clear();
            inWord = false;
        } else {
            word += letter;
            inWord = true;
        }
    }
    if (!quote.isNull()) {
        return {};
    }
    if (inWord) {
        words << word;
    }
    return words;
}

bool isEndless(const QString& command) {
    static const QSet<QString> list{u"MONITOR"_s,    u"SUBSCRIBE"_s, u"PSUBSCRIBE"_s,
                                    u"SSUBSCRIBE"_s, u"SYNC"_s,      u"PSYNC"_s};
    return list.contains(command.toUpper());
}

Table redisTable(const QStringList& words, const RedisReply& reply) {
    const QString command = words.value(0).toUpper();
    if (command == u"INFO" && reply.kind == RedisReply::Kind::Text) {
        Table table{.columns = {u"name"_s, u"value"_s}, .rows = {}};
        for (const QString& line : reply.text.split(u'\n')) {
            const qsizetype colon = line.indexOf(u':');
            if (colon > 0 && !line.startsWith(u'#')) {
                table.rows << QStringList{line.first(colon), line.sliced(colon + 1).trimmed()};
            }
        }
        return table;
    }
    if (reply.kind != RedisReply::Kind::List) {
        return {.columns = {u"value"_s}, .rows = {{shown(reply)}}};
    }
    static const QSet<QString> pairs{u"HGETALL"_s, u"CONFIG"_s};
    const bool scores = command.startsWith(u'Z') && words.last().toUpper() == u"WITHSCORES";
    if ((pairs.contains(command) || scores) && reply.items.size() % 2 == 0) {
        Table table{.columns = scores ? QStringList{u"member"_s, u"score"_s}
                                      : QStringList{u"field"_s, u"value"_s},
                    .rows = {}};
        for (qsizetype i = 0; i < reply.items.size(); i += 2) {
            table.rows << QStringList{shown(reply.items.at(i)), shown(reply.items.at(i + 1))};
        }
        return table;
    }
    Table table{.columns = {u"#"_s, u"value"_s}, .rows = {}};
    // SCAN gives [where to go on, [what it found]].
    const bool scan = command.endsWith(u"SCAN") && reply.items.size() == 2;
    const QList<RedisReply>& items = scan ? reply.items.at(1).items : reply.items;
    for (qsizetype i = 0; i < items.size(); ++i) {
        table.rows << QStringList{QString::number(i + 1), shown(items.at(i))};
    }
    return table;
}

} // namespace daylayer::core
