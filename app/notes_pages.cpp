// SPDX-License-Identifier: GPL-3.0-or-later
// The pages of the notes window: the tree, new pages and their types, names and places, links
// between pages, and the trash. See notes.h.
#include "core/notes/note_pages.h"
#include "core/palette/reminder.h"
#include "launcher/clipboard_history.h"
#include "launcher/launch.h"
#include "notes.h"

#include <QDate>
#include <QFileInfo>
#include <QLocale>
#include <QMap>
#include <QSet>
#include <QSettings>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr QLatin1StringView kTemplates("Templates"); // The folder with the user's own.
constexpr QLatin1StringView kCode("code-");
constexpr QLatin1StringView kTemplate("template-");
constexpr QLatin1StringView kNote("note-");

// The title of a note without its icon.
QString nameOf(const core::Note& note) {
    const QString name = note.title.sliced(core::noteIcon(note.title).size()).trimmed();
    return name.isEmpty() ? QFileInfo(core::fileBase(note.file)).fileName() : name;
}

// The new place of a file that `page` or a page inside it is, or the file itself.
QString placeOf(const QString& file, const QString& page, const QString& now) {
    if (file == page) {
        return now;
    }
    const QString inside = core::pageStem(page) + u'/';
    return file.startsWith(inside) ? core::pageStem(now) + u'/' + file.sliced(inside.size()) : file;
}

QVariantMap typeOf(const QString& id, const QString& title, const QString& section,
                   const QString& icon, const QString& details) {
    return {{u"id"_s, id},     {u"title"_s, title},     {u"section"_s, section},
            {u"icon"_s, icon}, {u"details"_s, details}, {u"keys"_s, QString()}};
}

} // namespace

QVariantList Notes::tree() {
    const QSet<QString> open(m_open.begin(), m_open.end());
    QVariantList result;
    const QList<core::NotePage> pages = core::pageTree(notes(), open);
    for (const core::NotePage& page : pages) {
        result.append(QVariantMap{{u"file"_s, page.file},
                                  {u"stem"_s, page.stem},
                                  {u"title"_s, page.title},
                                  {u"icon"_s, page.icon},
                                  {u"depth"_s, page.depth},
                                  {u"hasInside"_s, page.hasInside},
                                  {u"isOpen"_s, page.isOpen},
                                  {u"pin"_s, m_pins.indexOf(page.file) + 1}});
    }
    return result;
}

QVariantList Notes::pinnedPages() {
    QVariantList result;
    for (qsizetype at = 0; at < m_pins.size(); ++at) {
        const auto note = std::ranges::find(notes(), m_pins.at(at), &core::Note::file);
        if (note != notes().end()) {
            result.append(QVariantMap{{u"file"_s, note->file},
                                      {u"title"_s, nameOf(*note)},
                                      {u"icon"_s, core::noteIcon(note->title)},
                                      {u"pin"_s, at + 1}});
        }
    }
    return result;
}

QVariantList Notes::types() {
    QVariantList result{
        typeOf(u"page"_s, tr("Page"), tr("Types"), u"note"_s, tr("Text with headings and lists")),
        typeOf(u"tasks"_s, tr("To-do list"), tr("Types"), u"tasks"_s, tr("Tasks to tick off")),
        typeOf(u"markdown"_s, tr("Markdown"), tr("Types"), u"heading"_s,
               tr("Every sign shows, with a preview")),
        typeOf(u"plain"_s, tr("Plain text"), tr("Types"), u"text"_s, tr("No styles")),
        typeOf(u"json"_s, tr("JSON"), tr("Types"), u"code"_s, tr("Colours and a check"))};
    struct Template {
        QLatin1StringView id;
        QString title;
        QString details;
    };
    const std::array<Template, 4> own{
        Template{.id = "meeting"_L1,
                 .title = tr("Meeting"),
                 .details = tr("Who, what about and what next")},
        Template{.id = "journal"_L1, .title = tr("Journal"), .details = tr("How the day went")},
        Template{.id = "project"_L1,
                 .title = tr("Project"),
                 .details = tr("Goal, plan and open questions")},
        Template{.id = "week"_L1, .title = tr("Week"), .details = tr("Tasks for each day")}};
    for (const Template& one : own) {
        result.append(
            typeOf(kTemplate + one.id, one.title, tr("Templates"), u"layers"_s, one.details));
    }
    for (const core::Note& note : notes()) {
        if (note.file.startsWith(kTemplates + u'/')) {
            result.append(typeOf(kNote + note.file, nameOf(note), tr("Templates"), u"layers"_s,
                                 tr("From your Templates folder")));
        }
    }
    QSet<QLatin1StringView> named;
    for (const core::CodeLanguage& language : core::noteLanguages()) {
        if (!named.contains(language.name)) {
            named.insert(language.name);
            // The highlighter's names of two languages are longer than people say them.
            const QString name = QString(language.name).section(u'/', 0, 0);
            result.append(typeOf(kCode + language.ending, name, tr("Code"), u"code"_s,
                                 u'.' + language.ending));
        }
    }
    return result;
}

