// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/text/text_tools.h"

#include "core/answers/calculator.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrlQuery>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxIdentifier = 200;

QStringList linesOf(const QString& text) {
    return QString(text).remove(u'\r').split(u'\n');
}

QString caseless(const QString& word) {
    return word.toLower();
}

QString capitalized(const QString& word) {
    return word.left(1).toUpper() + word.mid(1).toLower();
}

// The words of "someName", "some_name" or "Some name"; none for text of several lines.
QStringList wordsOf(const QString& text) {
    if (text.contains(u'\n') || text.size() > kMaxIdentifier) {
        return {};
    }
    static const QRegularExpression boundary(u"[^\\p{L}\\p{N}]+|(?<=[\\p{Ll}\\p{N}])(?=\\p{Lu})"_s);
    return text.split(boundary, Qt::SkipEmptyParts);
}

QString joined(const QString& text, const QString& separator, QString (*first)(const QString&),
               QString (*rest)(const QString&)) {
    QStringList words = wordsOf(text);
    for (qsizetype i = 0; i < words.size(); ++i) {
        words[i] = (i == 0 ? first : rest)(words.at(i));
    }
    return words.join(separator);
}

QString upper(const QString& word) {
    return word.toUpper();
}

QString titleCase(const QString& text) {
    QString result = text.toLower();
    bool start = true;
    for (QChar& c : result) {
        if (start && c.isLetter()) {
            c = c.toUpper();
        }
        start = c.isSpace() || c == u'-';
    }
    return result;
}

QString sentenceCase(const QString& text) {
    QString result = text.toLower();
    bool start = true;
    for (QChar& c : result) {
        if (start && c.isLetter()) {
            c = c.toUpper();
            start = false;
        } else if (c == u'.' || c == u'!' || c == u'?' || c == u'\n') {
            start = true;
        }
    }
    return result;
}

// Applies `change` to the lines, if there are at least two.
QString withLines(const QString& text, const std::function<void(QStringList&)>& change) {
    QStringList lines = linesOf(text);
    if (lines.size() < 2) {
        return {};
    }
    change(lines);
    return lines.join(u'\n');
}

QString quotedList(const QString& text) {
    QStringList lines = linesOf(text);
    lines.removeIf([](const QString& line) { return line.trimmed().isEmpty(); });
    if (lines.size() < 2) {
        return {};
    }
    for (QString& line : lines) {
        line = u'"' + line.trimmed().replace(u'"', u"\\\""_s) + u'"';
    }
    return lines.join(u", "_s);
}

QString countOf(const QString& text) {
    static const QRegularExpression space(u"\\s+"_s);
    const QString plain = text.trimmed();
    return u"%1 words, %2 characters, %3 lines"_s
        .arg(plain.isEmpty() ? 0 : plain.split(space).size())
        .arg(text.size())
        .arg(linesOf(text).size());
}

QString sumOf(const QString& text) {
    static const QRegularExpression number(u"(?<![\\w.])-?\\d[\\d,]*(?:\\.\\d+)?"_s);
    double total = 0;
    int count = 0;
    for (auto it = number.globalMatch(text); it.hasNext(); ++count) {
        total += it.next().captured().remove(u',').toDouble();
    }
    return count < 2 ? QString() : formatNumber(total);
}

QString matches(const QString& text, const QRegularExpression& pattern) {
    QStringList found;
    for (auto it = pattern.globalMatch(text); it.hasNext();) {
        const QString match = it.next().captured();
        if (!found.contains(match)) {
            found.append(match);
        }
    }
    return found.join(u'\n');
}

QString emailsIn(const QString& text) {
    static const QRegularExpression email(u"[\\w.+-]+@[\\w-]+(?:\\.[\\w-]+)+"_s);
    return matches(text, email);
}

// Checks JSON, then spaces it out anew; QJsonDocument's own writer would reorder the keys.
QString spacedJson(const QString& text, bool compact) {
    if (QJsonDocument::fromJson(text.toUtf8()).isNull()) {
        return {};
    }
    QString result;
    int depth = 0;
    bool inString = false;
    const auto newLine = [&] {
        if (!compact) {
            result += u'\n' + QString(qsizetype{depth} * 2, u' ');
        }
    };
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (inString) {
            result += c;
            if (c == u'\\') {
                result += text.at(++i);
            } else if (c == u'"') {
                inString = false;
            }
        } else if (c == u'"') {
            inString = true;
            result += c;
        } else if (c == u'{' || c == u'[') {
            result += c;
            ++depth;
            newLine();
        } else if (c == u'}' || c == u']') {
            --depth;
            newLine();
            result += c;
        } else if (c == u',') {
            result += c;
            newLine();
        } else if (c == u':') {
            result += compact ? u":"_s : u": "_s;
        } else if (!c.isSpace()) {
            result += c;
        }
    }
    static const QRegularExpression empty(u"([{\\[])\\s+([}\\]])"_s);
    return compact ? result : result.replace(empty, u"\\1\\2"_s);
}

