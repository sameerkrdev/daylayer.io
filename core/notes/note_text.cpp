// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_text.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextBoundaryFinder>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Kind = NoteSpan::Kind;

constexpr qsizetype kMaxStyled = 4000; // Characters; a longer line gets no bold, links and so on.

// Indent, then a list sign with an optional task box.
const QRegularExpression& listPattern() {
    static const QRegularExpression pattern(
        u"^([ \\t]*)([-*+]|\\d{1,9}[.)])([ \\t]+)(\\[[ xX]\\][ \\t]+)?"_s);
    return pattern;
}

const QRegularExpression& headingPattern() {
    static const QRegularExpression pattern(u"^ {0,3}(#{1,6})[ \\t]+"_s);
    return pattern;
}

const QRegularExpression& quotePattern() {
    static const QRegularExpression pattern(u"^ {0,3}(?:> ?)+"_s);
    return pattern;
}

bool overlaps(const QList<NoteSpan>& spans, qsizetype start, qsizetype length) {
    return std::ranges::any_of(spans, [start, length](const NoteSpan& span) {
        return start < span.start + span.length && span.start < start + length;
    });
}

void add(QList<NoteSpan>& spans, Kind kind, qsizetype start, qsizetype length,
         const QString& target = {}) {
    spans.append({.kind = kind, .start = start, .length = length, .level = 0, .target = target});
}

// Bold, code, links and so on, from `from` to the end of the line.
void addInline(QList<NoteSpan>& spans, const QString& line, qsizetype from) {
    static const QRegularExpression code(u"(?<!`)(`+)(?!`)(.+?)(?<!`)\\1(?!`)"_s);
    static const QRegularExpression link(
        u"(!?\\[)([^\\]]*)(\\]\\((?:<([^>]*)>|([^)\\s]*))(?:\\s+\"[^\"]*\")?\\))"_s);
    static const QRegularExpression address(u"\\bhttps?://[^\\s<>\"]*[^\\s<>\".,;:!?)\\]']"_s);
    static const QRegularExpression bold(u"(\\*\\*|__)(?=\\S)(.+?)(?<=\\S)\\1(?!\\*)"_s);
    static const QRegularExpression strike(u"(~~)(?=\\S)(.+?)(?<=\\S)\\1"_s);
    static const QRegularExpression italic(
        u"(?<![\\w*])(\\*)(?![\\s*])(.+?)(?<![\\s*])\\*(?![\\w*])"
        u"|(?<!\\w)(_)(?![\\s_])(.+?)(?<![\\s_])_(?!\\w)"
        u"|(?<=\\*\\*)(\\*)(?![\\s*])(.+?)(?<![\\s*])\\*(?=\\*\\*)"_s);
    if (line.size() > kMaxStyled) {
        return;
    }
    // Nothing is styled inside code and addresses.
    QList<NoteSpan> closed;
    for (auto found = code.globalMatch(line, from); found.hasNext();) {
        const QRegularExpressionMatch match = found.next();
        add(spans, Kind::Marker, match.capturedStart(1), match.capturedLength(1));
        add(spans, Kind::Code, match.capturedStart(2), match.capturedLength(2));
        add(spans, Kind::Marker, match.capturedEnd(2), match.capturedLength(1));
        add(closed, Kind::Code, match.capturedStart(), match.capturedLength());
    }
    for (auto found = link.globalMatch(line, from); found.hasNext();) {
        const QRegularExpressionMatch match = found.next();
        if (overlaps(closed, match.capturedStart(), match.capturedLength())) {
            continue;
        }
        const QString target = match.hasCaptured(4) ? match.captured(4) : match.captured(5);
        add(spans, Kind::Marker, match.capturedStart(1), match.capturedLength(1));
        add(spans, line.at(match.capturedStart()) == u'!' ? Kind::Image : Kind::Link,
            match.capturedStart(2), match.capturedLength(2), target);
        add(spans, Kind::Marker, match.capturedStart(3), match.capturedLength(3));
        add(closed, Kind::Marker, match.capturedStart(3), match.capturedLength(3));
    }
    for (auto found = address.globalMatch(line, from); found.hasNext();) {
        const QRegularExpressionMatch match = found.next();
        if (!overlaps(closed, match.capturedStart(), match.capturedLength())) {
            add(spans, Kind::Link, match.capturedStart(), match.capturedLength(), match.captured());
            add(closed, Kind::Link, match.capturedStart(), match.capturedLength());
        }
    }
    for (const auto& [pattern, kind] :
         {std::pair(&bold, Kind::Bold), std::pair(&strike, Kind::Strike),
          std::pair(&italic, Kind::Italic)}) {
        for (auto found = pattern->globalMatch(line, from); found.hasNext();) {
            const QRegularExpressionMatch match = found.next();
            const qsizetype sign = std::max(
                {match.capturedLength(1), match.capturedLength(3), match.capturedLength(5)});
            const qsizetype first = match.capturedStart();
            const qsizetype last = match.capturedEnd() - sign;
            if (overlaps(closed, first, sign) || overlaps(closed, last, sign)) {
                continue;
            }
            add(spans, Kind::Marker, first, sign);
            add(spans, kind, first + sign, last - first - sign);
            add(spans, Kind::Marker, last, sign);
        }
    }
}

