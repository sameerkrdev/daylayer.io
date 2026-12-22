// SPDX-License-Identifier: GPL-3.0-or-later
#include "notes.h"

#include "core/notes/note_text.h"
#include "launcher/clipboard_history.h"
#include "launcher/companion.h"
#include "launcher/launch.h"
#include "note_highlighter.h"
#include "platform/linux/portal.h"
#include "preferences.h"

#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QCoreApplication>
#include <QDate>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QLocale>
#include <QMimeData>
#include <QPainter>
#include <QPalette>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QtMath>

#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kSaveDelay = 1s;
constexpr auto kSaveAgain = 5s; // After a failure.
constexpr auto kSettle = 300ms;
constexpr auto kMessageTime = 6s;
constexpr qsizetype kMostPins = 9; // Ctrl+1 to Ctrl+9.

const QString kPinsKey = u"notes/pinned"_s;
const QString kLastKey = u"notes/last"_s;

// The document's text. toPlainText() would turn no-break spaces into spaces.
QString textOf(const QTextDocument& document) {
    return document.toRawText()
        .replace(QChar::ParagraphSeparator, u'\n')
        .replace(QChar::LineSeparator, u'\n');
}

QString pictureLink(const QUrl& file) {
    QString name = QFileInfo(file.toLocalFile()).completeBaseName();
    name.remove(u'[').remove(u']');
    QString link = file.toString(QUrl::FullyEncoded);
    link.replace(u'(', u"%28"_s).replace(u')', u"%29"_s);
    return u"![%1](%2)"_s.arg(name, link);
}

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