QString fromBase64(const QString& text) {
    const auto decoded = QByteArray::fromBase64Encoding(text.simplified().toLatin1(),
                                                        QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || text.size() < 4) {
        return {};
    }
    const QString result = QString::fromUtf8(*decoded);
    return result.contains(QChar::ReplacementCharacter) || result.contains(QChar::Null) ? QString()
                                                                                        : result;
}

// The readable parts of a JSON Web Token. Nothing checks the signature.
QString fromJwt(const QString& text) {
    const QStringList parts = text.trimmed().split(u'.');
    if (parts.size() != 3) {
        return {};
    }
    QStringList result;
    for (const QString& part : parts.first(2)) {
        const QJsonDocument json = QJsonDocument::fromJson(
            QByteArray::fromBase64(part.toLatin1(), QByteArray::Base64UrlEncoding));
        if (json.isNull()) {
            return {};
        }
        result.append(QString::fromUtf8(json.toJson()).trimmed());
    }
    return result.join(u'\n');
}

QString fromHtml(QString text) {
    static const QRegularExpression number(u"&#(\\d{1,6});"_s);
    for (auto match = number.match(text); match.hasMatch(); match = number.match(text)) {
        const char32_t code = match.captured(1).toUInt();
        text.replace(match.capturedStart(), match.capturedLength(), QString::fromUcs4(&code, 1));
    }
    return text.replace(u"&lt;"_s, u"<"_s)
        .replace(u"&gt;"_s, u">"_s)
        .replace(u"&quot;"_s, u"\""_s)
        .replace(u"&nbsp;"_s, u" "_s)
        .replace(u"&amp;"_s, u"&"_s);
}

QString hashOf(const QString& text, QCryptographicHash::Algorithm algorithm) {
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), algorithm).toHex());
}

// One line of comma- or tab-separated values; quotes may hold the separator, not a line break.
QStringList cellsOf(const QString& line, QChar separator) {
    QStringList cells;
    QString cell;
    bool quoted = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == u'"' && quoted && line.mid(i + 1, 1) == u"\"") {
            cell += c;
            ++i;
        } else if (c == u'"') {
            quoted = !quoted;
        } else if (c == separator && !quoted) {
            cells.append(std::exchange(cell, {}).trimmed());
        } else {
            cell += c;
        }
    }
    cells.append(cell.trimmed());
    return cells;
}

// The rows of a table copied from a spreadsheet or a CSV file; none if it does not look like one.
QList<QStringList> tableOf(const QString& text) {
    const QStringList lines = linesOf(text.trimmed());
    const QChar separator = lines.constFirst().contains(u'\t') ? u'\t' : u',';
    QList<QStringList> rows;
    for (const QString& line : lines) {
        rows.append(cellsOf(line, separator));
    }
    const qsizetype width = rows.constFirst().size();
    const bool table =
        rows.size() > 1 && width > 1 &&
        std::ranges::all_of(rows, [width](const QStringList& row) { return row.size() == width; });
    return table ? rows : QList<QStringList>();
}

QString markdownTable(const QString& text) {
    QStringList lines;
    const QList<QStringList> rows = tableOf(text);
    for (QStringList row : rows) {
        for (QString& cell : row) {
            cell.replace(u'|', u"\\|"_s);
        }
        lines.append(u"| "_s + row.join(u" | "_s) + u" |"_s);
        if (lines.size() == 1) {
            lines.append(u'|' + u"---|"_s.repeated(row.size()));
        }
    }
    return lines.join(u'\n');
}

QString jsonFromTable(const QString& text) {
    const QList<QStringList> rows = tableOf(text);
    if (rows.isEmpty()) {
        return {};
    }
    QJsonArray array;
    for (const QStringList& row : rows.sliced(1)) {
        QJsonObject object;
        for (qsizetype i = 0; i < row.size(); ++i) {
            object.insert(rows.constFirst().at(i), row.at(i));
        }
        array.append(object);
    }
    return QString::fromUtf8(QJsonDocument(array).toJson()).trimmed();
}

QString cleanLink(const QString& text) {
    const QUrl url(text.trimmed(), QUrl::StrictMode);
    if (!url.scheme().startsWith(u"http")) {
        return {};
    }
    return withoutTrackers(url).toString(QUrl::FullyEncoded);
}

