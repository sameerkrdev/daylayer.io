// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_table.h"

#include <QList>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

struct Table {
    qsizetype from = 0; // The first line's start.
    qsizetype to = 0;   // The last line's end, without its line break.
    QString indent;
    QList<QStringList> rows; // The second one is the "---" one.
    qsizetype row = 0;       // Where the position is.
    qsizetype column = 0;
};

bool isRow(QStringView line) {
    return line.trimmed().startsWith(u'|');
}

// Where a line's "|" are, without those written as "\|".
QList<qsizetype> barsOf(QStringView line) {
    QList<qsizetype> bars;
    for (qsizetype at = 0; at < line.size(); ++at) {
        if (line.at(at) == u'\\') {
            ++at;
        } else if (line.at(at) == u'|') {
            bars.append(at);
        }
    }
    return bars;
}

QStringList cellsOf(QStringView line) {
    const QList<qsizetype> bars = barsOf(line);
    QStringList cells;
    for (qsizetype bar = 0; bar < bars.size(); ++bar) {
        const qsizetype from = bars.at(bar) + 1;
        const bool last = bar + 1 == bars.size();
        const QString cell =
            line.sliced(from, (last ? line.size() : bars.at(bar + 1)) - from).trimmed().toString();
        if (!last || !cell.isEmpty()) { // Nothing follows the "|" at the end.
            cells.append(cell);
        }
    }
    return cells;
}

bool isRule(const QStringList& cells) {
    static const QRegularExpression rule(u"^:?-+:?$"_s);
    return !cells.isEmpty() && std::ranges::all_of(cells, [](const QString& cell) {
        return rule.match(cell).hasMatch();
    });
}

qsizetype lineStart(const QString& text, qsizetype position) {
    return position == 0 ? 0 : text.lastIndexOf(u'\n', position - 1) + 1;
}

qsizetype lineEnd(const QString& text, qsizetype position) {
    const qsizetype end = text.indexOf(u'\n', position);
    return end < 0 ? text.size() : end;
}

std::optional<Table> tableAt(const QString& text, qsizetype position) {
    position = std::clamp<qsizetype>(position, 0, text.size());
    const QStringView all(text);
    const qsizetype start = lineStart(text, position);
    if (!isRow(all.sliced(start, lineEnd(text, position) - start))) {
        return std::nullopt;
    }
    Table table;
    table.from = start;
    while (table.from > 0) {
        const qsizetype above = lineStart(text, table.from - 1);
        if (!isRow(all.sliced(above, table.from - 1 - above))) {
            break;
        }
        table.from = above;
    }
    for (qsizetype at = table.from; at <= text.size(); at = table.to + 1) {
        const qsizetype end = lineEnd(text, at);
        const QStringView line = all.sliced(at, end - at);
        if (!isRow(line)) {
            break;
        }
        if (at == start) {
            table.row = table.rows.size();
            const QList<qsizetype> bars = barsOf(line);
            const auto before = std::ranges::count_if(
                bars, [column = position - start](qsizetype bar) { return bar < column; });
            table.column = std::max<qsizetype>(before - 1, 0);
        }
        table.rows.append(cellsOf(line));
        table.to = end;
    }
    if (table.rows.size() < 2 || !isRule(table.rows.at(1))) {
        return std::nullopt;
    }
    const QStringView first = all.sliced(table.from);
    table.indent = first.first(first.indexOf(u'|')).toString();
    return table;
}

qsizetype columnsOf(const Table& table) {
    qsizetype columns = 1;
    for (const QStringList& row : table.rows) {
        columns = std::max(columns, row.size());
    }
    return columns;
}

QString ruleCell(const QString& cell, qsizetype width) {
    const bool left = cell.startsWith(u':');
    const bool right = cell.size() > 1 && cell.endsWith(u':');
    return (left ? u":"_s : QString()) + QString(width - (left ? 1 : 0) - (right ? 1 : 0), u'-') +
           (right ? u":"_s : QString());
}

// The whole table written again, with the cell at `row` and `column` selected.
// shortcut: wide signs such as Chinese ones count as one column; count two when people write
// tables in those languages.
NoteEdit written(const Table& table, qsizetype row, qsizetype column) {
    constexpr qsizetype kNarrowest = 3;
    const qsizetype columns = columnsOf(table);
    QList<qsizetype> widths(columns, kNarrowest);
    for (qsizetype at = 0; at < table.rows.size(); ++at) {
        for (qsizetype cell = 0; at != 1 && cell < table.rows.at(at).size(); ++cell) {
            widths[cell] =
                std::max<qsizetype>(widths.at(cell), countCharacters(table.rows.at(at).at(cell)));
        }
    }
    NoteEdit edit{.from = table.from, .length = table.to - table.from, .text = {}};
    for (qsizetype at = 0; at < table.rows.size(); ++at) {
        edit.text += (at == 0 ? QString() : u"\n"_s) + table.indent + u'|';
        for (qsizetype cell = 0; cell < columns; ++cell) {
            const QString words = table.rows.at(at).value(cell);
            const qsizetype width = widths.at(cell);
            edit.text += u' ';
            if (at == row && cell == column) {
                edit.selectionStart = table.from + edit.text.size();
                edit.selectionEnd = edit.selectionStart + words.size();
            }
            edit.text += at == 1 ? ruleCell(words, width)
                                 : words + QString(width - countCharacters(words), u' ');
            edit.text += u" |"_s;
        }
    }
    return edit;
}

} // namespace

