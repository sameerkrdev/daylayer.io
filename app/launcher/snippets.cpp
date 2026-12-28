// SPDX-License-Identifier: GPL-3.0-or-later
// Snippets and quick links in the palette: making, editing, importing and exporting them (CLP,
// CMD-018), and the page of quick links. snippets_page.cpp has the page of snippets, EntryForm is
// where they are written.
#include "core/palette/quick_link.h"
#include "core/palette/snippet_files.h"
#include "core/palette/snippet_library.h"
#include "launch.h"
#include "launcher.h"
#include "output_files.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"
#include "web.h"

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;
using Entry = core::PaletteStore::Entry;
using Suggestions = QList<std::pair<QString, QString>>;

constexpr qint64 kMaxImport = 5'000'000; // Bytes per file.
constexpr qsizetype kMaxArgument = 2000; // Of selected or copied text put into a link.

QStringList tagWords(const QStringList& tags) {
    QStringList words;
    for (const QString& tag : tags) {
        words.append(u'#' + tag);
    }
    return words;
}

// Writes a private file into Downloads, as snippets may be private.
QString exportFile(const QByteArray& json, const QString& what) {
    const QString path =
        outputPath({}, QStandardPaths::DownloadLocation, {}, u' ' + what + u".json"_s);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return sources::tr("Could not write %1.").arg(path);
    }
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.write(json);
    return file.commit() ? sources::tr("Saved %1").arg(path)
                         : sources::tr("Could not write %1.").arg(path);
}

// The files to import from what was typed: a file, or the JSON, YAML and TextExpander files in a
// folder. A CSV file there may be anything, so it has to be named.
QStringList importFiles(QString typed) {
    typed = typed.trimmed();
    if (typed.startsWith(u"~/")) {
        typed = QDir::homePath() + typed.sliced(1);
    }
    const QFileInfo info(typed);
    if (!info.isDir()) {
        return info.isFile() ? QStringList{info.absoluteFilePath()} : QStringList();
    }
    QStringList files;
    const QFileInfoList inside = QDir(typed).entryInfoList(
        {u"*.json"_s, u"*.yml"_s, u"*.yaml"_s, u"*.textexpander"_s}, QDir::Files, QDir::Name);
    for (const QFileInfo& file : inside) {
        files.append(file.absoluteFilePath());
    }
    return files;
}

// Selected text, else copied text: what fills a quick link that is opened without words.
QString autofill() {
    if (!preferences::linkSelection()) {
        return {};
    }
    const QClipboard* clipboard = QGuiApplication::clipboard();
    QString text;
    if (clipboard->supportsSelection()) {
        text = clipboard->text(QClipboard::Selection).trimmed();
    }
    if (text.isEmpty()) {
        text = clipboard->text().trimmed();
    }
    return text.left(kMaxArgument);
}

} // namespace

QString Launcher::freeName(const QList<Entry>& entries, const QString& name) {
    QString result = tr("%1 copy").arg(name);
    for (int number = 2; std::ranges::find(entries, result, &Entry::name) != entries.end();
         ++number) {
        result = tr("%1 copy %2").arg(name).arg(number);
    }
    return result;
}

QString Launcher::rowIcon(const QString& icon) {
    return icon.startsWith(u"icon:") ? icon : u"text:"_s + icon;
}

void Launcher::ask(const QString& title, const QString& prompt,
                   const std::function<QString(const QString&)>& next,
                   const Suggestions& suggestions, bool secret) {
    const auto row = [this, next](const QString& shown, const QString& value) {
        return item({}, shown, u"icon:check"_s,
                    {{.title = tr("Next"),
                      .icon = u"check"_s,
                      .run =
                          [this, next, value] {
                              m_model.popPage();
                              return next(value);
                          },
                      .after = After::Stay}});
    };
    const auto items = [prompt, suggestions, row, secret](const QString& query) {
        if (!query.isEmpty()) {
            return QList<PaletteItem>{row(secret ? QString(query.size(), u'•') : query, query)};
        }
        QList<PaletteItem> result;
        for (const auto& [label, value] : suggestions) {
            constexpr qsizetype kShown = 120;
            PaletteItem suggestion =
                row(value.isEmpty() ? label : value.left(kShown).simplified(), value);
            suggestion.subtitle = value.isEmpty() ? QString() : label;
            result.append(suggestion);
        }
        result.append(item({}, prompt, u"icon:info"_s, {}));
        return result;
    };
    m_model.pushPage({.title = title,
                      .placeholder = prompt,
                      .items = items,
                      .filtered = false,
                      .secret = secret});
}

