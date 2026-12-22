// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/word_diff.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace daylayer::core {

namespace {

constexpr qsizetype kMostWords = 3000; // On each side: the table then has 9 million short numbers.

// Words, runs of spaces and single marks.
QList<QStringView> wordsOf(QStringView text) {
    const auto kind = [](QChar c) {
        if (c.isSpace()) {
            return 0;
        }
        return c.isLetterOrNumber() || c.isMark() || c.isSurrogate() ? 1 : 2;
    };
    QList<QStringView> words;
    qsizetype start = 0;
    for (qsizetype i = 1; i <= text.size(); ++i) {
        if (i == text.size() || kind(text[i]) != kind(text[i - 1]) || kind(text[i]) == 2) {
            words.append(text.sliced(start, i - start));
            start = i;
        }
    }
    return words;
}

void add(QList<WordChange>& changes, WordChange::Kind kind, QStringView text) {
    if (text.isEmpty()) {
        return;
    }
    if (!changes.isEmpty() && changes.constLast().kind == kind) {
        changes.last().text += text;
    } else {
        changes.append({.kind = kind, .text = text.toString()});
    }
}

// What is left between the equal ends, by the longest part that both have.
void compare(QList<WordChange>& changes, const QList<QStringView>& old,
             const QList<QStringView>& now) {
    using Kind = WordChange::Kind;
    const qsizetype rows = old.size();
    const qsizetype columns = now.size();
    // The longest common part of what is left from (row, column) on.
    std::vector<quint16> table(static_cast<std::size_t>((rows + 1) * (columns + 1)), 0);
    const auto at = [&table, columns](qsizetype row, qsizetype column) -> quint16& {
        return table.at(static_cast<std::size_t>((row * (columns + 1)) + column));
    };
    for (qsizetype row = rows - 1; row >= 0; --row) {
        for (qsizetype column = columns - 1; column >= 0; --column) {
            at(row, column) = old.at(row) == now.at(column)
                                  ? static_cast<quint16>(at(row + 1, column + 1) + 1)
                                  : std::max(at(row + 1, column), at(row, column + 1));
        }
    }
    qsizetype row = 0;
    qsizetype column = 0;
    while (row < rows || column < columns) {
        if (row < rows && column < columns && old.at(row) == now.at(column)) {
            add(changes, Kind::Same, old.at(row));
            ++row;
            ++column;
        } else if (column == columns ||
                   (row < rows && at(row + 1, column) >= at(row, column + 1))) {
            add(changes, Kind::Removed, old.at(row++));
        } else {
            add(changes, Kind::Added, now.at(column++));
        }
    }
}

} // namespace

QList<WordChange> wordChanges(const QString& before, const QString& after) {
    using Kind = WordChange::Kind;
    QList<WordChange> changes;
    const QList<QStringView> old = wordsOf(before);
    const QList<QStringView> now = wordsOf(after);
    const qsizetype shorter = std::min(old.size(), now.size());
    qsizetype head = 0;
    while (head < shorter && old.at(head) == now.at(head)) {
        add(changes, Kind::Same, old.at(head++));
    }
    qsizetype tail = 0;
    while (tail < shorter - head &&
           old.at(old.size() - 1 - tail) == now.at(now.size() - 1 - tail)) {
        ++tail;
    }
    const qsizetype rows = old.size() - head - tail;
    const qsizetype columns = now.size() - head - tail;
    if (rows > kMostWords || columns > kMostWords) {
        for (qsizetype i = 0; i < rows; ++i) {
            add(changes, Kind::Removed, old.at(head + i));
        }
        for (qsizetype i = 0; i < columns; ++i) {
            add(changes, Kind::Added, now.at(head + i));
        }
    } else {
        compare(changes, old.sliced(head, rows), now.sliced(head, columns));
    }
    for (qsizetype i = old.size() - tail; i < old.size(); ++i) {
        add(changes, Kind::Same, old.at(i));
    }
    return changes;
}

} // namespace daylayer::core