Notes::Notes(QQmlEngine& engine, Companion& companion, QObject* parent)
    : QObject(parent), m_engine(engine), m_companion(companion),
      m_pins(QSettings().value(kPinsKey).toStringList()) {
    m_save.setSingleShot(true);
    connect(&m_save, &QTimer::timeout, this, [this] {
        flush();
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
    connect(qApp, &QCoreApplication::aboutToQuit, this, &Notes::leave);
}

Notes::~Notes() {
    flush();
}

void Notes::run(const QString& command, const QString& activationToken) {
    if (!preferences::extensionOn(u"notes"_s)) {
        return;
    }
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
                         : chosen;
    // Text that could not be saved keeps its folder.
    if (folder == m_store.folder() || !flush()) {
        return;
    }
    m_store.setFolder(folder);
    m_visited.clear();
    m_at = -1;
    load({}, {});
}

void Notes::show(const QString& file, const QString& activationToken) {
    if (!createWindow()) {
        return;
    }
    useFolder();
    if (!file.isEmpty()) {
        open(file);
    } else if (m_file.isEmpty() && !m_unsaved) {
        // The note from last time, or the newest.
        const QString last = QSettings().value(kLastKey).toString();
        const QList<core::Note> notes = m_store.notes();
        if (std::ranges::find(notes, last, &core::Note::file) != notes.end()) {
            open(last);
        } else if (!notes.isEmpty()) {
            open(notes.first().file);
        }
    }
    watch();
    if (!activationToken.isEmpty()) {
        // Qt's Wayland plugin consumes and clears this variable in requestActivate().
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    m_raise = m_raise || !m_window->isVisible();
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
    filesChanged(); // What happened while the window was hidden.
}

void Notes::hide() {
    if (!m_window.isNull()) {
        m_window->hide();
    }
}

QString Notes::title() const {
    return core::noteTitle(m_text);
}

bool Notes::pinned() const {
    return !m_file.isEmpty() && m_pins.contains(m_file);
}

void Notes::attach(QQuickTextDocument* document) {
    m_document = document->textDocument();
    m_highlighter = new NoteHighlighter(m_document);
}

void Notes::setStyle(const QColor& faint, const QColor& accent, const QColor& fill, qreal size) {
    if (!m_highlighter.isNull()) {
        m_highlighter->setStyle({.faint = faint, .accent = accent, .fill = fill, .size = size});
    }
}

void Notes::edited() {
    if (m_loading || m_document.isNull()) {
        return;
    }
    const QString text = textOf(*m_document);
    if (text == m_text) {
        return; // Only the styling changed.
    }
    m_text = text;
    m_unsaved = true;
    if (!m_save.isActive()) {
        m_save.start(kSaveDelay);
    }
}

bool Notes::flush() {
    if (!m_unsaved) {
        return true;
    }
    if (m_file.isEmpty() && m_text.trimmed().isEmpty()) {
        m_unsaved = false; // Nothing was written.
        return true;
    }
    const core::NoteStore::Saved saved = m_store.save(m_file, m_text, m_base);
    if (!saved.ok) {
        const QString problem = tr("Not saved: could not write to %1.").arg(m_store.folder());
        setMessage(problem, true);
        if (m_window.isNull() || !m_window->isVisible()) {
            launch::notify(tr("Note not saved"), problem);
        }
        m_save.start(kSaveAgain);
        return false;
    }
    m_save.stop();
    m_unsaved = false;
    m_base = m_text;
    if (m_file.isEmpty()) {
        m_file = saved.file;
        visit(m_file);
    }
    setMessage(saved.conflict.isEmpty()
                   ? QString()
                   : tr("Another program changed this note. Its version is in “%1”.")
                         .arg(QFileInfo(saved.conflict).completeBaseName()));
    watch();
    ++m_revision;
    emit changed();
    return true;
}

// Before another note takes its place or the window goes: saves, and names a new note.
void Notes::leave() {
    if (!flush() || m_file.isEmpty()) {
        return;
    }
    const QString name = m_store.settleName(m_file, title());
    if (name != m_file) {
        renamed(m_file, name);
        m_file = name;
    }
    QSettings().setValue(kLastKey, m_file);
}

void Notes::renamed(const QString& from, const QString& to) {
    std::ranges::replace(m_visited, from, to);
    if (const qsizetype pin = m_pins.indexOf(from); pin >= 0) {
        m_pins[pin] = to;
        QSettings().setValue(kPinsKey, m_pins);
    }
}

void Notes::load(const QString& file, const QString& text, bool keepCursor) {
    setMessage({});
    m_file = file;
    m_base = text;
    m_text = text;
    m_unsaved = false;
    m_save.stop();
    m_loading = true;
    emit loaded(text, keepCursor);
    m_loading = false;
    if (!m_document.isNull()) {
        m_text = textOf(*m_document); // With the line ends of the editor.
    }
    watch();
    describe();
}

void Notes::open(const QString& file) {
    if (file == m_file) {
        return;
    }
    leave();
    if (m_unsaved) {
        return; // Not saved: it stays on the screen, with the message.
    }
    const std::optional<QString> text = m_store.read(file);
    if (!text) {
        setMessage(tr("This note cannot be read."));
        return;
    }
    visit(file);
    load(file, *text);
}

void Notes::openPinned(int number) {
    if (number >= 1 && number <= m_pins.size()) {
        open(m_pins.at(number - 1));
    }
}

void Notes::create() {
    leave();
    if (!m_unsaved) {
        load({}, {});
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
    leave(); // May add the note to m_visited, or rename it there.
    // Back from a new note without text is the note before it.
    const qsizetype to = m_at + (m_file.isEmpty() && by < 0 ? 0 : by);
    if (m_unsaved || to < 0 || to >= m_visited.size()) {
        return;
    }
    if (const std::optional<QString> text = m_store.read(m_visited.at(to))) {
        m_at = to;
        load(m_visited.at(to), *text);
    } else {
        m_visited.removeAt(to); // Deleted or moved since.
        m_at -= by < 0 ? 1 : 0;
        emit changed();
    }
}

void Notes::togglePin(const QString& file) {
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
    ++m_revision;
    emit changed();
}

void Notes::remove(const QString& file) {
    const bool open = file == m_file;
    if (open && file.isEmpty()) {
        return;
    }
    if (open && !flush()) {
        return;
    }
    if (!m_store.moveToTrash(file)) {
        setMessage(tr("Could not move the note to the trash."));
        return;
    }
    m_pins.removeAll(file);
    QSettings().setValue(kPinsKey, m_pins);
    for (qsizetype at = m_visited.size() - 1; at >= 0; --at) {
        if (m_visited.at(at) == file) {
            m_visited.removeAt(at);
            m_at -= at <= m_at ? 1 : 0;
        }
    }
    m_at = m_visited.isEmpty() ? -1 : std::max<qsizetype>(m_at, 0);
    if (open) {
        const QString before = m_visited.value(m_at);
        const std::optional<QString> text = before.isEmpty() ? std::nullopt : m_store.read(before);
        load(text ? before : QString(), text.value_or(QString()));
    }
    ++m_revision;
    emit changed();
    setMessage(tr("Moved to the trash."));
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
        const int unpinned =
            static_cast<int>(kMostPins) + (hasEvery(terms, found.note.title) ? 1 : 2);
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
    const std::optional<QString> old = file.isEmpty() ? QString() : m_store.read(file);
    if (!old) {
        return tr("This note cannot be read.");
    }
    QString joined = *old;
    while (!joined.isEmpty() && !joined.endsWith(u"\n\n")) {
        joined += u'\n';
    }
    joined += text.trimmed() + u'\n';
    const core::NoteStore::Saved saved = m_store.save(file, joined, *old);
    if (!saved.ok) {
        return tr("Could not write to %1.").arg(m_store.folder());
    }
    if (file.isEmpty()) {
        (void)m_store.settleName(saved.file, core::noteTitle(joined));
    } else if (file == m_file) {
        load(file, joined);
    }
    ++m_revision;
    emit changed();
    return {};
}

QPoint Notes::format(const QString& what, int start, int end) {
    if (m_document.isNull()) {
        return {-1, -1};
    }
    const QString text = textOf(*m_document);
    const std::optional<core::NoteEdit> edit = what == u"enter"
                                                   ? core::continueNote(text, start)
                                                   : core::formatNote(text, start, end, what);
    return apply(edit);
}

QPoint Notes::apply(const std::optional<core::NoteEdit>& edit) {
    if (!edit) {
        return {-1, -1};
    }
    QTextCursor cursor(m_document);
    cursor.setPosition(static_cast<int>(edit->from));
    cursor.setPosition(static_cast<int>(edit->from + edit->length), QTextCursor::KeepAnchor);
    cursor.insertText(edit->text);
    return {static_cast<int>(edit->selectionStart), static_cast<int>(edit->selectionEnd)};
}

QString Notes::contentAs(const QString& format) const {
    if (format == u"md") {
        return m_text;
    }
    if (format == u"txt") {
        return core::plainNote(m_text);
    }
    QTextDocument document;
    // HTML in the note is shown as text, not taken over.
    document.setMarkdown(m_text, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownNoHTML) |
                                     QTextDocument::MarkdownDialectGitHub);
    document.setMetaInformation(QTextDocument::DocumentTitle, title());
    return document.toHtml();
}

void Notes::copyAs(const QString& format) {
    const QString content = contentAs(format);
    if (format == u"html") {
        auto* data = new QMimeData; // The clipboard owns it.
        data->setHtml(content);
        data->setText(content);
        QGuiApplication::clipboard()->setMimeData(data);
    } else {
        QGuiApplication::clipboard()->setText(content);
    }
    setMessage(tr("Copied."));
}

void Notes::copySlide(int position) {
    constexpr int kWidth = 760;
    constexpr int kEdge = 60;
    constexpr int kScale = 2; // Sharp on any screen.
    constexpr int kMostHeight = 8000;
    constexpr int kText = 18; // Pixels.
    const QString text = core::noteSlide(m_text, position);
    if (text.isEmpty()) {
        setMessage(tr("There is nothing to copy here."));
        return;
    }
    QTextDocument document;
    QFont font = QGuiApplication::font();
    font.setPixelSize(kText);
    document.setDefaultFont(font);
    document.setBaseUrl(QUrl::fromLocalFile(path(m_file))); // Pictures beside the notes.
    // HTML is shown as text. The document loads local pictures only, nothing from the web.
    document.setMarkdown(text, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownNoHTML) |
                                   QTextDocument::MarkdownDialectGitHub);
    document.setTextWidth(kWidth);
    const int height = qCeil(document.size().height());
    if (height > kMostHeight) {
        setMessage(tr("That is too long for a picture. Set the parts apart with lines of ---."));
        return;
    }
    QImage image(QSize(kWidth + (2 * kEdge), height + (2 * kEdge)) * kScale, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(kScale, kScale);
    painter.translate(kEdge, kEdge);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, Qt::black); // The dark look's text is white.
    document.documentLayout()->draw(&painter, context);
    painter.end();
    QGuiApplication::clipboard()->setImage(image);
    setMessage(tr("Copied as a picture."));
}

void Notes::exportAs(const QString& format) {
    leave(); // Saves the note and names it.
    if (m_unsaved || m_file.isEmpty()) {
        return;
    }
    watch();
    const QDir downloads(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    const QString name = QFileInfo(m_file).completeBaseName();
    QString path = downloads.filePath(name + u'.' + format);
    for (int number = 2; QFileInfo::exists(path); ++number) {
        path = downloads.filePath(u"%1 %2.%3"_s.arg(name).arg(number).arg(format));
    }
    const QByteArray bytes = contentAs(format).toUtf8();
    QSaveFile file(path);
    const bool saved = downloads.mkpath(u"."_s) && file.open(QIODevice::WriteOnly) &&
                       file.write(bytes) == bytes.size() && file.commit();
    setMessage((saved ? tr("Saved %1") : tr("Could not write %1.")).arg(path));
}

int Notes::listItemAt(int position) const {
    return m_document.isNull()
               ? -1
               : static_cast<int>(core::noteItemStart(textOf(*m_document), position));
}

QPoint Notes::moveItem(int from, int to) {
    return m_document.isNull() ? QPoint(-1, -1)
                               : apply(core::moveNoteItem(textOf(*m_document), from, to));
}

QVariantList Notes::emoji(const QString& word) {
    constexpr qsizetype kMost = 8;
    if (m_emoji.isEmpty()) {
        QFile file(u":/daylayer/emoji.tsv"_s);
        if (file.open(QIODevice::ReadOnly)) {
            m_emoji = QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
        }
    }
    // Names that start with the word first, then any name or search word that does.
    QVariantList first;
    QVariantList others;
    const QString start = word.toLower();
    for (const QString& line : std::as_const(m_emoji)) {
        const QStringList fields = line.split(u'\t');
        if (fields.size() < 3 || fields.at(2) == u"symbol") {
            continue;
        }
        const QVariantMap one{{u"text"_s, fields.at(0)}, {u"name"_s, fields.at(1)}};
        if (fields.at(1).startsWith(start, Qt::CaseInsensitive)) {
            first.append(one);
        } else if ((u' ' + fields.at(1) + u' ' + fields.at(2))
                       .contains(u' ' + start, Qt::CaseInsensitive)) {
            others.append(one);
        }
        if (first.size() >= kMost) {
            break;
        }
    }
    first << others;
    return first.first(std::min(first.size(), kMost));
}

bool Notes::pastePicture() {
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    if (data == nullptr) {
        return false;
    }
    if (data->hasUrls()) {
        return addPictures(data->urls());
    }
    if (!data->hasImage() || data->hasText()) {
        return false; // Office programs add a picture of the text they copy.
    }
    const auto picture = qvariant_cast<QImage>(data->imageData());
    const QString name = u"picture-"_s +
                         QDateTime::currentDateTime().toString(u"yyyy-MM-dd-HHmmss-zzz"_s) +
                         u".png"_s;
    const QString folder = m_store.folder() + u"/pictures"_s;
    if (picture.isNull() || !QDir().mkpath(folder) || !picture.save(folder + u'/' + name)) {
        setMessage(tr("Could not write to %1.").arg(folder));
        return true;
    }
    emit insertWanted(u"![%1](pictures/%2)"_s.arg(tr("Picture"), name));
    return true;
}

bool Notes::addPictures(const QList<QUrl>& urls) {
    static const QStringList kinds{u"png"_s, u"jpg"_s, u"jpeg"_s, u"gif"_s, u"webp"_s, u"bmp"_s};
    QStringList links;
    for (const QUrl& url : urls) {
        if (url.isLocalFile() && kinds.contains(QFileInfo(url.toLocalFile()).suffix().toLower())) {
            links << pictureLink(url);
        }
    }
    if (links.isEmpty()) {
        return false;
    }
    emit insertWanted(links.join(u'\n'));
    return true;
}

QList<core::NoteStore::Deleted> Notes::deleted() {
    useFolder();
    return m_store.deleted();
}

QString Notes::restore(const core::NoteStore::Deleted& note) {
    const QString file = m_store.restore(note);
    if (file.isEmpty()) {
        return tr("Could not put the note back.");
    }
    show(file);
    return {};
}

void Notes::choosePicture() {
    platform::chooseFile(
        this, tr("Add a picture"), false,
        [this](const QUrl& url) { emit insertWanted(pictureLink(url)); },
        [this] {
            if (!m_window.isNull()) {
                m_window->requestActivate();
            }
        });
}

void Notes::openLink(int position) {
    if (m_document.isNull()) {
        return;
    }
    const QTextBlock block = m_document->findBlock(position);
    const QString link = core::noteLink(block.text(), position - block.position());
    if (!link.isEmpty()) {
        setMessage(launch::open(QUrl(link)));
    }
}

void Notes::openFile(const QUrl& url) {
    if (m_images.contains(url)) {
        setMessage(launch::open(url));
    }
}

void Notes::showInFolder() {
    if (flush() && !m_file.isEmpty()) {
        setMessage(launch::showInFolder(m_store.path(m_file)));
    }
}

void Notes::describe() {
    m_words = core::countWords(m_text);
    m_characters = core::countCharacters(m_text);
    m_images.clear();
    for (const QString& image : core::noteImages(m_text, m_store.folder())) {
        m_images.append(QUrl::fromLocalFile(image));
    }
    emit changed();
}

// Saving replaces the file, which ends watching it, so this is called again after each save.
void Notes::watch() {
    if (!m_watcher.directories().contains(m_store.folder())) {
        if (!m_watcher.directories().isEmpty()) {
            m_watcher.removePaths(m_watcher.directories());
        }
        if (QFileInfo::exists(m_store.folder())) {
            m_watcher.addPath(m_store.folder());
        }
    }
    const QString open = m_file.isEmpty() ? QString() : m_store.path(m_file);
    QStringList others = m_watcher.files();
    others.removeAll(open);
    if (!others.isEmpty()) {
        m_watcher.removePaths(others);
    }
    if (!open.isEmpty() && QFileInfo::exists(open)) {
        m_watcher.addPath(open); // Does nothing when it is watched already.
    }
}

void Notes::filesChanged() {
    // With text that is not saved yet, flush() compares and keeps both.
    if (!m_file.isEmpty() && !m_unsaved) {
        const std::optional<QString> now = m_store.read(m_file);
        if (now && *now != m_base) {
            load(m_file, *now, true);
            setMessage(tr("Another program changed this note. This is how it is now."));
        } else if (!now && !QFileInfo::exists(m_store.path(m_file))) {
            m_file.clear();
            m_base.clear();
            setMessage(tr("This note's file is gone. Type here to save it again."), true);
        }
    }
    watch();
    ++m_revision;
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