void Launcher::editSnippet(const QString& old, const QString& value) {
    const QList<Entry>& snippets = m_store.snippets();
    const auto found = std::ranges::find(snippets, old, &Entry::name);
    m_palette.hide();
    if (found == snippets.end()) {
        m_form.open(false, {}, {.value = value});
    } else {
        m_form.open(false, old, *found);
    }
}

void Launcher::editLink(const QString& old, const Entry& start) {
    const QList<Entry>& links = m_store.links();
    const auto found = std::ranges::find(links, old, &Entry::name);
    Entry entry = found == links.end() ? start : *found;
    if (entry.value.isEmpty()) {
        // The copied address, as Raycast fills in the browser's; while the palette can read it.
        const QString copied = QGuiApplication::clipboard()->text().trimmed();
        if (!web::address(copied).isEmpty()) {
            entry.value = copied;
        }
    }
    m_palette.hide();
    m_form.open(true, found == links.end() ? QString() : old, entry);
}

void Launcher::changeLink(const QString& name, const std::function<void(Entry&)>& change) {
    const QList<Entry>& links = m_store.links();
    const auto found = std::ranges::find(links, name, &Entry::name);
    if (found != links.end()) {
        Entry changed = *found;
        change(changed);
        m_store.replaceLink(name, changed);
        loadLinks();
        m_model.refresh();
    }
}

QString Launcher::openLink(const Entry& link, const QString& words) {
    return openAddress(
        link, core::fillLink(link.value, words, QGuiApplication::clipboard()->text().trimmed()));
}

QString Launcher::openAddress(const Entry& link, const QString& address) {
    const QUrl url(address, QUrl::StrictMode);
    if (!link.app.isEmpty()) {
        const QList<sources::InstalledEntry> entries = sources::desktopEntries();
        const auto app = std::ranges::find(entries, link.app, &sources::InstalledEntry::id);
        if (app != entries.end()) {
            return launch::start(core::execArguments(app->entry, app->entry.exec, url));
        }
    }
    return launch::open(url);
}

void Launcher::askFields(const Entry& link, qsizetype at, const QHash<QString, QString>& values) {
    const QList<core::SnippetArgument> fields = core::snippetArguments(link.value, true);
    if (at >= fields.size()) {
        const QString address = core::fillLinkFields(
            link.value, values, QGuiApplication::clipboard()->text().trimmed());
        m_palette.hide();
        if (const QString problem = openAddress(link, address); !problem.isEmpty()) {
            launch::notify(tr("The quick link did not open"), problem);
        }
        return;
    }
    const core::SnippetArgument& field = fields.at(at);
    Suggestions suggestions;
    if (!field.fallback.isEmpty()) {
        suggestions.append({tr("Default"), field.fallback});
    }
    for (const QString& option : field.options) {
        if (option != field.fallback) {
            suggestions.append({field.name, option});
        }
    }
    ask(
        link.name, tr("Type the %1, then press Enter").arg(field.name),
        [this, link, at, values, name = field.name](const QString& typed) {
            QHash<QString, QString> filled = values;
            filled.insert(name, typed);
            askFields(link, at + 1, filled);
            return QString();
        },
        suggestions);
}

void Launcher::chooseLinkApp(const Entry& link) {
    const auto choose = [this, name = link.name](const QString& title, const QString& icon,
                                                 const QString& id) {
        return item({}, title, icon,
                    {{.title = tr("Choose"),
                      .icon = u"check"_s,
                      .run =
                          [this, name, id] {
                              m_model.popPage();
                              changeLink(name, [id](Entry& entry) { entry.app = id; });
                              return QString();
                          },
                      .after = After::Stay}});
    };
    const QString type = u"x-scheme-handler/"_s + QUrl(link.value).scheme();
    m_model.pushPage(
        {.title = tr("Open %1 with").arg(link.name),
         .placeholder = tr("Search apps"),
         .items = [choose, type](const QString&) {
             QList<PaletteItem> result{choose(tr("The default browser"), u"icon:link"_s, {})};
             const QList<sources::InstalledEntry> entries = sources::desktopEntries();
             for (const sources::InstalledEntry& app : entries) {
                 if (!app.entry.noDisplay && app.entry.mimeTypes.contains(type)) {
                     result.append(choose(app.entry.name, u"app:"_s + app.entry.icon, app.id));
                 }
             }
             return result;
         }});
}

