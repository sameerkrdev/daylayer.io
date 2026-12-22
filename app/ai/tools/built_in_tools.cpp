// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/tools/built_in_tools.h"

#include "ai/secrets.h"
#include "core/ai/tools/skill.h"
#include "core/ai/tools/tool_files.h"
#include "core/ai/tools/web_search.h"
#include "core/answers/answers.h"
#include "core/calendar/planning.h"
#include "core/palette/palette_store.h"
#include "core/palette/quick_link.h"
#include "launcher/calendar.h"
#include "launcher/clipboard_history.h"
#include "launcher/companion.h"
#include "launcher/launch.h"
#include "launcher/reminders.h"
#include "launcher/sources.h"
#include "launcher/text_page.h"
#include "notes.h"
#include "preferences.h"

#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using core::AiTool;
using core::ToolKind;
using Done = PreparedCall::Done;

namespace {

constexpr qsizetype kMostRows = 20;
constexpr qsizetype kMostFiles = 50;
constexpr qsizetype kMaxExcerpt = 500;
constexpr qint64 kMaxFile = 60'000; // Bytes at a time; core::toolResult() cuts to less.
constexpr int kMostText = 20'000;
constexpr qint64 kMaxReply = 2'000'000;
constexpr std::chrono::seconds kPatience{30};

// {name: description} as a JSON schema of texts; a "?" at the end of a name makes it optional.
QJsonObject texts(const QList<std::pair<QString, QString>>& fields) {
    QJsonObject properties;
    QJsonArray required;
    for (const auto& [field, description] : fields) {
        const bool optional = field.endsWith(u'?');
        const QString name = optional ? field.chopped(1) : field;
        properties.insert(name,
                          QJsonObject{{u"type"_s, u"string"_s}, {u"description"_s, description}});
        if (!optional) {
            required.append(name);
        }
    }
    return {{u"type"_s, u"object"_s}, {u"properties"_s, properties}, {u"required"_s, required}};
}

// The same with one text that has to be one of `choices`.
QJsonObject oneOf(QJsonObject schema, const QString& field, const QStringList& choices) {
    QJsonObject properties = schema.value(u"properties"_s).toObject();
    QJsonObject entry = properties.value(field).toObject();
    entry.insert(u"enum"_s, QJsonArray::fromStringList(choices));
    properties.insert(field, entry);
    schema.insert(u"properties"_s, properties);
    return schema;
}

QString textOf(const QJsonObject& arguments, const QString& name) {
    const QJsonValue value = arguments.value(name);
    return (value.isString() ? value.toString() : value.toVariant().toString()).trimmed();
}

PreparedCall problem(const QString& text) {
    return {.problem = text, .effect = {}, .run = {}};
}

// A call whose answer is there at once.
PreparedCall now(const QString& effect, const std::function<QString()>& answer) {
    return {.problem = {}, .effect = effect, .run = [answer](const Done& done) {
                const QString text = answer();
                done(text.isEmpty() ? u"Nothing was found."_s : text, true);
            }};
}

// A change that gives a problem, or nothing when it worked.
PreparedCall change(const QString& effect, const std::function<QString()>& run) {
    return {.problem = {}, .effect = effect, .run = [run](const Done& done) {
                const QString failed = run();
                done(failed.isEmpty() ? u"Done."_s : failed, failed.isEmpty());
            }};
}

bool fits(const QString& text, const QString& words) {
    const QStringList all = words.split(u' ', Qt::SkipEmptyParts);
    return std::ranges::all_of(
        all, [&text](const QString& word) { return text.contains(word, Qt::CaseInsensitive); });
}

QString timeText(const QDateTime& time) {
    return time.toString(u"ddd yyyy-MM-dd HH:mm"_s);
}

// "2026-12-24T09:00", in local time; a date alone is its start.
QDateTime timeIn(const QString& text) {
    const QDateTime time = QDateTime::fromString(text, Qt::ISODate);
    return time.isValid() ? time.toLocalTime() : QDateTime();
}

QStringList windowPlaces() {
    return {u"left"_s,       u"right"_s,        u"top"_s,         u"bottom"_s,
            u"top-left"_s,   u"top-right"_s,    u"bottom-left"_s, u"bottom-right"_s,
            u"left-third"_s, u"center-third"_s, u"right-third"_s, u"center"_s,
            u"maximize"_s,   u"restore"_s,      u"activate"_s};
}

// Those of sources::systemCommands() that harm nothing: no power, network, camera or microphone,
// and nothing that deletes.
QStringList safeSettings() {
    return {u"dark"_s,        u"light"_s,          u"dnd-on"_s,
            u"dnd-off"_s,     u"night-light-on"_s, u"night-light-off"_s,
            u"volume-0"_s,    u"volume-25"_s,      u"volume-50"_s,
            u"volume-75"_s,   u"volume-100"_s,     u"volume-up"_s,
            u"volume-down"_s, u"mute"_s,           u"play-pause"_s,
            u"next"_s,        u"previous"_s};
}

} // namespace