struct Lines {
    qsizetype from = 0; // The first line's start.
    qsizetype to = 0;   // The last line's end, without its line break.
    QStringList list;
};

Lines linesOf(const QString& text, qsizetype start, qsizetype end) {
    if (end > start && text.at(end - 1) == u'\n') {
        --end; // The next line is not selected.
    }
    const qsizetype before = start == 0 ? -1 : text.lastIndexOf(u'\n', start - 1);
    const qsizetype after = text.indexOf(u'\n', end);
    Lines lines{.from = before + 1, .to = after < 0 ? text.size() : after, .list = {}};
    lines.list = text.sliced(lines.from, lines.to - lines.from).split(u'\n');
    return lines;
}

// Replaces whole lines. A selection grows to those lines; a cursor keeps its place from the end of
// its line, as signs are added at the start.
NoteEdit replaceLines(const Lines& lines, const QStringList& changed, qsizetype start,
                      qsizetype end) {
    const QString text = changed.join(u'\n');
    NoteEdit edit{.from = lines.from,
                  .length = lines.to - lines.from,
                  .text = text,
                  .selectionStart = lines.from,
                  .selectionEnd = lines.from + text.size()};
    if (start == end) {
        const qsizetype cursor = std::max(edit.selectionEnd - (lines.to - start), lines.from);
        edit.selectionStart = cursor;
        edit.selectionEnd = cursor;
    }
    return edit;
}

QChar listKind(const QRegularExpressionMatch& list) {
    if (!list.hasMatch()) {
        return {};
    }
    if (list.capturedLength(4) > 0) {
        return u'x';
    }
    return list.captured(2).at(0).isDigit() ? u'1' : u'-';
}

NoteEdit listLines(const Lines& lines, qsizetype start, qsizetype end, QChar kind) {
    const bool single = lines.list.size() == 1;
    const auto skipped = [single](const QString& line) {
        return !single && line.trimmed().isEmpty();
    };
    const bool all = std::ranges::all_of(lines.list, [&](const QString& line) {
        return skipped(line) || listKind(listPattern().match(line)) == kind;
    });
    QStringList changed;
    int number = 0;
    for (const QString& line : lines.list) {
        if (skipped(line)) {
            changed.append(line);
            continue;
        }
        const QRegularExpressionMatch list = listPattern().match(line);
        qsizetype indent = 0;
        while (indent < line.size() && line.at(indent).isSpace()) {
            ++indent;
        }
        const QString rest = line.sliced(list.hasMatch() ? list.capturedLength() : indent);
        QString sign;
        if (!all) {
            ++number;
            sign = kind == u'x' ? u"- [ ] "_s : u"- "_s;
            if (kind == u'1') {
                sign = QString::number(number) + u". "_s;
            }
        }
        changed.append(line.first(indent) + sign + rest);
    }
    return replaceLines(lines, changed, start, end);
}

