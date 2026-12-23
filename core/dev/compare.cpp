// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dev/compare.h"

#include <QStringList>

#include <algorithm>

namespace daylayer::core {

QList<ComparedLine> compareLines(const QString& before, const QString& after) {
    using Kind = ComparedLine::Kind;
    const QStringList old = before.split(u'\n');
    const QStringList now = after.split(u'\n');
    qsizetype start = 0;
    while (start < std::min(old.size(), now.size()) && old.at(start) == now.at(start)) {
        ++start;
    }
    qsizetype end = 0;
    while (end < std::min(old.size(), now.size()) - start &&
           old.at(old.size() - 1 - end) == now.at(now.size() - 1 - end)) {
        ++end;
    }
    QList<ComparedLine> result;
    for (qsizetype i = 0; i < start; ++i) {
        result << ComparedLine{.kind = Kind::Same, .text = old.at(i)};
    }
    // The longest run of common lines of what is between.
    const qsizetype rows = old.size() - start - end;
    const qsizetype columns = now.size() - start - end;
    constexpr qsizetype kMost = 3000;
    const bool small = rows <= kMost && columns <= kMost;
    QList<quint16> longest(small ? (rows + 1) * (columns + 1) : 0);
    const auto at = [&](qsizetype row, qsizetype column) -> quint16& {
        return longest[(row * (columns + 1)) + column];
    };
    for (qsizetype row = rows - 1; small && row >= 0; --row) {
        for (qsizetype column = columns - 1; column >= 0; --column) {
            at(row, column) = old.at(start + row) == now.at(start + column)
                                  ? static_cast<quint16>(at(row + 1, column + 1) + 1)
                                  : std::max(at(row + 1, column), at(row, column + 1));
        }
    }
    qsizetype row = 0;
    qsizetype column = 0;
    while (row < rows || column < columns) {
        if (small && row < rows && column < columns &&
            old.at(start + row) == now.at(start + column)) {
            result << ComparedLine{.kind = Kind::Same, .text = old.at(start + row)};
            ++row;
            ++column;
        } else if (row < rows &&
                   (column >= columns || !small || at(row + 1, column) >= at(row, column + 1))) {
            result << ComparedLine{.kind = Kind::Gone, .text = old.at(start + row++)};
        } else {
            result << ComparedLine{.kind = Kind::New, .text = now.at(start + column++)};
        }
    }
    for (qsizetype i = old.size() - end; i < old.size(); ++i) {
        result << ComparedLine{.kind = Kind::Same, .text = old.at(i)};
    }
    return result;
}

} // namespace daylayer::core
