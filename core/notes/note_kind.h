// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLatin1StringView>
#include <QString>

#include <cstdint>
#include <span>

// The types of pages (NOT-091). A type follows from the file's ending and its text, so that every
// page stays an ordinary file; only how a Markdown file is shown is a choice of its own.
namespace daylayer::core {

enum class NoteKind : std::uint8_t { Page, Tasks, Markdown, Plain, Code, Json };

// "page", "tasks", "markdown", "plain", "code" and "json".
[[nodiscard]] QString noteKindName(NoteKind kind);
// `view` is such a name that was chosen for a Markdown file, or empty.
[[nodiscard]] NoteKind noteKind(const QString& file, const QString& text, const QString& view);

struct CodeLanguage {
    QLatin1StringView name;         // As KSyntaxHighlighting knows it.
    QLatin1StringView ending;       // Of its files, without the dot.
    QLatin1StringView comment;      // What starts a comment; empty when there are none.
    QLatin1StringView commentEnd{}; // What ends it, when a line's end does not.
};
[[nodiscard]] std::span<const CodeLanguage> noteLanguages();
// The language of a file, or null.
[[nodiscard]] const CodeLanguage* languageOf(const QString& file);

// Whether files with this name in the notes folder are notes.
[[nodiscard]] bool isNoteFile(const QString& file);
[[nodiscard]] bool isMarkdown(const QString& file);
// The ending without the dot, in small letters; empty when there is none.
[[nodiscard]] QString noteEnding(const QString& file);

} // namespace daylayer::core