QList<PaletteAction> Launcher::linkActions(const Entry& link) {
    const QList<core::SnippetArgument> arguments = core::snippetArguments(link.value, true);
    const bool fields = !arguments.isEmpty();
    QList<PaletteAction> result{
        {.title = fields ? tr("Open with the selected or copied text") : tr("Open"),
         .icon = u"play"_s,
         .run = [this, link, fields] { return openLink(link, fields ? autofill() : QString()); }},
        sources::copyAction(tr("Copy the link"), link.value),
        sources::copyAction(tr("Copy the name"), link.name),
        {.title = tr("Edit..."),
         .icon = u"pen"_s,
         .run =
             [this, name = link.name] {
                 editLink(name);
                 return QString();
             },
         .keys = u"Ctrl+E"_s},
        {.title =
             link.pinned ? tr("Unpin on the Quick links page") : tr("Pin on the Quick links page"),
         .icon = u"star"_s,
         .run =
             [this, name = link.name] {
                 changeLink(name, [](Entry& entry) { entry.pinned = !entry.pinned; });
                 return QString();
             },
         .after = After::Stay,
         .keys = u"Ctrl+."_s},
        {.title = tr("Duplicate"),
         .icon = u"duplicate"_s,
         .run =
             [this, link] {
                 Entry copy = link;
                 copy.name = freeName(m_store.links(), link.name);
                 m_store.importLinks({copy});
                 loadLinks();
                 m_model.refresh();
                 return QString();
             },
         .after = After::Stay,
         .keys = u"Ctrl+D"_s},
        {.title = tr("Open it with an app..."),
         .icon = u"grid"_s,
         .run =
             [this, link] {
                 chooseLinkApp(link);
                 return QString();
             },
         .after = After::Stay},
        {.title = link.hidden ? tr("Show in the search") : tr("Leave out of the search"),
         .icon = u"search"_s,
         .run =
             [this, name = link.name] {
                 changeLink(name, [](Entry& entry) { entry.hidden = !entry.hidden; });
                 return QString();
             },
         .after = After::Stay},
        {.title = tr("Delete the quick link"),
         .icon = u"trash"_s,
         .run =
             [this, name = link.name] {
                 m_store.removeLink(name);
                 loadLinks();
                 m_model.refresh();
                 return tr("Deleted “%1”").arg(name);
             },
         .after = After::Delete,
         .keys = u"Ctrl+X"_s},
    };
    if (fields) {
        // First where there is something to choose from.
        const bool options = std::ranges::any_of(
            arguments, [](const core::SnippetArgument& field) { return !field.options.isEmpty(); });
        result.insert(options ? 0 : 1, {.title = tr("Fill in its fields..."),
                                        .icon = u"pen"_s,
                                        .run =
                                            [this, link] {
                                                askFields(link, 0, {});
                                                return QString();
                                            },
                                        .after = After::Stay});
    }
    return result;
}

PaletteItem Launcher::linkItem(const Entry& link) {
    PaletteItem entry =
        item(u"link:"_s + link.name, link.name,
             link.icon.isEmpty() ? u"site:"_s + QUrl(link.value).host() : rowIcon(link.icon),
             linkActions(link));
    if (!link.value.contains(u'{')) { // Nothing left to fill in.
        entry.link = QUrl(link.value).toString();
    }
    entry.subtitle = link.value;
    entry.text = link.value;
    const auto fact = [](const QString& label, const QString& value) {
        return QVariantMap{{u"label"_s, label}, {u"value"_s, value}};
    };
    entry.facts = {fact(tr("Name"), link.name), fact(tr("Link"), link.value)};
    if (!link.tags.isEmpty()) {
        entry.facts << fact(tr("Tags"), link.tags.join(u", "_s));
    }
    if (!link.app.isEmpty()) {
        entry.facts << fact(tr("Opens with"), link.app.section(u".desktop"_s, 0, 0));
    }
    entry.keywords = tagWords(link.tags);
    entry.kind = tr("Quick link");
    const QList<core::SnippetArgument> arguments = core::snippetArguments(link.value, true);
    for (const core::SnippetArgument& argument : arguments) {
        PaletteField field{.name = argument.name, .optional = true};
        for (const QString& option : argument.options) {
            field.choices.append({option, option});
        }
        entry.fields.append(field);
    }
    if (!arguments.isEmpty()) {
        entry.runFields = [link, arguments](const QStringList& values) {
            if (values.join(QString()).isEmpty()) {
                return openLink(link, autofill());
            }
            QHash<QString, QString> filled;
            for (qsizetype i = 0; i < arguments.size(); ++i) {
                filled.insert(arguments.at(i).name, values.value(i));
            }
            return openAddress(
                link, core::fillLinkFields(link.value, filled,
                                           QGuiApplication::clipboard()->text().trimmed()));
        };
    }
    return entry;
}

