// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_json.h"

#include <QList>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Mistake = JsonMistake::Kind;

constexpr qsizetype kDeepest = 200;

struct Token {
    QChar kind; // One of "{}[]:,", or 's' for a text, 'v' for another value, and 0 for the end.
    qsizetype start = 0;
    qsizetype length = 0;
};

bool isSpace(QChar c) {
    return c == u' ' || c == u'\t' || c == u'\n' || c == u'\r';
}

// The next token from `at`; its length is 0 when what is there is none.
Token nextToken(const QString& text, qsizetype at) {
    static const QRegularExpression string(
        u"\\G\"(?:[^\"\\\\\\x00-\\x1f]|\\\\(?:[\"\\\\/bfnrt]|u[0-9a-fA-F]{4}))*+\""_s);
    static const QRegularExpression value(
        u"\\G(?:true|false|null|-?(?:0|[1-9][0-9]*+)(?:\\.[0-9]++)?(?:[eE][-+]?[0-9]++)?)(?![\\w.])"_s);
    while (at < text.size() && isSpace(text.at(at))) {
        ++at;
    }
    if (at == text.size()) {
        return {.kind = {}, .start = at};
    }
    const QChar first = text.at(at);
    if (u"{}[]:,"_s.contains(first)) {
        return {.kind = first, .start = at, .length = 1};
    }
    const bool isText = first == u'"';
    const QRegularExpressionMatch match = (isText ? string : value).match(text, at);
    return {.kind = isText ? u's' : u'v', .start = at, .length = match.capturedLength()};
}

struct Read {
    QList<Token> tokens;
    std::optional<JsonMistake> mistake;
};

enum class Expect : std::uint8_t { Value, ValueOrEnd, Key, KeyOrEnd, Colon, CommaOrEnd, Nothing };

Mistake mistakeOf(Expect expect) {
    switch (expect) {
    case Expect::Value:
    case Expect::ValueOrEnd:
        return Mistake::Value;
    case Expect::Key:
    case Expect::KeyOrEnd:
        return Mistake::Key;
    case Expect::Colon:
        return Mistake::Colon;
    case Expect::CommaOrEnd:
        return Mistake::Comma;
    case Expect::Nothing:
        break;
    }
    return Mistake::TooMuch;
}

// What may follow after `token`, or nothing when it may not be here. `open` has the brackets.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one rule of JSON after the other.
std::optional<Expect> follow(Expect expect, QChar token, QString& open) {
    const auto after = [&open] { return open.isEmpty() ? Expect::Nothing : Expect::CommaOrEnd; };
    const bool closes = token == u'}' || token == u']';
    if (closes) {
        const bool fits = !open.isEmpty() && open.back() == (token == u'}' ? u'{' : u'[');
        if (!fits || (expect != Expect::CommaOrEnd && expect != Expect::ValueOrEnd &&
                      expect != Expect::KeyOrEnd)) {
            return std::nullopt;
        }
        open.chop(1);
        return after();
    }
    switch (expect) {
    case Expect::Value:
    case Expect::ValueOrEnd:
        if (token == u'{' || token == u'[') {
            open += token;
            return token == u'{' ? Expect::KeyOrEnd : Expect::ValueOrEnd;
        }
        return token == u's' || token == u'v' ? std::optional(after()) : std::nullopt;
    case Expect::Key:
    case Expect::KeyOrEnd:
        return token == u's' ? std::optional(Expect::Colon) : std::nullopt;
    case Expect::Colon:
        return token == u':' ? std::optional(Expect::Value) : std::nullopt;
    case Expect::CommaOrEnd:
        if (token == u',') {
            return open.back() == u'{' ? Expect::Key : Expect::Value;
        }
        return std::nullopt;
    case Expect::Nothing:
        break;
    }
    return std::nullopt;
}