QString Notes::templateText(const QString& id) {
    const QString date = QLocale().toString(QDate::currentDate(), QLocale::LongFormat);
    if (id == u"meeting") {
        return tr("# Meeting\n\n%1\n\n**Who:** \n\n## What we talked about\n\n- \n\n"
                  "## Decided\n\n- \n\n## To do\n\n- [ ] \n")
            .arg(date);
    }
    if (id == u"journal") {
        return tr("# %1\n\n## What happened\n\n\n\n## What went well\n\n- \n\n"
                  "## For tomorrow\n\n- [ ] \n")
            .arg(date);
    }
    if (id == u"project") {
        return tr("# Project\n\n> [!note]\n> What it is for, in one sentence.\n\n## Steps\n\n"
                  "- [ ] \n\n## Open questions\n\n- \n\n## Links\n\n- \n");
    }
    if (id == u"week") {
        QString text = tr("# Week %1\n").arg(QDate::currentDate().weekNumber());
        const QDate monday = QDate::currentDate().addDays(1 - QDate::currentDate().dayOfWeek());
        for (int day = 0; day < 7; ++day) {
            text += u"\n## "_s + QLocale().standaloneDayName(monday.addDays(day).dayOfWeek()) +
                    u"\n\n- [ ] \n"_s;
        }
        return text;
    }
    return {};
}

void Notes::create(const QString& type, const QString& stem) {
    core::NoteTab tab;
    tab.folder = stem;
    QString text;
    if (type == u"tasks") {
        tab.view = type;
        text = u"# \n\n- [ ] "_s;
    } else if (type == u"markdown") {
        tab.view = type;
    } else if (type == u"plain") {
        tab.ending = u"txt"_s;
    } else if (type == u"json") {
        tab.ending = u"json"_s;
    } else if (type.startsWith(kCode)) {
        tab.ending = type.sliced(kCode.size());
    } else if (type.startsWith(kTemplate)) {
        text = templateText(type.sliced(kTemplate.size()));
    } else if (type.startsWith(kNote)) {
        const QString file = type.sliced(kNote.size());
        text = m_store.read(file).value_or(QString());
        tab.ending = core::noteEnding(file);
    }
    if (core::isNoteFile(u"new."_s + tab.ending)) {
        openNew(tab, text);
    }
}

void Notes::openNew(const core::NoteTab& tab, const QString& text) {
    if (!leave()) {
        return;
    }
    if (m_tabs.current().isNew() && !m_unsaved) {
        m_tabs.current() = tab;
    } else {
        m_tabs.add(tab);
    }
    load();
    if (!text.isEmpty()) { // Not a page yet: it becomes one with the first letter typed.
        showText(text, tab.view == u"tasks" ? 2 : static_cast<int>(text.size()));
        describe();
    }
    afterTabs();
}

void Notes::createInside() {
    if (!leave()) {
        return;
    }
    if (file().isEmpty() || !core::isMarkdown(file())) {
        setMessage(tr("Write a title first. Only pages can have pages inside."));
        return;
    }
    const QString made = m_store.add(tr("New page"), {}, core::pageStem(file()));
    if (made.isEmpty()) {
        setMessage(tr("Could not write to %1.").arg(m_store.folder()));
        return;
    }
    if (!m_open.contains(core::pageStem(file()))) {
        m_open.append(core::pageStem(file()));
    }
    touch();
    // The link follows when the page gets its name.
    emit insertWanted(u"[["_s + core::pageName(made, notes()) + u"]]"_s);
    open(made);
}