BuiltInTools::BuiltInTools(core::ToolSettings& settings, QObject* parent)
    : QObject(parent), m_settings(settings) {
    m_threads.setMaxThreadCount(1);
    const auto tool = [](const QString& name, const QString& group, const QString& title,
                         const QString& description, const QJsonObject& parameters,
                         ToolKind kind = ToolKind::Reads, bool outside = true) {
        return AiTool{.name = name,
                      .group = group,
                      .title = title,
                      .description = description,
                      .parameters = parameters,
                      .kind = kind,
                      .outside = outside};
    };
    add(tool(u"calculate"_s, u"calculator"_s, tr("Calculate"),
             u"Calculates, converts units and number bases, and works out dates and times in other "
             "cities. Exact, unlike doing it yourself."_s,
             texts({{u"question"_s, u"Such as \"15% of 80\", \"3 miles in km\", \"days until 25 "
                                    "dec\" or \"time in tokyo\""_s}}),
             ToolKind::Reads, false),
        &BuiltInTools::calculate);
    add(tool(u"find_clips"_s, u"clipboard"_s, tr("Search the clipboard history"),
             u"Texts and files that the user copied lately, the newest first."_s,
             texts({{u"words?"_s, u"Words that must be in it; empty for the newest"_s}})),
        [this](const QJsonObject& arguments) { return findClips(arguments); });
    add(tool(u"find_files"_s, u"files"_s, tr("Search files by name"),
             u"Files and folders in the folders the user chose, the last changed first."_s,
             texts({{u"words?"_s, u"Words that must be in the name; empty for the newest"_s}})),
        [this](const QJsonObject& arguments) { return findFiles(arguments); });
    add(tool(u"read_file"_s, u"files"_s, tr("Read a text file"),
             u"A text file in the folders the user chose."_s,
             texts({{u"path"_s, u"As find_files gives it"_s}})),
        [this](const QJsonObject& arguments) { return readFile(arguments); });
    add(tool(u"find_notes"_s, u"notes"_s, tr("Search notes"),
             u"The user's notes: file name, title and an excerpt of each."_s,
             texts({{u"words?"_s, u"Words that must be in it; empty for the newest"_s}})),
        [this](const QJsonObject& arguments) { return findNotes(arguments); });
    add(tool(u"read_note"_s, u"notes"_s, tr("Read a note"), u"The whole text of one note."_s,
             texts({{u"file"_s, u"Its file name, as find_notes gives it"_s}})),
        [this](const QJsonObject& arguments) { return readNote(arguments); });
    add(tool(u"add_note"_s, u"notes"_s, tr("Write a note"),
             u"Makes a note, or adds to the end of one. Markdown; the first line is the title of a "
             "new note."_s,
             texts({{u"text"_s, u"What to write"_s},
                    {u"file?"_s, u"The note to add to; empty for a new one"_s}}),
             ToolKind::Changes, false),
        [this](const QJsonObject& arguments) { return addNote(arguments); });
    add(tool(u"find_snippets"_s, u"snippets"_s, tr("Search snippets"), u"The user's saved texts."_s,
             texts({{u"words?"_s, u"Words that must be in the name or text"_s}})),
        [this](const QJsonObject& arguments) { return findSnippets(arguments); });
    add(tool(u"add_snippet"_s, u"snippets"_s, tr("Save a snippet"), u"Saves a text to use again."_s,
             texts({{u"name"_s, u"A new name"_s}, {u"text"_s, u"The text"_s}}), ToolKind::Changes,
             false),
        [this](const QJsonObject& arguments) { return addSnippet(arguments); });
    add(tool(u"find_links"_s, u"links"_s, tr("Search quick links"),
             u"The user's saved web links."_s,
             texts({{u"words?"_s, u"Words that must be in the name or address"_s}})),
        [this](const QJsonObject& arguments) { return findLinks(arguments); });
    add(tool(u"open_link"_s, u"links"_s, tr("Open a quick link"),
             u"Opens one of the user's quick links in the browser."_s,
             texts({{u"name"_s, u"Its name, as find_links gives it"_s},
                    {u"query?"_s, u"What goes into its fields"_s}}),
             ToolKind::Sends, false),
        [this](const QJsonObject& arguments) { return openLink(arguments); });
    add(tool(u"list_events"_s, u"calendar"_s, tr("Read the calendar"),
             u"The user's events from today on, with place and notes, or the times that are free "
             "on the next weekdays."_s,
             oneOf(texts({{u"what?"_s, u"Events, or free times"_s},
                          {u"until?"_s, u"The last day, as YYYY-MM-DD; a week from now if empty"_s},
                          {u"words?"_s, u"Words that must be in the event"_s}}),
                   u"what"_s, {u"events"_s, u"free"_s})),
        [this](const QJsonObject& arguments) { return listEvents(arguments); });
    add(tool(u"add_event"_s, u"calendar"_s, tr("Add an event"),
             u"Adds an event to one of the user's calendars. Nobody is invited."_s,
             texts({{u"title"_s, u"Its title"_s},
                    {u"start"_s, u"Local time, as 2026-12-24T09:00"_s},
                    {u"end?"_s, u"Local time; an hour later if empty"_s},
                    {u"calendar?"_s, u"The calendar's name"_s}}),
             ToolKind::Changes, false),
        [this](const QJsonObject& arguments) { return addEvent(arguments); });
    add(tool(u"list_reminders"_s, u"reminders"_s, tr("Read the reminders"),
             u"The user's reminders that are still to come."_s, texts({})),
        [this](const QJsonObject& arguments) { return listReminders(arguments); });
    add(tool(u"add_reminder"_s, u"reminders"_s, tr("Set a reminder"),
             u"Shows the user a notification at a time."_s,
             texts({{u"text"_s, u"What to remind of"_s},
                    {u"at"_s, u"Local time, as 2026-12-24T09:00"_s}}),
             ToolKind::Changes, false),
        [this](const QJsonObject& arguments) { return addReminder(arguments); });
    add(tool(u"list_windows"_s, u"windows"_s, tr("List the open windows"),
             u"The open windows: number, app and title, the last used first."_s, texts({})),
        [this](const QJsonObject& arguments) { return listWindows(arguments); });
    add(tool(u"place_window"_s, u"windows"_s, tr("Move a window"),
             u"Moves a window to a part of the screen, or brings it to the front."_s,
             oneOf(texts({{u"window"_s, u"Its number, as list_windows gives it"_s},
                          {u"place"_s, u"Where; \"activate\" brings it to the front"_s}}),
                   u"place"_s, windowPlaces()),
             ToolKind::Changes, false),
        [this](const QJsonObject& arguments) { return placeWindow(arguments); });
    add(tool(u"change_setting"_s, u"system"_s, tr("Change a system setting"),
             u"Appearance, notifications, night light, volume and the media player."_s,
             oneOf(texts({{u"setting"_s, u"What to do; dnd is Do not disturb"_s}}), u"setting"_s,
                   safeSettings()),
             ToolKind::Changes, false),
        &BuiltInTools::changeSetting);
    add(tool(u"search_manual"_s, u"manual"_s, tr("Search Daylayer's user guide"),
             u"Parts of Daylayer's own user guide. Use it for every question about Daylayer."_s,
             texts({{u"question"_s, u"A few words"_s}}), ToolKind::Reads, false),
        [this](const QJsonObject& arguments) { return searchManual(arguments); });
    add(tool(
            u"search_web"_s, u"web"_s, tr("Search the web"),
            u"Asks the user's search service. Gives titles, addresses and short texts."_s,
            texts({{u"query"_s, u"What to search for. The service sees it: no private details"_s}}),
            ToolKind::Sends),
        [this](const QJsonObject& arguments) { return searchWeb(arguments); });
    // The user turned each skill on, and wants the model to follow it.
    add(tool(u"read_skill"_s, u"skills"_s, tr("Read a skill"),
             u"The instructions of one of the user's skills, or a file that it names. Read the "
             "skill before a task that it is for."_s,
             texts({{u"name"_s, u"The skill's name"_s},
                    {u"file?"_s, u"A file in the skill's folder; empty for its instructions"_s}}),
             ToolKind::Reads, false),
        [this](const QJsonObject& arguments) { return readSkill(arguments); });
}