NoteEdit headingLines(const Lines& lines, qsizetype start, qsizetype end, int level) {
    const bool single = lines.list.size() == 1;
    const auto levelOf = [](const QString& line) {
        return headingPattern().match(line).capturedLength(1);
    };
    const bool all = std::ranges::all_of(lines.list, [&](const QString& line) {
        return (!single && line.trimmed().isEmpty()) || levelOf(line) == level;
    });
    QStringList changed;
    for (const QString& line : lines.list) {
        if (!single && line.trimmed().isEmpty()) {
            changed.append(line);
            continue;
        }
        const QString rest = line.sliced(headingPattern().match(line).capturedLength());
        changed.append(all ? rest : QString(level, u'#') + u' ' + rest);
    }
    return replaceLines(lines, changed, start, end);
}

NoteEdit quoteLines(const Lines& lines, qsizetype start, qsizetype end) {
    const bool all =
        std::ranges::all_of(lines.list, [](const QString& line) { return line.startsWith(u'>'); });
    QStringList changed;
    for (const QString& line : lines.list) {
        if (all) {
            changed.append(line.sliced(line.startsWith(u"> ") ? 2 : 1));
        } else {
            changed.append(u"> "_s + line);
        }
    }
    return replaceLines(lines, changed, start, end);
}

NoteEdit fenceLines(const QString& text, const Lines& lines, qsizetype start, qsizetype end) {
    // Already between two fences: take those away.
    if (lines.from > 0 && lines.to < text.size()) {
        const Lines above = linesOf(text, lines.from - 1, lines.from - 1);
        const Lines below = linesOf(text, lines.to + 1, lines.to + 1);
        if (above.list.first().startsWith(u"```") && below.list.first().startsWith(u"```")) {
            const QString inside = lines.list.join(u'\n');
            return {.from = above.from,
                    .length = below.to - above.from,
                    .text = inside,
                    .selectionStart = above.from + (start - lines.from),
                    .selectionEnd = above.from + (std::min(end, lines.to) - lines.from)};
        }
    }
    const QString inside = lines.list.join(u'\n');
    QString fence = u"```"_s;
    while (inside.contains(fence)) {
        fence += u'`';
    }
    const qsizetype moved = fence.size() + 1;
    return {.from = lines.from,
            .length = lines.to - lines.from,
            .text = fence + u'\n' + inside + u'\n' + fence,
            .selectionStart = start + moved,
            .selectionEnd = std::min(end, lines.to) + moved};
}

NoteEdit toggleTasks(const Lines& lines, qsizetype start, qsizetype end) {
    const auto boxOf = [](const QString& line) { return listPattern().match(line); };
    const bool open = std::ranges::any_of(lines.list, [&](const QString& line) {
        const QRegularExpressionMatch match = boxOf(line);
        return match.capturedLength(4) > 0 && match.captured(4).at(1) == u' ';
    });
    QStringList changed = lines.list;
    for (QString& line : changed) {
        const QRegularExpressionMatch match = boxOf(line);
        if (match.capturedLength(4) > 0) {
            line[match.capturedStart(4) + 1] = open ? u'x' : u' ';
        }
    }
    return replaceLines(lines, changed, start, end);
}

std::optional<NoteEdit> moveLines(const QString& text, const Lines& lines, qsizetype start,
                                  qsizetype end, bool up) {
    if (up ? lines.from == 0 : lines.to == text.size()) {
        return std::nullopt;
    }
    const Lines other = up ? linesOf(text, lines.from - 1, lines.from - 1)
                           : linesOf(text, lines.to + 1, lines.to + 1);
    const QString moved = lines.list.join(u'\n');
    const QString passed = other.list.first();
    const qsizetype step = up ? -(passed.size() + 1) : passed.size() + 1;
    return NoteEdit{.from = std::min(lines.from, other.from),
                    .length = moved.size() + 1 + passed.size(),
                    .text = up ? moved + u'\n' + passed : passed + u'\n' + moved,
                    .selectionStart = start + step,
                    .selectionEnd = std::min(end, lines.to) + step};
}

