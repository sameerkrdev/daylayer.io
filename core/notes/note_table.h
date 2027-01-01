// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "note_text.h"

#include <QList>
#include <QString>

#include <optional>

// Tables of Markdown (NOT-101): lines of cells between "|", the second one with "---". Lines that
// only start with "|" are left alone.
namespace daylayer::core {

// Whether both places are in one table.
[[nodiscard]] bool inOneTable(const QString& text, qsizetype position, qsizetype other);
// Lines the columns up. Nothing when they are already, or when there is no table.
[[nodiscard]] std::optional<NoteEdit> alignNoteTable(const QString& text, qsizetype position);
// Tab (`step` 1) and Shift+Tab (-1): lines the columns up and selects the next cell. After the last
// cell comes a new row.
[[nodiscard]] std::optional<NoteEdit> nextNoteCell(const QString& text, qsizetype position,
                                                   int step);
// Enter: a new row below. In an empty last row it ends the table instead.
[[nodiscard]] std::optional<NoteEdit> addNoteRow(const QString& text, qsizetype position);
// A new column after the one at `position`.
[[nodiscard]] std::optional<NoteEdit> addNoteColumn(const QString& text, qsizetype position);

// Without the row or the column at `position`; nothing for the first row and the last column.
[[nodiscard]] std::optional<NoteEdit> dropNoteRow(const QString& text, qsizetype position);
[[nodiscard]] std::optional<NoteEdit> dropNoteColumn(const QString& text, qsizetype position);

// Where the words of a row's cells are, without the spaces around them.
struct NoteCell {
    qsizetype from = 0;
    qsizetype to = 0;
};
[[nodiscard]] QList<NoteCell> noteCells(const QString& line);
// Whether a line is the one with "---" below a table's first row.
[[nodiscard]] bool isNoteTableRule(const QString& line);

} // namespace daylayer::core