BuiltInTools::~BuiltInTools() {
    m_stop = true;
}

void BuiltInTools::add(const AiTool& tool,
                       const std::function<PreparedCall(const QJsonObject&)>& make) {
    m_tools.append(tool);
    m_make.insert(tool.name, make);
}

PreparedCall BuiltInTools::prepare(const AiTool& tool, const QJsonObject& arguments) {
    const auto make = m_make.constFind(tool.name);
    if (make == m_make.cend() || m_sources.store == nullptr) {
        return problem(u"There is no such tool."_s);
    }
    const QStringList required = tool.parameters.value(u"required"_s).toVariant().toStringList();
    for (const QString& name : required) {
        if (textOf(arguments, name).isEmpty()) {
            return problem(u"\"%1\" is missing."_s.arg(name));
        }
        if (textOf(arguments, name).size() > kMostText) {
            return problem(u"\"%1\" is too long."_s.arg(name));
        }
    }
    return (*make)(arguments);
}

PreparedCall BuiltInTools::calculate(const QJsonObject& arguments) {
    const QString question = textOf(arguments, u"question"_s);
    return now(question, [question] {
        QStringList lines;
        const QList<core::Answer> answers =
            core::answersTo(question, QDateTime::currentDateTime(), answerSettings());
        for (const core::Answer& answer : answers) {
            if (answer.keep) { // Not a new password.
                lines.append(answer.text + (answer.detail.isEmpty()
                                                ? QString()
                                                : u" ("_s + answer.detail + u')'));
            }
        }
        return lines.isEmpty() ? u"It cannot work this out."_s : lines.join(u'\n');
    });
}

