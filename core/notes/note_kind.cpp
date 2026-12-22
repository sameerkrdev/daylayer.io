// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_kind.h"

#include "note_text.h"

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr std::array kKinds{
    std::pair{NoteKind::Page, "page"_L1},         std::pair{NoteKind::Tasks, "tasks"_L1},
    std::pair{NoteKind::Markdown, "markdown"_L1}, std::pair{NoteKind::Plain, "plain"_L1},
    std::pair{NoteKind::Code, "code"_L1},         std::pair{NoteKind::Json, "json"_L1}};

// The first with a name is the one that is offered; those after it are other endings of it.
constexpr std::array kLanguages{
    CodeLanguage{.name = "Bash"_L1, .ending = "sh"_L1, .comment = "#"_L1},
    CodeLanguage{.name = "C"_L1, .ending = "c"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "C++"_L1, .ending = "cpp"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "C++"_L1, .ending = "h"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "C++"_L1, .ending = "hpp"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "C++"_L1, .ending = "cc"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "C#"_L1, .ending = "cs"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "CSS"_L1, .ending = "css"_L1, .comment = "/*"_L1, .commentEnd = "*/"_L1},
    CodeLanguage{.name = "Go"_L1, .ending = "go"_L1, .comment = "//"_L1},
    CodeLanguage{
        .name = "HTML"_L1, .ending = "html"_L1, .comment = "<!--"_L1, .commentEnd = "-->"_L1},
    CodeLanguage{.name = "INI Files"_L1, .ending = "ini"_L1, .comment = ";"_L1},
    CodeLanguage{.name = "Java"_L1, .ending = "java"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "JavaScript"_L1, .ending = "js"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "JavaScript"_L1, .ending = "mjs"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "Kotlin"_L1, .ending = "kt"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "Lua"_L1, .ending = "lua"_L1, .comment = "--"_L1},
    CodeLanguage{.name = "PHP/PHP"_L1, .ending = "php"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "Python"_L1, .ending = "py"_L1, .comment = "#"_L1},
    CodeLanguage{.name = "QML"_L1, .ending = "qml"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "Ruby"_L1, .ending = "rb"_L1, .comment = "#"_L1},
    CodeLanguage{.name = "Rust"_L1, .ending = "rs"_L1, .comment = "//"_L1},
    CodeLanguage{.name = "SQL"_L1, .ending = "sql"_L1, .comment = "--"_L1},
    CodeLanguage{.name = "TOML"_L1, .ending = "toml"_L1, .comment = "#"_L1},
    CodeLanguage{.name = "TypeScript"_L1, .ending = "ts"_L1, .comment = "//"_L1},
    CodeLanguage{
        .name = "XML"_L1, .ending = "xml"_L1, .comment = "<!--"_L1, .commentEnd = "-->"_L1},
    CodeLanguage{.name = "YAML"_L1, .ending = "yaml"_L1, .comment = "#"_L1},
    CodeLanguage{.name = "YAML"_L1, .ending = "yml"_L1, .comment = "#"_L1}};

} // namespace

QString noteKindName(NoteKind kind) {
    return kKinds.at(static_cast<std::size_t>(kind)).second;
}

NoteKind noteKind(const QString& file, const QString& text, const QString& view) {
    if (!file.isEmpty() && !isMarkdown(file)) {
        if (noteEnding(file) == u"json") {
            return NoteKind::Json;
        }
        return languageOf(file) != nullptr ? NoteKind::Code : NoteKind::Plain;
    }
    if (view == "markdown"_L1) {
        return NoteKind::Markdown;
    }
    const bool tasks = view.isEmpty() ? isTaskList(text) : view == "tasks"_L1;
    return tasks ? NoteKind::Tasks : NoteKind::Page;
}

std::span<const CodeLanguage> noteLanguages() {
    return kLanguages;
}

const CodeLanguage* languageOf(const QString& file) {
    const QString ending = noteEnding(file);
    const auto* const found = std::ranges::find_if(
        kLanguages, [&ending](const CodeLanguage& one) { return one.ending == ending; });
    return found == kLanguages.end() ? nullptr : found;
}

bool isNoteFile(const QString& file) {
    const QString ending = noteEnding(file);
    return ending == u"md" || ending == u"txt" || ending == u"json" || languageOf(file) != nullptr;
}

bool isMarkdown(const QString& file) {
    const QString ending = noteEnding(file);
    return ending == u"md" || ending == u"markdown";
}

QString noteEnding(const QString& file) {
    const QString name = file.sliced(file.lastIndexOf(u'/') + 1);
    const qsizetype dot = name.lastIndexOf(u'.');
    return dot <= 0 ? QString() : name.sliced(dot + 1).toLower();
}

} // namespace daylayer::core
