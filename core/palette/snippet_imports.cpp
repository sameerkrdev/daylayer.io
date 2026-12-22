// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/snippet_imports.h"

#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <QXmlStreamReader>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;
using Entry = PaletteStore::Entry;

namespace {

// strftime's letters, as TextExpander uses them, and the date patterns of {date format="..."}.
// "%1H" is the same without a zero in front.
constexpr auto kDateCodes = std::to_array<std::pair<char16_t, const char16_t*>>({
    {u'Y', u"yyyy"},
    {u'y', u"yy"},
    {u'm', u"MM"},
    {u'd', u"dd"},
    {u'e', u"d"},
    {u'B', u"MMMM"},
    {u'b', u"MMM"},
    {u'A', u"EEEE"},
    {u'a', u"EEE"},
    {u'H', u"HH"},
    {u'I', u"hh"},
    {u'M', u"mm"},
    {u'S', u"ss"},
    {u'p', u"a"},
});

// What may stand inside a placeholder's quotes.
QString quotable(QString text) {
    text.replace(u'"', u'\'');
    text.remove(QRegularExpression(u"[{}|]"_s));
    return text.simplified();
}

QString datePlaceholder(const QString& codes) {
    QString format;
    for (qsizetype i = 0; i < codes.size(); ++i) {
        if (codes.at(i) != u'%') {
            format += codes.at(i);
            continue;
        }
        const bool bare = codes.at(i + 1) == u'1';
        i += bare ? 2 : 1;
        const auto* const found = std::ranges::find(kDateCodes, codes.at(i).unicode(),
                                                    &std::pair<char16_t, const char16_t*>::first);
        const QString pattern =
            found == kDateCodes.end() ? QString() : QString::fromUtf16(found->second);
        format += bare && pattern.size() == 2 ? pattern.first(1) : pattern;
    }
    return u"{date format=\"%1\"}"_s.arg(format);
}

// "name=Colour:default=red:blue" of a fill-in, as an {argument}.
QString fillPlaceholder(const QString& kind, const QString& fields) {
    QString name = u"text"_s;
    QString fallback;
    QStringList options;
    for (const QString& field : fields.split(u':', Qt::SkipEmptyParts)) {
        if (field.startsWith(u"name=")) {
            name = quotable(field.sliced(5));
        } else if (field.startsWith(u"default=")) {
            fallback = quotable(field.sliced(8));
            options.prepend(fallback);
        } else if (!field.startsWith(u"width=") && !field.startsWith(u"height=")) {
            options.append(quotable(field));
        }
    }
    QString result = u"{argument name=\""_s + name + u'"';
    if (!fallback.isEmpty()) {
        result += u" default=\""_s + fallback + u'"';
    }
    if (kind == u"popup" && options.size() > 1) {
        result += u" options=\""_s + options.join(u'|') + u'"';
    }
    return result + u'}';
}

QString placeholderFor(const QRegularExpressionMatch& match) {
    if (match.hasCaptured(u"date"_s)) {
        return datePlaceholder(match.captured(u"date"_s));
    }
    if (match.hasCaptured(u"kind"_s)) {
        return fillPlaceholder(match.captured(u"kind"_s), match.captured(u"fields"_s));
    }
    if (match.hasCaptured(u"other"_s)) {
        return u"{snippet name=\"%1\"}"_s.arg(quotable(match.captured(u"other"_s)));
    }
    const QString code = match.captured();
    if (code == u"%|") {
        return u"{cursor}"_s;
    }
    return code == u"%%" ? u"%"_s : u"{clipboard}"_s;
}

// "{snippet name=...}" goes by a snippet's name, TextExpander by its abbreviation.
void nameInner(QList<Entry>& entries) {
    QHash<QString, QString> names;
    for (const Entry& entry : std::as_const(entries)) {
        names.insert(quotable(entry.keyword), quotable(entry.name));
    }
    static const QRegularExpression inner(u"\\{snippet name=\"([^\"]+)\"\\}"_s);
    for (Entry& entry : entries) {
        qsizetype from = 0;
        QRegularExpressionMatch match = inner.match(entry.value);
        while (match.hasMatch()) {
            const QString name = names.value(match.captured(1), match.captured(1));
            entry.value.replace(match.capturedStart(1), match.capturedLength(1), name);
            from = match.capturedStart(1) + name.size();
            match = inner.match(entry.value, from);
        }
    }
}

// Names are unique; two abbreviations may have the same label.
Entry entryOf(const QString& abbreviation, const QString& text, const QString& label,
              const QList<Entry>& before) {
    const QString shown = label.simplified();
    const bool taken = std::ranges::find(before, shown, &Entry::name) != before.end();
    return {.name = shown.isEmpty() || taken ? abbreviation : shown,
            .value = withoutTextExpanderCodes(text),
            .keyword = abbreviation};
}

// Reads the table, with quotes as RFC 4180 has them. Rows without anything in them are left out.
QList<QStringList> tableOf(const QString& text, QChar separator) {
    QList<QStringList> rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    const auto endRow = [&] {
        row.append(std::exchange(cell, {}));
        if (row.size() > 1 || !row.constFirst().trimmed().isEmpty()) {
            rows.append(row);
        }
        row.clear();
    };
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        // NOLINTBEGIN(bugprone-branch-clone): the order of these cases matters.
        if (quoted && c == u'"' && i + 1 < text.size() && text.at(i + 1) == u'"') {
            cell += c;
            ++i;
        } else if (c == u'"' && (quoted || cell.isEmpty())) {
            quoted = !quoted;
        } else if (quoted) {
            cell += c;
        } else if (c == separator) {
            row.append(std::exchange(cell, {}));
        } else if (c == u'\n') {
            endRow();
        } else if (c != u'\r') {
            cell += c;
        }
        // NOLINTEND(bugprone-branch-clone)
    }
    if (quoted) {
        return {}; // It never ended: not a table.
    }
    if (!cell.isEmpty() || !row.isEmpty()) {
        endRow();
    }
    return rows;
}

