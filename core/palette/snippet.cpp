// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/snippet.h"

#include "core/answers/calculator.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QRegularExpression>
#include <QUrl>
#include <QUuid>

#include <optional>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kMaxDepth = 5; // Snippets in snippets, so one that names itself ends.

// The placeholders that are not shorthand arguments in a quick link.
bool isKnown(const QString& name) {
    static const QStringList known{u"argument"_s, u"clipboard"_s,  u"selection"_s, u"date"_s,
                                   u"time"_s,     u"datetime"_s,   u"day"_s,       u"uuid"_s,
                                   u"snippet"_s,  u"calculator"_s, u"cursor"_s};
    return known.contains(name);
}

// One placeholder, the text between its braces: `name rest | modifier | modifier`.
struct Placeholder {
    QString name{};
    QString rest{};                       // After the name, before the first modifier.
    QHash<QString, QString> attributes{}; // name="value" in `rest`.
    QStringList modifiers{};
};

std::optional<Placeholder> parse(const QString& content) {
    // Split at "|" outside quotes.
    QStringList parts{QString()};
    QChar quote;
    for (const QChar c : content) {
        if (!quote.isNull()) {
            quote = c == quote ? QChar() : quote;
        } else if (c == u'"' || c == u'\'') {
            quote = c;
        } else if (c == u'|') {
            parts.append(QString());
            continue;
        }
        parts.last() += c;
    }
    static const QRegularExpression head(u"^\\s*([A-Za-z][\\w+-]*)(?:\\s+(.*))?$"_s,
                                         QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = head.match(parts.constFirst());
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    Placeholder result{.name = match.captured(1), .rest = match.captured(2).trimmed()};
    static const QRegularExpression attribute(
        u"(\\w+)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|(\\S+))"_s);
    for (const QRegularExpressionMatch& pair : attribute.globalMatch(result.rest)) {
        result.attributes.insert(pair.captured(1),
                                 pair.captured(2) + pair.captured(3) + pair.captured(4));
    }
    for (qsizetype i = 1; i < parts.size(); ++i) {
        result.modifiers.append(parts.at(i).trimmed());
    }
    return result;
}

SnippetArgument argumentOf(const Placeholder& placeholder) {
    const QString list = placeholder.attributes.value(u"options"_s);
    QStringList options;
    for (const QString& option : list.split(list.contains(u'|') ? u'|' : u',')) {
        if (!option.trimmed().isEmpty()) {
            options.append(option.trimmed());
        }
    }
    return {.name = placeholder.attributes.value(u"name"_s, u"argument"_s),
            .fallback = placeholder.attributes.value(u"default"_s),
            .options = options};
}

// Unicode date patterns, as Raycast takes them ("EEEE d MMMM yyyy, h:mm a"), in Qt's words.
QString qtFormat(const QString& pattern) {
    QString result;
    bool quoted = false;
    for (qsizetype i = 0; i < pattern.size();) {
        const QChar c = pattern.at(i);
        qsizetype run = 1;
        while (i + run < pattern.size() && pattern.at(i + run) == c) {
            ++run;
        }
        const bool quote = c == u'\'';
        if (quote && run % 2 == 1) {
            quoted = !quoted;
        }
        const QChar letter = quote || quoted ? QChar() : c; // Quoted text stays as it is.
        if (letter == u'E') {
            result += run >= 4 ? u"dddd"_s : u"ddd"_s;
        } else if (letter == u'a') {
            result += u"AP"_s;
        } else if (letter == u'y') {
            result += run == 2 ? u"yy"_s : u"yyyy"_s;
        } else if (letter == u'S') {
            result += u"zzz"_s;
        } else {
            result += QString(run, c);
        }
        i += run;
    }
    return result;
}

// "+2y -5M +1w +3d +4h +10m +30s"; std::nullopt when it is not one.
std::optional<QDateTime> shifted(QDateTime time, const QString& offset) {
    static const QRegularExpression part(u"([+-])\\s*(\\d{1,5})\\s*([yMwdhms])"_s);
    static const QRegularExpression whole(u"^(?:\\s*[+-]\\s*\\d{1,5}\\s*[yMwdhms])*\\s*$"_s);
    if (!whole.match(offset).hasMatch()) {
        return std::nullopt;
    }
    for (const QRegularExpressionMatch& match : part.globalMatch(offset)) {
        const int amount = match.captured(2).toInt() * (match.captured(1) == u"-" ? -1 : 1);
        switch (match.captured(3).at(0).unicode()) {
        case 'y':
            time = time.addYears(amount);
            break;
        case 'M':
            time = time.addMonths(amount);
            break;
        case 'w':
            time = time.addDays(7LL * amount);
            break;
        case 'd':
            time = time.addDays(amount);
            break;
        case 'h':
            time = time.addSecs(3600LL * amount);
            break;
        case 'm':
            time = time.addSecs(60LL * amount);
            break;
        default:
            time = time.addSecs(amount);
            break;
        }
    }
    return time;
}

std::optional<QString> timeValue(const Placeholder& placeholder, const QDateTime& now) {
    QString name = placeholder.name;
    QString offset = placeholder.attributes.value(u"offset"_s);
    // The older "{date+3}" and "{date-1}": days.
    static const QRegularExpression days(u"^date([+-]\\d{1,4})$"_s);
    if (const QRegularExpressionMatch match = days.match(name); match.hasMatch()) {
        name = u"date"_s;
        offset = match.captured(1) + u'd';
    }
    if (name != u"date" && name != u"time" && name != u"datetime" && name != u"day") {
        return std::nullopt;
    }
    const std::optional<QDateTime> time = shifted(now, offset);
    if (!time) {
        return std::nullopt;
    }
    const QString localeName = placeholder.attributes.value(u"locale"_s);
    const QLocale locale = localeName.isEmpty() ? QLocale() : QLocale(localeName);
    if (const QString format = placeholder.attributes.value(u"format"_s); !format.isEmpty()) {
        return locale.toString(*time, qtFormat(format));
    }
    if (name == u"date") {
        return locale.toString(time->date(), QLocale::ShortFormat);
    }
    if (name == u"time") {
        return locale.toString(time->time(), QLocale::ShortFormat);
    }
    if (name == u"day") {
        return locale.dayName(time->date().dayOfWeek());
    }
    return locale.toString(*time, QLocale::ShortFormat);
}

std::optional<QString> modified(QString value, const QStringList& modifiers, bool encode) {
    for (const QString& modifier : modifiers) {
        if (modifier == u"uppercase") {
            value = value.toUpper();
        } else if (modifier == u"lowercase") {
            value = value.toLower();
        } else if (modifier == u"trim") {
            value = value.trimmed();
        } else if (modifier == u"percent-encode") {
            value = QString::fromLatin1(QUrl::toPercentEncoding(value));
        } else if (modifier == u"json-stringify" || modifier == u"json-escape") {
            const QString json =
                QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact));
            value = json.mid(1, json.size() - 2); // Without the brackets: "the text".
            if (modifier == u"json-escape") {
                value = value.mid(1, value.size() - 2);
            }
        } else if (modifier != u"raw") {
            return std::nullopt;
        }
    }
    if (encode && !modifiers.contains(u"raw"_s) && !modifiers.contains(u"percent-encode"_s)) {
        value = QString::fromLatin1(QUrl::toPercentEncoding(value));
    }
    return value;
}