void Launcher::importInto(bool snippets) {
    Suggestions places;
    const QString espanso =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
        u"/espanso/match"_s;
    if (snippets && QFileInfo(espanso).isDir()) {
        places.append({tr("Espanso's snippets"), espanso});
    }
    ask(
        snippets ? tr("Import snippets") : tr("Import quick links"),
        snippets ? tr("Type the path of a file or folder: a Daylayer or Raycast export, an "
                      "Espanso match file, Alfred's snippet files, or a .textexpander or CSV "
                      "file from TextExpander or aText")
                 : tr("Type the path of a Daylayer or Raycast export"),
        [this, snippets](const QString& typed) {
            const QStringList files = importFiles(typed);
            QList<Entry> found;
            for (const QString& path : files) {
                QFile file(path);
                if (file.size() <= kMaxImport && file.open(QIODevice::ReadOnly)) {
                    const QByteArray data = file.readAll();
                    found += snippets ? core::snippetsFromFile(data) : core::linksFromJson(data);
                }
            }
            if (found.isEmpty()) {
                return tr("Found nothing to import there.");
            }
            // A keyword finds one snippet: one that is taken is left out.
            for (qsizetype i = 0; snippets && i < found.size(); ++i) {
                const auto same = [&](const Entry& other) {
                    return other.keyword == found.at(i).keyword;
                };
                if (std::ranges::any_of(m_store.snippets(), same) ||
                    std::ranges::any_of(found.first(i), same)) {
                    found[i].keyword.clear();
                }
            }
            const qsizetype added =
                snippets ? m_store.importSnippets(found) : m_store.importLinks(found);
            m_picker.refresh();
            loadLinks();
            return tr("Added %1 of %2. The others have a name that is already taken.")
                .arg(added)
                .arg(found.size());
        },
        places);
}

// Ready snippets that are not among the user's own yet (CLP-071).
QList<PaletteItem> Launcher::libraryRows() {
    const QHash<QString, QString> headings{{u"mail"_s, tr("Mail")},
                                           {u"notes"_s, tr("Notes")},
                                           {u"work"_s, tr("Development")},
                                           {u"small"_s, tr("Small things")}};
    QList<PaletteItem> result;
    for (const Entry& ready : core::snippetLibrary()) {
        if (std::ranges::find(m_store.snippets(), ready.name, &Entry::name) !=
            m_store.snippets().end()) {
            continue;
        }
        PaletteItem choice = item(
            {}, ready.name, u"icon:text"_s,
            {{.title = tr("Add to my snippets"),
              .icon = u"plus"_s,
              .run =
                  [this, ready] {
                      Entry added = ready;
                      if (std::ranges::find(m_store.snippets(), ready.keyword, &Entry::keyword) !=
                          m_store.snippets().end()) {
                          added.keyword.clear(); // One of the user's own has it.
                      }
                      m_store.importSnippets({added});
                      m_picker.refresh();
                      watchSnippets();
                      m_model.refresh();
                      return added.keyword.isEmpty()
                                 ? tr("Added “%1”, without its keyword: it is taken.")
                                       .arg(added.name)
                                 : tr("Added “%1”. Its keyword is %2.")
                                       .arg(added.name, added.keyword);
                  },
              .after = After::Stay},
             {.title = tr("Change it, then add it..."), .icon = u"pen"_s, .run = [this, ready] {
                  m_form.open(false, {}, ready);
                  return QString();
              }}});
        choice.subtitle = ready.value.simplified();
        choice.kind = ready.keyword;
        choice.section = headings.value(ready.tags.value(0));
        choice.text = ready.value;
        result.append(choice);
    }
    if (result.isEmpty()) {
        result.append(item({}, tr("You have added all of them."), u"icon:check"_s, {}));
    }
    return result;
}