// List items only: elsewhere four spaces would make a code block, and Tab stays a tab.
std::optional<NoteEdit> indentLines(const Lines& lines, qsizetype start, qsizetype end, bool more) {
    constexpr qsizetype kStep = 4; // Enough for an item under "1. " as well as under "- ".
    QStringList changed = lines.list;
    for (QString& line : changed) {
        if (!listPattern().match(line).hasMatch()) {
            continue;
        }
        if (more) {
            line.prepend(QString(kStep, u' '));
            continue;
        }
        qsizetype gone = line.startsWith(u'\t') ? 1 : 0;
        while (gone < kStep && line.at(gone) == u' ') {
            ++gone;
        }
        line.remove(0, gone);
    }
    if (changed == lines.list) {
        return std::nullopt;
    }
    return replaceLines(lines, changed, start, end);
}

// Moves the ends of a selection in from spaces, or without one, out to the word at the cursor.
void fitToWords(const QString& text, qsizetype& start, qsizetype& end) {
    if (start == end) {
        while (start > 0 && text.at(start - 1).isLetterOrNumber()) {
            --start;
        }
        while (end < text.size() && text.at(end).isLetterOrNumber()) {
            ++end;
        }
        return;
    }
    while (start < end && text.at(start).isSpace()) {
        ++start;
    }
    while (end > start && text.at(end - 1).isSpace()) {
        --end;
    }
}

NoteEdit wrapWords(const QString& text, qsizetype start, qsizetype end, const QString& sign) {
    const qsizetype cursor = start;
    const bool selected = start != end;
    fitToWords(text, start, end);
    const QChar character = sign.at(0);
    // How many of the sign's character are on both sides, looking away from the text.
    const auto around = [&text, character](qsizetype first, qsizetype last) {
        qsizetype count = 0;
        while (first - count > 0 && last + count < text.size() &&
               text.at(first - count - 1) == character && text.at(last + count) == character) {
            ++count;
        }
        return count;
    };
    const auto has = [&sign, character](qsizetype count) {
        // "*" is italic, "**" bold and "***" both.
        return character == u'*' && sign.size() == 1 ? count % 2 == 1 : count >= sign.size();
    };
    // The signs may be selected too.
    if (selected && !has(around(start, end))) {
        qsizetype inner = 0;
        while (start + inner < end - inner - 1 && text.at(start + inner) == character &&
               text.at(end - inner - 1) == character) {
            ++inner;
        }
        if (has(inner)) {
            start += inner;
            end -= inner;
        }
    }
    const QString words = text.sliced(start, end - start);
    const qsizetype size = sign.size();
    if (has(around(start, end))) {
        const qsizetype at = selected ? start - size : cursor - size;
        return {.from = start - size,
                .length = words.size() + (2 * size),
                .text = words,
                .selectionStart = at,
                .selectionEnd = selected ? at + words.size() : at};
    }
    const qsizetype at = selected ? start + size : cursor + size;
    return {.from = start,
            .length = words.size(),
            .text = sign + words + sign,
            .selectionStart = at,
            .selectionEnd = selected ? at + words.size() : at};
}

NoteEdit linkWords(const QString& text, qsizetype start, qsizetype end) {
    static const QRegularExpression address(u"^(?:https?://|mailto:)\\S+$"_s);
    fitToWords(text, start, end);
    const QString words = text.sliced(start, end - start);
    const bool isAddress = address.match(words).hasMatch();
    const QString link = isAddress ? u"[]("_s + words + u')' : u'[' + words + u"]()"_s;
    // Where something is missing: the text, or the address.
    const qsizetype cursor = start + (isAddress || words.isEmpty() ? 1 : link.size() - 1);
    return {.from = start,
            .length = words.size(),
            .text = link,
            .selectionStart = cursor,
            .selectionEnd = cursor};
}

} // namespace

