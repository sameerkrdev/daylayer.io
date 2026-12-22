// SPDX-License-Identifier: GPL-3.0-or-later
// Snippets and quick links in the palette: making, editing, importing and exporting them (CLP,
// CMD-018). The picker lists and types snippets; EntryForm is where
// they are written.
#include "core/palette/quick_link.h"
#include "core/palette/snippet_files.h"
#include "launch.h"
#include "launcher.h"
#include "output_files.h"
#include "palette.h"
#include "palette_model.h"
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

QString freeName(const QList<Entry>& entries, const QString& name) {
    QString result = sources::tr("%1 copy").arg(name);
    for (int number = 2; std::ranges::find(entries, result, &Entry::name) != entries.end();
         ++number) {
        result = sources::tr("%1 copy %2").arg(name).arg(number);
    }
    return result;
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

// The files to import from what was typed: a file, or the JSON and YAML files in a folder.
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
    const QFileInfoList inside =
        QDir(typed).entryInfoList({u"*.json"_s, u"*.yml"_s, u"*.yaml"_s}, QDir::Files, QDir::Name);
    for (const QFileInfo& file : inside) {
        files.append(file.absoluteFilePath());
    }
    return files;
}

// Selected text, else copied text: what fills a quick link that is opened without words.
QString autofill() {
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
             }},
        {.title =
             link.pinned ? tr("Unpin on the Quick links page") : tr("Pin on the Quick links page"),
         .icon = u"star"_s,
         .run =
             [this, name = link.name] {
                 changeLink(name, [](Entry& entry) { entry.pinned = !entry.pinned; });
                 return QString();
             },
         .after = After::Stay},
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
         .after = After::Stay},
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
                 return QString();
             },
         .after = After::Delete},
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
             link.icon.isEmpty() ? u"icon:link"_s : u"text:"_s + link.icon, linkActions(link));
    entry.subtitle = link.value;
    entry.text = ([&link] {
        QStringList lines{link.value, {}};
        for (const core::SnippetArgument& field : core::snippetArguments(link.value, true)) {
            lines.append(tr("Asks for: %1").arg(field.name) +
                         (field.options.isEmpty() ? QString()
                                                  : u" ("_s + field.options.join(u", "_s) + u')'));
        }
        lines.append(tagWords(link.tags).join(u"  "_s));
        return lines.join(u'\n').trimmed();
    })();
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
                      "Espanso match file, or Alfred's snippet files")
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

QList<PaletteItem> Launcher::snippetCommands() {
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QString& keywords, const std::function<QString()>& run,
                            After after) {
        PaletteItem result =
            item(id, title, u"icon:"_s + icon,
                 {{.title = tr("Run"), .icon = u"play"_s, .run = run, .after = after}});
        result.keywords = {keywords};
        result.kind = tr("Command");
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
            u"load json raycast espanso alfred"_s,
            [this] {
                importInto(true);
                return QString();
            },
            After::Stay),
        pageCommand(u"links"_s, u"link"_s, {u"quicklinks bookmarks search all hidden"_s},
                    {.title = tr("Quick links"),
                     .placeholder = tr("Search quick links, or #tag"),
                     .items =
                         [this](const QString&) {
                             QList<PaletteItem> result;
                             QList<Entry> links = m_store.links();
                             std::ranges::stable_sort(links, std::ranges::greater(),
                                                      &Entry::pinned);
                             for (const Entry& link : std::as_const(links)) {
                                 result.append(linkItem(link));
                             }
                             return result;
                         }}),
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
