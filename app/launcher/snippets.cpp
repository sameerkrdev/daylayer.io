// SPDX-License-Identifier: GPL-3.0-or-later
// Snippets and quick links in the palette: making, editing, importing and exporting them (CLP,
// CMD-018). The picker lists and types snippets; editing happens here, one question at a time.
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

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;
using Entry = core::PaletteStore::Entry;
using Suggestions = QList<std::pair<QString, QString>>;

constexpr qint64 kMaxImport = 5'000'000; // Bytes per file.
constexpr qsizetype kMaxArgument = 2000; // Of selected or copied text put into a link.

// What is there now, to keep with Enter.
Suggestions keep(const QString& value) {
    return value.isEmpty() ? Suggestions() : Suggestions{{sources::tr("Keep"), value}};
}

QStringList tagsOf(const QString& typed) {
    QStringList tags;
    for (const QString& tag : typed.split(u',')) {
        if (const QString clean = tag.trimmed().remove(u'#'); !clean.isEmpty()) {
            tags.append(clean);
        }
    }
    return tags;
}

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
                   const Suggestions& suggestions) {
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
    const auto items = [prompt, suggestions, row](const QString& query) {
        if (!query.isEmpty()) {
            return QList<PaletteItem>{row(query, query)};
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
    m_model.pushPage({.title = title, .placeholder = prompt, .items = items, .filtered = false});
}

void Launcher::editSnippet(const QString& old) {
    const QList<Entry>& snippets = m_store.snippets();
    const auto found = std::ranges::find(snippets, old, &Entry::name);
    const Entry current = found == snippets.end() ? Entry() : *found;
    const QString title = current.name.isEmpty() ? tr("New snippet") : tr("Edit snippet");
    Suggestions texts = keep(current.value);
    if (const QString copied = QGuiApplication::clipboard()->text();
        !copied.trimmed().isEmpty() && copied != current.value) {
        texts.append({tr("Use the copied text"), copied});
    }
    const auto save = [this, old](const Entry& entry) {
        m_store.replaceSnippet(old, entry);
        m_picker.refresh();
        return tr("Saved. Find it under Snippets.");
    };
    // Each question keeps what the ones before it got.
    // NOLINTBEGIN(cppcoreguidelines-misleading-capture-default-by-value)
    ask(
        title, tr("Type a name, then press Enter"),
        [=, this](const QString& name) {
            ask(
                title,
                tr("Type or paste its text, then press Enter. For more than one line, copy the "
                   "text "
                   "first and choose it here."),
                [=, this](const QString& text) {
                    ask(
                        title, tr("Type a keyword that finds it first, such as ;sig"),
                        [=, this](const QString& keyword) {
                            ask(
                                title, tr("Type tags, separated by commas"),
                                [=](const QString& tags) {
                                    Entry entry = current;
                                    entry.name = name;
                                    entry.value = text;
                                    entry.keyword = keyword.trimmed();
                                    entry.tags = tagsOf(tags);
                                    return save(entry);
                                },
                                keep(current.tags.join(u", "_s)) +
                                    Suggestions{{tr("No tags"), {}}});
                            return QString();
                        },
                        keep(current.keyword) + Suggestions{{tr("No keyword"), {}}});
                    return QString();
                },
                texts);
            return QString();
        },
        keep(current.name));
}

void Launcher::editLink(const QString& old) {
    const QList<Entry>& links = m_store.links();
    const auto found = std::ranges::find(links, old, &Entry::name);
    const Entry current = found == links.end() ? Entry() : *found;
    const QString title = current.name.isEmpty() ? tr("New quick link") : tr("Edit quick link");
    Suggestions addresses = keep(current.value);
    // The copied address, as Raycast fills in the browser's.
    if (const QString copied = QGuiApplication::clipboard()->text().trimmed();
        copied != current.value && !web::address(copied).isEmpty()) {
        addresses.append({tr("Use the copied address"), copied});
    }
    ask(
        title, tr("Type a name, then press Enter"),
        [=, this](const QString& name) {
            ask(
                title,
                tr("Paste its address, then press Enter. {query} stands for what you type; names "
                   "such as {owner} and {repo} take a word each; {argument name=\"lang\" "
                   "default=\"en\"} has a default."),
                [=, this](const QString& value) {
                    const QUrl url = web::address(core::fillLink(value, u"x x x x x x"_s));
                    if (!url.isValid() || url.isEmpty()) {
                        return tr("That is not a web address.");
                    }
                    ask(
                        title, tr("Type tags, separated by commas"),
                        [=, this](const QString& tags) {
                            Entry entry = current;
                            entry.name = name;
                            entry.value =
                                (value.contains(u"://") ? QString() : u"https://"_s) + value;
                            entry.tags = tagsOf(tags);
                            m_store.replaceLink(old, entry);
                            loadLinks();
                            return tr("Saved. Type its name to use it.");
                        },
                        keep(current.tags.join(u", "_s)) + Suggestions{{tr("No tags"), {}}});
                    return QString();
                },
                addresses);
            return QString();
        },
        keep(current.name));
}
// NOLINTEND(cppcoreguidelines-misleading-capture-default-by-value)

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
    const QUrl url(
        core::fillLink(link.value, words, QGuiApplication::clipboard()->text().trimmed()),
        QUrl::StrictMode);
    if (!link.app.isEmpty()) {
        const QList<sources::InstalledEntry> entries = sources::desktopEntries();
        const auto app = std::ranges::find(entries, link.app, &sources::InstalledEntry::id);
        if (app != entries.end()) {
            return launch::start(core::execArguments(app->entry, app->entry.exec, url));
        }
    }
    return launch::open(url);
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
    const bool fields = !core::linkFields(link.value).isEmpty();
    return {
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
         .after = After::Confirm},
    };
}

PaletteItem Launcher::linkItem(const Entry& link) {
    PaletteItem entry = item(u"link:"_s + link.name, link.name, u"icon:link"_s, linkActions(link));
    entry.subtitle = link.value;
    entry.keywords = tagWords(link.tags);
    entry.kind = tr("Quick link");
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
            After::Stay),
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
                             for (const Entry& link : m_store.links()) {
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
            After::Stay),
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