QList<NoteSpan> noteSpans(const QString& line, int& fence) {
    static const QRegularExpression fenceSign(u"^ {0,3}(`{3,}|~{3,})(.*)$"_s);
    QList<NoteSpan> spans;
    // `fence` is the number of signs times two, plus one for "~".
    const QRegularExpressionMatch sign = fenceSign.match(line);
    if (sign.hasMatch()) {
        const int found = (static_cast<int>(sign.capturedLength(1)) * 2) +
                          (sign.captured(1).at(0) == u'~' ? 1 : 0);
        const bool closes = fence != 0 && found >= fence && found % 2 == fence % 2 &&
                            sign.captured(2).trimmed().isEmpty();
        const bool opens = fence == 0 && !sign.captured(2).contains(u'`');
        if (closes || opens) {
            fence = opens ? found : 0;
            add(spans, Kind::Marker, 0, line.size());
            return spans;
        }
    }
    if (fence != 0) {
        add(spans, Kind::CodeBlock, 0, line.size());
        return spans;
    }
    if (const auto heading = headingPattern().match(line); heading.hasMatch()) {
        spans.append({.kind = Kind::Heading,
                      .start = 0,
                      .length = line.size(),
                      .level = static_cast<int>(heading.capturedLength(1)),
                      .target = {}});
        add(spans, Kind::Marker, 0, heading.capturedLength());
        addInline(spans, line, heading.capturedLength());
        return spans;
    }
    qsizetype from = 0;
    if (const auto quote = quotePattern().match(line); quote.hasMatch()) {
        from = quote.capturedLength();
        add(spans, Kind::Quote, from, line.size() - from);
        add(spans, Kind::Marker, 0, from);
    } else if (const auto list = listPattern().match(line); list.hasMatch()) {
        from = list.capturedLength();
        add(spans, Kind::ListMark, 0, from);
        if (list.capturedLength(4) > 0 && list.captured(4).at(1) != u' ') {
            add(spans, Kind::Done, from, line.size() - from);
        }
    }
    addInline(spans, line, from);
    return spans;
}

std::optional<NoteEdit> formatNote(const QString& text, qsizetype start, qsizetype end,
                                   const QString& what) {
    if (start > end) {
        std::swap(start, end);
    }
    start = std::clamp<qsizetype>(start, 0, text.size());
    end = std::clamp<qsizetype>(end, 0, text.size());
    if (what == u"bold") {
        return wrapWords(text, start, end, u"**"_s);
    }
    if (what == u"italic") {
        return wrapWords(text, start, end, u"*"_s);
    }
    if (what == u"strike") {
        return wrapWords(text, start, end, u"~~"_s);
    }
    if (what == u"code") {
        return wrapWords(text, start, end, u"`"_s);
    }
    if (what == u"link") {
        return linkWords(text, start, end);
    }
    const Lines lines = linesOf(text, start, end);
    if (what == u"heading1" || what == u"heading2" || what == u"heading3") {
        return headingLines(lines, start, end, what.back().digitValue());
    }
    if (what == u"bullets") {
        return listLines(lines, start, end, u'-');
    }
    if (what == u"numbers") {
        return listLines(lines, start, end, u'1');
    }
    if (what == u"tasks") {
        return listLines(lines, start, end, u'x');
    }
    if (what == u"toggleTask") {
        const bool any = std::ranges::any_of(lines.list, [](const QString& line) {
            return listPattern().match(line).capturedLength(4) > 0;
        });
        return any ? toggleTasks(lines, start, end) : listLines(lines, start, end, u'x');
    }
    if (what == u"quote") {
        return quoteLines(lines, start, end);
    }
    if (what == u"codeBlock") {
        return fenceLines(text, lines, start, end);
    }
    if (what == u"lineUp" || what == u"lineDown") {
        return moveLines(text, lines, start, end, what == u"lineUp");
    }
    if (what == u"indent" || what == u"outdent") {
        return indentLines(lines, start, end, what == u"indent");
    }
    return std::nullopt;
}

