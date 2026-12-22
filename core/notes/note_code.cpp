// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_code.h"

#include <QStringList>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

struct Chosen {
    qsizetype from = 0;
    qsizetype to = 0;
    QStringList lines;
};

Chosen chosenLines(const QString& text, qsizetype start, qsizetype end) {
    if (end > start && text.at(end - 1) == u'\n') {
        --end; // The next line is not chosen.
    }
    const qsizetype from = start == 0 ? 0 : text.lastIndexOf(u'\n', start - 1) + 1;
    const qsizetype after = text.indexOf(u'\n', end);
    const qsizetype to = after < 0 ? text.size() : after;
    return {.from = from, .to = to, .lines = text.sliced(from, to - from).split(u'\n')};
}

qsizetype depthOf(const QString& line) {
    qsizetype depth = 0;
    while (depth < line.size() && (line.at(depth) == u' ' || line.at(depth) == u'\t')) {
        ++depth;
    }
    return depth;
}

// The lines written again, all chosen; a cursor stays before the same character.
NoteEdit replaced(const Chosen& chosen, qsizetype start, qsizetype end) {
    const QString now = chosen.lines.join(u'\n');
    NoteEdit edit{.from = chosen.from,
                  .length = chosen.to - chosen.from,
                  .text = now,
                  .selectionStart = chosen.from,
                  .selectionEnd = chosen.from + now.size()};
    if (start == end) {
        edit.selectionStart = std::max(edit.selectionEnd - (chosen.to - start), chosen.from);
        edit.selectionEnd = edit.selectionStart;
    }
    return edit;
}

} // namespace

QString codeIndent(const QString& text, int width) {
    const bool tabs = text.startsWith(u'\t') || text.contains(u"\n\t"_s);
    return tabs ? u"\t"_s : QString(std::max(width, 1), u' ');
}

NoteEdit newCodeLine(const QString& text, qsizetype start, qsizetype end, const QString& indent) {
    const Chosen line = chosenLines(text, start, start);
    const QString before = text.sliced(line.from, start - line.from);
    const QString own = before.first(depthOf(before));
    const QString words = before.trimmed();
    const bool opens = words.endsWith(u'{') || words.endsWith(u'[') || words.endsWith(u'(') ||
                       words.endsWith(u':');
    const QChar next = end < text.size() ? text.at(end) : QChar();
    const bool closes = next == u'}' || next == u']' || next == u')';
    NoteEdit edit{.from = start, .length = end - start, .text = u'\n' + own};
    edit.text += opens ? indent : QString();
    edit.selectionStart = start + edit.text.size();
    edit.selectionEnd = edit.selectionStart;
    if (opens && closes) { // Between two brackets: the second one gets its own line.
        edit.text += u'\n' + own;
    }
    return edit;
}

std::optional<NoteEdit> indentCode(const QString& text, qsizetype start, qsizetype end,
                                   const QString& indent, bool more) {
    Chosen chosen = chosenLines(text, start, end);
    if (more && start == end) {
        const qsizetype column = start - chosen.from;
        const QString step =
            indent == u"\t" ? indent : QString(indent.size() - (column % indent.size()), u' ');
        return NoteEdit{.from = start,
                        .length = 0,
                        .text = step,
                        .selectionStart = start + step.size(),
                        .selectionEnd = start + step.size()};
    }
    bool changed = false;
    for (QString& line : chosen.lines) {
        if (more && !line.isEmpty()) {
            line.prepend(indent);
            changed = true;
        } else if (!more && depthOf(line) > 0) {
            const qsizetype step = line.at(0) == u'\t' ? 1 : indent.size();
            line.remove(0, std::min(depthOf(line), step));
            changed = true;
        }
    }
    return changed ? std::optional(replaced(chosen, start, end)) : std::nullopt;
}

std::optional<NoteEdit> commentCode(const QString& text, qsizetype start, qsizetype end,
                                    const CodeLanguage& language) {
    const QString sign = language.comment;
    const QString last = language.commentEnd;
    Chosen chosen = chosenLines(text, start, end);
    const auto isEmpty = [](const QString& line) { return line.trimmed().isEmpty(); };
    if (sign.isEmpty() || std::ranges::all_of(chosen.lines, isEmpty)) {
        return std::nullopt;
    }
    const bool all = std::ranges::all_of(chosen.lines, [&](const QString& line) {
        const QString words = line.trimmed();
        return words.isEmpty() || (words.startsWith(sign) && words.endsWith(last));
    });
    qsizetype depth = text.size();
    for (const QString& line : std::as_const(chosen.lines)) {
        depth = isEmpty(line) ? depth : std::min(depth, depthOf(line));
    }
    for (QString& line : chosen.lines) {
        if (isEmpty(line)) {
            continue;
        }
        if (!all) {
            line.insert(depth, sign + u' ');
            line += last.isEmpty() ? QString() : u' ' + last;
            continue;
        }
        const qsizetype at = depthOf(line);
        line.remove(at, sign.size() + (line.sliced(at + sign.size()).startsWith(u' ') ? 1 : 0));
        if (!last.isEmpty()) {
            line = line.first(line.lastIndexOf(last));
            line.chop(line.endsWith(u' ') ? 1 : 0);
        }
    }
    return replaced(chosen, start, end);
}

std::pair<qsizetype, qsizetype> matchingBrackets(const QString& text, qsizetype cursor) {
    constexpr QLatin1StringView kBrackets("(){}[]");
    constexpr qsizetype kFarthest = 100'000; // Characters, so that moving the cursor stays quick.
    for (const qsizetype at : {cursor, cursor - 1}) {
        if (at < 0 || at >= text.size()) {
            continue;
        }
        const qsizetype kind = kBrackets.indexOf(text.at(at));
        if (kind < 0) {
            continue;
        }
        const bool opens = kind % 2 == 0;
        const QChar other = kBrackets.at(opens ? kind + 1 : kind - 1);
        const qsizetype step = opens ? 1 : -1;
        int depth = 0;
        for (qsizetype to = at; to >= 0 && to < text.size() && qAbs(to - at) < kFarthest;
             to += step) {
            const QChar c = text.at(to);
            depth += c == text.at(at) ? 1 : 0;
            depth -= c == other ? 1 : 0;
            if (depth == 0) {
                return {at, to};
            }
        }
    }
    return {-1, -1};
}

} // namespace daylayer::core
