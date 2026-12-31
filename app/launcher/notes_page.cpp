// SPDX-License-Identifier: GPL-3.0-or-later
// Notes in the palette (NOT-063, NOT-064): the commands, the search and adding text to a note. The
// notes themselves are in app/notes.cpp.
#include "clipboard_history.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "sources.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QUrl>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr qsizetype kMostText = 100'000; // Of selected or copied text.

QString selectedOrCopied() {
    const QClipboard* clipboard = QGuiApplication::clipboard();
    QString text;
    if (clipboard->supportsSelection()) {
        text = clipboard->text(QClipboard::Selection);
    }
    return (text.trimmed().isEmpty() ? clipboard->text() : text).left(kMostText);
}

} // namespace

QList<PaletteItem> Launcher::noteCommands() {
    QList<PaletteItem> result;
    for (const auto& [id, title, keywords] :
         {std::tuple{u"notes.toggle"_s, tr("Show or hide notes"), u"open floating sticky memo"_s},
          std::tuple{u"notes.new"_s, tr("New note"), u"create add write memo"_s},
          std::tuple{u"notes.today"_s, tr("Today's note"), u"daily journal diary create"_s}}) {
        PaletteItem command = item(id, title, u"icon:note"_s,
                                   {{.title = tr("Open"), .icon = u"play"_s, .run = [this, id] {
                                         m_palette.hide();
                                         m_notes.run(id, {});
                                         return QString();
                                     }}});
        command.keywords = {keywords};
        result << command;
    }
    result << pageCommand(u"search-notes"_s, u"note"_s, {u"find browse markdown memo"_s},
                          {.title = tr("Search notes"),
                           .placeholder = tr("Words in the title or the text"),
                           .items = [this](const QString& query) { return noteRows(query); },
                           .filtered = false});
    result << pageCommand(u"deleted-notes"_s, u"trash"_s,
                          {u"trash restore recover undo recently removed"_s},
                          {.title = tr("Recently deleted notes"),
                           .placeholder = tr("Search deleted notes"),
                           .items = [this](const QString&) { return deletedNoteRows(); }});
    result << pageCommand(u"add-to-note"_s, u"note"_s,
                          {u"append selection selected copied text clipboard"_s},
                          addToNotePage({}));
    return result;
}

QList<PaletteItem> Launcher::noteRows(const QString& query) {
    const QDateTime now = QDateTime::currentDateTime();
    QList<PaletteItem> result;
    for (const Notes::Found& found : m_notes.search(query)) {
        const QString file = found.note.file;
        PaletteItem row =
            item({}, found.note.title, found.pin > 0 ? u"icon:star"_s : u"icon:note"_s,
                 {{.title = tr("Open"),
                   .icon = u"play"_s,
                   .run =
                       [this, file] {
                           m_palette.hide();
                           m_notes.show(file);
                           return QString();
                       }},
                  sources::copyAction(tr("Copy the text"), found.note.text),
                  {.title = found.pin > 0 ? tr("Unpin") : tr("Pin"),
                   .icon = u"star"_s,
                   .run =
                       [this, file] {
                           m_notes.togglePin(file);
                           m_model.refresh();
                           return m_notes.message();
                       },
                   .after = After::Stay},
                  {.title = tr("Show in the folder"),
                   .icon = u"folder"_s,
                   .run = [this, file] { return launch::showInFolder(m_notes.path(file)); },
                   .keys = u"Ctrl+Shift+O"_s},
                  {.title = tr("Move to the trash"),
                   .icon = u"trash"_s,
                   .run =
                       [this, file] {
                           m_notes.remove(file);
                           m_model.refresh();
                           return m_notes.message();
                       },
                   .after = After::Confirm,
                   .keys = u"Ctrl+X"_s}});
        sources::addUseIn(row.actions, u"text"_s, found.note.text);
        row.subtitle = found.excerpt;
        row.kind = agoText(found.note.modified, now);
        row.text = found.note.text;
        result << row;
    }
    if (result.isEmpty() && query.trimmed().isEmpty()) {
        result << item({}, tr("No notes yet. Search for “New note”."), u"icon:info"_s, {});
    }
    return result;
}

QList<PaletteItem> Launcher::deletedNoteRows() {
    const QDateTime now = QDateTime::currentDateTime();
    QList<PaletteItem> result;
    for (const core::NoteStore::Deleted& note : m_notes.deleted()) {
        PaletteItem row = item({}, note.title.isEmpty() ? note.file : note.title, u"icon:trash"_s,
                               {{.title = tr("Put it back"),
                                 .icon = u"undo"_s,
                                 .run =
                                     [this, note] {
                                         const QString problem = m_notes.restore(note);
                                         if (problem.isEmpty()) {
                                             m_palette.hide();
                                         }
                                         return problem;
                                     }},
                                sources::copyAction(tr("Copy the text"), note.text)});
        row.kind = agoText(note.when, now);
        row.text = note.text;
        result << row;
    }
    if (result.isEmpty()) {
        result << item({}, tr("No deleted notes are in the trash."), u"icon:info"_s, {});
    }
    return result;
}

PalettePage Launcher::addToNotePage(const QString& text) {
    // What is selected arrives a little after the palette has the keyboard, so it is read last.
    const auto add = [this, text](const std::function<QString()>& fileOf) {
        const QString added = text.isEmpty() ? selectedOrCopied() : text;
        if (added.trimmed().isEmpty()) {
            return tr("Select or copy some text in any app first.");
        }
        const QString problem = m_notes.append(fileOf(), added);
        return problem.isEmpty() ? tr("Added.") : problem;
    };
    return {.title = tr("Add to a note"),
            .placeholder = tr("Which note"),
            .items =
                [this, add](const QString& query) {
                    const auto row = [add](const QString& title, const QString& icon,
                                           const std::function<QString()>& fileOf) {
                        return item({}, title, icon,
                                    {{.title = tr("Add the selected or copied text"),
                                      .icon = u"plus"_s,
                                      .run = [add, fileOf] { return add(fileOf); }}});
                    };
                    QList<PaletteItem> result;
                    if (query.trimmed().isEmpty()) {
                        result << row(tr("New note"), u"icon:plus"_s, [] { return QString(); });
                        result << row(tr("Today's note"), u"icon:note"_s,
                                      [this] { return m_notes.today(); });
                    }
                    for (const Notes::Found& found : m_notes.search(query)) {
                        if (!core::isMarkdown(found.note.file) &&
                            core::noteEnding(found.note.file) != u"txt") {
                            continue;
                        }
                        PaletteItem note = row(found.note.title, u"icon:note"_s,
                                               [file = found.note.file] { return file; });
                        note.subtitle = found.excerpt;
                        result << note;
                    }
                    return result;
                },
            .filtered = false};
}

} // namespace daylayer::app