void Notes::turnInto(const QString& type) {
    const core::NoteTab& tab = m_tabs.current();
    if (!tab.path.isEmpty()) {
        setMessage(tr("Only pages in your notes folder can be another type. Use Save as."));
        return;
    }
    if (type == u"page" || type == u"tasks" || type == u"markdown") {
        const QString ending = tab.file.isEmpty() ? tab.ending : core::noteEnding(tab.file);
        if (ending != u"md") {
            retype(u"md"_s);
        }
        if (outsidePath().isEmpty() &&
            (file().isEmpty() ? m_tabs.current().ending == u"md" : core::isMarkdown(file()))) {
            setLook(u"view"_s, type);
        }
        return;
    }
    QString ending = type == u"plain" ? u"txt"_s : type;
    ending = type.startsWith(kCode) ? type.sliced(kCode.size()) : ending;
    if (!core::isNoteFile(u"new."_s + ending)) {
        return;
    }
    const bool hasInside = std::ranges::any_of(notes(), [this](const core::Note& note) {
        return !file().isEmpty() && note.file.startsWith(core::pageStem(file()) + u'/');
    });
    if (!hasInside) {
        retype(ending);
        return;
    }
    ask(tr("Turn %1 into another type?").arg(title()),
        tr("Only Markdown pages have pages inside. Those stay, in a folder of their own."),
        {{.id = u"yes"_s, .title = tr("Turn into")}},
        [this, ending](const QString& /*id*/, const QString& /*input*/) { retype(ending); });
}

// The same text, letter for letter, in a file with another ending.
void Notes::retype(const QString& ending) {
    if (!flush()) {
        return;
    }
    if (file().isEmpty()) {
        m_tabs.current().ending = ending;
        useKind();
        describe();
        return;
    }
    const QList<core::Note> before = notes();
    const QString page = file();
    const QString now = m_store.retype(page, ending);
    if (now.isEmpty()) {
        setMessage(tr("Could not write to %1.").arg(m_store.folder()));
        return;
    }
    // Only this file moves; pages inside stay in their folder.
    movedFile(page, now);
    touch();
    const QMap<QString, QString> moved{std::pair(page, now)};
    relink(moved, before);
    load(m_view.position());
    afterTabs();
}

// A page has a new path: so have those inside it, and links are changed to go on working.
void Notes::follow(const QString& page, const QString& now, const QList<core::Note>& before,
                   bool links) {
    QMap<QString, QString> moved;
    for (const core::Note& note : before) {
        const QString place = placeOf(note.file, page, now);
        if (place != note.file) {
            moved.insert(note.file, place);
            movedFile(note.file, place);
        }
    }
    touch();
    if (links) {
        relink(moved, before);
    }
    if (m_loaded && !m_unsaved) {
        watch();
    }
}

void Notes::relink(const QMap<QString, QString>& moved, const QList<core::Note>& before) {
    const QList<core::Note> after = notes();
    bool changedAny = false;
    for (const core::Note& note : after) {
        if (!core::isMarkdown(note.file)) {
            continue;
        }
        const QString text = core::relinked(note.text, moved, before, after);
        const bool open = m_loaded && note.file == file();
        if (text == note.text || (open && m_unsaved)) {
            continue;
        }
        if (m_store.save(note.file, text, note.text).ok) {
            changedAny = true;
            if (open) {
                load(m_view.position());
            }
        }
    }
    if (changedAny) {
        touch();
    }
}

void Notes::askRename(const QString& page) {
    const auto note = std::ranges::find(notes(), page, &core::Note::file);
    const bool markdown = core::isMarkdown(page);
    const QString name = note != notes().end() && markdown
                             ? nameOf(*note)
                             : QFileInfo(core::fileBase(page)).fileName();
    ask(
        tr("Rename %1").arg(name), {}, {{.id = u"rename"_s, .title = tr("Rename")}},
        [this, page](const QString& /*id*/, const QString& input) { rename(page, input); }, name);
}