std::optional<NoteEdit> continueNote(const QString& text, qsizetype cursor) {
    cursor = std::clamp<qsizetype>(cursor, 0, text.size());
    int fence = 0;
    const Lines lines = linesOf(text, cursor, cursor);
    const QString before = text.first(lines.from);
    for (const QString& line : before.split(u'\n')) {
        (void)noteSpans(line, fence);
    }
    if (fence != 0) {
        return std::nullopt;
    }
    const QString& line = lines.list.first();
    const QRegularExpressionMatch list = listPattern().match(line);
    const QRegularExpressionMatch quote = quotePattern().match(line);
    const qsizetype sign = list.hasMatch() ? list.capturedLength() : quote.capturedLength();
    if (sign == 0 || cursor - lines.from < sign) {
        return std::nullopt;
    }
    if (line.sliced(sign).trimmed().isEmpty()) {
        return NoteEdit{.from = lines.from,
                        .length = line.size(),
                        .text = {},
                        .selectionStart = lines.from,
                        .selectionEnd = lines.from};
    }
    QString next = line.first(sign);
    if (list.hasMatch()) {
        QString mark = list.captured(2);
        if (mark.at(0).isDigit()) {
            mark = QString::number(mark.chopped(1).toLongLong() + 1) + mark.back();
        }
        next = list.captured(1) + mark + list.captured(3) +
               (list.capturedLength(4) > 0 ? u"[ ] "_s : QString());
    }
    next.prepend(u'\n');
    return NoteEdit{.from = cursor,
                    .length = 0,
                    .text = next,
                    .selectionStart = cursor + next.size(),
                    .selectionEnd = cursor + next.size()};
}

QString noteSlide(const QString& text, qsizetype position) {
    static const QRegularExpression rule(u"^ {0,3}-(?:[ \\t]*-){2,}[ \\t]*$"_s);
    qsizetype start = 0;
    qsizetype at = 0;
    bool code = false;
    for (const QString& line : text.split(u'\n')) {
        const qsizetype next = at + line.size() + 1;
        if (line.trimmed().startsWith(u"```")) {
            code = !code;
        } else if (!code && rule.match(line).hasMatch()) {
            if (position < at) {
                return text.sliced(start, at - start).trimmed();
            }
            start = std::min(next, text.size());
        }
        at = next;
    }
    return text.sliced(start).trimmed();
}

QString plainNote(const QString& text) {
    int fence = 0;
    QStringList result;
    for (QString line : text.split(u'\n')) {
        QList<NoteSpan> spans = noteSpans(line, fence);
        const bool fenceLine = spans.size() == 1 && spans.first().kind == Kind::Marker &&
                               spans.first().length == line.size() && !line.isEmpty();
        if (fenceLine) {
            continue; // The ``` around code.
        }
        spans.removeIf([](const NoteSpan& span) { return span.kind != Kind::Marker; });
        std::ranges::sort(spans, std::ranges::greater(), &NoteSpan::start);
        qsizetype last = line.size();
        for (const NoteSpan& span : std::as_const(spans)) {
            // Signs of nested styles never overlap; a stray one is left alone.
            if (span.start + span.length <= last) {
                line.remove(span.start, span.length);
                last = span.start;
            }
        }
        result.append(line);
    }
    return result.join(u'\n');
}

qsizetype noteItemStart(const QString& text, qsizetype position) {
    const qsizetype at = std::clamp<qsizetype>(position, 0, text.size());
    const Lines line = linesOf(text, at, at);
    return listPattern().match(line.list.constFirst()).hasMatch() ? line.from : -1;
}