QList<TextTool> makeTools() {
    using Hash = QCryptographicHash;
    const auto hash = [](Hash::Algorithm algorithm) {
        return [algorithm](const QString& text) { return hashOf(text, algorithm); };
    };
    const auto lines = [](const std::function<void(QStringList&)>& change) {
        return [change](const QString& text) { return withLines(text, change); };
    };
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    return {
        {u"cleanlink"_s, u"Link without trackers"_s, cleanLink},
        {u"json"_s, u"Format JSON"_s, [](const QString& text) { return spacedJson(text, false); }},
        {{}, u"Compact JSON"_s, [](const QString& text) { return spacedJson(text, true); }},
        {u"jwt"_s, u"Decode a JWT (its signature is not checked)"_s, fromJwt},
        {{}, u"Table to Markdown"_s, markdownTable},
        {{}, u"Table to JSON"_s, jsonFromTable},
        {u"unbase64"_s, u"Decode Base64"_s, fromBase64},
        {{}, u"Links in the text"_s, [](const QString& text) { return linksIn(text).join(u'\n'); }},
        {{}, u"Email addresses in the text"_s, emailsIn},
        {{}, u"Sum of the numbers"_s, sumOf},
        {{}, u"Count words and characters"_s, countOf},
        {u"upper"_s, u"UPPER CASE"_s, [](const QString& text) { return text.toUpper(); }},
        {u"lower"_s, u"lower case"_s, [](const QString& text) { return text.toLower(); }},
        {{}, u"Title Case"_s, titleCase},
        {{}, u"Sentence case"_s, sentenceCase},
        {u"camel"_s, u"camelCase"_s,
         [](const QString& text) { return joined(text, {}, caseless, capitalized); }},
        {u"pascal"_s, u"PascalCase"_s,
         [](const QString& text) { return joined(text, {}, capitalized, capitalized); }},
        {u"snake"_s, u"snake_case"_s,
         [](const QString& text) { return joined(text, u"_"_s, caseless, caseless); }},
        {u"kebab"_s, u"kebab-case"_s,
         [](const QString& text) { return joined(text, u"-"_s, caseless, caseless); }},
        {{},
         u"CONSTANT_CASE"_s,
         [](const QString& text) { return joined(text, u"_"_s, upper, upper); }},
        {{}, u"Clean up spaces"_s, [](const QString& text) { return text.simplified(); }},
        {{}, u"Sort lines"_s, lines([](QStringList& all) {
             std::ranges::sort(all, [](const QString& a, const QString& b) {
                 return a.compare(b, Qt::CaseInsensitive) < 0;
             });
         })},
        {{}, u"Remove repeated lines"_s, lines([](QStringList& all) { all.removeDuplicates(); })},
        {{}, u"Reverse lines"_s, lines([](QStringList& all) { std::ranges::reverse(all); })},
        {{}, u"Lines to a quoted list"_s, quotedList},
        {u"base64"_s, u"Encode as Base64"_s,
         [](const QString& text) { return QString::fromLatin1(text.toUtf8().toBase64()); }},
        {u"urlencode"_s, u"Encode for a URL"_s,
         [](const QString& text) { return QString::fromLatin1(QUrl::toPercentEncoding(text)); }},
        {u"urldecode"_s, u"Decode from a URL"_s,
         [](const QString& text) { return QUrl::fromPercentEncoding(text.toUtf8()); }},
        {{}, u"Escape for HTML"_s, [](const QString& text) { return text.toHtmlEscaped(); }},
        {{}, u"Unescape HTML"_s, fromHtml},
        {u"md5"_s, u"MD5"_s, hash(Hash::Md5)},
        {u"sha1"_s, u"SHA-1"_s, hash(Hash::Sha1)},
        {u"sha256"_s, u"SHA-256"_s, hash(Hash::Sha256)},
        {u"sha512"_s, u"SHA-512"_s, hash(Hash::Sha512)},
    };
    // NOLINTEND(modernize-use-designated-initializers)
}

} // namespace

const QList<TextTool>& textTools() {
    static const QList<TextTool> tools = makeTools();
    return tools;
}

QUrl withoutTrackers(QUrl url) {
    static const QStringList trackers{
        u"fbclid"_s, u"gclid"_s,   u"dclid"_s, u"msclkid"_s, u"yclid"_s,   u"twclid"_s, u"ttclid"_s,
        u"wbraid"_s, u"gbraid"_s,  u"igsh"_s,  u"igshid"_s,  u"mc_cid"_s,  u"mc_eid"_s, u"_hsenc"_s,
        u"_hsmi"_s,  u"vero_id"_s, u"si"_s,    u"ref_src"_s, u"ref_url"_s, u"spm"_s};
    QUrlQuery query(url);
    const QList<std::pair<QString, QString>> items = query.queryItems(QUrl::FullyEncoded);
    for (const auto& item : items) {
        if (item.first.startsWith(u"utm_") || trackers.contains(item.first)) {
            query.removeAllQueryItems(item.first);
        }
    }
    if (query.isEmpty()) {
        url.setQuery(QString()); // Without the "?" too.
    } else {
        url.setQuery(query);
    }
    return url;
}

QStringList linksIn(const QString& text) {
    static const QRegularExpression link(u"https?://[^\\s<>\"'\\])}]+[^\\s<>\"'\\])}.,;:!?]"_s);
    return matches(text, link).split(u'\n', Qt::SkipEmptyParts);
}

} // namespace daylayer::core