void Notes::rename(const QString& page, const QString& title) {
    if (core::pageFileName(title).isEmpty()) {
        setMessage(tr("This name cannot be used."));
        return;
    }
    const qsizetype count = core::linkedFrom(page, notes()).size();
    if (count == 0) {
        renameNow(page, title, true); // Links between the pages inside may still have to follow.
        return;
    }
    ask(tr("Change the links too?"),
        count == 1 ? tr("One page has a link to this one.")
                   : tr("%1 pages have a link to this one.").arg(count),
        {{.id = u"links"_s, .title = tr("Rename and change the links")},
         {.id = u"only"_s, .title = tr("Only rename")}},
        [this, page, title](const QString& id, const QString& /*input*/) {
            renameNow(page, title, id == u"links");
        });
}

void Notes::renameNow(const QString& page, const QString& title, bool links) {
    if (!flush()) {
        return;
    }
    const QList<core::Note> before = notes();
    const QString now = m_store.rename(page, title);
    if (now.isEmpty()) {
        setMessage(tr("The page could not be renamed."));
        return;
    }
    const std::optional<QString> text =
        core::isMarkdown(now) && core::isNoteFile(now) ? m_store.read(now) : std::nullopt;
    const bool titled = !text || m_store.save(now, core::withNoteTitle(*text, title), *text).ok;
    if (now != page) {
        follow(page, now, before, links);
    } else {
        touch();
    }
    if (m_loaded && now == file()) {
        load(m_view.position());
    }
    afterTabs();
    if (!titled) {
        setMessage(tr("The page has its new name, but its title could not be written."));
    }
}

void Notes::setIcon(const QString& icon) {
    if (outsidePath().isEmpty() &&
        (file().isEmpty() ? m_tabs.current().ending == u"md" : core::isMarkdown(file()))) {
        (void)m_view.apply(core::withNoteIcon(m_view.text(), icon));
    }
}

void Notes::movePage(const QString& page, const QString& stem) {
    if (!flush() || page.isEmpty()) {
        return;
    }
    const QList<core::Note> before = notes();
    const QString now = m_store.move(page, stem);
    if (now.isEmpty()) {
        setMessage(tr("The page cannot go there."));
        return;
    }
    if (now == page) {
        return;
    }
    if (!stem.isEmpty() && !m_open.contains(stem)) {
        m_open.append(stem);
    }
    follow(page, now, before);
    describe(); // Pictures are looked for from its new place.
    useKind();
    afterTabs();
}

void Notes::askRemove(const QString& page) {
    const QString inside = core::pageStem(page) + u'/';
    const auto count = std::ranges::count_if(
        notes(), [&inside](const core::Note& note) { return note.file.startsWith(inside); });
    if (page.isEmpty() || count == 0) {
        remove(page);
        return;
    }
    ask(tr("Move %1 to the trash?").arg(QFileInfo(core::fileBase(page)).fileName()),
        (count == 1 ? tr("The page inside goes with it.")
                    : tr("The %1 pages inside go with it.").arg(count)) +
            u' ' + tr("“Recently deleted” puts them back."),
        {{.id = u"yes"_s, .title = tr("Move to the trash"), .danger = true}},
        [this, page](const QString& /*id*/, const QString& /*input*/) { remove(page); });
}

void Notes::remove(const QString& page) {
    if (page.isEmpty()) {
        return;
    }
    useFolder();
    const QString inside = core::pageStem(page) + u'/';
    const auto goes = [&page, &inside](const QString& file) {
        return file == page || (!file.isEmpty() && file.startsWith(inside));
    };
    const bool wasOpen = goes(file());
    if (wasOpen && !flush()) {
        return;
    }
    if (!m_store.moveToTrash(page)) {
        touch();
        setMessage(tr("Could not move the note to the trash."));
        return;
    }
    m_pins.removeIf(goes);
    QSettings().setValue(kPinsKey, m_pins);
    for (qsizetype at = m_visited.size() - 1; at >= 0; --at) {
        if (goes(m_visited.at(at))) {
            m_visited.removeAt(at);
            m_at -= at <= m_at ? 1 : 0;
        }
    }
    m_at = m_visited.isEmpty() ? -1 : std::max<qsizetype>(m_at, 0);
    for (qsizetype at = m_tabs.all().size() - 1; at >= 0; --at) {
        const core::NoteTab& tab = m_tabs.all().at(at);
        if (goes(tab.file) && tab.draft.isEmpty()) { // Text that is nowhere else keeps its tab.
            m_tabs.close(at);
        }
    }
    touch();
    if (wasOpen && m_loaded) {
        load();
        // With no other tab, the page before it.
        const QString before = m_visited.value(m_at);
        if (m_tabs.current().isNew() && !before.isEmpty()) {
            open(before);
        }
    }
    afterTabs();
    setMessage(tr("Moved to the trash."));
}

