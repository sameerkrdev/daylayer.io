// SPDX-License-Identifier: GPL-3.0-or-later
#include "notes.h"

#include "app_identity.h"
#include "core/notes/note_pages.h"
#include "launcher/clipboard_history.h"
#include "launcher/companion.h"
#include "launcher/launch.h"
#include "preferences.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kSaveDelay = 1s;
constexpr auto kSaveAgain = 5s; // After a failure.
constexpr auto kSettle = 300ms;
constexpr auto kMessageTime = 6s;
constexpr qint64 kLargestDraft = qint64{64} << 20;
constexpr qsizetype kMostWatched = 200; // Folders.

constexpr QLatin1StringView kLastKey("notes/last"); // Of versions without tabs.
constexpr QLatin1StringView kTabsKey("notes/tabs");
constexpr QLatin1StringView kLooksKey("notes/looks");
constexpr QLatin1StringView kOpenKey("notes/open");

bool hasEvery(const QStringList& terms, const QString& text) {
    return std::ranges::all_of(
        terms, [&text](const QString& term) { return text.contains(term, Qt::CaseInsensitive); });
}

// The first line with the first of the words, or else the line after the title.
QString excerptOf(const core::Note& note, const QStringList& terms) {
    constexpr qsizetype kLongest = 160;
    QString second;
    int filled = 0;
    for (const auto& line : QStringView(note.text).split(u'\n')) {
        if (line.trimmed().isEmpty()) {
            continue;
        }
        ++filled;
        const bool wanted = !terms.isEmpty() && line.contains(terms.first(), Qt::CaseInsensitive);
        if (filled > 1 && (wanted || second.isEmpty())) {
            second = core::plainNote(line.toString()).simplified().left(kLongest);
        }
        if (filled > 1 && (wanted || terms.isEmpty())) {
            break;
        }
    }
    return second;
}

} // namespace

// Tells whether a file is still as it was; empty when there is none.
QString Notes::fileHash(const QString& path) {
    QFile file(path);
    if (path.isEmpty() || !QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    return hash.addData(&file) ? QString::fromLatin1(hash.result().toHex()) : QString();
}

Notes::Notes(QQmlEngine& engine, Companion& companion, QObject* parent)
    : QObject(parent), m_engine(engine), m_companion(companion),
      m_tabs(core::NoteTabs::fromJson(QSettings().value(kTabsKey).toByteArray())),
      m_pins(QSettings().value(kPinsKey).toStringList()),
      m_open(QSettings().value(kOpenKey).toStringList()),
      m_looks(QSettings().value(kLooksKey).toMap()) {
    m_save.setSingleShot(true);
    connect(&m_save, &QTimer::timeout, this, [this] {
        if (outsidePath().isEmpty()) {
            flush();
        } else {
            autoSave();
        }
        describe();
    });
    m_settle.setSingleShot(true);
    m_settle.setInterval(kSettle);
    connect(&m_settle, &QTimer::timeout, this, &Notes::filesChanged);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_settle,
            qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));
    m_messageEnd.setSingleShot(true);
    m_messageEnd.setInterval(kMessageTime);
    connect(&m_messageEnd, &QTimer::timeout, this, [this] { setMessage({}); });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { leave(); });
}

Notes::~Notes() {
    if (m_unsaved && (!outsidePath().isEmpty() || !flush())) {
        keepDraft();
    }
}

void Notes::run(const QString& command, const QString& activationToken) {
    if (!preferences::extensionOn(u"notes"_s)) {
        return;
    }
    // "notes.open", of its icon, only shows it.
    if (command == u"notes.toggle" && !m_window.isNull() && m_window->isActive()) {
        hide();
        return;
    }
    show({}, activationToken);
    if (command == u"notes.new") {
        create();
    } else if (command == u"notes.today") {
        openToday();
    }
}

bool Notes::createWindow() {
    if (!m_window.isNull()) {
        return true;
    }
    QQmlComponent component(&m_engine, "Daylayer", "NotesWindow");
    QObject* object =
        component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
    m_window = qobject_cast<QQuickWindow*>(object);
    if (m_window.isNull()) {
        qWarning().noquote() << "Could not load the notes window:" << component.errorString();
        delete object;
        return false;
    }
    connect(m_window, &QQuickWindow::visibleChanged, this, [this](bool visible) {
        if (!visible) {
            leave();
            emit changed();
        }
    });
    // GNOME knows the window only once it has shown it, and forgets it when it is hidden.
    connect(m_window, &QQuickWindow::activeChanged, this, [this] {
        if (m_raise && m_window->isActive()) {
            m_raise = false;
            m_companion.keepNotesAbove([this] {
                setMessage(tr("Log out and in once, so that notes can stay over other windows."));
            });
        }
    });
    return true;
}

