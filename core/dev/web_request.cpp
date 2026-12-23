// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dev/web_request.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

const QRegularExpression& placeholder() {
    static const QRegularExpression expression(uR"(\{\{\s*([\w.-]+)\s*\}\})"_s);
    return expression;
}

QString quoted(QString word) {
    static const QRegularExpression plain(uR"(^[\w@%+=:,./-]+$)"_s);
    if (plain.match(word).hasMatch()) {
        return word;
    }
    return u'\'' + word.replace(u'\'', u"'\\''"_s) + u'\'';
}

} // namespace

QString filledIn(const QString& text, const QVariantMap& values) {
    QString result;
    qsizetype at = 0;
    for (const QRegularExpressionMatch& match : placeholder().globalMatch(text)) {
        const auto value = values.constFind(match.captured(1));
        result += text.sliced(at, match.capturedStart() - at);
        result += value == values.cend() ? match.captured() : value->toString();
        at = match.capturedEnd();
    }
    return result + text.sliced(at);
}

QStringList missingNames(const QString& text, const QVariantMap& values) {
    QStringList names;
    for (const QRegularExpressionMatch& match : placeholder().globalMatch(text)) {
        if (!values.contains(match.captured(1)) && !names.contains(match.captured(1))) {
            names << match.captured(1);
        }
    }
    return names;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of letter after the other.
QStringList shellWords(const QString& command) {
    QStringList words;
    QString word;
    bool inWord = false;
    QChar quote;
    bool escapes = false; // In $'...'.
    for (qsizetype i = 0; i < command.size(); ++i) {
        const QChar letter = command.at(i);
        const QChar next = i + 1 < command.size() ? command.at(i + 1) : QChar();
        if (quote == u'\'') {
            if (letter == u'\'') {
                quote = {};
            } else if (escapes && letter == u'\\' && !next.isNull()) {
                ++i;
                if (next == u'u' && i + 4 < command.size()) {
                    word += QChar(command.sliced(i + 1, 4).toUShort(nullptr, 16));
                    i += 4;
                } else {
                    static const QHash<QChar, QChar> kMeanings{
                        {u'n', u'\n'}, {u't', u'\t'}, {u'r', u'\r'}};
                    word += kMeanings.value(next, next);
                }
            } else {
                word += letter;
            }
        } else if (quote == u'"') {
            if (letter == u'"') {
                quote = {};
            } else if (letter == u'\\' && QStringView(u"\"\\$`\n").contains(next)) {
                ++i;
                word += next == u'\n' ? QString() : QString(next);
            } else {
                word += letter;
            }
        } else if (letter == u'\\' && !next.isNull()) {
            ++i;
            if (next == u'\r' && i + 1 < command.size() && command.at(i + 1) == u'\n') {
                ++i;
            } else if (next != u'\n') {
                word += next;
                inWord = true;
            }
        } else if (letter == u'\'' || letter == u'"' || (letter == u'$' && next == u'\'')) {
            escapes = letter == u'$';
            quote = escapes ? next : letter;
            i += escapes ? 1 : 0;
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
    if (inWord) {
        words << word;
    }
    return words;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one option after the other.
QVariantMap requestFromCurl(const QString& command, QString& secret) {
    QStringList words = shellWords(command);
    if (words.isEmpty() || words.takeFirst().section(u'/', -1) != u"curl") {
        return {};
    }
    // Options with a value that means nothing here.
    static const QSet<QString> skipped{
        u"-o"_s, u"--output"_s,     u"-m"_s,       u"--max-time"_s, u"--retry"_s,
        u"-w"_s, u"--write-out"_s,  u"-x"_s,       u"--proxy"_s,    u"--connect-timeout"_s,
        u"-c"_s, u"--cookie-jar"_s, u"--cacert"_s, u"--cert"_s,     u"--key"_s,
        u"-F"_s, u"--form"_s,       u"-T"_s};
    QVariantMap request{{u"auth"_s, u"none"_s}, {u"user"_s, QString()}};
    QVariantList headers;
    QStringList body;
    QString method;
    QString url;
    bool query = false;
    const auto header = [&](const QString& line) {
        const QString name = line.section(u':', 0, 0).trimmed();
        const QString value = line.section(u':', 1).trimmed();
        if (name.compare(u"authorization", Qt::CaseInsensitive) == 0 &&
            value.startsWith(u"bearer ", Qt::CaseInsensitive)) {
            request[u"auth"_s] = u"bearer"_s;
            secret = value.sliced(7).trimmed();
        } else if (!name.isEmpty()) {
            headers << QVariantMap{{u"name"_s, name}, {u"value"_s, value}, {u"on"_s, true}};
        }
    };
    while (!words.isEmpty()) {
        QString word = words.takeFirst();
        // --request=PUT and -XPUT.
        if (word.startsWith(u"--") && word.contains(u'=')) {
            words.prepend(word.section(u'=', 1));
            word = word.section(u'=', 0, 0);
        } else if (word.size() > 2 && word.startsWith(u'-') && u"XHdubAe"_s.contains(word.at(1))) {
            words.prepend(word.sliced(2));
            word = word.first(2);
        }
        const auto value = [&words] { return words.isEmpty() ? QString() : words.takeFirst(); };
        if (word == u"-X" || word == u"--request") {
            method = value().toUpper();
        } else if (word == u"-H" || word == u"--header") {
            header(value());
        } else if (word == u"-d" || word.startsWith(u"--data")) {
            body << value();
        } else if (word == u"--json") {
            body << value();
            header(u"Content-Type: application/json"_s);
            header(u"Accept: application/json"_s);
        } else if (word == u"-u" || word == u"--user") {
            const QString user = value();
            request[u"auth"_s] = u"basic"_s;
            request[u"user"_s] = user.section(u':', 0, 0);
            secret = user.section(u':', 1);
        } else if (word == u"-b" || word == u"--cookie") {
            header(u"Cookie: "_s + value());
        } else if (word == u"-A" || word == u"--user-agent") {
            header(u"User-Agent: "_s + value());
        } else if (word == u"-e" || word == u"--referer") {
            header(u"Referer: "_s + value());
        } else if (word == u"-I" || word == u"--head") {
            method = u"HEAD"_s;
        } else if (word == u"-G" || word == u"--get") {
            query = true;
        } else if (word == u"--url") {
            url = value();
        } else if (skipped.contains(word)) {
            value();
        } else if (!word.startsWith(u'-') && url.isEmpty()) {
            url = word;
        }
    }
    if (url.isEmpty()) {
        return {};
    }
    if (!url.contains(u"://")) {
        url.prepend(u"http://"_s); // As curl does.
    }
    const QString data = body.join(u'&');
    if (query && !data.isEmpty()) {
        url += (url.contains(u'?') ? u'&' : u'?') + data;
    } else {
        request.insert(u"body"_s, data);
        // What curl says when nobody else does.
        const bool typed = std::ranges::any_of(std::as_const(headers), [](const QVariant& entry) {
            return entry.toMap().value(u"name"_s).toString().compare(u"content-type",
                                                                     Qt::CaseInsensitive) == 0;
        });
        if (!data.isEmpty() && !typed) {
            header(u"Content-Type: application/x-www-form-urlencoded"_s);
        }
    }
    request.insert(u"url"_s, url);
    if (method.isEmpty()) {
        method = !data.isEmpty() && !query ? u"POST"_s : u"GET"_s;
    }
    request.insert(u"method"_s, method);
    request.insert(u"headers"_s, headers);
    request.insert(u"name"_s, QUrl(url).host() + QUrl(url).path());
    return request;
}

QString curlOf(const QVariantMap& request) {
    const QString method = request.value(u"method"_s).toString();
    QStringList lines{u"curl "_s +
                      (method == u"GET" ? QString() : u"-X "_s + quoted(method) + u' ') +
                      quoted(request.value(u"url"_s).toString())};
    for (const QVariant& entry : request.value(u"headers"_s).toList()) {
        const QVariantMap header = entry.toMap();
        if (header.value(u"on"_s).toBool() && !header.value(u"name"_s).toString().isEmpty()) {
            lines << u"-H "_s + quoted(header.value(u"name"_s).toString() + u": "_s +
                                       header.value(u"value"_s).toString());
        }
    }
    const QString auth = request.value(u"auth"_s).toString();
    if (auth == u"bearer") {
        lines << u"-H 'Authorization: Bearer {{token}}'"_s;
    } else if (auth == u"basic") {
        lines << u"-u "_s + quoted(request.value(u"user"_s).toString() + u":{{password}}"_s);
    }
    if (const QString body = request.value(u"body"_s).toString(); !body.isEmpty()) {
        lines << u"--data-raw "_s + quoted(body);
    }
    return lines.join(u" \\\n  "_s);
}

} // namespace daylayer::core