struct Columns {
    qsizetype abbreviation = 0;
    qsizetype text = 1;
    qsizetype label = 2;
    bool named = false;
};

Columns columnsOf(const QStringList& first) {
    Columns result;
    QStringList names;
    for (const QString& name : first) {
        names.append(name.trimmed().toLower());
    }
    const auto find = [&names](const QStringList& known) {
        const auto at = std::ranges::find_if(
            names, [&known](const QString& name) { return known.contains(name); });
        return at == names.end() ? qsizetype{-1} : at - names.begin();
    };
    const qsizetype abbreviation =
        find({u"abbreviation"_s, u"shortcut"_s, u"keyword"_s, u"trigger"_s});
    const qsizetype text =
        find({u"snippet"_s, u"content"_s, u"text"_s, u"plain text"_s, u"expansion"_s});
    if (abbreviation >= 0 && text >= 0) {
        result = {.abbreviation = abbreviation,
                  .text = text,
                  .label = find({u"label"_s, u"name"_s, u"description"_s}),
                  .named = true};
    }
    return result;
}

// The <dict> the reader is in, its plain values by their keys. What is nested is skipped.
QHash<QString, QString> dictOf(QXmlStreamReader& xml) {
    QHash<QString, QString> result;
    QString key;
    while (xml.readNextStartElement()) {
        if (xml.name() == u"key") {
            key = xml.readElementText();
        } else if (xml.name() == u"string" || xml.name() == u"integer") {
            result.insert(key, xml.readElementText());
        } else {
            xml.skipCurrentElement();
        }
    }
    return result;
}

} // namespace

QString withoutTextExpanderCodes(const QString& text) {
    static const QRegularExpression code(
        u"(?<date>%1?[YymdeBbAaHIMSp](?![a-z])(?:[ ,./:-]*%1?[YymdeBbAaHIMSp](?![a-z]))*)"
        "|%fill(?<kind>text|area|popup):(?<fields>[^%]*)%"
        "|%snippet:(?<other>[^%]+)%|%clipboard|%\\||%%"_s);
    QString result;
    qsizetype end = 0;
    for (const QRegularExpressionMatch& match : code.globalMatch(text)) {
        result += QStringView(text).sliced(end, match.capturedStart() - end);
        result += placeholderFor(match);
        end = match.capturedEnd();
    }
    return result + QStringView(text).sliced(end);
}

QList<Entry> snippetsFromTextExpander(const QByteArray& plist) {
    QList<Entry> result;
    QXmlStreamReader xml(plist);
    QString key;
    if (!xml.readNextStartElement() || xml.name() != u"plist" || !xml.readNextStartElement() ||
        xml.name() != u"dict") {
        return result;
    }
    while (xml.readNextStartElement()) {
        if (xml.name() == u"key") {
            key = xml.readElementText();
        } else if (xml.name() != u"array" || !key.startsWith(u"snippets")) {
            xml.skipCurrentElement();
        } else {
            while (xml.readNextStartElement()) {
                const QHash<QString, QString> snippet = dictOf(xml);
                const QString text = snippet.value(u"plainText"_s);
                const QString abbreviation = snippet.value(u"abbreviation"_s);
                // 0 is plain, 1 formatted; the others are scripts.
                if (snippet.value(u"snippetType"_s).toInt() <= 1 && !text.isEmpty() &&
                    !abbreviation.isEmpty()) {
                    result.append(entryOf(abbreviation, text, snippet.value(u"label"_s), result));
                }
            }
        }
    }
    if (xml.hasError()) {
        return {}; // Half a file is no import.
    }
    nameInner(result);
    return result;
}

QList<Entry> snippetsFromCsv(const QByteArray& csv) {
    QString text = QString::fromUtf8(csv);
    if (text.startsWith(QChar::ByteOrderMark)) {
        text.removeFirst();
    }
    constexpr qsizetype kLeast = 2;
    constexpr qsizetype kMost = 3;
    for (const QChar separator : {u',', u';', u'\t'}) {
        const QList<QStringList> rows = tableOf(text, separator);
        if (rows.isEmpty() || rows.constFirst().size() < kLeast) {
            continue;
        }
        const Columns columns = columnsOf(rows.constFirst());
        const qsizetype most = columns.named ? rows.constFirst().size() : kMost;
        if (std::ranges::any_of(rows, [most](const QStringList& row) {
                return row.size() < kLeast || row.size() > most;
            })) {
            continue;
        }
        QList<Entry> result;
        for (const QStringList& row : rows.sliced(columns.named ? 1 : 0)) {
            const QString abbreviation = row.value(columns.abbreviation).trimmed();
            const QString value = row.value(columns.text);
            if (!abbreviation.isEmpty() && !value.trimmed().isEmpty()) {
                result.append(entryOf(abbreviation, value, row.value(columns.label), result));
            }
        }
        nameInner(result);
        return result;
    }
    return {};
}

} // namespace daylayer::core