QList<core::NoteStore::Deleted> Notes::deleted() {
    useFolder();
    return m_store.deleted();
}

QString Notes::restore(const core::NoteStore::Deleted& note) {
    const QString file = m_store.restore(note);
    touch();
    if (file.isEmpty()) {
        return tr("Could not put the note back.");
    }
    show(note.trashed.isEmpty() ? QString() : file); // Else a folder without a page of its own.
    return {};
}

QVariantList Notes::deletedPages() {
    const QDateTime now = QDateTime::currentDateTime();
    m_deleted = deleted();
    QVariantList result;
    for (const core::NoteStore::Deleted& note : std::as_const(m_deleted)) {
        result.append(QVariantMap{{u"title"_s, note.title.isEmpty() ? note.file : note.title},
                                  {u"details"_s, agoText(note.when, now)}});
    }
    return result;
}

void Notes::putBack(int index) {
    if (index >= 0 && index < m_deleted.size()) {
        const core::NoteStore::Deleted note = m_deleted.at(index);
        if (const QString problem = restore(note); !problem.isEmpty()) {
            setMessage(problem);
        }
    }
}

QVariantList Notes::pagesFor(const QString& word) {
    constexpr int kMost = 8;
    QVariantList result;
    for (const core::Note& note : notes()) {
        const QString name = core::pageName(note.file, notes());
        const QString title = nameOf(note);
        const bool fits =
            name.contains(word, Qt::CaseInsensitive) || title.contains(word, Qt::CaseInsensitive);
        if (fits && note.file != file() && result.size() < kMost) {
            result.append(QVariantMap{{u"name"_s, name}, {u"title"_s, title}});
        }
    }
    return result;
}

QVariantList Notes::linkedFrom() {
    QVariantList result;
    if (file().isEmpty()) {
        return result;
    }
    const QList<core::Note> from = core::linkedFrom(file(), notes());
    for (const core::Note& note : from) {
        result.append(QVariantMap{{u"file"_s, note.file}, {u"title"_s, nameOf(note)}});
    }
    return result;
}

void Notes::openLink(int position) {
    if (const QString link = m_view.linkAt(position); !link.isEmpty()) {
        setMessage(launch::open(QUrl(link)));
        return;
    }
    const QString page = m_view.pageAt(position);
    if (page.isEmpty() || !flush()) {
        return;
    }
    QString target = core::findPage(page, notes());
    if (target.isEmpty()) {
        const QString stem = core::pageStem(page);
        const QString name = stem.sliced(stem.lastIndexOf(u'/') + 1);
        target = m_store.add(name, u"# "_s + name + u"\n\n"_s, core::pageFolder(stem));
        if (target.isEmpty()) {
            setMessage(tr("There is no page “%1”, and it could not be made.").arg(page));
            return;
        }
        touch();
    }
    open(target);
}

void Notes::remind(int position) {
    const QString all = m_view.text();
    const QPoint line = m_view.blockAt(position);
    const QString text =
        core::plainNote(all.sliced(line.x(), line.y() - line.x())).simplified().left(200);
    const QString about = text.isEmpty() ? title() : text;
    ask(
        tr("When should Daylayer remind you?"), about,
        {{.id = u"remind"_s, .title = tr("Remind me")}},
        [this, about](const QString& /*id*/, const QString& input) {
            const auto reminder = core::parseReminder(u"remind me %1 to x"_s.arg(input.trimmed()),
                                                      QDateTime::currentDateTime());
            if (!reminder) {
                setMessage(tr("Write a time such as “tomorrow at 9:30” or “in 2 hours”."));
                return;
            }
            emit reminderWanted(about, reminder->at);
            setMessage(tr("Daylayer reminds you at %1.")
                           .arg(QLocale().toString(reminder->at, QLocale::ShortFormat)));
        },
        tr("tomorrow at 9:00"));
}

} // namespace daylayer::app