PreparedCall BuiltInTools::findClips(const QJsonObject& arguments) const {
    const QString words = textOf(arguments, u"words"_s);
    if (!preferences::paletteClipboard()) {
        return problem(u"The clipboard history is off in Daylayer's settings."_s);
    }
    return now(words, [this, words] {
        QStringList rows;
        const QList<Clip> clips = m_sources.history->clips();
        for (const Clip& clip : clips) {
            if (rows.size() < kMostRows && clip.image.isEmpty() &&
                fits(clip.title + u' ' + clip.text, words)) {
                rows.append(u"[%1%2]\n%3"_s.arg(timeText(clip.copied),
                                                clip.source.isEmpty() ? QString()
                                                                      : u", from "_s + clip.source,
                                                clip.text.left(kMaxExcerpt)));
            }
        }
        return rows.join(u"\n\n"_s);
    });
}

PreparedCall BuiltInTools::findFiles(const QJsonObject& arguments) {
    const QString words = textOf(arguments, u"words"_s);
    const QStringList folders = m_settings.folders();
    if (folders.isEmpty()) {
        return problem(u"The user chose no folder for this. It is in Daylayer's settings, AI "
                       "answers."_s);
    }
    return {.problem = {}, .effect = words, .run = [this, words, folders](const Done& done) {
                m_threads.start([this, words, folders, done] {
                    const QString found =
                        core::findAllowed(words, folders, kMostFiles, m_stop).join(u'\n');
                    QMetaObject::invokeMethod(this, [done, found] {
                        done(found.isEmpty() ? u"Nothing was found."_s : found, true);
                    });
                });
            }};
}