bool inOneTable(const QString& text, qsizetype position, qsizetype other) {
    const std::optional<Table> table = tableAt(text, position);
    return table && other >= table->from && other <= table->to;
}

std::optional<NoteEdit> alignNoteTable(const QString& text, qsizetype position) {
    const std::optional<Table> table = tableAt(text, position);
    if (!table) {
        return std::nullopt;
    }
    NoteEdit edit = written(*table, table->row, table->column);
    if (edit.text == QStringView(text).sliced(edit.from, edit.length)) {
        return std::nullopt;
    }
    return edit;
}

std::optional<NoteEdit> nextNoteCell(const QString& text, qsizetype position, int step) {
    std::optional<Table> table = tableAt(text, position);
    if (!table) {
        return std::nullopt;
    }
    const qsizetype columns = columnsOf(*table);
    qsizetype cell = (table->row * columns) + std::min(table->column, columns - 1) + step;
    if (cell >= 0 && cell / columns == 1) {
        cell += step * columns; // Over the "---" row.
    }
    if (cell < 0) {
        return std::nullopt;
    }
    if (cell / columns >= table->rows.size()) {
        table->rows.append(QStringList());
        cell = (table->rows.size() - 1) * columns;
    }
    return written(*table, cell / columns, cell % columns);
}

std::optional<NoteEdit> addNoteRow(const QString& text, qsizetype position) {
    std::optional<Table> table = tableAt(text, position);
    if (!table) {
        return std::nullopt;
    }
    const auto filled = [](const QString& cell) { return !cell.isEmpty(); };
    if (table->row > 1 && table->row + 1 == table->rows.size() &&
        std::ranges::none_of(table->rows.constLast(), filled)) {
        table->rows.removeLast();
        NoteEdit edit = written(*table, 0, 0);
        edit.text += u'\n';
        edit.selectionStart = table->from + edit.text.size();
        edit.selectionEnd = edit.selectionStart;
        return edit;
    }
    const qsizetype row = std::max<qsizetype>(table->row + 1, 2);
    table->rows.insert(row, QStringList());
    return written(*table, row, 0);
}

std::optional<NoteEdit> addNoteColumn(const QString& text, qsizetype position) {
    std::optional<Table> table = tableAt(text, position);
    if (!table) {
        return std::nullopt;
    }
    const qsizetype column = std::min(table->column + 1, columnsOf(*table));
    for (qsizetype at = 0; at < table->rows.size(); ++at) {
        QStringList& row = table->rows[at];
        while (row.size() < column) {
            row.append(QString());
        }
        row.insert(column, at == 1 ? u"---"_s : QString());
    }
    return written(*table, 0, column);
}

std::optional<NoteEdit> dropNoteRow(const QString& text, qsizetype position) {
    std::optional<Table> table = tableAt(text, position);
    if (!table || table->row < 2) {
        return std::nullopt;
    }
    table->rows.removeAt(table->row);
    const qsizetype row = std::min(table->row, table->rows.size() - 1);
    return written(*table, row == 1 ? 0 : row, table->column);
}

std::optional<NoteEdit> dropNoteColumn(const QString& text, qsizetype position) {
    std::optional<Table> table = tableAt(text, position);
    if (!table || columnsOf(*table) < 2) {
        return std::nullopt;
    }
    const qsizetype columns = columnsOf(*table);
    const qsizetype column = std::min(table->column, columns - 1);
    for (QStringList& row : table->rows) {
        if (column < row.size()) {
            row.removeAt(column);
        }
    }
    return written(*table, table->row == 1 ? 0 : table->row, std::min(column, columns - 2));
}

QList<NoteCell> noteCells(const QString& line) {
    const QList<qsizetype> bars = barsOf(line);
    QList<NoteCell> cells;
    for (qsizetype bar = 0; bar < bars.size(); ++bar) {
        const bool last = bar + 1 == bars.size();
        NoteCell cell{.from = bars.at(bar) + 1, .to = last ? line.size() : bars.at(bar + 1)};
        const qsizetype end = cell.to;
        while (cell.from < cell.to && line.at(cell.from).isSpace()) {
            ++cell.from;
        }
        while (cell.to > cell.from && line.at(cell.to - 1).isSpace()) {
            --cell.to;
        }
        if (cell.from < cell.to) {
            cells.append(cell);
        } else if (!last) { // Empty: words start after one space.
            cell.from = std::min(bars.at(bar) + 2, end);
            cells.append({.from = cell.from, .to = cell.from});
        }
    }
    return cells;
}

bool isNoteTableRule(const QString& line) {
    return isRow(line) && isRule(cellsOf(line));
}

} // namespace daylayer::core