// Where the brace that `text` has at `start` closes, or -1.
qsizetype closingBrace(const QString& text, qsizetype start) {
    int open = 0;
    for (qsizetype end = start; end < text.size(); ++end) {
        open += int{text.at(end) == u'{'} - int{text.at(end) == u'}'};
        if (open == 0) {
            return end;
        }
    }
    return -1;
}

// valueOf() and expand() call each other, at most kMaxDepth snippets deep.
// NOLINTBEGIN(misc-no-recursion)
QString expand(const QString& text, const SnippetContext& context, int depth);

std::optional<QString> valueOf(const Placeholder& placeholder, const SnippetContext& context,
                               int depth) {
    const QString& name = placeholder.name;
    const auto attribute = [&placeholder](const char16_t* key) {
        return placeholder.attributes.value(QString::fromUtf16(key));
    };
    if (name == u"clipboard") {
        return context.clipboard.value(attribute(u"offset").toInt());
    }
    if (name == u"selection") {
        return context.selection;
    }
    if (name == u"uuid") {
        return QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    // shortcut: GNOME's input method cannot move the caret after typing (ADR 0015), so {cursor}
    // only goes away; place the caret if the companion ever gets a way to.
    if (name == u"cursor") {
        return QString();
    }
    if (name == u"argument") {
        const SnippetArgument argument = argumentOf(placeholder);
        return chooseArgument(context.arguments.value(argument.name), argument);
    }
    if (name == u"snippet") {
        const QString text =
            context.snippet && depth < kMaxDepth ? context.snippet(attribute(u"name")) : QString();
        return text.isNull() ? std::nullopt : std::optional(expand(text, context, depth + 1));
    }
    if (name == u"calculator") {
        const QString expression = placeholder.attributes.value(u"expression"_s, placeholder.rest);
        const std::optional<double> value = calculate(expression);
        return value ? std::optional(formatNumber(*value)) : std::nullopt;
    }
    if (std::optional<QString> time = timeValue(placeholder, context.now)) {
        return time;
    }
    if (placeholder.rest.isEmpty() && context.arguments.contains(name)) {
        return context.arguments.value(name);
    }
    return std::nullopt;
}

QString expand(const QString& text, const SnippetContext& context, int depth) {
    QString result;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) != u'{') {
            result += text.at(i);
            continue;
        }
        const qsizetype end = closingBrace(text, i);
        if (end < 0) { // No closing brace: the rest is text.
            result += text.sliced(i);
            break;
        }
        QString content = text.sliced(i + 1, end - i - 1);
        if (content.contains(u'{')) {
            content = expand(content, context, depth); // {calculator {argument} * 2}
        }
        const std::optional<Placeholder> placeholder = parse(content);
        std::optional<QString> value =
            placeholder ? valueOf(*placeholder, context, depth) : std::nullopt;
        if (value) {
            value = modified(*value, placeholder->modifiers, context.encode);
        }
        result += value ? *value : u'{' + content + u'}';
        i = end;
    }
    return result;
}
// NOLINTEND(misc-no-recursion)

} // namespace