PreparedCall BuiltInTools::readFile(const QJsonObject& arguments) const {
    const QString path = core::allowedPath(textOf(arguments, u"path"_s), m_settings.folders());
    if (path.isEmpty()) {
        return problem(u"There is no such file in the folders that the user chose."_s);
    }
    return {.problem = {}, .effect = path, .run = [this, path](const Done& done) {
                const auto file = core::readAllowed(path, m_settings.folders(), kMaxFile);
                if (!file || file->data.contains('\0')) {
                    done(u"It is not a text file, or it cannot be read."_s, false);
                    return;
                }
                const QString more =
                    file->data.size() < file->size
                        ? u"[The first %1 of %2 bytes]\n"_s.arg(file->data.size()).arg(file->size)
                        : QString();
                done(more + QString::fromUtf8(file->data), true);
            }};
}

PreparedCall BuiltInTools::findNotes(const QJsonObject& arguments) const {
    const QString words = textOf(arguments, u"words"_s);
    return now(words, [this, words] {
        QStringList rows;
        const QList<Notes::Found> found = m_sources.notes->search(words);
        for (const Notes::Found& entry : found.first(std::min(kMostRows, found.size()))) {
            rows.append(u"%1\n%2 (changed %3)\n%4"_s.arg(entry.note.file, entry.note.title,
                                                         timeText(entry.note.modified),
                                                         entry.excerpt.left(kMaxExcerpt)));
        }
        return rows.join(u"\n\n"_s);
    });
}

PreparedCall BuiltInTools::readNote(const QJsonObject& arguments) const {
    const QString file = textOf(arguments, u"file"_s);
    return now(file, [this, file] {
        const QList<Notes::Found> all = m_sources.notes->search({});
        for (const Notes::Found& entry : all) {
            if (entry.note.file == file) {
                return entry.note.text;
            }
        }
        return QString();
    });
}

PreparedCall BuiltInTools::addNote(const QJsonObject& arguments) const {
    const QString file = textOf(arguments, u"file"_s);
    const QString text = textOf(arguments, u"text"_s);
    if (!file.isEmpty()) {
        // One of the notes there are, not any path.
        const QList<Notes::Found> all = m_sources.notes->search({});
        if (std::ranges::none_of(
                all, [&file](const Notes::Found& entry) { return entry.note.file == file; })) {
            return problem(u"There is no note with this file name."_s);
        }
    }
    return change(file.isEmpty() ? tr("Make a new note with this text")
                                 : tr("Add this text to the note %1").arg(file),
                  [this, file, text] { return m_sources.notes->append(file, text); });
}

PreparedCall BuiltInTools::findSnippets(const QJsonObject& arguments) const {
    const QString words = textOf(arguments, u"words"_s);
    return now(words, [this, words] {
        QStringList rows;
        for (const core::PaletteStore::Entry& entry : m_sources.store->snippets()) {
            if (rows.size() < kMostRows && fits(entry.name + u' ' + entry.value, words)) {
                rows.append(entry.name + u":\n"_s + entry.value);
            }
        }
        return rows.join(u"\n\n"_s);
    });
}

PreparedCall BuiltInTools::addSnippet(const QJsonObject& arguments) const {
    const QString name = textOf(arguments, u"name"_s).simplified();
    const QString text = textOf(arguments, u"text"_s);
    const QList<core::PaletteStore::Entry>& all = m_sources.store->snippets();
    // Adding it would replace the other one.
    if (std::ranges::any_of(all, [&name](const core::PaletteStore::Entry& entry) {
            return entry.name.compare(name, Qt::CaseInsensitive) == 0;
        })) {
        return problem(u"There is a snippet with this name. Choose another name."_s);
    }
    return change(tr("Save a snippet named %1").arg(name), [this, name, text] {
        m_sources.store->addSnippet({.name = name, .value = text});
        return QString();
    });
}