// Where the notes are: the folder chosen in the settings, or "Daylayer Notes" in Documents.
void Notes::useFolder() {
    const QString chosen = preferences::notesFolder();
    const QString folder =
        chosen.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
                               u"/Daylayer Notes"_s
                         : QDir::cleanPath(chosen);
    if (folder == m_store.folder()) {
        return;
    }
    if (m_store.folder().isEmpty()) {
        m_store.setFolder(folder); // The tabs of last time are of this folder.
        return;
    }
    // Text that could not be saved keeps its folder.
    if (!flush() || !leave()) {
        return;
    }
    // Before any tab closes, as the editor's text belongs to the current one.
    if (std::ranges::any_of(m_tabs.all(), [](const core::NoteTab& tab) {
            return tab.path.isEmpty() && !tab.draft.isEmpty();
        })) {
        setMessage(tr("A page is not saved yet. Open its tab first."), true);
        return;
    }
    for (qsizetype at = m_tabs.all().size() - 1; at >= 0; --at) {
        if (m_tabs.all().at(at).path.isEmpty()) {
            m_tabs.close(at);
        }
    }
    m_store.setFolder(folder);
    m_visited.clear();
    m_at = -1;
    if (m_loaded) {
        load();
    }
    touch();
}

void Notes::raise(const QString& activationToken) {
    if (!activationToken.isEmpty()) {
        // Qt's Wayland plugin consumes and clears this variable in requestActivate().
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    m_raise = (m_raise || !m_window->isVisible()) && m_window->property("onTop").toBool();
    const AppIdentity identity(u"Notes"_s);
    if (m_window->property("maximised").toBool()) {
        m_window->showMaximized(); // show() would make it smaller.
    } else {
        m_window->show();
    }
    m_window->raise();
    m_window->requestActivate();
}

void Notes::show(const QString& file, const QString& activationToken) {
    if (!createWindow()) {
        return;
    }
    useFolder();
    if (!m_loaded) {
        load();
    }
    if (!file.isEmpty()) {
        open(file);
    } else if (m_tabs.all().size() == 1 && m_tabs.current().isNew() && !m_unsaved) {
        // The note from last time, or the newest.
        const QString last = QSettings().value(kLastKey).toString();
        const QList<core::Note>& all = notes();
        if (std::ranges::find(all, last, &core::Note::file) != all.end()) {
            open(last);
        } else if (!all.isEmpty()) {
            open(QString(all.constFirst().file)); // The list may change while it opens.
        }
    }
    watch();
    raise(activationToken);
    filesChanged(); // What happened while the window was hidden.
}

void Notes::showPath(const QString& path, const QString& activationToken) {
    if (!preferences::extensionOn(u"notes"_s)) {
        launch::notify(tr("Notes are off"),
                       tr("Turn on Notes in Daylayer's settings to open files with it."));
        return;
    }
    if (!createWindow()) {
        return;
    }
    useFolder();
    if (!m_loaded) {
        load();
    }
    raise(activationToken);
    filesChanged();
    openPath(path);
}

void Notes::showAgain() {
    if (!m_window.isNull()) {
        m_window->hide();
        QTimer::singleShot(0, this, [this] { raise({}); });
    }
}

void Notes::hide() {
    if (!m_window.isNull()) {
        m_window->hide();
    }
}

const QList<core::Note>& Notes::notes() {
    if (m_notesOf != m_revision) {
        m_notes = m_store.notes();
        m_notesOf = m_revision;
    }
    return m_notes;
}

void Notes::touch() {
    ++m_revision;
    emit changed();
}

QString Notes::title() const {
    const core::NoteTab& tab = m_tabs.current();
    if (!tab.path.isEmpty()) {
        return QFileInfo(tab.path).fileName();
    }
    if (!tab.file.isEmpty() && !core::isMarkdown(tab.file)) {
        return QFileInfo(tab.file).fileName();
    }
    const QString whole =
        tab.ending == u"md" || !tab.file.isEmpty() ? core::noteTitle(m_text) : QString();
    return whole.sliced(core::noteIcon(whole).size()).trimmed();
}

QString Notes::icon() const {
    const core::NoteTab& tab = m_tabs.current();
    const bool markdown = tab.path.isEmpty() &&
                          (tab.file.isEmpty() ? tab.ending == u"md" : core::isMarkdown(tab.file));
    return markdown ? core::noteIcon(core::noteTitle(m_text)) : QString();
}

QString Notes::lastChange() const {
    const core::NoteTab& tab = m_tabs.current();
    const QFileInfo info(tab.path.isEmpty() ? m_store.path(tab.file) : tab.path);
    return tab.isNew() || !info.exists()
               ? QString()
               : QLocale().toString(info.lastModified(), QLocale::ShortFormat);
}

bool Notes::pinned() const {
    return !file().isEmpty() && m_pins.contains(file());
}

QVariantMap Notes::look() const {
    const core::NoteTab& tab = m_tabs.current();
    QVariantMap look{{u"view"_s, tab.view},
                     {u"font"_s, u"default"_s},
                     {u"small"_s, false},
                     {u"wide"_s, false},
                     {u"locked"_s, false}};
    look.insert(m_looks.value(tab.path.isEmpty() ? tab.file : tab.path).toMap());
    return look;
}

bool Notes::locked() const {
    return m_inexact || look().value(u"locked"_s).toBool();
}

void Notes::ask(const QString& title, const QString& text, const QList<Choice>& choices,
                const Answer& answer, const std::optional<QString>& input) {
    QVariantList list;
    for (const Choice& choice : choices) {
        list.append(QVariantMap{
            {u"id"_s, choice.id}, {u"title"_s, choice.title}, {u"danger"_s, choice.danger}});
    }
    m_question = {{u"title"_s, title}, {u"text"_s, text}, {u"choices"_s, list}};
    if (input) {
        m_question[u"input"_s] = *input;
    }
    m_answer = answer;
    emit questionChanged();
}

void Notes::dropQuestion() {
    m_answer = {};
    if (!m_question.isEmpty()) {
        m_question.clear();
        emit questionChanged();
    }
}

void Notes::answer(const QString& id, const QString& input) {
    const Answer answered = std::exchange(m_answer, {});
    dropQuestion(); // The answer may ask the next one.
    if (answered && !id.isEmpty()) {
        answered(id, input);
    }
}

void Notes::edited() {
    if (m_loading || !m_loaded || m_inexact) {
        return;
    }
    const QString text = m_view.text();
    if (text == m_text) {
        return; // Only the styling changed.
    }
    const bool first = !m_unsaved;
    m_text = text;
    m_unsaved = true;
    m_view.typed();
    if (!m_save.isActive()) {
        m_save.start(kSaveDelay);
    }
    if (first && !outsidePath().isEmpty()) {
        emit changed(); // The dot in the tab.
    }
}

bool Notes::flush() {
    core::NoteTab& tab = m_tabs.current();
    if (!m_unsaved || !tab.path.isEmpty()) {
        return true;
    }
    if (tab.file.isEmpty() && m_text.trimmed().isEmpty()) {
        m_unsaved = false; // Nothing was written.
        dropDraft();
        return true;
    }
    // Half of a sign, as a program can paste it, cannot be written.
    const QString text = m_text.isValidUtf16() ? m_text : QString::fromUtf8(m_text.toUtf8());
    const core::NoteStore::Saved saved =
        m_store.save(tab.file, text, m_base, tab.folder, tab.ending);
    if (!saved.ok) {
        const bool kept = keepDraft();
        QString problem = tr("Not saved: could not write to %1.").arg(m_store.folder());
        if (saved.tooLarge) {
            problem = tr("Not saved: a note can have 4 MB at most. Make it shorter, or put a "
                         "part of it into another note.");
        } else if (kept) {
            problem = tr("Not saved: could not write to %1. Your text is kept until that works.")
                          .arg(m_store.folder());
        }
        setMessage(problem, true);
        if (m_window.isNull() || !m_window->isVisible()) {
            launch::notify(tr("Note not saved"), problem);
        }
        m_save.start(kSaveAgain);
        return false;
    }
    m_save.stop();
    m_unsaved = false;
    m_base = text;
    dropDraft();
    if (tab.file.isEmpty()) {
        tab.file = saved.file;
        if (!tab.view.isEmpty()) {
            setLookOf(tab.file, u"view"_s, tab.view);
        }
        visit(tab.file);
        remember();
    }
    m_disk.raw = core::withLineEnds(m_disk.raw, text);
    if (!core::encodeText(m_disk.raw, m_disk.encoding)) {
        m_disk.encoding = core::TextEncoding::Utf8;
    }
    setMessage(saved.conflict.isEmpty()
                   ? QString()
                   : tr("Another program changed this note. Its version is in “%1”.")
                         .arg(core::fileBase(saved.conflict)));
    touch();
    watch();
    return true;
}

// Before another tab takes its place or the window goes: saves, and names a new page. False when
// the text can be kept nowhere.
bool Notes::leave() {
    if (!m_loaded) {
        return true;
    }
    if (outsidePath().isEmpty()) {
        if (!flush() && m_tabs.current().draft.isEmpty()) {
            return false;
        }
    } else if (!autoSave()) {
        return false;
    }
    const QString name = QFileInfo(file()).fileName();
    if (!m_unsaved && (name.startsWith(u"Note ") || name.startsWith(u"New page"))) {
        const QList<core::Note> before = notes();
        const QString now = m_store.settleName(file(), core::noteTitle(m_text));
        if (now != file()) {
            follow(file(), now, before);
        }
    }
    remember();
    return true;
}

// Which tabs are open, for the next start. No text is in it.
void Notes::remember() {
    core::NoteTab& tab = m_tabs.current();
    if (m_loaded) {
        tab.cursor = m_view.position();
        tab.folds = m_view.folds();
    }
    QSettings().setValue(kTabsKey, m_tabs.toJson());
}

// Shows the current tab's file, or its draft when it has one.
void Notes::load(int cursor) {
    constexpr qint64 kLargest = qint64{4} << 20;
    dropQuestion();
    setMessage({});
    m_save.stop();
    m_refused.clear();
    core::NoteTab& tab = m_tabs.current();
    const QString where = tab.path.isEmpty() ? m_store.path(tab.file) : tab.path;
    const std::optional<core::TextFile> disk =
        tab.isNew() ? std::nullopt : core::readTextFile(where, kLargest);
    const std::optional<core::TextFile> draft =
        tab.draft.isEmpty() ? std::nullopt
                            : core::readTextFile(draftPath(tab.draft), kLargestDraft);
    const QString unread = !tab.draft.isEmpty() && !draft && QFileInfo::exists(draftPath(tab.draft))
                               ? draftPath(tab.draft)
                               : QString();
    const bool lost = !tab.isNew() && !disk && !draft;
    if (lost) { // Never an editor over a file that could not be read.
        tab = core::NoteTab();
    }
    m_disk = disk.value_or(core::TextFile());
    m_base = m_disk.text;
    const QString hash = tab.isNew() ? QString() : fileHash(where);
    if (!draft) {
        tab.draft.clear();
        tab.hash = hash;
    } else if (tab.path.isEmpty() && tab.hash != hash) {
        m_base.clear(); // Changed since: saving keeps both.
    }
    m_unsaved = draft.has_value();
    showText(draft ? draft->text : m_base, cursor < 0 ? tab.cursor : cursor);
    m_view.setFolds(tab.folds);
    if (!unread.isEmpty()) {
        setMessage(tr("Your unsaved changes could not be read. They are still in %1.").arg(unread),
                   true);
    } else if (lost) {
        setMessage(tr("This file is gone or cannot be read any more."));
    } else if (m_unsaved) {
        m_save.start(kSaveDelay); // Perhaps it can be saved now.
    }
    watch();
    describe();
}

void Notes::showText(const QString& text, int cursor) {
    m_text = text;
    m_inexact = false;
    if (m_window.isNull()) {
        return;
    }
    m_loading = true;
    emit loaded(text, cursor);
    m_loading = false;
    m_loaded = true;
    m_inexact = m_view.text() != text;
    useKind();
    if (m_inexact) {
        setMessage(tr("This text has characters that cannot be edited here. It can only be read."),
                   true);
    }
}

void Notes::useKind() {
    const core::NoteTab& tab = m_tabs.current();
    QString name = tab.path.isEmpty() ? tab.file : tab.path;
    const QString where = tab.path.isEmpty() ? m_store.path(tab.file) : tab.path;
    name = name.isEmpty() ? u"new."_s + tab.ending : name;
    const QString folder = tab.isNew() ? m_store.folder() : QFileInfo(where).path();
    m_kind = core::noteKind(name, m_text, look().value(u"view"_s).toString());
    m_view.setKind(m_kind, name, folder, tab.path.isEmpty() ? m_store.folder() : folder);
    m_view.setLocked(locked());
}

QString Notes::language() const {
    const core::NoteTab& tab = m_tabs.current();
    const QString file = tab.path.isEmpty() ? tab.file : tab.path;
    const core::CodeLanguage* language =
        core::languageOf(tab.isNew() ? u"new."_s + tab.ending : file);
    return language == nullptr ? QString() : QString(language->name);
}

void Notes::open(const QString& file, bool newTab) {
    const core::NoteTab& now = m_tabs.current();
    if (file.isEmpty() || (m_loaded && now.path.isEmpty() && file == now.file) || !leave()) {
        return; // Text that is nowhere stays on the screen, with the message.
    }
    core::NoteTab wanted;
    wanted.file = file;
    if (const qsizetype at = m_tabs.find(wanted); at >= 0) {
        m_tabs.choose(at);
    } else if (!m_store.read(file)) {
        setMessage(tr("This note cannot be read."));
        return;
    } else if ((newTab && !now.isNew()) || !now.path.isEmpty() || !now.draft.isEmpty()) {
        m_tabs.add(wanted);
    } else {
        m_tabs.current() = wanted;
    }
    visit(file);
    load();
    afterTabs();
}

void Notes::openPinned(int number) {
    if (number >= 1 && number <= m_pins.size()) {
        const QString file = m_pins.at(number - 1);
        open(file);
    }
}

QString Notes::today() {
    useFolder();
    const QDate date = QDate::currentDate();
    QString file = date.toString(Qt::ISODate) + u".md"_s;
    if (QFileInfo::exists(m_store.path(file))) {
        return file;
    }
    const QString text = u"# "_s + QLocale().toString(date, QLocale::LongFormat) + u"\n\n"_s;
    return m_store.save(file, text, {}).ok ? file : QString();
}

void Notes::openToday() {
    const QString file = today();
    if (file.isEmpty()) {
        setMessage(tr("Could not write to %1.").arg(m_store.folder()));
        return;
    }
    touch();
    open(file);
}

void Notes::visit(const QString& file) {
    if (m_visited.value(m_at) == file) {
        return;
    }
    m_visited = m_visited.first(m_at + 1);
    m_visited.append(file);
    m_at = m_visited.size() - 1;
}

void Notes::step(int by) {
    if (!leave()) { // May add the note to m_visited, or rename it there.
        return;
    }
    // Back from a new note without text, or another file, is the note before it.
    const qsizetype to = m_at + (file().isEmpty() && by < 0 ? 0 : by);
    if (to < 0 || to >= m_visited.size()) {
        return;
    }
    const QString file = m_visited.at(to);
    if (m_store.read(file)) {
        m_at = to; // So that open() does not cut off what comes after.
        open(file);
    } else {
        m_visited.removeAt(to); // Deleted or moved since.
        m_at -= by < 0 ? 1 : 0;
        emit changed();
    }
}

void Notes::togglePin(const QString& file) {
    constexpr qsizetype kMostPins = 9; // Ctrl+1 to Ctrl+9.
    if (file.isEmpty()) {
        return;
    }
    setMessage({});
    if (m_pins.removeAll(file) == 0) {
        // Pins of notes that are gone make room.
        m_pins.removeIf(
            [this](const QString& pin) { return !QFileInfo::exists(m_store.path(pin)); });
        if (m_pins.size() >= kMostPins) {
            setMessage(tr("Nine notes are pinned already. Unpin one first."));
            return;
        }
        m_pins.append(file);
    }
    QSettings().setValue(kPinsKey, m_pins);
    touch();
}

// `key` of how a file is shown; a default is not kept.
void Notes::setLookOf(const QString& file, const QString& key, const QVariant& value) {
    QVariantMap look = m_looks.value(file).toMap();
    if (!value.isValid() || value == QVariant(false) || value.toString().isEmpty() ||
        value == QVariant(u"default"_s)) {
        look.remove(key);
    } else {
        look.insert(key, value);
    }
    if (look.isEmpty()) {
        m_looks.remove(file);
    } else {
        m_looks.insert(file, look);
    }
    QSettings().setValue(kLooksKey, m_looks);
}

void Notes::setLook(const QString& key, const QVariant& value) {
    core::NoteTab& tab = m_tabs.current();
    if (!flush()) {
        return;
    }
    if (tab.isNew()) {
        if (key != u"view") {
            setMessage(tr("Write something first."));
            return;
        }
        tab.view = value.toString();
    } else {
        setLookOf(tab.path.isEmpty() ? tab.file : tab.path, key, value);
    }
    useKind();
    describe();
}

// A file has another name now: everything that remembers it follows.
void Notes::movedFile(const QString& from, const QString& to) {
    std::ranges::replace(m_visited, from, to);
    std::ranges::replace(m_pins, from, to);
    std::ranges::replace(m_open, core::pageStem(from), core::pageStem(to));
    m_tabs.renamed(from, to);
    if (const QVariant look = m_looks.take(from); look.isValid()) {
        m_looks.insert(to, look);
    }
    QSettings settings;
    settings.setValue(kPinsKey, m_pins);
    settings.setValue(kOpenKey, m_open);
    settings.setValue(kLooksKey, m_looks);
    emit fileMoved(from, to);
}

void Notes::toggleInside(const QString& stem) {
    if (m_open.removeAll(stem) == 0) {
        m_open.append(stem);
    }
    QSettings().setValue(kOpenKey, m_open);
    emit changed();
}

QList<Notes::Found> Notes::search(const QString& query) {
    useFolder();
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    QList<Found> result;
    for (core::Note& note : m_store.notes()) {
        if (!hasEvery(terms, note.text + u'\n' + note.file)) {
            continue;
        }
        const auto pin = static_cast<int>(m_pins.indexOf(note.file)) + 1;
        const QString excerpt = excerptOf(note, terms);
        if (note.title.isEmpty()) {
            note.title = tr("Empty note");
        }
        result.append({.note = note, .excerpt = excerpt, .pin = pin});
    }
    std::ranges::stable_sort(result, {}, [&terms](const Found& found) {
        constexpr int kMostPins = 9;
        const int unpinned = kMostPins + (hasEvery(terms, found.note.title) ? 1 : 2);
        return found.pin > 0 ? found.pin : unpinned;
    });
    return result;
}

QVariantList Notes::find(const QString& query) {
    const QDateTime now = QDateTime::currentDateTime();
    QVariantList result;
    for (const Found& found : search(query)) {
        result.append(QVariantMap{{u"file"_s, found.note.file},
                                  {u"title"_s, found.note.title},
                                  {u"excerpt"_s, found.excerpt},
                                  {u"details"_s, agoText(found.note.modified, now)},
                                  {u"pin"_s, found.pin}});
    }
    return result;
}

QString Notes::append(const QString& file, const QString& text) {
    useFolder();
    if (!flush()) {
        return tr("Could not write to %1.").arg(m_store.folder());
    }
    if (!file.isEmpty() && !core::isMarkdown(file) && core::noteEnding(file) != u"txt") {
        return tr("Text can only be added to a page or a text file."); // It would break the code.
    }
    const std::optional<QString> old = file.isEmpty() ? QString() : m_store.read(file);
    if (!old) {
        return tr("This note cannot be read.");
    }
    QString joined = *old;
    while (!joined.isEmpty() && !joined.endsWith(u"\n\n")) {
        joined += u'\n';
    }
    joined += text.trimmed() + u'\n';
    if (!file.isEmpty()) {
        return replaceText(file, *old, joined);
    }
    const core::NoteStore::Saved saved = m_store.save(file, joined, *old);
    if (!saved.ok) {
        return tr("Could not write to %1.").arg(m_store.folder());
    }
    (void)m_store.settleName(saved.file, core::noteTitle(joined));
    touch();
    return {};
}

QString Notes::replaceText(const QString& file, const QString& old, const QString& text) {
    if (!m_store.save(file, text, old).ok) {
        return tr("Could not write to %1.").arg(m_store.folder());
    }
    if (m_loaded && file == this->file()) {
        load(m_view.position());
    }
    touch();
    return {};
}

std::optional<QString> Notes::textOf(const QString& title) {
    useFolder();
    return flush() ? m_store.read(title + u".md") : std::nullopt;
}

QString Notes::addLine(const QString& title, const QString& line) {
    useFolder();
    if (!flush()) {
        return tr("Could not write to %1.").arg(m_store.folder());
    }
    const QString file = title + u".md";
    if (!QFileInfo::exists(m_store.path(file))) {
        const QString made = m_store.add(title, u"# "_s + title + u"\n\n"_s + line + u'\n', {});
        touch();
        return made.isEmpty() ? tr("Could not write to %1.").arg(m_store.folder()) : QString();
    }
    const std::optional<QString> old = m_store.read(file);
    if (!old) {
        return tr("This note cannot be read.");
    }
    QString text = *old;
    if (!text.isEmpty() && !text.endsWith(u'\n')) {
        text += u'\n';
    }
    return replaceText(file, *old, text + line + u'\n');
}

QString Notes::finishTask(const QString& title, const QString& task) {
    const std::optional<QString> old = textOf(title);
    return old ? replaceText(title + u".md", *old, core::withTaskDone(*old, task))
               : tr("This note cannot be read.");
}

void Notes::describe() {
    // The pictures that have a line of their own are in the text already.
    QStringList lines = m_text.split(u'\n');
    if (m_view.showsPictures()) {
        lines.removeIf([](const QString& line) { return !core::notePicture(line).isEmpty(); });
    }
    const core::NoteTab& tab = m_tabs.current();
    const QString where = tab.path.isEmpty() ? m_store.path(tab.file) : tab.path;
    const QString folder = tab.isNew() ? m_store.folder() : QFileInfo(where).path();
    const bool markdown = m_kind == core::NoteKind::Page || m_kind == core::NoteKind::Tasks ||
                          m_kind == core::NoteKind::Markdown;
    m_pageFiles.clear();
    const QStringList found = markdown
                                  ? core::noteFiles(lines.join(u'\n'), folder,
                                                    tab.path.isEmpty() ? m_store.folder() : folder)
                                  : QStringList();
    for (const QString& path : found) {
        m_pageFiles.append(path);
    }
    emit changed();
}

// Saving replaces the file, which ends watching it, so this is called again after each save.
void Notes::watch() {
    QSet<QString> wanted;
    if (QFileInfo::exists(m_store.folder())) {
        wanted.insert(m_store.folder());
    }
    const QList<core::Note>& all = notes();
    for (const core::Note& note : all) {
        if (wanted.size() < kMostWatched) {
            wanted.insert(QFileInfo(m_store.path(note.file)).path());
        }
    }
    const core::NoteTab& tab = m_tabs.current();
    const QString open = tab.path.isEmpty() ? m_store.path(tab.file) : tab.path;
    if (!tab.isNew() && QFileInfo::exists(open)) {
        wanted.insert(open);
    }
    const QStringList before = m_watcher.directories() + m_watcher.files();
    const QSet<QString> watched(before.begin(), before.end());
    const QSet<QString> gone = watched - wanted;
    const QSet<QString> added = wanted - watched;
    if (!gone.isEmpty()) {
        m_watcher.removePaths(QStringList(gone.begin(), gone.end()));
    }
    if (!added.isEmpty()) {
        m_watcher.addPaths(QStringList(added.begin(), added.end()));
    }
}

void Notes::filesChanged() {
    if (!m_loaded) {
        return;
    }
    touch(); // First: watch() goes by the notes that are there now.
    core::NoteTab& tab = m_tabs.current();
    if (!tab.path.isEmpty()) {
        outsideChanged();
    } else if (!tab.file.isEmpty() && !m_unsaved) {
        // With text that is not saved yet, flush() compares and keeps both.
        const std::optional<QString> now = m_store.read(tab.file);
        if (now && *now != m_base) {
            load(m_view.position());
            setMessage(tr("Another program changed this note. This is how it is now."));
        } else if (!now && !QFileInfo::exists(m_store.path(tab.file))) {
            tab.ending = core::noteEnding(tab.file);
            tab.folder = core::pageFolder(tab.file);
            tab.file.clear();
            m_base.clear();
            setMessage(tr("This note's file is gone. Type here to save it again."), true);
        }
    }
    watch();
    emit changed();
}

void Notes::setMessage(const QString& message, bool stays) {
    m_messageEnd.stop();
    if (!message.isEmpty() && !stays) {
        m_messageEnd.start();
    }
    if (message != m_message) {
        m_message = message;
        emit messageChanged();
    }
}

} // namespace daylayer::app
