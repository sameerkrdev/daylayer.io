// SPDX-License-Identifier: GPL-3.0-or-later
// The user's snippets as a page of the palette (CLP): what they say with today's date and what is
// typed for them, and what to do with them. snippets.cpp has the commands and the form.
#include "core/palette/snippet.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QSet>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;
using Entry = core::PaletteStore::Entry;

QHash<QString, QString> byName(const QList<core::SnippetArgument>& arguments,
                               const QStringList& values) {
    QHash<QString, QString> result;
    for (qsizetype i = 0; i < arguments.size(); ++i) {
        result.insert(arguments.at(i).name, values.value(i));
    }
    return result;
}

} // namespace

QList<std::pair<QString, QString>> Launcher::tagFilters(const QList<Entry>& entries) {
    QStringList tags;
    for (const Entry& entry : entries) {
        tags += entry.tags;
    }
    tags.removeDuplicates();
    tags.sort(Qt::CaseInsensitive);
    QList<std::pair<QString, QString>> result;
    if (!tags.isEmpty()) {
        result.append({tr("All tags"), {}});
        for (const QString& tag : std::as_const(tags)) {
            result.append({tag, tag});
        }
    }
    return result;
}

PalettePage Launcher::snippetPage() {
    m_snippetTag.clear();
    return {.title = tr("Snippets"),
            .placeholder = tr("Search snippets"),
            .items = [this](const QString& query) { return snippetRows(query); },
            .filtered = false,
            .preview = true,
            .filters = tagFilters(m_store.snippets()),
            .filter = [this] { return m_snippetTag; },
            .setFilter = [this](const QString& value) { m_snippetTag = value; },
            .id = u"snippets"_s};
}

QList<PaletteItem> Launcher::snippetRows(const QString& query) {
    QList<PaletteItem> rows;
    if (m_store.snippets().isEmpty()) {
        for (const auto& [title, icon, id] :
             {std::tuple{tr("New snippet"), u"plus"_s, u"page.new-snippet"_s},
              std::tuple{tr("Import snippets"), u"backward"_s, u"page.import-snippets"_s},
              std::tuple{tr("Snippet library"), u"text"_s, u"page.snippet-library"_s}}) {
            rows << item({}, title, u"icon:"_s + icon,
                         {{.title = tr("Open"),
                           .icon = u"play"_s,
                           .run =
                               [this, id] {
                                   m_model.runById(id);
                                   return QString();
                               },
                           .after = After::Stay}});
        }
        return rows;
    }
    for (const Entry& snippet : m_picker.findSnippets(query, m_snippetTag)) {
        rows << snippetRow(snippet);
    }
    return rows;
}

PaletteItem Launcher::snippetRow(const Entry& snippet) {
    const QList<core::SnippetArgument> arguments = core::snippetArguments(snippet.value);
    const auto use = [this, name = snippet.name, arguments](bool copy) {
        return [this, name, arguments, copy](const QStringList& values) {
            m_picker.useSnippet(name, byName(arguments, values), copy);
            return QString();
        };
    };
    const bool copyFirst = preferences::snippetPrimary() == u"copy";
    QList<PaletteAction> uses;
    if (m_picker.canType()) {
        uses << PaletteAction{.title = tr("Paste"),
                              .icon = u"clipboard"_s,
                              .run = [run = use(false)] { return run({}); },
                              .runFilled = use(false)};
    }
    uses << PaletteAction{.title = tr("Copy"),
                          .icon = u"duplicate"_s,
                          .run = [run = use(true)] { return run({}); },
                          .runFilled = use(true)};
    if (copyFirst) {
        std::ranges::reverse(uses);
    }
    PaletteItem row = item({}, snippet.name,
                           snippet.icon.isEmpty() ? u"icon:text"_s : rowIcon(snippet.icon), uses);
    row.key = snippet.name;
    row.subtitle = snippet.keyword;
    row.section = snippet.pinned ? tr("Pinned") : tr("Snippets");
    for (const core::SnippetArgument& argument : arguments) {
        PaletteField field{.name = argument.name,
                           .optional = !argument.fallback.isEmpty() || !argument.options.isEmpty()};
        for (const QString& option : argument.options) {
            field.choices.append({option, option});
        }
        row.fields << field;
    }
    if (!arguments.isEmpty()) {
        row.runFields = uses.constFirst().runFilled;
    }
    row.look = [this, snippet, arguments](const QStringList& values) {
        QHash<QString, QString> filled = byName(arguments, values);
        for (const core::SnippetArgument& argument : arguments) {
            if (filled.value(argument.name).isEmpty() && argument.fallback.isEmpty() &&
                argument.options.isEmpty()) {
                filled.insert(argument.name, u'[' + argument.name + u']'); // Still to type.
            }
        }
        const auto fact = [](const QString& label, const QString& value) {
            return QVariantMap{{u"label"_s, label}, {u"value"_s, value}};
        };
        QVariantList facts{fact(tr("Name"), snippet.name)};
        if (!snippet.keyword.isEmpty()) {
            facts << fact(tr("Keyword"), snippet.keyword);
        }
        if (!snippet.tags.isEmpty()) {
            facts << fact(tr("Tags"), snippet.tags.join(u", "_s));
        }
        return QVariantMap{{u"text"_s, m_picker.fillSnippet(snippet.name, filled)},
                           {u"metadata"_s, facts}};
    };
    row.more = [this, snippet] { return snippetActions(snippet); };
    return row;
}

QList<PaletteAction> Launcher::snippetActions(const Entry& snippet) {
    const auto changed = [this](const std::function<void()>& what, const QString& message = {}) {
        // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): the function owns its copy.
        return [this, what, message] {
            what();
            m_picker.refresh();
            return message;
        };
    };
    const auto edit = [this](const QString& name) {
        return [this, name] {
            editSnippet(name);
            return QString();
        };
    };
    return {
        {.title = snippet.pinned ? tr("Unpin") : tr("Pin"),
         .icon = u"star"_s,
         .run = changed([this, snippet] {
             Entry entry = snippet;
             entry.pinned = !entry.pinned;
             m_store.replaceSnippet(snippet.name, entry);
         }),
         .after = After::Stay,
         .keys = u"Ctrl+."_s},
        {.title = tr("Edit..."), .icon = u"pen"_s, .run = edit(snippet.name), .keys = u"Ctrl+E"_s},
        {.title = tr("Duplicate"),
         .icon = u"duplicate"_s,
         .run = changed([this, snippet] {
             Entry copy = snippet;
             copy.keyword.clear(); // A keyword finds one snippet.
             copy.name = freeName(m_store.snippets(), snippet.name);
             m_store.importSnippets({copy});
         }),
         .after = After::Stay,
         .keys = u"Ctrl+D"_s},
        {.title = tr("New snippet"), .icon = u"plus"_s, .run = edit({}), .keys = u"Ctrl+N"_s},
        {.title = tr("Delete the snippet"),
         .icon = u"trash"_s,
         .run = changed([this, name = snippet.name] { m_store.removeSnippet(name); },
                        tr("Deleted “%1”").arg(snippet.name)),
         .after = After::Delete,
         .keys = u"Ctrl+X"_s},
    };
}

} // namespace daylayer::app