PreparedCall BuiltInTools::findLinks(const QJsonObject& arguments) const {
    const QString words = textOf(arguments, u"words"_s);
    return now(words, [this, words] {
        QStringList rows;
        for (const core::PaletteStore::Entry& entry : m_sources.store->links()) {
            if (rows.size() < kMostRows && fits(entry.name + u' ' + entry.value, words)) {
                rows.append(entry.name + u": "_s + entry.value);
            }
        }
        return rows.join(u'\n');
    });
}

PreparedCall BuiltInTools::openLink(const QJsonObject& arguments) const {
    const QString name = textOf(arguments, u"name"_s);
    for (const core::PaletteStore::Entry& entry : m_sources.store->links()) {
        if (entry.name != name) {
            continue;
        }
        // Without what is copied, which a link may ask for.
        const QUrl url(core::fillLink(entry.value, textOf(arguments, u"query"_s)),
                       QUrl::StrictMode);
        if (!url.isValid() || (url.scheme() != u"https" && url.scheme() != u"http")) {
            return problem(u"Only links to web pages can be opened this way."_s);
        }
        return change(tr("Open %1 in the browser").arg(url.toString(QUrl::FullyEncoded)),
                      [url] { return launch::open(url); });
    }
    return problem(u"There is no quick link with this name."_s);
}

PreparedCall BuiltInTools::listEvents(const QJsonObject& arguments) const {
    if (!preferences::extensionOn(u"calendar"_s)) {
        return problem(u"The calendar is off in Daylayer's settings."_s);
    }
    const QString words = textOf(arguments, u"words"_s);
    if (textOf(arguments, u"what"_s) == u"free") {
        return now(tr("Free times"), [this] {
            constexpr int kDays = 5;
            QStringList rows;
            const QList<core::FreeTime> times =
                core::freeTimes(m_sources.calendar->events(), QDateTime::currentDateTime(), kDays,
                                QTime(9, 0), QTime(18, 0));
            for (const core::FreeTime& time : times) {
                rows.append(timeText(time.start) + u" to "_s + time.end.toString(u"HH:mm"_s));
            }
            return rows.join(u'\n');
        });
    }
    constexpr int kWeek = 7;
    QDate last = QDate::fromString(textOf(arguments, u"until"_s), Qt::ISODate);
    if (!last.isValid()) {
        last = QDate::currentDate().addDays(kWeek);
    }
    return now(tr("Until %1").arg(last.toString(Qt::ISODate)), [this, last, words] {
        constexpr qsizetype kMostEvents = 60;
        QStringList rows;
        for (const core::CalendarEvent& event : m_sources.calendar->events()) {
            if (rows.size() >= kMostEvents || event.start.date() > last) {
                break;
            }
            if (!fits(event.summary + u' ' + event.location + u' ' + event.notes, words)) {
                continue;
            }
            QString row = event.allDay
                              ? event.start.date().toString(u"ddd yyyy-MM-dd"_s)
                              : timeText(event.start) + u" to "_s + event.end.toString(u"HH:mm"_s);
            row += u": "_s + event.summary;
            if (!event.location.isEmpty()) {
                row += u", at "_s + event.location;
            }
            if (!event.notes.isEmpty()) {
                row += u"\n  "_s + event.notes.left(kMaxExcerpt).simplified();
            }
            rows.append(row);
        }
        return rows.join(u'\n');
    });
}