std::optional<NoteEdit> moveNoteItem(const QString& text, qsizetype from, qsizetype to) {
    const qsizetype start = noteItemStart(text, from);
    if (start < 0) {
        return std::nullopt;
    }
    const auto indent = [](const QString& line) {
        const auto* const letter = std::ranges::find_if(line, [](QChar c) { return !c.isSpace(); });
        return letter - line.begin();
    };
    const Lines item = linesOf(text, start, start);
    const qsizetype own = indent(item.list.constFirst());
    qsizetype end = item.to; // Of the last line that moves along.
    while (end < text.size()) {
        const Lines next = linesOf(text, end + 1, end + 1);
        const QString& line = next.list.constFirst();
        if (line.trimmed().isEmpty() || indent(line) <= own) {
            break;
        }
        end = next.to;
    }
    if (to >= text.size() && !text.endsWith(u'\n')) { // After the last line.
        if (end == text.size()) {
            return std::nullopt;
        }
        const QString passed = text.sliced(end + 1);
        const qsizetype at = start + passed.size() + 1;
        return NoteEdit{.from = start,
                        .length = text.size() - start,
                        .text = passed + u'\n' + text.sliced(start, end - start),
                        .selectionStart = at,
                        .selectionEnd = text.size()};
    }
    const qsizetype place = std::clamp<qsizetype>(to, 0, text.size());
    const Lines target = linesOf(text, place, place);
    if (target.from >= start && target.from <= end + 1) {
        return std::nullopt;
    }
    const QString moved = text.sliced(start, end - start);
    if (target.from < start) {
        return NoteEdit{.from = target.from,
                        .length = end - target.from,
                        .text = moved + u'\n' + text.sliced(target.from, start - 1 - target.from),
                        .selectionStart = target.from,
                        .selectionEnd = target.from + moved.size()};
    }
    const QString passed = text.sliced(end + 1, target.from - end - 2);
    const qsizetype at = start + passed.size() + 1;
    return NoteEdit{.from = start,
                    .length = target.from - 1 - start,
                    .text = passed + u'\n' + moved,
                    .selectionStart = at,
                    .selectionEnd = at + moved.size()};
}

QString noteTitle(const QString& text) {
    constexpr qsizetype kLongest = 100;
    for (const auto& line : QStringView(text).split(u'\n')) {
        const QString plain = plainNote(line.toString());
        const QString title =
            plain.sliced(listPattern().match(plain).capturedLength()).simplified();
        if (!title.isEmpty()) {
            return title.left(kLongest);
        }
    }
    return {};
}

QStringList noteImages(const QString& text, const QString& folder) {
    static const QStringList endings{u"png"_s, u"jpg"_s, u"jpeg"_s, u"gif"_s, u"webp"_s, u"bmp"_s};
    int fence = 0;
    QStringList result;
    for (const auto& line : QStringView(text).split(u'\n')) {
        const QList<NoteSpan> spans = noteSpans(line.toString(), fence);
        for (const NoteSpan& span : spans) {
            if (span.kind != Kind::Image || span.target.isEmpty()) {
                continue;
            }
            QString path = span.target;
            if (path.contains(u"://")) {
                const QUrl url(path);
                if (!url.isLocalFile() || !url.host().isEmpty()) {
                    continue;
                }
                path = url.toLocalFile();
            } else if (path.startsWith(u"~/")) {
                path = QDir::homePath() + path.sliced(1);
            }
            path = QDir(folder).absoluteFilePath(path);
            if (!QFileInfo::exists(path)) {
                path = QUrl::fromPercentEncoding(path.toUtf8());
            }
            // isFile() keeps out devices and pipes, which would never end.
            const QFileInfo info(path);
            if (info.isFile() && endings.contains(info.suffix().toLower()) &&
                !result.contains(info.absoluteFilePath())) {
                result.append(info.absoluteFilePath());
            }
        }
    }
    return result;
}

QString noteLink(const QString& line, qsizetype column) {
    int fence = 0;
    const QList<NoteSpan> spans = noteSpans(line, fence);
    for (const NoteSpan& span : spans) {
        if (span.kind == Kind::Link && column >= span.start && column <= span.start + span.length) {
            const QUrl url(span.target, QUrl::StrictMode);
            const bool opens =
                url.scheme() == u"http" || url.scheme() == u"https" || url.scheme() == u"mailto";
            return opens && url.isValid() ? span.target : QString();
        }
    }
    return {};
}

int countWords(const QString& text) {
    int words = 0;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Word, text);
    while (finder.toNextBoundary() >= 0) {
        words += finder.boundaryReasons().testFlag(QTextBoundaryFinder::EndOfItem) ? 1 : 0;
    }
    return words;
}

int countCharacters(const QString& text) {
    return static_cast<int>(
        std::ranges::count_if(text, [](QChar character) { return !character.isLowSurrogate(); }));
}

} // namespace daylayer::core