Read readJson(const QString& text) {
    Read read;
    QString open;
    Expect expect = Expect::Value;
    qsizetype at = 0;
    while (true) {
        const Token token = nextToken(text, at);
        if (token.kind.isNull()) {
            if (expect != Expect::Nothing) {
                read.mistake = {.kind = Mistake::End, .at = token.start};
            }
            return read;
        }
        if (token.length == 0) {
            read.mistake = {.kind = token.kind == u's' ? Mistake::Text : mistakeOf(expect),
                            .at = token.start};
            return read;
        }
        const std::optional<Expect> next = follow(expect, token.kind, open);
        if (!next || open.size() > kDeepest) {
            read.mistake = {.kind = next ? Mistake::TooDeep : mistakeOf(expect), .at = token.start};
            return read;
        }
        read.tokens.append(token);
        expect = *next;
        at = token.start + token.length;
    }
}

QString written(const QString& text, const QList<Token>& tokens, const QString& indent) {
    QString result;
    qsizetype depth = 0;
    const auto newLine = [&] { result += u'\n' + indent.repeated(depth); };
    for (qsizetype at = 0; at < tokens.size(); ++at) {
        const Token& token = tokens.at(at);
        const QChar before = at == 0 ? QChar() : tokens.at(at - 1).kind;
        const bool opened = before == u'{' || before == u'[';
        const bool closes = token.kind == u'}' || token.kind == u']';
        depth -= closes ? 1 : 0;
        if ((opened && !closes) || (closes && !opened) || before == u',') {
            newLine();
        }
        result += QStringView(text).sliced(token.start, token.length);
        if (token.kind == u':') {
            result += u' ';
        }
        depth += token.kind == u'{' || token.kind == u'[' ? 1 : 0;
    }
    return result;
}

} // namespace

std::optional<JsonMistake> checkJson(const QString& text) {
    return readJson(text).mistake;
}

std::optional<QString> formatJson(const QString& text, const QString& indent) {
    const Read read = readJson(text);
    return read.mistake ? std::nullopt : std::optional(written(text, read.tokens, indent) + u'\n');
}

std::optional<QString> minifyJson(const QString& text) {
    const Read read = readJson(text);
    if (read.mistake) {
        return std::nullopt;
    }
    QString result;
    for (const Token& token : read.tokens) {
        result += QStringView(text).sliced(token.start, token.length);
    }
    return result;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of token after the other.
std::optional<QString> sortJson(const QString& text, const QString& indent) {
    const Read read = readJson(text);
    if (read.mistake) {
        return std::nullopt;
    }
    // One bracket that is open, with the values in it so far.
    struct Frame {
        bool isObject = false;
        QList<std::pair<QString, QString>> values; // By name; without one in a list.
        QString key;
    };
    QList<Frame> open{Frame()};
    for (const Token& token : read.tokens) {
        const QString words = text.sliced(token.start, token.length);
        if (token.kind == u'{' || token.kind == u'[') {
            open.append({.isObject = token.kind == u'{', .values = {}, .key = {}});
            continue;
        }
        if (token.kind == u',' || token.kind == u':') {
            continue;
        }
        QString value = words;
        if (token.kind == u'}' || token.kind == u']') {
            Frame frame = open.takeLast();
            if (frame.isObject) { // Names that are there twice stay in their order.
                std::ranges::stable_sort(frame.values, {}, &std::pair<QString, QString>::first);
            }
            QStringList parts;
            for (const auto& [key, part] : std::as_const(frame.values)) {
                parts.append(frame.isObject ? key + u':' + part : part);
            }
            value = (frame.isObject ? u'{' : u'[') + parts.join(u',') + token.kind;
        } else if (token.kind == u's' && open.constLast().isObject &&
                   open.constLast().key.isEmpty()) {
            open.last().key = words;
            continue;
        }
        Frame& frame = open.last();
        frame.values.append({std::exchange(frame.key, {}), value});
    }
    return formatJson(open.constLast().values.constFirst().second, indent);
}

} // namespace daylayer::core