PreparedCall BuiltInTools::addEvent(const QJsonObject& arguments) const {
    const QDateTime start = timeIn(textOf(arguments, u"start"_s));
    const QString endText = textOf(arguments, u"end"_s);
    constexpr int kHour = 3600;
    const QDateTime end = endText.isEmpty() ? start.addSecs(kHour) : timeIn(endText);
    if (!start.isValid() || !end.isValid() || end <= start) {
        return problem(u"Give the start, and an end after it, as 2026-12-24T09:00."_s);
    }
    const QList<core::CalendarSource> calendars = m_sources.calendar->writable();
    const QString wanted = textOf(arguments, u"calendar"_s);
    const auto calendar = std::ranges::find_if(calendars, [&wanted](const auto& entry) {
        return wanted.isEmpty() || entry.name.compare(wanted, Qt::CaseInsensitive) == 0;
    });
    if (!preferences::extensionOn(u"calendar"_s) || calendar == calendars.end()) {
        return problem(calendars.isEmpty() ? u"There is no calendar to write to."_s
                                           : u"There is no calendar with this name."_s);
    }
    const core::NewEvent event{.title = textOf(arguments, u"title"_s).simplified(),
                               .start = start,
                               .end = end,
                               .allDay = false};
    return {.problem = {},
            .effect = tr("Add “%1” to the calendar %2, from %3 to %4")
                          .arg(event.title, calendar->name, timeText(start), timeText(end)),
            .run = [this, id = calendar->id, event](const Done& done) {
                m_sources.calendar->add(id, event, [done](const QString& failed) {
                    done(failed.isEmpty() ? u"Done."_s : failed, failed.isEmpty());
                });
            }};
}

PreparedCall BuiltInTools::listReminders(const QJsonObject& /*arguments*/) const {
    return now({}, [this] {
        QStringList rows;
        for (const core::PaletteStore::Entry& entry : m_sources.store->reminders()) {
            rows.append(entry.value + u": "_s + entry.name);
        }
        return rows.join(u'\n');
    });
}

PreparedCall BuiltInTools::addReminder(const QJsonObject& arguments) const {
    const QDateTime at = timeIn(textOf(arguments, u"at"_s));
    const QString text = textOf(arguments, u"text"_s).simplified();
    if (!at.isValid() || at <= QDateTime::currentDateTime()) {
        return problem(u"Give a time that is still to come, as 2026-12-24T09:00."_s);
    }
    return change(tr("Remind you on %1: %2").arg(timeText(at), text), [this, at, text] {
        m_sources.store->addReminder({.name = text, .value = at.toString(Qt::ISODate)});
        m_sources.reminders->check();
        return QString();
    });
}

PreparedCall BuiltInTools::listWindows(const QJsonObject& /*arguments*/) {
    if (!Companion::isRunning()) {
        return problem(u"This needs Daylayer's GNOME extension, which is not running."_s);
    }
    return {.problem = {}, .effect = {}, .run = [this](const Done& done) {
                m_sources.companion->survey(
                    [this, self = QPointer(this), done](const QList<Companion::Window>& windows,
                                                        const QList<Companion::Screen>&) {
                        if (self.isNull()) {
                            return;
                        }
                        m_windows.clear();
                        QStringList rows;
                        for (const Companion::Window& window : windows) {
                            m_windows.insert(window.id, window.app + u", "_s + window.title);
                            rows.append(u"%1: %2, %3%4"_s.arg(window.id).arg(
                                window.app, window.title,
                                window.minimized ? u" (minimised)"_s : QString()));
                        }
                        done(rows.isEmpty() ? u"No window is open."_s : rows.join(u'\n'), true);
                    });
            }};
}

PreparedCall BuiltInTools::placeWindow(const QJsonObject& arguments) const {
    const uint window = textOf(arguments, u"window"_s).toUInt();
    const QString place = textOf(arguments, u"place"_s);
    if (!m_windows.contains(window)) {
        return problem(u"There is no such window. Call list_windows first."_s);
    }
    if (!windowPlaces().contains(place)) {
        return problem(u"There is no such place."_s);
    }
    return change(place == u"activate"
                      ? tr("Bring this window to the front: %1").arg(m_windows.value(window))
                      : tr("Move this window (%1): %2").arg(place, m_windows.value(window)),
                  [this, window, place] { return m_sources.companion->arrange(window, place); });
}

