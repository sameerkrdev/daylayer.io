// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace daylayer::core {

// What a snippet's or quick link's placeholders are filled from (CLP-028).
struct SnippetContext {
    QDateTime now{};
    QStringList clipboard{}; // Newest first: [0] is what is copied now.
    QString selection{};
    // What was typed, by the argument's name; a plain {argument} is "argument".
    QHash<QString, QString> arguments{};
    // Another snippet's text by its name, for {snippet name="..."}; may be empty.
    std::function<QString(const QString& name)> snippet{};
    bool encode = false; // Percent-encode each value put in, as a link needs; `| raw` stops it.
};

// An {argument} to ask for before a snippet is used.
struct SnippetArgument {
    QString name{};        // "argument" for a plain {argument}.
    QString fallback{};    // default="..."
    QStringList options{}; // options="a|b"

    bool operator==(const SnippetArgument&) const = default;
};

// The arguments of `text` in order, each name once. With `shorthand`, a name in braces that is no
// placeholder, such as {owner} or {query} in a quick link, counts as one too.
[[nodiscard]] QList<SnippetArgument> snippetArguments(const QString& text, bool shorthand = false);

// A placeholder in a text being written, for a form to colour (CLP-060). `valid` when it will be
// filled in; not when its name, a modifier or an offset is wrong.
struct PlaceholderMark {
    qsizetype start = 0;
    qsizetype length = 0;
    bool valid = true;

    bool operator==(const PlaceholderMark&) const = default;
};
// The placeholders of `text`, outermost only, `shorthand` as in snippetArguments(). Braces that
// are only text, such as JSON or code, are left out.
[[nodiscard]] QList<PlaceholderMark> placeholderMarks(const QString& text, bool shorthand = false);

// What goes in for an argument: what was typed, or the option it starts, or else the default
// (the first option when there is no default).
[[nodiscard]] QString chooseArgument(const QString& typed, const SnippetArgument& argument);

// `text` with its placeholders filled in: {clipboard offset=N}, {selection}, {date}, {time},
// {datetime}, {day} (with format=, offset=, locale=), {uuid}, {argument ...}, {snippet name=...},
// {calculator ...} and {cursor}, each optionally followed by modifiers such as `| uppercase`. A
// value put in is not looked through again; unknown placeholders stay as they are.
[[nodiscard]] QString expandSnippet(const QString& text, const SnippetContext& context);

} // namespace daylayer::core