QList<SnippetArgument> snippetArguments(const QString& text, bool shorthand) {
    static const QRegularExpression braces(u"\\{([^{}]*)\\}"_s);
    QList<SnippetArgument> result;
    for (const QRegularExpressionMatch& match : braces.globalMatch(text)) {
        const std::optional<Placeholder> placeholder = parse(match.captured(1));
        if (!placeholder) {
            continue;
        }
        SnippetArgument argument;
        if (placeholder->name == u"argument") {
            argument = argumentOf(*placeholder);
        } else if (shorthand && placeholder->rest.isEmpty() && !isKnown(placeholder->name) &&
                   !placeholder->name.contains(u'+') && !placeholder->name.startsWith(u"date-")) {
            argument.name = placeholder->name;
        } else {
            continue;
        }
        if (std::ranges::find(result, argument.name, &SnippetArgument::name) == result.end()) {
            result.append(argument);
        }
    }
    return result;
}

QList<PlaceholderMark> placeholderMarks(const QString& text, bool shorthand) {
    // A lone word, maybe with name="value" or modifiers after it; "{ return x; }" is code.
    static const QRegularExpression likeOne(u"^[A-Za-z][\\w+-]*(?:\\s*\\||\\s+\\w+\\s*=|\\s*$)"_s);
    // Any snippet may exist by the time this one is used.
    const SnippetContext probe{
        .now = QDateTime::currentDateTime(),
        .snippet = [](const QString& name) { return name.isEmpty() ? QString() : u"x"_s; }};
    QList<PlaceholderMark> result;
    for (qsizetype start = text.indexOf(u'{'); start >= 0; start = text.indexOf(u'{', start + 1)) {
        const qsizetype end = closingBrace(text, start);
        if (end < 0) {
            continue;
        }
        const QString content = text.sliced(start + 1, end - start - 1);
        const std::optional<Placeholder> placeholder = parse(content);
        const bool known = placeholder && (isKnown(placeholder->name) ||
                                           timeValue(*placeholder, probe.now).has_value());
        if (!known && !likeOne.match(content).hasMatch()) {
            continue;
        }
        bool valid = placeholder.has_value();
        if (valid && !known) {
            valid = shorthand && placeholder->rest.isEmpty();
        } else if (valid && !content.contains(u'{')) { // What is inside may be anything.
            valid = valueOf(*placeholder, probe, 0).has_value();
        }
        valid = valid && modified({}, placeholder->modifiers, false).has_value();
        result.append({.start = start, .length = end - start + 1, .valid = valid});
        start = end;
    }
    return result;
}

QString chooseArgument(const QString& typed, const SnippetArgument& argument) {
    if (typed.isEmpty()) {
        return argument.fallback.isEmpty() ? argument.options.value(0) : argument.fallback;
    }
    for (const QString& option : argument.options) {
        if (option.startsWith(typed, Qt::CaseInsensitive)) {
            return option;
        }
    }
    return typed;
}

QString expandSnippet(const QString& text, const SnippetContext& context) {
    return expand(text, context, 0);
}

} // namespace daylayer::core