PalettePage Launcher::linkPage() {
    m_linkTag.clear();
    return {.title = tr("Quick links"),
            .placeholder = tr("Search quick links"),
            .items = [this](const QString& query) { return linkRows(query); },
            .filtered = false,
            .preview = true,
            .filters = tagFilters(m_store.links()),
            .filter = [this] { return m_linkTag; },
            .setFilter = [this](const QString& value) { m_linkTag = value; },
            .id = u"links"_s};
}

QList<PaletteItem> Launcher::linkRows(const QString& query) {
    const QStringList words = query.split(u' ', Qt::SkipEmptyParts);
    QList<Entry> links = m_store.links();
    links.removeIf([&](const Entry& link) {
        const QString all = link.name + u' ' + link.value + u' ' + tagWords(link.tags).join(u' ');
        return (!m_linkTag.isEmpty() && !link.tags.contains(m_linkTag)) ||
               !std::ranges::all_of(words, [&all](const QString& word) {
                   return all.contains(word, Qt::CaseInsensitive);
               });
    });
    std::ranges::stable_sort(links, std::ranges::greater(), &Entry::pinned);
    QList<PaletteItem> rows;
    for (const Entry& link : std::as_const(links)) {
        PaletteItem row = linkItem(link);
        row.key = row.id;
        row.section = link.pinned ? tr("Pinned") : tr("Quick links");
        rows << row;
    }
    if (rows.isEmpty() && query.isEmpty()) {
        rows << item({}, tr("New quick link"), u"icon:plus"_s,
                     {{.title = tr("Write one"), .icon = u"plus"_s, .run = [this] {
                           editLink({});
                           return QString();
                       }}});
    }
    return rows;
}

void Launcher::changeLinkAs(const QString& commandId, const QString& action) {
    const QList<Entry>& links = m_store.links();
    const auto found = std::ranges::find(links, commandId.section(u':', 1), &Entry::name);
    if (found == links.end()) {
        return;
    }
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the store changes below.
    const Entry link = *found;
    if (action == u"edit") {
        editLink(link.name);
    } else if (action == u"copy") {
        launch::copy(link.value);
    } else if (action == u"duplicate") {
        Entry copy = link;
        copy.name = freeName(links, link.name);
        m_store.importLinks({copy});
        loadLinks();
    } else if (action == u"delete") {
        m_store.removeLink(link.name);
        loadLinks();
    }
}

QList<PaletteItem> Launcher::snippetCommands() {
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QString& keywords, const std::function<QString()>& run,
                            After after) {
        PaletteItem result =
            item(id, title, u"icon:"_s + icon,
                 {{.title = tr("Run"), .icon = u"play"_s, .run = run, .after = after}});
        result.keywords = {keywords};
        return result;
    };
    return {
        command(
            u"page.new-snippet"_s, tr("New snippet"), u"plus"_s, u"add text template"_s,
            [this] {
                editSnippet({});
                return QString();
            },
            After::Hide),
        command(
            u"page.export-snippets"_s, tr("Export snippets"), u"forward"_s,
            u"save backup json raycast"_s,
            [this] { return exportFile(core::snippetsToJson(m_store.snippets()), tr("snippets")); },
            After::Stay),
        command(
            u"page.import-snippets"_s, tr("Import snippets"), u"backward"_s,
            u"load json raycast espanso alfred textexpander atext csv"_s,
            [this] {
                importInto(true);
                return QString();
            },
            After::Stay),
        pageCommand(u"snippet-library"_s, u"text"_s,
                    {u"ready templates examples mail notes add snippets"_s},
                    {.title = tr("Snippet library"),
                     .placeholder = tr("Search ready snippets; Enter adds one to yours"),
                     .items = [this](const QString&) { return libraryRows(); }}),
        command(
            u"page.new-link"_s, tr("New quick link"), u"plus"_s, u"add bookmark url web"_s,
            [this] {
                editLink({});
                return QString();
            },
            After::Hide),
        command(
            u"page.export-links"_s, tr("Export quick links"), u"forward"_s,
            u"save backup json raycast quicklinks"_s,
            [this] { return exportFile(core::linksToJson(m_store.links()), tr("quick links")); },
            After::Stay),
        command(
            u"page.import-links"_s, tr("Import quick links"), u"backward"_s,
            u"load json raycast quicklinks"_s,
            [this] {
                importInto(false);
                return QString();
            },
            After::Stay),
    };
}

} // namespace daylayer::app
