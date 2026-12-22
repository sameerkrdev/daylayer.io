// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "note_kind.h"
#include "note_text.h"

#include <QString>

#include <optional>
#include <utility>

// Typing code (NOT-103).
namespace daylayer::core {

// What one step of indentation is in this text: a tab, or `width` spaces.
[[nodiscard]] QString codeIndent(const QString& text, int width);
// Enter: a new line that starts as deep as this one, and one step deeper after a bracket.
[[nodiscard]] NoteEdit newCodeLine(const QString& text, qsizetype start, qsizetype end,
                                   const QString& indent);
// Tab and Shift+Tab: moves the chosen lines a step; without a choice Tab goes to the next step.
[[nodiscard]] std::optional<NoteEdit> indentCode(const QString& text, qsizetype start,
                                                 qsizetype end, const QString& indent, bool more);
// Ctrl+/: makes the chosen lines comments, or takes that back when all of them are.
[[nodiscard]] std::optional<NoteEdit> commentCode(const QString& text, qsizetype start,
                                                  qsizetype end, const CodeLanguage& language);
// The bracket beside the cursor and the one that belongs to it; (-1, -1) when there is none.
// shortcut: brackets in texts and comments count too; ask the highlighter when that disturbs.
[[nodiscard]] std::pair<qsizetype, qsizetype> matchingBrackets(const QString& text,
                                                               qsizetype cursor);

} // namespace daylayer::core
