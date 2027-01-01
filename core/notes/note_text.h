// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

// Notes are plain Markdown (NOT-050 to NOT-067, NOT-090 to NOT-119). This is what
// the editor needs to know about the text: how a line is styled, what the shortcuts change, and
// what a note is called.
namespace daylayer::core {

struct NoteSpan {
    enum class Kind : std::uint8_t {
        Marker, // Signs such as ** and #, which only the line with the cursor shows.
        Heading,
        Bold,
        Italic,
        Strike,
        Underline, // Between <u> and </u>.
        Mark,      // Highlighted, between ==.
        Code,
        CodeBlock,
        Quote,
        QuoteMark, // The ">" before it.
        Callout,   // "[!note]"; `level` is a NoteCallout.
        Fence,     // A line of ``` or ~~~.
        ListMark,  // `level` is a NoteListMark.
        Done,      // The text of a finished task.
        Link,      // `target` is where it goes.
        Image,     // `target` is the picture.
        Page,      // `target` is the page's name, of "[[name]]".
        Rule,      // A line of "---".
        Table,     // A line that starts with "|".
        Bar,       // Signs in a table, which always show.
        Date,      // "@2026-12-24", when a task is due.
    };
    Kind kind = Kind::Marker;
    qsizetype start = 0;
    qsizetype length = 0;
    int level = 0; // Of a heading, 1 to 6.
    QString target;
};

enum class NoteCallout : std::uint8_t { None, Note, Tip, Warning };
enum class NoteListMark : std::uint8_t { Bullet, Number, Open, Done };

// How one line is styled. `state` is 0 for the first line; give each line what the one before left
// in it.
[[nodiscard]] QList<NoteSpan> noteSpans(const QString& line, int& state);
// What a state says: whether the next line is code, and the callout that a quote goes on with.
[[nodiscard]] bool inNoteCode(int state);
[[nodiscard]] NoteCallout noteCallout(int state);

// One change to the text, and what is selected after it.
struct NoteEdit {
    qsizetype from = 0;
    qsizetype length = 0;
    QString text;
    qsizetype selectionStart = 0;
    qsizetype selectionEnd = 0;
};

// What a format button or key does to the selection `start` to `end` (the same without one):
// "bold", "italic", "strike", "underline", "mark", "code" and "link" change the selected words, or
// the word at the cursor; "heading1" to "heading3", "quote", "bullets", "numbers", "tasks" and
// "codeBlock" the selected lines, and a second time takes it away; "toggleTask" ticks tasks;
// "lineUp", "lineDown", "indent" and "outdent" move lines. "plain" takes the signs of the lines
// away, "callout-note", "callout-tip" and "callout-warning" put them in a callout, and "rule" and
// "table" put those below the line. Nothing when it does not apply.
[[nodiscard]] std::optional<NoteEdit> formatNote(const QString& text, qsizetype start,
                                                 qsizetype end, const QString& what);
// What Enter does at the end of a list item or quote: the next item, or the end of the list when
// the item is empty. Nothing for a plain new line.
[[nodiscard]] std::optional<NoteEdit> continueNote(const QString& text, qsizetype cursor);

// What Backspace does right after the signs of a heading, list or quote: it takes them away at
// once. Nothing elsewhere.
[[nodiscard]] std::optional<NoteEdit> eraseNoteSigns(const QString& text, qsizetype cursor);

// How many characters the signs at the start of a line take: of a heading, list, quote or callout.
[[nodiscard]] qsizetype noteSignsLength(const QString& line);

// Where the line at `position` starts when it is a list item, or -1.
[[nodiscard]] qsizetype noteItemStart(const QString& text, qsizetype position);
// Moves the list item at `from`, with the lines indented under it, before the line at `to`, or
// after the last line when `to` is the end of the text. Nothing when it would stay where it is.
[[nodiscard]] std::optional<NoteEdit> moveNoteItem(const QString& text, qsizetype from,
                                                   qsizetype to);

// The lines that belong together around `position`, from the first one's start to the last one's
// end (NOT-105): a list item with what is under it, a table, a quote, a code block, or one line.
struct NoteBlock {
    qsizetype from = 0;
    qsizetype to = 0;
};
[[nodiscard]] NoteBlock noteBlockAt(const QString& text, qsizetype position);
// Moves that block before the line at `to`, as moveNoteItem() does.
[[nodiscard]] std::optional<NoteEdit> moveNoteBlock(const QString& text, qsizetype position,
                                                    qsizetype to);
// "duplicate" and "delete" for that block.
[[nodiscard]] std::optional<NoteEdit> changeNoteBlock(const QString& text, qsizetype position,
                                                      const QString& what);

// How many tasks there are, and are done (NOT-104).
struct NoteTasks {
    int all = 0;
    int done = 0;
};
[[nodiscard]] NoteTasks countTasks(const QString& text);
// Whether a text has a title at most and tasks besides.
[[nodiscard]] bool isTaskList(const QString& text);
// The list around `position` with its done items below the open ones; nothing when it is so
// already.
[[nodiscard]] std::optional<NoteEdit> sinkDoneTasks(const QString& text, qsizetype position);

// What typing a space after "[]" makes of the line, and Enter after "```": a task, and the end of
// the code block. Nothing otherwise.
[[nodiscard]] std::optional<NoteEdit> noteShortcut(const QString& text, qsizetype cursor,
                                                   bool enter);
// The chosen words as a link to an address that was copied (NOT-107); nothing when `address` is
// none.
[[nodiscard]] std::optional<NoteEdit> linkTo(const QString& text, qsizetype start, qsizetype end,
                                             const QString& address);

struct NoteHeading {
    int line = 0;
    int level = 1;
    QString title;
};
[[nodiscard]] QList<NoteHeading> noteHeadings(const QString& text);

// Whether something can be folded under a line, given the line after it: what follows a heading, or
// the lines indented under a list item (NOT-095). Neither is in code.
[[nodiscard]] bool canFoldNote(const QString& line, const QString& next);
// The last line that folds under the one at `line`; `line` itself when there is none.
[[nodiscard]] qsizetype noteFoldEnd(const QStringList& lines, qsizetype line);

// The emoji a title starts with, which is the page's icon; empty for others (NOT-092).
[[nodiscard]] QString noteIcon(const QString& title);
// Puts `icon` before the title, in place of the one there; an empty one takes it away.
[[nodiscard]] NoteEdit withNoteIcon(const QString& text, const QString& icon);
// The text with another title. A first line that is no heading stays, under the new one.
[[nodiscard]] QString withNoteTitle(const QString& text, const QString& title);

// The first line with text, without its Markdown signs; empty for an empty note.
[[nodiscard]] QString noteTitle(const QString& text);
// The part of a note around `position` that lines of "---" set apart, as slides are written in
// Markdown; the whole note without such lines (NOT-080).
[[nodiscard]] QString noteSlide(const QString& text, qsizetype position);
// Without the signs of headings, bold, links and so on. Lists stay lists.
// The tasks of a page that are not done, as "- [ ] Buy milk" has them.
[[nodiscard]] QStringList openTasks(const QString& text);
// The page with the first open task of this name ticked; unchanged when there is none.
[[nodiscard]] QString withTaskDone(const QString& text, const QString& task);
[[nodiscard]] QString plainNote(const QString& text);
// The pictures of a note, and the videos, sounds, PDFs and video projects it links to, that are
// files on this computer, each once. `folder` is where relative paths start, and `root` the notes
// folder, where they are looked for next. Pictures from the web are left out: showing one would
// fetch it.
[[nodiscard]] QStringList noteFiles(const QString& text, const QString& folder,
                                    const QString& root = {});
// The picture's target when the line has nothing else, so that it can show in its place; or empty.
[[nodiscard]] QString notePicture(const QString& line);
// The file of one such picture, or empty.
[[nodiscard]] QString noteImage(const QString& target, const QString& folder, const QString& root);
// The web or mail address at `column` of `line`; empty when there is none.
[[nodiscard]] QString noteLink(const QString& line, qsizetype column);

[[nodiscard]] int countWords(const QString& text);
[[nodiscard]] int countCharacters(const QString& text);

} // namespace daylayer::core
