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

// "[!note]", after the ">".
const QRegularExpression& calloutPattern() {
    static const QRegularExpression pattern(u"^ {0,3}> ?(\\[!(note|tip|warning)\\][ \\t]*)"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern;
}

// A state is the fence of the code block that is open, and the callout above that.
constexpr int kCalloutStep = 1 << 16;
constexpr int kMostSigns = 1000; // Of a fence.

qsizetype indentOf(const QString& line) {
    const auto* const letter = std::ranges::find_if(line, [](QChar c) { return !c.isSpace(); });
    return letter - line.begin();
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
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of mark after the other.
void addInline(QList<NoteSpan>& spans, const QString& line, qsizetype from) {
    static const QRegularExpression code(u"(?<!`)(`+)(?!`)(.+?)(?<!`)\\1(?!`)"_s);
    static const QRegularExpression link(
        u"(!?\\[)([^\\]]*)(\\]\\((?:<([^>]*)>|([^)\\s]*))(?:\\s+\"[^\"]*\")?\\))"_s);
    static const QRegularExpression page(
        u"(\\[\\[)([^\\[\\]|#]+)(#[^\\[\\]|]*)?(?:(\\|)([^\\[\\]|]+))?\\]\\]"_s);
    static const QRegularExpression address(u"\\bhttps?://[^\\s<>\"]*[^\\s<>\".,;:!?)\\]']"_s);
    static const QRegularExpression bold(u"(\\*\\*|__)(?=\\S)(.+?)(?<=\\S)\\1(?!\\*)"_s);
    static const QRegularExpression strike(u"(~~)(?=\\S)(.+?)(?<=\\S)\\1"_s);
    static const QRegularExpression italic(
        u"(?<![\\w*])(\\*)(?![\\s*])(.+?)(?<![\\s*])\\*(?![\\w*])"
        u"|(?<!\\w)(_)(?![\\s_])(.+?)(?<![\\s_])_(?!\\w)"
        u"|(?<=\\*\\*)(\\*)(?![\\s*])(.+?)(?<![\\s*])\\*(?=\\*\\*)"_s);
    static const QRegularExpression underline(u"(<u>)(.+?)</u>"_s);
    static const QRegularExpression mark(u"(?<!=)(==)(?![\\s=])(.+?)(?<![\\s=])\\1(?!=)"_s);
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
    for (auto found = page.globalMatch(line, from); found.hasNext();) {
        const QRegularExpressionMatch match = found.next();
        if (overlaps(closed, match.capturedStart(), match.capturedLength())) {
            continue;
        }
        // The words after "|" show in place of the name.
        const qsizetype words =
            match.capturedLength(5) > 0 ? match.capturedStart(5) : match.capturedStart(2);
        const qsizetype end = match.capturedEnd() - 2;
        add(spans, Kind::Marker, match.capturedStart(), words - match.capturedStart());
        add(spans, Kind::Page, words, end - words, match.captured(2));
        add(spans, Kind::Marker, end, 2);
        add(closed, Kind::Page, match.capturedStart(), match.capturedLength());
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
    static const QRegularExpression date(u"(?<!\\S)@\\d{4}-\\d\\d-\\d\\d(?!\\w)"_s);
    for (auto found = date.globalMatch(line, from); found.hasNext();) {
        const QRegularExpressionMatch match = found.next();
        if (!overlaps(closed, match.capturedStart(), match.capturedLength())) {
            add(spans, Kind::Date, match.capturedStart(), match.capturedLength(),
                match.captured().sliced(1));
        }
    }
    for (const auto& [pattern, kind] :
         {std::pair(&bold, Kind::Bold), std::pair(&strike, Kind::Strike),
          std::pair(&italic, Kind::Italic), std::pair(&underline, Kind::Underline),
          std::pair(&mark, Kind::Mark)}) {
        for (auto found = pattern->globalMatch(line, from); found.hasNext();) {
            const QRegularExpressionMatch match = found.next();
            const qsizetype sign = std::max(
                {match.capturedLength(1), match.capturedLength(3), match.capturedLength(5)});
            const qsizetype first = match.capturedStart();
            const qsizetype after = kind == Kind::Underline ? sign + 1 : sign; // The "/".
            const qsizetype last = match.capturedEnd() - after;
            if (overlaps(closed, first, sign) || overlaps(closed, last, after)) {
                continue;
            }
            add(spans, Kind::Marker, first, sign);
            add(spans, kind, first + sign, last - first - sign);
            add(spans, Kind::Marker, last, after);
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
        const qsizetype heading = all ? 0 : headingPattern().match(line).capturedLength();
        const QString rest =
            line.sliced(list.hasMatch() ? list.capturedLength() : std::max(indent, heading));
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
        const QString rest = line.sliced(noteSignsLength(line));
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

// The words without those pairs of "**", "==" or "~~" that would end the new one early.
QString withoutPairs(const QString& words, const QString& sign) {
    if (sign.size() != 2) {
        return words;
    }
    const QString mark = QRegularExpression::escape(sign);
    const QRegularExpression pair(u"`[^`]*`|%1(?=\\S)(.+?)(?<=\\S)%1"_s.arg(mark));
    QString inside;
    qsizetype from = 0;
    for (const QRegularExpressionMatch& match : pair.globalMatch(words)) {
        inside += QStringView(words).sliced(from, match.capturedStart() - from);
        inside += match.hasCaptured(1) ? match.capturedView(1) : match.capturedView();
        from = match.capturedEnd();
    }
    return inside + QStringView(words).sliced(from);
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
    const QString inside = withoutPairs(words, sign);
    return {.from = start,
            .length = words.size(),
            .text = sign + inside + sign,
            .selectionStart = at,
            .selectionEnd = selected ? at + inside.size() : at};
}

// Puts <u> and </u> around the words, or takes them away.
NoteEdit underlineWords(const QString& text, qsizetype start, qsizetype end) {
    constexpr QLatin1StringView kOpen("<u>");
    constexpr QLatin1StringView kClose("</u>");
    const qsizetype cursor = start;
    const bool selected = start != end;
    fitToWords(text, start, end);
    const QStringView all(text);
    if (const QStringView words = all.sliced(start, end - start);
        words.startsWith(kOpen) && words.endsWith(kClose)) { // They may be selected too.
        start += kOpen.size();
        end -= kClose.size();
    }
    const QString words = text.sliced(start, end - start);
    const bool has = all.first(start).endsWith(kOpen) && all.sliced(end).startsWith(kClose);
    const qsizetype at = (selected ? start : cursor) + (has ? -kOpen.size() : kOpen.size());
    return {.from = has ? start - kOpen.size() : start,
            .length = words.size() + (has ? kOpen.size() + kClose.size() : 0),
            .text = has ? words : kOpen + words + kClose,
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

NoteEdit plainLines(const Lines& lines, qsizetype start, qsizetype end) {
    QStringList changed;
    for (const QString& line : lines.list) {
        changed.append(line.sliced(noteSignsLength(line)));
    }
    return replaceLines(lines, changed, start, end);
}

NoteEdit calloutLines(const Lines& lines, qsizetype start, qsizetype end, const QString& kind) {
    QStringList changed = lines.list;
    const QRegularExpressionMatch now = calloutPattern().match(changed.constFirst());
    if (now.hasMatch()) { // Another kind of callout.
        changed.first().replace(now.capturedStart(2), now.capturedLength(2), kind);
        return replaceLines(lines, changed, start, end);
    }
    for (QString& line : changed) {
        line.prepend(line.startsWith(u'>') ? QString() : u"> "_s);
    }
    changed.prepend(u"> [!"_s + kind + u']');
    return replaceLines(lines, changed, start, end);
}

// A block of its own under the line, or in its place when that is empty.
NoteEdit insertBelow(const Lines& lines, const QString& block, qsizetype cursor) {
    const bool empty = lines.list.constLast().trimmed().isEmpty();
    const qsizetype from = empty ? lines.to - lines.list.constLast().size() : lines.to;
    const qsizetype at = from + (empty ? 0 : 1) + cursor;
    return {.from = from,
            .length = lines.to - from,
            .text = (empty ? QString() : u"\n"_s) + block,
            .selectionStart = at,
            .selectionEnd = at};
}

std::optional<NoteEdit> formatBlock(const Lines& lines, qsizetype start, qsizetype end,
                                    const QString& what) {
    if (what == u"plain") {
        return plainLines(lines, start, end);
    }
    if (what == u"rule") {
        return insertBelow(lines, u"---\n"_s, 4);
    }
    if (what == u"table") {
        return insertBelow(lines, u"|     |     |\n| --- | --- |\n|     |     |"_s, 2);
    }
    constexpr QLatin1StringView kCallout("callout-");
    if (what.startsWith(kCallout)) {
        return calloutLines(lines, start, end, what.sliced(kCallout.size()));
    }
    return std::nullopt;
}

// The spans of a line of "|" and cells.
QList<NoteSpan> tableSpans(const QString& line) {
    QList<NoteSpan> spans;
    add(spans, Kind::Table, 0, line.size());
    addInline(spans, line, 0);
    for (qsizetype at = 0; at < line.size(); ++at) {
        if (line.at(at) == u'|' && (at == 0 || line.at(at - 1) != u'\\')) {
            add(spans, Kind::Bar, at, 1);
        }
    }
    return spans;
}

NoteListMark listMarkOf(const QRegularExpressionMatch& list) {
    if (list.capturedLength(4) > 0) {
        return list.captured(4).at(1) == u' ' ? NoteListMark::Open : NoteListMark::Done;
    }
    return list.captured(2).at(0).isDigit() ? NoteListMark::Number : NoteListMark::Bullet;
}

} // namespace

bool inNoteCode(int state) {
    return state % kCalloutStep != 0;
}

NoteCallout noteCallout(int state) {
    return static_cast<NoteCallout>(state / kCalloutStep);
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of line after the other.
QList<NoteSpan> noteSpans(const QString& line, int& state) {
    static const QRegularExpression fenceSign(u"^ {0,3}(`{3,}|~{3,})(.*)$"_s);
    static const QRegularExpression rule(u"^ {0,3}([-*_])(?:[ \\t]*\\1){2,}[ \\t]*$"_s);
    QList<NoteSpan> spans;
    const int fence = state % kCalloutStep;
    const NoteCallout before = noteCallout(state);
    state = fence; // A callout goes on in quotes only.
    // `fence` is the number of signs times two, plus one for "~".
    const QRegularExpressionMatch sign = fenceSign.match(line);
    if (sign.hasMatch()) {
        const int signs = static_cast<int>(std::min<qsizetype>(sign.capturedLength(1), kMostSigns));
        const int found = (signs * 2) + (sign.captured(1).at(0) == u'~' ? 1 : 0);
        const bool closes = fence != 0 && found >= fence && found % 2 == fence % 2 &&
                            sign.captured(2).trimmed().isEmpty();
        const bool opens = fence == 0 && !sign.captured(2).contains(u'`');
        if (closes || opens) {
            state = opens ? found : 0;
            add(spans, Kind::Fence, 0, line.size());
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
    if (rule.match(line).hasMatch()) {
        add(spans, Kind::Rule, 0, line.size());
        return spans;
    }
    if (line.trimmed().startsWith(u'|')) {
        return tableSpans(line);
    }
    qsizetype from = 0;
    if (const auto quote = quotePattern().match(line); quote.hasMatch()) {
        from = quote.capturedLength();
        NoteCallout callout = before;
        add(spans, Kind::QuoteMark, 0, from);
        if (const auto box = calloutPattern().match(line); box.hasMatch()) {
            const QChar letter = box.captured(2).at(0).toLower();
            callout = letter == u'n' ? NoteCallout::Note : NoteCallout::Warning;
            callout = letter == u't' ? NoteCallout::Tip : callout;
            from = box.capturedEnd(1);
            spans.append({.kind = Kind::Callout,
                          .start = box.capturedStart(1),
                          .length = box.capturedLength(1),
                          .level = static_cast<int>(callout),
                          .target = {}});
        }
        if (callout == NoteCallout::None) {
            add(spans, Kind::Quote, from, line.size() - from);
        }
        state = static_cast<int>(callout) * kCalloutStep;
    } else if (const auto list = listPattern().match(line); list.hasMatch()) {
        from = list.capturedLength();
        spans.append({.kind = Kind::ListMark,
                      .start = 0,
                      .length = from,
                      .level = static_cast<int>(listMarkOf(list)),
                      .target = {}});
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
    if (what == u"underline") {
        return underlineWords(text, start, end);
    }
    if (what == u"mark") {
        return wrapWords(text, start, end, u"=="_s);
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
    return formatBlock(lines, start, end, what);
}

std::optional<NoteEdit> eraseNoteSigns(const QString& text, qsizetype cursor) {
    const Lines lines = linesOf(text, cursor, cursor);
    const QString& line = lines.list.constFirst();
    const qsizetype column = cursor - lines.from;
    if (column == 0 || noteSignsLength(line) != column) {
        return std::nullopt;
    }
    return NoteEdit{.from = lines.from,
                    .length = column,
                    .text = {},
                    .selectionStart = lines.from,
                    .selectionEnd = lines.from};
}

qsizetype noteSignsLength(const QString& line) {
    qsizetype signs = calloutPattern().match(line).capturedLength();
    for (const QRegularExpression* pattern : {&quotePattern(), &headingPattern(), &listPattern()}) {
        signs = std::max(signs, pattern->match(line).capturedLength());
    }
    return signs;
}

std::optional<NoteEdit> continueNote(const QString& text, qsizetype cursor) {
    cursor = std::clamp<qsizetype>(cursor, 0, text.size());
    int state = 0;
    const Lines lines = linesOf(text, cursor, cursor);
    const QString before = text.first(lines.from);
    for (const QString& line : before.split(u'\n')) {
        (void)noteSpans(line, state);
    }
    if (inNoteCode(state)) {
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

namespace {

const QRegularExpression& openTaskPattern() {
    static const QRegularExpression pattern(uR"(^(\s*[-*+] \[) (\] )(.*\S)\s*$)"_s);
    return pattern;
}

} // namespace

QStringList openTasks(const QString& text) {
    QStringList result;
    for (const QString& line : text.split(u'\n')) {
        if (const auto task = openTaskPattern().match(line); task.hasMatch()) {
            result.append(task.captured(3));
        }
    }
    return result;
}

QString withTaskDone(const QString& text, const QString& task) {
    QStringList lines = text.split(u'\n');
    for (QString& line : lines) {
        const auto found = openTaskPattern().match(line);
        if (found.hasMatch() && found.captured(3) == task) {
            line = found.captured(1) + u'x' + found.captured(2) + task;
            break;
        }
    }
    return lines.join(u'\n');
}

QString plainNote(const QString& text) {
    int state = 0;
    QStringList result;
    for (QString line : text.split(u'\n')) {
        QList<NoteSpan> spans = noteSpans(line, state);
        if (!spans.isEmpty() && spans.constFirst().kind == Kind::Fence) {
            continue; // The ``` around code.
        }
        spans.removeIf([](const NoteSpan& span) {
            return span.kind != Kind::Marker && span.kind != Kind::QuoteMark &&
                   span.kind != Kind::Callout;
        });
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

namespace {

NoteBlock itemAt(const QString& text, qsizetype start) {
    const Lines item = linesOf(text, start, start);
    const qsizetype own = indentOf(item.list.constFirst());
    NoteBlock block{.from = item.from, .to = item.to};
    while (block.to < text.size()) {
        const Lines next = linesOf(text, block.to + 1, block.to + 1);
        const QString& line = next.list.constFirst();
        if (line.trimmed().isEmpty() || indentOf(line) <= own) {
            break;
        }
        block.to = next.to;
    }
    return block;
}

// Moves the lines from `start` to `end` before the line at `to`.
std::optional<NoteEdit> moveTo(const QString& text, qsizetype start, qsizetype end, qsizetype to) {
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

} // namespace

std::optional<NoteEdit> moveNoteItem(const QString& text, qsizetype from, qsizetype to) {
    const qsizetype start = noteItemStart(text, from);
    if (start < 0) {
        return std::nullopt;
    }
    const NoteBlock item = itemAt(text, start);
    return moveTo(text, item.from, item.to, to);
}

NoteBlock noteBlockAt(const QString& text, qsizetype position) {
    position = std::clamp<qsizetype>(position, 0, text.size());
    if (const qsizetype item = noteItemStart(text, position); item >= 0) {
        const Lines line = linesOf(text, item, item);
        int state = 0; // An item in code is code.
        for (const auto& above : QStringView(text).first(item).split(u'\n')) {
            const QStringView start = above.trimmed();
            if (start.startsWith(u"```") || start.startsWith(u"~~~")) {
                (void)noteSpans(above.toString(), state);
            }
        }
        if (!inNoteCode(state)) {
            return itemAt(text, line.from);
        }
    }
    // What a line belongs to, as the kind that its first span has.
    enum class Part : std::uint8_t { Line, Code, Table, Quote };
    int state = 0;
    NoteBlock block;
    Part last = Part::Line;
    qsizetype at = 0;
    for (const auto& piece : QStringView(text).split(u'\n')) {
        const QString line = piece.toString();
        const bool codeBefore = inNoteCode(state);
        const QList<NoteSpan> spans = noteSpans(line, state);
        const auto has = [&spans](Kind kind) {
            return std::ranges::any_of(spans,
                                       [kind](const auto& span) { return span.kind == kind; });
        };
        Part part = Part::Line;
        if (codeBefore || inNoteCode(state)) {
            part = Part::Code;
        } else if (has(Kind::Table)) {
            part = Part::Table;
        } else if (has(Kind::QuoteMark)) {
            part = Part::Quote;
        }
        const qsizetype end = at + line.size();
        const bool goesOn =
            part != Part::Line && part == last && (part != Part::Code || codeBefore);
        if (!goesOn) {
            if (position < at) {
                break; // The block before was the one.
            }
            block.from = at;
        }
        block.to = end;
        last = part;
        at = end + 1;
    }
    return block;
}

std::optional<NoteEdit> moveNoteBlock(const QString& text, qsizetype position, qsizetype to) {
    const NoteBlock block = noteBlockAt(text, position);
    return moveTo(text, block.from, block.to, to);
}

std::optional<NoteEdit> changeNoteBlock(const QString& text, qsizetype position,
                                        const QString& what) {
    const NoteBlock block = noteBlockAt(text, position);
    if (what == u"duplicate") {
        const QString copy = u'\n' + text.sliced(block.from, block.to - block.from);
        return NoteEdit{.from = block.to,
                        .length = 0,
                        .text = copy,
                        .selectionStart = block.to + copy.size(),
                        .selectionEnd = block.to + copy.size()};
    }
    if (what != u"delete") {
        return std::nullopt;
    }
    const bool hasNext = block.to < text.size();
    const qsizetype from = hasNext ? block.from : std::max<qsizetype>(block.from - 1, 0);
    return NoteEdit{.from = from,
                    .length = block.to + (hasNext ? 1 : 0) - from,
                    .text = {},
                    .selectionStart = from,
                    .selectionEnd = from};
}

NoteTasks countTasks(const QString& text) {
    NoteTasks tasks;
    int state = 0;
    for (const QString& line : text.split(u'\n')) {
        const QList<NoteSpan> spans = noteSpans(line, state);
        for (const NoteSpan& span : spans) {
            const auto mark = static_cast<NoteListMark>(span.level);
            const bool isTask = span.kind == Kind::ListMark &&
                                (mark == NoteListMark::Open || mark == NoteListMark::Done);
            tasks.all += isTask ? 1 : 0;
            tasks.done += isTask && mark == NoteListMark::Done ? 1 : 0;
        }
    }
    return tasks;
}

bool isTaskList(const QString& text) {
    bool first = true;
    bool any = false;
    for (const auto& piece : QStringView(text).split(u'\n')) {
        if (piece.trimmed().isEmpty()) {
            continue;
        }
        const QString line = piece.toString();
        const bool isTask = listPattern().match(line).capturedLength(4) > 0;
        if (!isTask && !(first && headingPattern().match(line).hasMatch())) {
            return false;
        }
        any = any || isTask;
        first = false;
    }
    return any;
}

std::optional<NoteEdit> sinkDoneTasks(const QString& text, qsizetype position) {
    const qsizetype at = noteItemStart(text, std::clamp<qsizetype>(position, 0, text.size()));
    if (at < 0) {
        return std::nullopt;
    }
    const qsizetype own = indentOf(linesOf(text, at, at).list.constFirst());
    // The first of the items beside this one.
    qsizetype start = at;
    for (qsizetype above = at; above > 0;) {
        const Lines line = linesOf(text, above - 1, above - 1);
        const QString& words = line.list.constFirst();
        if (words.trimmed().isEmpty() || indentOf(words) < own ||
            (indentOf(words) == own && !listPattern().match(words).hasMatch())) {
            break;
        }
        above = line.from;
        start = indentOf(words) == own ? above : start;
    }
    QStringList open;
    QStringList done;
    qsizetype end = start;
    for (qsizetype next = start; next <= text.size();) {
        const Lines line = linesOf(text, next, next);
        const QRegularExpressionMatch match = listPattern().match(line.list.constFirst());
        if (!match.hasMatch() || indentOf(line.list.constFirst()) != own) {
            break;
        }
        const NoteBlock item = itemAt(text, next);
        const bool isDone = match.capturedLength(4) > 0 && match.captured(4).at(1) != u' ';
        (isDone ? done : open).append(text.sliced(item.from, item.to - item.from));
        end = item.to;
        next = end + 1;
    }
    const QString sorted = (open + done).join(u'\n');
    if (end <= start || sorted == QStringView(text).sliced(start, end - start)) {
        return std::nullopt;
    }
    return NoteEdit{.from = start,
                    .length = end - start,
                    .text = sorted,
                    .selectionStart = std::min(position, end),
                    .selectionEnd = std::min(position, end)};
}

std::optional<NoteEdit> noteShortcut(const QString& text, qsizetype cursor, bool enter) {
    cursor = std::clamp<qsizetype>(cursor, 0, text.size());
    const Lines lines = linesOf(text, cursor, cursor);
    const QString before = text.sliced(lines.from, cursor - lines.from);
    const QString words = before.trimmed();
    int state = 0;
    for (const auto& line : QStringView(text).first(lines.from).split(u'\n')) {
        (void)noteSpans(line.toString(), state);
    }
    if (inNoteCode(state)) {
        return std::nullopt;
    }
    if (!enter && (words == u"[]" || words == u"[ ]" || words == u"[x]")) {
        const qsizetype from = lines.from + indentOf(before);
        const QString sign = words == u"[x]" ? u"- [x] "_s : u"- [ ] "_s;
        return NoteEdit{.from = from,
                        .length = cursor - from,
                        .text = sign,
                        .selectionStart = from + sign.size(),
                        .selectionEnd = from + sign.size()};
    }
    static const QRegularExpression fence(u"^```[^`]*$"_s);
    const bool endsHere = text.sliced(cursor, lines.to - cursor).trimmed().isEmpty();
    if (enter && endsHere && fence.match(before).hasMatch() &&
        !text.sliced(lines.to).contains(u"\n```"_s)) {
        return NoteEdit{.from = cursor,
                        .length = lines.to - cursor,
                        .text = u"\n\n```"_s,
                        .selectionStart = cursor + 1,
                        .selectionEnd = cursor + 1};
    }
    return std::nullopt;
}

std::optional<NoteEdit> linkTo(const QString& text, qsizetype start, qsizetype end,
                               const QString& address) {
    static const QRegularExpression web(u"^(?:https?://|mailto:)[^\\s<>]+$"_s);
    const QString target = address.trimmed();
    const QString words = text.sliced(start, end - start);
    if (words.trimmed().isEmpty() || words.contains(u'\n') || words.contains(u']') ||
        !web.match(target).hasMatch()) {
        return std::nullopt;
    }
    const bool plain = !target.contains(u'(') && !target.contains(u')');
    const QString link =
        u'[' + words + (plain ? u"]("_s : u"](<"_s) + target + (plain ? u")"_s : u">)"_s);
    return NoteEdit{.from = start,
                    .length = end - start,
                    .text = link,
                    .selectionStart = start + link.size(),
                    .selectionEnd = start + link.size()};
}

QList<NoteHeading> noteHeadings(const QString& text) {
    QList<NoteHeading> headings;
    int state = 0;
    int line = 0;
    for (const QString& words : text.split(u'\n')) {
        const QList<NoteSpan> spans = noteSpans(words, state);
        for (const NoteSpan& span : spans) {
            if (span.kind == Kind::Heading) {
                headings.append(
                    {.line = line, .level = span.level, .title = plainNote(words).trimmed()});
            }
        }
        ++line;
    }
    return headings;
}

bool canFoldNote(const QString& line, const QString& next) {
    const qsizetype level = headingPattern().match(line).capturedLength(1);
    if (level > 0) {
        const qsizetype below = headingPattern().match(next).capturedLength(1);
        return below == 0 || below > level;
    }
    return listPattern().match(line).hasMatch() && !next.trimmed().isEmpty() &&
           indentOf(next) > indentOf(line);
}

qsizetype noteFoldEnd(const QStringList& lines, qsizetype line) {
    const QString& first = lines.at(line);
    if (line + 1 >= lines.size() || !canFoldNote(first, lines.at(line + 1))) {
        return line;
    }
    const qsizetype level = headingPattern().match(first).capturedLength(1);
    qsizetype end = line;
    int state = 0;
    for (qsizetype at = line + 1; at < lines.size(); ++at) {
        const QString& next = lines.at(at);
        if (level == 0) {
            if (next.trimmed().isEmpty() || indentOf(next) <= indentOf(first)) {
                break;
            }
        } else if (!inNoteCode(state)) {
            const qsizetype below = headingPattern().match(next).capturedLength(1);
            if (below > 0 && below <= level) {
                break;
            }
        }
        const QString start = next.trimmed().first(std::min<qsizetype>(next.trimmed().size(), 3));
        if (start == u"```" || start == u"~~~") {
            (void)noteSpans(next, state); // Only these lines open or close code.
        }
        end = at;
    }
    return end;
}

QString noteIcon(const QString& title) {
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, title);
    const QString first = title.first(std::max<qsizetype>(finder.toNextBoundary(), 0));
    if (first.isEmpty()) {
        return {};
    }
    const char32_t sign = first.toUcs4().constFirst();
    constexpr QChar kAsPicture(u'\uFE0F'); // Asks for the coloured look of a sign.
    return QChar::category(sign) == QChar::Symbol_Other || first.contains(kAsPicture) ? first
                                                                                      : QString();
}

NoteEdit withNoteIcon(const QString& text, const QString& icon) {
    const QString sign = icon.isEmpty() ? QString() : icon + u' ';
    qsizetype start = 0;
    while (start < text.size() && text.at(start).isSpace()) {
        ++start;
    }
    const Lines line = linesOf(text, start, start);
    const QString& first = line.list.constFirst();
    const qsizetype heading = headingPattern().match(first).capturedLength();
    const bool isPlain = heading == 0 && !first.trimmed().isEmpty() &&
                         !listPattern().match(first).hasMatch() &&
                         !quotePattern().match(first).hasMatch() && !first.startsWith(u'|') &&
                         !first.startsWith(u"```");
    NoteEdit edit{.from = line.from, .length = 0, .text = {}};
    if (heading > 0 || isPlain) {
        const QString rest = first.sliced(heading);
        const QString old = noteIcon(rest);
        edit.from += heading;
        edit.length = rest.startsWith(old + u' ') && !old.isEmpty() ? old.size() + 1 : old.size();
        edit.text = (isPlain && !icon.isEmpty() ? u"# "_s : QString()) + sign;
    } else if (!icon.isEmpty()) { // A title of its own above.
        edit.text = u"# "_s + sign + (first.isEmpty() ? QString() : u"\n"_s);
    }
    edit.selectionStart = edit.from + edit.text.size();
    edit.selectionEnd = edit.selectionStart;
    return edit;
}

QString withNoteTitle(const QString& text, const QString& title) {
    const QString wanted = title.simplified();
    qsizetype start = 0;
    while (start < text.size() && text.at(start).isSpace()) {
        ++start;
    }
    const Lines line = linesOf(text, start, start);
    const QString& first = line.list.constFirst();
    const qsizetype heading = headingPattern().match(first).capturedLength();
    if (heading == 0) {
        return u"# "_s + wanted + u"\n\n"_s + text;
    }
    const QString icon = noteIcon(first.sliced(heading));
    const QString kept = icon.isEmpty() || !noteIcon(wanted).isEmpty() ? QString() : icon + u' ';
    return text.first(line.from + heading) + kept + wanted + text.sliced(line.to);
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

QString notePicture(const QString& line) {
    int state = 0;
    const QString words = line.trimmed();
    const QList<NoteSpan> spans = noteSpans(words, state);
    const bool alone = spans.size() == 3 && spans.at(1).kind == Kind::Image &&
                       spans.constFirst().start == 0 &&
                       spans.constLast().start + spans.constLast().length == words.size();
    return alone ? spans.at(1).target : QString();
}

namespace {

const QStringList& pictures() {
    static const QStringList list{u"png"_s, u"jpg"_s, u"jpeg"_s, u"gif"_s, u"webp"_s, u"bmp"_s};
    return list;
}
// What else a page shows as a card: videos, sound, PDFs and video projects.
const QStringList& cards() {
    static const QStringList list =
        pictures() + QStringList{u"mp4"_s, u"mkv"_s, u"webm"_s, u"mov"_s,  u"mp3"_s, u"m4a"_s,
                                 u"wav"_s, u"ogg"_s, u"opus"_s, u"flac"_s, u"pdf"_s, u"json"_s};
    return list;
}

// The file on this computer that a target means, if it has one of these endings.
QString localFile(const QString& target, const QString& folder, const QString& root,
                  const QStringList& endings) {
    QString path = target;
    if (path.contains(u"://")) {
        const QUrl url(path);
        if (!url.isLocalFile() || !url.host().isEmpty()) {
            return {};
        }
        path = url.toLocalFile();
    } else if (path.startsWith(u"~/")) {
        path = QDir::homePath() + path.sliced(1);
    }
    QString moved = path; // A page that was moved still finds the pictures beside the notes.
    while (moved.startsWith(u"../")) {
        moved.remove(0, 3);
    }
    for (const QString& place :
         {QDir(folder).absoluteFilePath(path), QDir(root).absoluteFilePath(moved)}) {
        for (const QString& name : {place, QUrl::fromPercentEncoding(place.toUtf8())}) {
            // isFile() keeps out devices and pipes, which would never end.
            const QFileInfo info(name);
            if (info.isFile() && endings.contains(info.suffix().toLower())) {
                return QDir::cleanPath(info.absoluteFilePath());
            }
        }
    }
    return {};
}

} // namespace

QString noteImage(const QString& target, const QString& folder, const QString& root) {
    return localFile(target, folder, root, pictures());
}

QStringList noteFiles(const QString& text, const QString& folder, const QString& root) {
    int state = 0;
    QStringList result;
    for (const auto& line : QStringView(text).split(u'\n')) {
        const QList<NoteSpan> spans = noteSpans(line.toString(), state);
        for (const NoteSpan& span : spans) {
            if ((span.kind != Kind::Image && span.kind != Kind::Link) || span.target.isEmpty()) {
                continue;
            }
            const QString path = localFile(span.target, folder, root.isEmpty() ? folder : root,
                                           span.kind == Kind::Image ? pictures() : cards());
            if (!path.isEmpty() && !result.contains(path)) {
                result.append(path);
            }
        }
    }
    return result;
}

QString noteLink(const QString& line, qsizetype column) {
    int state = 0;
    const QList<NoteSpan> spans = noteSpans(line, state);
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