PreparedCall BuiltInTools::changeSetting(const QJsonObject& arguments) {
    const QString setting = textOf(arguments, u"setting"_s);
    if (safeSettings().contains(setting)) {
        const QList<PaletteItem> commands = sources::systemCommands();
        for (const PaletteItem& command : commands) {
            if (command.id == u"system."_s + setting && !command.actions.isEmpty()) {
                return change(command.title, command.actions.constFirst().run);
            }
        }
    }
    return problem(u"This computer does not have this setting."_s);
}

PreparedCall BuiltInTools::searchManual(const QJsonObject& arguments) {
    const QString question = textOf(arguments, u"question"_s);
    return now(question, [this, question] {
        if (m_manual.isEmpty()) {
            QDirIterator files(u":/daylayer/manual"_s, {u"*.md"_s}, QDir::Files,
                               QDirIterator::Subdirectories);
            while (files.hasNext()) {
                QFile file(files.next());
                if (file.open(QIODevice::ReadOnly)) {
                    m_manual.append(
                        {.path = file.fileName(), .text = QString::fromUtf8(file.readAll())});
                }
            }
        }
        return core::searchManual(m_manual, question);
    });
}

void BuiltInTools::askSearch(const core::SearchRequest& wanted, const QString& key,
                             const PreparedCall::Done& done) {
    QNetworkRequest request(wanted.url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kPatience);
    request.setRawHeader("Accept", "application/json");
    const QByteArray clean = key.trimmed().toUtf8();
    if (!clean.isEmpty() && !clean.contains('\n') && !clean.contains('\r')) {
        request.setRawHeader(wanted.keyHeader, wanted.keyPrefix + clean);
    }
    if (!wanted.body.isEmpty()) {
        request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    }
    QNetworkReply* reply =
        wanted.body.isEmpty() ? m_network.get(request) : m_network.post(request, wanted.body);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64) {
        if (got > kMaxReply) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            done(status == 0 ? reply->errorString()
                             : u"The search service answered with error %1."_s.arg(status),
                 false);
            return;
        }
        const QString results = core::searchResults(reply->readAll());
        done(results.isEmpty() ? u"Nothing was found."_s : results, true);
    });
}

PreparedCall BuiltInTools::searchWeb(const QJsonObject& arguments) {
    const QString query = textOf(arguments, u"query"_s).simplified();
    const core::SearchService service = m_settings.search();
    const auto wanted = core::searchRequest(service, query);
    if (!wanted) {
        return problem(u"The user has set no search service. It is in Daylayer's settings, AI "
                       "answers."_s);
    }
    return {.problem = {},
            .effect = tr("Send this to %1: %2").arg(wanted->url.host(), query),
            .run = [this, wanted = *wanted, service](const Done& done) {
                secrets::read(
                    u"search:"_s + service.kind, this,
                    [this, wanted, service, done](const QString& key, const QString& failed) {
                        if (key.isEmpty() && service.kind != u"searxng") {
                            done(failed.isEmpty() ? u"The search service has no key yet."_s
                                                  : failed,
                                 false);
                        } else {
                            askSearch(wanted, key, done);
                        }
                    });
            }};
}

QList<core::Skill> BuiltInTools::skills() const {
    QList<core::Skill> all = core::skillsIn(m_settings.skillFolders());
    all.removeIf(
        [this](const core::Skill& skill) { return !m_settings.skills().contains(skill.folder); });
    return all;
}

PreparedCall BuiltInTools::readSkill(const QJsonObject& arguments) const {
    const QString name = textOf(arguments, u"name"_s);
    const QString file = textOf(arguments, u"file"_s);
    const QList<core::Skill> all = skills();
    const auto skill = std::ranges::find(all, name, &core::Skill::name);
    if (skill == all.end()) {
        return problem(u"There is no skill with this name."_s);
    }
    return now(file.isEmpty() ? name : name + u", "_s + file,
               [found = *skill, file] { return core::skillText(found, file); });
}

} // namespace daylayer::app
