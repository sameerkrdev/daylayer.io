// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

// Notes are plain Markdown (NOT-050 to NOT-067). This is what the editor needs to know about the
// text: how a line is styled, what the shortcuts change, and what a note is called.
namespace daylayer::core {

struct NoteSpan {
    enum class Kind : std::uint8_t {
        Marker, // Signs such as ** and #, which are drawn faint.
        Heading,
        Bold,
        Italic,
        Strike,
        Code,
        CodeBlock,
        Quote,
        ListMark,
        Done,  // The text of a finished task.
        Link,  // `target` is where it goes.
        Image, // `target` is the picture.
    };
    Kind kind = Kind::Marker;
    qsizetype start = 0;
    qsizetype length = 0;
    int level = 0; // Of a heading, 1 to 6.
    QString target;
};

// How one line is styled. `fence` is 0 outside a code block; give each line what the one before
// left in it.
[[nodiscard]] QList<NoteSpan> noteSpans(const QString& line, int& fence);

// One change to the text, and what is selected after it.
struct NoteEdit {
    qsizetype from = 0;
    qsizetype length = 0;
    QString text;
    qsizetype selectionStart = 0;
    qsizetype selectionEnd = 0;
};

// What a format button or key does to the selection `start` to `end` (the same without one):
// "bold", "italic", "strike", "code" and "link" change the selected words, or the word at the
// cursor; "heading1" to "heading3", "quote", "bullets", "numbers", "tasks" and "codeBlock" the
// selected lines, and a second time takes it away; "toggleTask" ticks tasks; "lineUp", "lineDown",
// "indent" and "outdent" move lines. Nothing when it does not apply.
[[nodiscard]] std::optional<NoteEdit> formatNote(const QString& text, qsizetype start,
                                                 qsizetype end, const QString& what);
// What Enter does at the end of a list item or quote: the next item, or the end of the list when
// the item is empty. Nothing for a plain new line.
[[nodiscard]] std::optional<NoteEdit> continueNote(const QString& text, qsizetype cursor);

// Where the line at `position` starts when it is a list item, or -1.
[[nodiscard]] qsizetype noteItemStart(const QString& text, qsizetype position);
// Moves the list item at `from`, with the lines indented under it, before the line at `to`, or
// after the last line when `to` is the end of the text. Nothing when it would stay where it is.
[[nodiscard]] std::optional<NoteEdit> moveNoteItem(const QString& text, qsizetype from,
                                                   qsizetype to);

// The first line with text, without its Markdown signs; empty for an empty note.
[[nodiscard]] QString noteTitle(const QString& text);
// The part of a note around `position` that lines of "---" set apart, as slides are written in
// Markdown; the whole note without such lines (NOT-080).
[[nodiscard]] QString noteSlide(const QString& text, qsizetype position);
// Without the signs of headings, bold, links and so on. Lists stay lists.
[[nodiscard]] QString plainNote(const QString& text);
// The pictures of a note that are files on this computer, each once. `folder` is where relative
// paths start. Pictures from the web are left out: showing one would fetch it.
[[nodiscard]] QStringList noteImages(const QString& text, const QString& folder);
// The web or mail address at `column` of `line`; empty when there is none.
[[nodiscard]] QString noteLink(const QString& line, qsizetype column);

[[nodiscard]] int countWords(const QString& text);
[[nodiscard]] int countCharacters(const QString& text);

} // namespace daylayer::core
