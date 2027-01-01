// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's bigger tools: working on files, asking an AI, focus time, things to do.
#include "core/answers/answers.h"
#include "core/files/file_search.h"
#include "core/notes/note_text.h"
#include "core/palette/leftovers.h"
#include "core/palette/reminder.h"
#include "launch.h"
#include "launcher.h"
#include "media/media.h"
#include "output_files.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "preview.h"
#include "saved_pictures.h"
#include "sources.h"
#include "use_in.h"
#include "web.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QLocale>
#include <QMimeData>
#include <QMimeDatabase>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <memory>
#include <tuple>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

QString nameOf(const QString& path) {
    return QFileInfo(path).fileName();
}

bool isOf(const QString& path, const QString& type) {
    return QMimeDatabase().mimeTypeForFile(path).inherits(type);
}

bool isKind(const QString& path, const QString& kind) {
    return QMimeDatabase().mimeTypeForFile(path).name().startsWith(kind + u'/');
}

PaletteItem row(const QString& title, const QString& icon, const std::function<QString()>& run,
                After after = After::Hide) {
    return item({}, title, u"icon:"_s + icon,
                {{.title = sources::tr("Run"), .icon = u"play"_s, .run = run, .after = after}});
}

// A copy of the picture beside it: in another format, or smaller if `longest` is not 0.
QString convertImage(const QString& path, const QString& ending, int longest) {
    QImageReader reader(path);
    reader.setAutoTransform(true); // As the camera was held.
    QImage image = reader.read();
    if (image.isNull()) {
        return sources::tr("Could not read the picture.");
    }
    if (longest > 0 && std::max(image.width(), image.height()) > longest) {
        image = image.scaled(longest, longest, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    const QString target = freePathBeside(path, ending);
    if (!image.save(target)) {
        return sources::tr("Could not write %1.").arg(target);
    }
    launch::notify(sources::tr("Picture saved"), target);
    return {};
}

} // namespace

void Launcher::showText(const QString& title, const QString& text, const QString& details) {
    emit m_model.presented(preview::fullText(title, text, details));
}

void Launcher::pickFolder(const QString& title,
                          const std::function<QString(const QString&)>& next) {
    const auto choose = [this, next](const QString& folder) {
        PaletteItem choice = sources::file(folder, true);
        choice.actions = {{.title = tr("Choose"),
                           .icon = u"check"_s,
                           .run =
                               [this, next, folder] {
                                   m_model.popPage();
                                   return next(folder);
                               },
                           .after = After::Stay}};
        return choice;
    };
    const auto items = [this, choose](const QString& query) {
        QList<PaletteItem> result;
        if (query.startsWith(u'/') || query.startsWith(u"~/")) {
            const QList<PaletteItem> inside = sources::filesAt(query, m_browseHidden);
            for (const PaletteItem& entry : inside) {
                if (QFileInfo(entry.file).isDir()) {
                    result.append(choose(entry.file));
                }
            }
            return result;
        }
        for (const auto place : {QStandardPaths::DesktopLocation, QStandardPaths::DocumentsLocation,
                                 QStandardPaths::DownloadLocation, QStandardPaths::PicturesLocation,
                                 QStandardPaths::MoviesLocation, QStandardPaths::MusicLocation,
                                 QStandardPaths::HomeLocation}) {
            const QString folder = QStandardPaths::writableLocation(place);
            if (nameOf(folder).contains(query, Qt::CaseInsensitive) && QFileInfo(folder).isDir()) {
                result.append(choose(folder));
            }
        }
        if (!query.isEmpty()) {
            const QList<FileHit> hits = m_fileIndex.search(query);
            for (const FileHit& hit : hits) {
                if (hit.folder) {
                    result.append(choose(hit.path));
                }
            }
        }
        return result;
    };
    m_model.pushPage({.title = title,
                      .placeholder = tr("Type a folder's name, or a path such as ~/Documents"),
                      .items = items,
                      .filtered = false});
}

QString Launcher::transfer(const QStringList& paths, const QString& folder, bool move) {
    for (const QString& path : paths) {
        if (QFileInfo::exists(folder + u'/' + nameOf(path))) {
            return tr("%1 is already in that folder.").arg(nameOf(path));
        }
        if ((folder + u'/').startsWith(path + u'/')) {
            return tr("A folder cannot go into itself.");
        }
    }
    const QStringList how = move ? QStringList{u"mv"_s, u"--no-clobber"_s}
                                 : QStringList{u"cp"_s, u"--archive"_s, u"--no-clobber"_s};
    work(how + QStringList{u"--target-directory="_s + folder, u"--"_s} + paths, {},
         move ? tr("Moved to %1").arg(folder) : tr("Copied to %1").arg(folder));
    return tr("Started. A notification tells when it is done.");
}

// Runs a program that takes a while, and says when it is done.
void Launcher::work(const QStringList& command, const QString& directory, const QString& done) {
    constexpr std::chrono::hours kLimit{1};
    launch::run({.command = command, .input = {}, .directory = directory, .limit = kLimit}, this,
                [done](const QString& text, bool ok) {
                    constexpr qsizetype kShown = 300;
                    launch::notify(ok ? done : tr("It did not work"),
                                   ok ? QString() : text.right(kShown));
                });
}

QString Launcher::renameFile(const QString& path, const QString& name) {
    const QString target = QFileInfo(path).path() + u'/' + name;
    if (name.contains(u'/') || name == u"." || name == u"..") {
        return tr("A name cannot contain “/”.");
    }
    if (QFileInfo::exists(target)) {
        return tr("There is already a “%1”.").arg(name);
    }
    return QDir().rename(path, target) ? QString() : tr("Could not rename it.");
}

QList<PaletteItem> Launcher::oneFileTools(const QString& path) {
    const QFileInfo info(path);
    QList<PaletteItem> result;
    result << row(
        tr("Rename..."), u"pen"_s,
        [this, path] {
            ask(tr("Rename %1").arg(nameOf(path)), tr("Type the new name, then press Enter"),
                [this, path](const QString& name) { return renameFile(path, name); });
            m_palette.search(nameOf(path));
            return QString();
        },
        After::Stay);
    const QString ending =
        info.suffix().isEmpty() || info.isDir() ? QString() : u'.' + info.suffix();
    const QString base = ending.isEmpty() ? info.fileName() : info.completeBaseName();
    result << row(tr("Duplicate"), u"duplicate"_s, [this, path, info, base, ending] {
        work({u"cp"_s, u"--archive"_s, u"--no-clobber"_s, u"--"_s, path,
              freePath(info.path(), base + tr(" copy"), ending)},
             {}, tr("Duplicated %1").arg(nameOf(path)));
        return QString();
    });
    if (info.isDir()) {
        return result;
    }
    result << row(
        tr("Show its SHA-256 checksum"), u"text"_s,
        [this, path] {
            launch::run({.command = {u"sha256sum"_s, u"--"_s, path}, .input = {}, .directory = {}},
                        this, [this, path](const QString& text, bool) {
                            showText(nameOf(path), text.section(u' ', 0, 0).remove(u'\\'),
                                     tr("SHA-256. Enter copies, Esc closes."));
                        });
            return QString();
        },
        After::Stay);
    const bool zip = isOf(path, u"application/zip"_s);
    if (zip || isOf(path, u"application/x-tar"_s) || info.fileName().contains(u".tar.")) {
        result << row(tr("Extract here"), u"folder"_s, [this, path, info, zip] {
            const QString folder = freePath(info.path(), info.baseName(), {});
            if (!QDir().mkpath(folder)) {
                return tr("Could not create the folder.");
            }
            work(zip ? QStringList{u"unzip"_s, u"-q"_s, u"-n"_s, path, u"-d"_s, folder}
                     : QStringList{u"tar"_s, u"--extract"_s, u"--file="_s + path,
                                   u"--directory="_s + folder},
                 {}, tr("Extracted to %1").arg(folder));
            return QString();
        });
    }
    return result + mediaTools(path);
}

QList<PaletteItem> Launcher::mediaTools(const QString& path) {
    QList<PaletteItem> result;
    if (isKind(path, u"image"_s)) {
        if (preferences::extensionOn(u"reader"_s)) {
            result << row(
                tr("Copy the text in it"), u"text"_s, [this, path] { return readInPalette(path); },
                After::Stay);
        }
        constexpr int kLarge = 1920;
        constexpr int kSmall = 800;
        const auto add = [&](const QString& title, const QString& ending, int longest) {
            result << row(title, u"image"_s,
                          [path, ending, longest] { return convertImage(path, ending, longest); });
        };
        const QString own = u'.' + QFileInfo(path).suffix();
        add(tr("Convert to PNG"), u".png"_s, 0);
        add(tr("Convert to JPEG"), u".jpg"_s, 0);
        add(tr("Convert to WebP"), u".webp"_s, 0);
        add(tr("Make it at most %1 pixels long").arg(kLarge), own, kLarge);
        add(tr("Make it at most %1 pixels long").arg(kSmall), own, kSmall);
    }
    const bool video = isKind(path, u"video"_s);
    if ((video || isKind(path, u"audio"_s)) &&
        !QStandardPaths::findExecutable(u"ffmpeg"_s).isEmpty()) {
        const auto add = [&](const QString& title, const QString& ending,
                             const QStringList& options) {
            result << row(title, u"film"_s, [this, path, ending, options] {
                const QString target = freePathBeside(path, ending);
                work(QStringList{u"ffmpeg"_s, u"-nostdin"_s, u"-n"_s, u"-loglevel"_s, u"error"_s,
                                 u"-i"_s, u"file:"_s + path} +
                         options + QStringList{u"file:"_s + target},
                     {}, tr("Saved %1").arg(target));
                return QString();
            });
        };
        add(tr("Save the sound as MP3"), u".mp3"_s, {u"-vn"_s});
        if (video) {
            add(tr("Make a smaller MP4"), u".mp4"_s,
                {u"-c:v"_s, u"libx264"_s, u"-crf"_s, u"28"_s, u"-preset"_s, u"fast"_s, u"-vf"_s,
                 u"scale='min(1280,iw)':-2"_s});
            result << row(tr("Make a GIF"), u"film"_s, [this, path] {
                const QString target = freePathBeside(path, u".gif"_s);
                work(gifCommand(path, target), {}, tr("Saved %1").arg(target));
                return QString();
            });
        }
    }
    return result;
}

void Launcher::useInPalette(const PalettePage& page) {
    if (!m_palette.isVisible()) {
        m_palette.show({});
    }
    m_model.pushPage(page);
}

void Launcher::offerPlaces() {
    const auto on = [](const QString& feature) {
        return [feature] { return preferences::extensionOn(feature); };
    };
    const auto tell = [](const QString& problem) {
        if (!problem.isEmpty()) {
            launch::notify(tr("That did not work"), problem);
        }
    };
    const QString image = u"image"_s;
    const QString text = u"text"_s;
    UseIn& places = UseIn::instance();
    // Of Home's search only: no tool takes such a kind.
    const auto opener = [&places](const QString& id, const auto& run) {
        UseIn::Place place;
        place.id = id;
        place.run = run;
        places.add(place);
    };
    opener(u"copy-text"_s, [](const QString& words) { launch::copy(words); });
    opener(u"open-day"_s, [](const QString& day) { showDay(QDate::fromString(day, Qt::ISODate)); });
    places.add({.id = u"ai-file"_s,
                .kinds = {image, u"pdf"_s},
                .icon = u"emoji"_s,
                .tint = u"#AF52DE"_s,
                .name = tr("AI chat"),
                .detail = tr("Attached to a new chat; ask about it"),
                .on = [this] { return m_ai.available(); },
                .run = [this](const QString& path) { m_ai.openWithFile(path); }});
    places.add({.id = u"note-file"_s,
                .kinds = {image, u"video"_s, u"sound"_s, u"pdf"_s, u"project"_s},
                .icon = u"note"_s,
                .tint = u"#FF9F0A"_s,
                .name = tr("Notes"),
                .detail = tr("On a new page"),
                .on = on(u"notes"_s),
                .run = [this](const QString& path) {
                    m_notes.run(u"notes.new"_s, {});
                    (void)m_notes.addFiles({QUrl::fromLocalFile(path)});
                }});
    places.add({.id = u"read-text"_s,
                .kinds = {image},
                .icon = text,
                .tint = u"#64D2FF"_s,
                .name = tr("Copy the text in it"),
                .detail = tr("Words and codes in the picture"),
                .inPalette = true,
                .on = on(u"reader"_s),
                .run = [this](const QString& path) {
                    if (!m_palette.isVisible()) {
                        m_palette.show({});
                    }
                    m_palette.setStatus(readInPalette(path));
                }});
    places.add({.id = u"wallpaper"_s,
                .kinds = {image},
                .icon = u"monitor"_s,
                .tint = u"#FF375F"_s,
                .name = tr("Wallpaper"),
                .detail = tr("Behind your windows, by day and night"),
                .on = [this] { return m_look.missing().isEmpty(); },
                .run = [this](const QString& path) { m_look.useAsWallpaper(path); }});
    places.add({.id = u"note-text"_s,
                .kinds = {text},
                .icon = u"note"_s,
                .tint = u"#FF9F0A"_s,
                .name = tr("Notes"),
                .detail = tr("At the end of a page you choose"),
                .inPalette = true,
                .on = on(u"notes"_s),
                .run = [this](const QString& words) { useInPalette(addToNotePage(words)); }});
    places.add({.id = u"translate"_s,
                .kinds = {text},
                .icon = text,
                .tint = u"#0A84FF"_s,
                .name = tr("Translator"),
                .detail = tr("Into another language"),
                .on = on(u"translate"_s),
                .run = [this](const QString& words) { m_translate.open(words); }});
    places.add({.id = u"ai-text"_s,
                .kinds = {text},
                .icon = u"emoji"_s,
                .tint = u"#AF52DE"_s,
                .name = tr("AI chat"),
                .detail = tr("In the box, before you ask"),
                .on = [this] { return m_ai.available(); },
                .run = [this](const QString& words) { m_ai.writeInWindow(words); }});
    places.add({.id = u"sticky-note"_s,
                .kinds = {text},
                .icon = u"note"_s,
                .tint = u"#FFD60A"_s,
                .name = tr("Sticky note"),
                .detail = tr("On the desktop"),
                .on = on(u"desktopWidgets"_s),
                .run = [this, tell](const QString& words) { tell(m_desktop.addNote(words)); }});
    places.add({.id = u"reminder"_s,
                .kinds = {text},
                .icon = u"bell"_s,
                .tint = u"#FF453A"_s,
                .name = tr("Reminder"),
                .detail = tr("Change the time, then press Enter"),
                .inPalette = true,
                .on = on(u"everyday"_s),
                .run = [this](const QString& words) {
                    constexpr qsizetype kMost = 100;
                    if (!m_palette.isVisible()) {
                        m_palette.show({});
                    }
                    const QString when = core::timeIn(words, QDateTime::currentDateTime());
                    m_palette.search(u"remind me %1 %2"_s.arg(when.isEmpty() ? u"in 10 minutes"_s
                                                                             : when.toLower(),
                                                              words.simplified().left(kMost)));
                }});
}

QList<PaletteItem> Launcher::fileTools(const QStringList& paths) {
    const QString folder = QFileInfo(paths.constFirst()).path();
    const bool together = std::ranges::all_of(
        paths, [&](const QString& path) { return QFileInfo(path).path() == folder; });
    QList<PaletteItem> result;
    if (paths.size() == 1) {
        result << oneFileTools(paths.constFirst());
    }
    for (const bool move : {true, false}) {
        result << row(
            move ? tr("Move to...") : tr("Copy to..."), u"folder"_s,
            [this, paths, move] {
                pickFolder(move ? tr("Move to") : tr("Copy to"),
                           [this, paths, move](const QString& target) {
                               return transfer(paths, target, move);
                           });
                return QString();
            },
            After::Stay);
    }
    const auto allAre = [&paths](const QStringList& kinds) {
        return std::ranges::all_of(
            paths, [&kinds](const QString& path) { return kinds.contains(Media::kindOf(path)); });
    };
    if (preferences::extensionOn(u"media"_s)) {
        if (allAre({u"video"_s, u"image"_s, u"sound"_s})) {
            result << row(tr("Add to the video editor"), u"film"_s, [this, paths] {
                emit mediaWanted(u"editor"_s, paths);
                return QString();
            });
        }
        if (allAre({Media::kindOf(paths.constFirst())}) &&
            !Media::kindOf(paths.constFirst()).isEmpty()) {
            result << row(tr("Open in the media tools"), u"sliders"_s, [this, paths] {
                emit mediaWanted(u"tools"_s, paths);
                return QString();
            });
        }
    }
    if (together) {
        result << row(tr("Compress to a ZIP file"), u"layers"_s, [this, paths, folder] {
            const QString base = paths.size() == 1
                                     ? QFileInfo(paths.constFirst()).completeBaseName()
                                     : tr("Archive");
            const QString target = freePath(folder, base, u".zip"_s);
            QStringList command{u"zip"_s, u"-q"_s, u"-r"_s, target};
            for (const QString& path : paths) {
                command << u"./"_s + nameOf(path);
            }
            work(command, folder, tr("Saved %1").arg(target));
            return QString();
        });
    }
    const bool pdfs = std::ranges::all_of(
        paths, [](const QString& path) { return isOf(path, u"application/pdf"_s); });
    if (paths.size() > 1 && pdfs) {
        result << row(tr("Join into one PDF"), u"layers"_s, [this, paths, folder] {
            const QString target = freePath(folder, tr("Joined"), u".pdf"_s);
            work(QStringList{u"pdfunite"_s} + paths + QStringList{target}, {},
                 tr("Saved %1").arg(target));
            return QString();
        });
    }
    result << row(
        tr("Add to the file collection"), u"plus"_s,
        [this, paths] {
            m_collection << paths;
            m_collection.removeDuplicates();
            return tr("%1 in the collection. Search for “File collection” to work on all.")
                .arg(m_collection.size());
        },
        After::Stay);
    return result;
}

PalettePage Launcher::fileToolsPage(const QStringList& paths) {
    return {.title =
                paths.size() == 1 ? nameOf(paths.constFirst()) : tr("%1 files").arg(paths.size()),
            .placeholder = tr("What to do"),
            .items = [this, paths](const QString&) { return fileTools(paths); }};
}

QList<PaletteItem> Launcher::collectionRows() {
    QList<PaletteItem> result;
    m_collection.removeIf([](const QString& path) { return !QFileInfo::exists(path); });
    if (m_collection.isEmpty()) {
        return {item({}, tr("Empty. Press Ctrl+K on a file, “File tools”, to add it."),
                     u"icon:info"_s, {})};
    }
    result << row(
        tr("Work on all %1").arg(m_collection.size()), u"layers"_s,
        [this] {
            m_model.pushPage(fileToolsPage(m_collection));
            return QString();
        },
        After::Stay);
    result << row(
        tr("Empty the collection"), u"close"_s,
        [this] {
            m_collection.clear();
            m_model.refresh();
            return tr("The files themselves stay where they are.");
        },
        After::Stay);
    for (const QString& path : std::as_const(m_collection)) {
        result << withApps({sources::file(path, QFileInfo(path).isDir())});
    }
    return result;
}

// With Notes on, tasks and quick notes are pages of the notes folder. What was kept elsewhere
// before goes there, once; a task leaves its old place only when it is written. The old file stays.
void Launcher::moveIntoNotes() {
    const QList<core::PaletteStore::Entry> todos = m_store.todos();
    for (const core::PaletteStore::Entry& todo : todos) {
        if (!m_notes.addLine(Notes::kTodoPage, u"- [ ] "_s + todo.name).isEmpty()) {
            return;
        }
        m_store.removeTodo(todo.name);
    }
    const QString moved = u"quickNotesMoved"_s;
    if (QFile old(notesPath()); !QSettings().value(moved).toBool() && old.exists()) {
        if (!old.open(QIODevice::ReadOnly) ||
            !m_notes.addLine(Notes::kQuickPage, QString::fromUtf8(old.readAll()).trimmed())
                 .isEmpty()) {
            return;
        }
        QSettings().setValue(moved, true);
    }
}

QList<PaletteItem> Launcher::todoRows() {
    const bool inNotes = preferences::extensionOn(u"notes"_s);
    QStringList tasks;
    if (inNotes) {
        moveIntoNotes();
        tasks = core::openTasks(m_notes.textOf(Notes::kTodoPage).value_or(QString()));
    } else {
        for (const core::PaletteStore::Entry& todo : m_store.todos()) {
            tasks.append(todo.name);
        }
    }
    QList<PaletteItem> result;
    for (const QString& task : std::as_const(tasks)) {
        result << item({}, task, u"icon:check"_s,
                       {{.title = tr("Done"),
                         .icon = u"check"_s,
                         .run =
                             [this, task, inNotes] {
                                 QString problem;
                                 if (inNotes) {
                                     problem = m_notes.finishTask(Notes::kTodoPage, task);
                                 } else {
                                     m_store.removeTodo(task);
                                 }
                                 m_model.refresh();
                                 return problem;
                             },
                         .after = After::Stay}});
    }
    if (result.isEmpty()) {
        result << item({}, tr("Nothing to do. Add something: “todo buy milk”."), u"icon:info"_s,
                       {});
    }
    return result;
}

// "todo buy milk" and "note an idea".
QList<PaletteItem> Launcher::jotRows(const QString& query) {
    const QString word = query.section(u' ', 0, 0).toLower();
    const QString text = query.section(u' ', 1).trimmed();
    if (text.isEmpty()) {
        return {};
    }
    if (word == u"todo") {
        return {row(tr("Add to the to-do list: %1").arg(text), u"check"_s, [this, text] {
            if (preferences::extensionOn(u"notes"_s)) {
                moveIntoNotes();
                return m_notes.addLine(Notes::kTodoPage, u"- [ ] "_s + text);
            }
            m_store.addTodo({.name = text, .value = {}});
            return QString();
        })};
    }
    if (word == u"note") {
        return {row(tr("Write down: %1").arg(text), u"pen"_s,
                    [this, text] { return writeNote(text); })};
    }
    return {};
}

QString Launcher::writeNote(const QString& text) {
    const QString line =
        u"- %1  %2"_s.arg(QDateTime::currentDateTime().toString(u"yyyy-MM-dd HH:mm"_s), text);
    if (preferences::extensionOn(u"notes"_s)) {
        moveIntoNotes();
        return m_notes.addLine(Notes::kQuickPage, line);
    }
    QFile file(notesPath());
    const QByteArray bytes = line.toUtf8() + '\n';
    return file.open(QIODevice::Append) && file.write(bytes) == bytes.size()
               ? QString()
               : tr("Could not write %1.").arg(file.fileName());
}

QString Launcher::notesPath() {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
           u"/Daylayer notes.md"_s;
}

QFileInfoList Launcher::captures(bool others) {
    QFileInfoList found;
    const auto orDefault = [](const QString& folder, QStandardPaths::StandardLocation place,
                              const QString& name) {
        return folder.isEmpty() ? QStandardPaths::writableLocation(place) + u'/' + name : folder;
    };
    QStringList folders{orDefault(preferences::screenshotFolder(), QStandardPaths::PicturesLocation,
                                  u"Screenshots"_s),
                        orDefault(preferences::recordingFolder(), QStandardPaths::MoviesLocation,
                                  u"Screencasts"_s)};
    if (others) {
        folders += preferences::foldersIn(preferences::capturesAlsoIn());
        folders.removeDuplicates();
    }
    for (const QString& folder : std::as_const(folders)) {
        found += QDir(folder).entryInfoList({u"*.png"_s, u"*.jpg"_s, u"*.jpeg"_s, u"*.webp"_s,
                                             u"*.gif"_s, u"*.mp4"_s, u"*.webm"_s, u"*.mkv"_s,
                                             u"*.mov"_s},
                                            QDir::Files);
    }
    std::ranges::sort(found, std::ranges::greater(),
                      [](const QFileInfo& info) { return info.lastModified(); });
    return found;
}

bool Launcher::isPicture(const QFileInfo& capture) {
    static const QStringList films{u"mp4"_s, u"webm"_s, u"mkv"_s, u"mov"_s};
    return !films.contains(capture.suffix(), Qt::CaseInsensitive);
}

namespace {

QString copyPicture(const QString& path) {
    const QImage image(path);
    if (image.isNull()) {
        return sources::tr("Could not read the picture.");
    }
    auto data = std::make_unique<QMimeData>();
    data->setImageData(image);
    data->setUrls({QUrl::fromLocalFile(path)});
    QGuiApplication::clipboard()->setMimeData(data.release()); // The clipboard owns it.
    return {};
}

// For a screenshot that would go to the trash one day (CAP-061).
void addKeepAction(PaletteItem& capture, const QString& path) {
    bool kept = false;
    if (!saved_pictures::isListed(path, kept)) {
        return;
    }
    if (kept) {
        capture.kind = sources::tr("Kept");
    }
    capture.actions.append({.title = kept ? sources::tr("Tidy it with the others again")
                                          : sources::tr("Keep it: never tidy it away"),
                            .icon = u"pin"_s,
                            .run =
                                [path, kept] {
                                    saved_pictures::keep(path, !kept);
                                    return kept ? sources::tr(
                                                      "It goes to the trash when it is old enough.")
                                                : sources::tr("Kept.");
                                },
                            .after = After::Stay});
}

QString copyNewestScreenshot() {
    for (const QFileInfo& info : Launcher::captures(false)) {
        if (Launcher::isPicture(info)) {
            return copyPicture(info.filePath());
        }
    }
    return sources::tr("No screenshots yet.");
}

} // namespace

// The newest screenshots, for TextIndex.
QStringList Launcher::capturedPictures() {
    constexpr qsizetype kMost = 1000;
    QStringList result;
    for (const QFileInfo& info : captures(true)) {
        if (isPicture(info) && result.size() < kMost) {
            result.append(info.filePath());
        }
    }
    return result;
}

QList<PaletteItem> Launcher::captureRows(const QString& query) {
    constexpr qsizetype kMaxCaptures = 60;
    // Larger pictures without a thumbnail get the file type's icon: the grid draws icons on the
    // UI thread.
    constexpr qint64 kMaxIconBytes = 4'000'000;
    const QDate today = QDate::currentDate();
    QList<PaletteItem> result;
    for (const QFileInfo& info : captures(true)) {
        if (result.size() >= kMaxCaptures) {
            break;
        }
        if (!core::fitsCaptureQuery(query, info.fileName(), info.lastModified().date(), today,
                                    m_textIndex.textOf(info.filePath()))) {
            continue;
        }
        PaletteItem capture = sources::file(info.filePath(), false);
        capture.subtitle = QLocale().toString(info.lastModified(), QLocale::ShortFormat);
        const QString thumbnail = preview::thumbnailFile(info.filePath());
        if (!thumbnail.isEmpty()) {
            capture.icon = u"app:"_s + thumbnail;
        } else if (isPicture(info) && info.size() <= kMaxIconBytes) {
            capture.icon = u"app:"_s + info.filePath();
        }
        if (isPicture(info)) {
            capture.actions.prepend(
                {.title = tr("Copy the picture"),
                 .icon = u"clipboard"_s,
                 .run = [path = info.filePath()] { return copyPicture(path); }});
            if (preferences::extensionOn(u"reader"_s)) {
                capture.actions.insert(1, readAction(info.filePath()));
            }
            addKeepAction(capture, info.filePath());
        }
        result << capture;
    }
    if (result.isEmpty()) {
        result << item({},
                       query.isEmpty() ? tr("No screenshots or recordings yet.")
                                       : tr("No capture fits. Try date:today or date:week."),
                       u"icon:info"_s, {});
    }
    return withApps(result);
}

// Daylayer's own screenshots and recordings past some age, to move to the trash (FIL-085).
QList<PaletteItem> Launcher::oldCaptureRows() {
    QList<PaletteItem> result;
    const QDateTime now = QDateTime::currentDateTime();
    const QFileInfoList all = captures(false);
    for (const int days : {7, 30, 90, 365}) {
        QStringList old;
        qint64 bytes = 0;
        for (const QFileInfo& info : all) {
            if (info.lastModified().daysTo(now) >= days) {
                old.append(info.filePath());
                bytes += info.size();
            }
        }
        if (old.isEmpty()) {
            continue;
        }
        PaletteItem choice = row(
            tr("Older than %1 days").arg(days), u"trash"_s,
            [old] {
                const auto failed = std::ranges::count_if(
                    old, [](const QString& path) { return !QFile::moveToTrash(path); });
                return failed == 0 ? tr("Moved %1 files to the trash.").arg(old.size())
                                   : tr("Could not move %1 of %2 files to the trash.")
                                         .arg(failed)
                                         .arg(old.size());
            },
            After::Confirm);
        choice.subtitle =
            tr("%1 files, %2").arg(old.size()).arg(QLocale().formattedDataSize(bytes));
        result << choice;
    }
    if (result.isEmpty()) {
        result << item({}, tr("No screenshot or recording is older than a week."), u"icon:info"_s,
                       {});
    }
    return result;
}

QVariantList Launcher::languages() {
    return TranslateWindow::languages();
}

void Launcher::addTranslation(const QString& from, const QString& to) {
    m_translate.savePair(from, to);
}

void Launcher::removeTranslation(const QString& commandId) {
    for (const QString& pair : TranslateWindow::pairs()) { // Codes can have a "-", as zh-CN.
        if (commandId == u"palette.translate-"_s + QString(pair).replace(u'>', u'-')) {
            TranslateWindow::removePair(pair);
        }
    }
    m_reload.start();
}

QList<PaletteItem> Launcher::translateCommands() {
    const auto open = [this](const QString& id, const QString& title, const QString& from,
                             const QString& to) {
        PaletteItem result = row(title, u"text"_s, [this, from, to] {
            const QClipboard* clipboard = QGuiApplication::clipboard();
            // Before the palette, which has the keyboard, goes.
            const QString selected =
                preferences::translateSelection() && clipboard->supportsSelection()
                    ? clipboard->text(QClipboard::Selection)
                    : QString();
            m_palette.hide();
            m_translate.open(selected, from, to);
            return QString();
        });
        result.id = id;
        result.keywords = {u"translate language german french spanish mymemory"_s};
        return result;
    };
    QList<PaletteItem> result{open(u"palette.translate"_s, tr("Translate"), {}, {})};
    for (const QString& pair : TranslateWindow::pairs()) {
        const QString from = pair.section(u'>', 0, 0);
        const QString to = pair.section(u'>', 1);
        PaletteItem command =
            open(u"palette.translate-%1-%2"_s.arg(from, to),
                 tr("Translate %1 to %2").arg(core::languageName(from), core::languageName(to)),
                 from, to);
        command.actions.append({.title = tr("Remove the command"),
                                .icon = u"trash"_s,
                                .run =
                                    [this, pair] {
                                        TranslateWindow::removePair(pair);
                                        m_reload.start();
                                        return tr("Removed.");
                                    },
                                .after = After::Confirm});
        result << command;
    }
    return result;
}

QList<PaletteItem> Launcher::historyRows() const {
    QList<PaletteItem> result;
    for (const Visit& visit : m_browserHistory.visits()) {
        const QUrl url(visit.url);
        PaletteItem page = item(
            {}, visit.title.isEmpty() ? url.host() : visit.title, u"icon:link"_s,
            {{.title = tr("Open"), .icon = u"play"_s, .run = [url] { return launch::open(url); }},
             sources::copyAction(tr("Copy the link"), visit.url)});
        page.subtitle = url.host();
        page.keywords = {url.path()};
        page.text = visit.url;
        page.kind = QLocale().toString(visit.when, QLocale::ShortFormat);
        result << page;
    }
    if (result.isEmpty()) {
        result << item({},
                       m_browserHistory.isLoading() ? tr("Reading the history...")
                                                    : tr("No visited pages were found."),
                       u"icon:info"_s, {});
    }
    return result;
}

QList<PaletteItem> Launcher::installRows(const QString& query) {
    QList<PaletteItem> result;
    const QStringList lines = m_packages.search(query);
    for (const QString& line : lines) {
        const QString name = line.section(u" - "_s, 0, 0);
        PaletteItem package = row(name, u"plus"_s, [name] {
            return launch::inTerminal({u"sudo"_s, u"apt"_s, u"install"_s, u"--"_s, name}, true);
        });
        package.subtitle = line.section(u" - "_s, 1);
        result << package;
    }
    return result;
}

// Settings and cache folders that an app may have left behind (CMD-049).
QList<PaletteItem> Launcher::leftoverRows(const QString& itemId) {
    const QString home = QDir::homePath();
    const QStringList roots{QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation),
                            QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation),
                            QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation),
                            QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation),
                            home + u"/.var/app"_s};
    const QStringList folders = core::leftoverFolders(
        core::leftoverNames(itemId.sliced(4), sources::appCommand(itemId).value(0)), roots);
    if (folders.isEmpty()) {
        return {item({}, tr("No settings or cache folders of this app were found."), u"icon:info"_s,
                     {})};
    }
    const auto trash = [](const QStringList& paths) {
        qsizetype failed = 0;
        for (const QString& path : paths) {
            failed += QFile::moveToTrash(path) ? 0 : 1;
        }
        return failed == 0 ? tr("Moved to the trash. Restore from there if you need them.")
                           : tr("%1 could not be moved to the trash.").arg(failed);
    };
    PaletteItem all = row(
        tr("Move all %1 to the trash").arg(folders.size()), u"trash"_s,
        [trash, folders] { return trash(folders); }, After::Delete);
    all.subtitle = tr("Quit the app first. Only the folders listed below.");
    QList<PaletteItem> result{all};
    for (const QString& folder : folders) {
        PaletteItem one = row(
            QString(folder).replace(home, u"~"_s), u"folder"_s,
            [trash, folder] { return trash({folder}); }, After::Delete);
        one.actions << PaletteAction{.title = tr("Show in Files"),
                                     .icon = u"folder"_s,
                                     .run = [folder] { return launch::showInFolder(folder); }};
        result << one;
    }
    return result;
}

QList<PaletteAction> Launcher::restingActions(const QString& desktopId, const QString& name) {
    return {{.title = tr("Snooze its block (focus time)"),
             .icon = u"bell"_s,
             .run =
                 [this, desktopId] {
                     return m_focus.blocks(desktopId) ? m_focus.snooze(desktopId, true)
                                                      : tr("It is not blocked now.");
                 }},
            {.title = FrontWatch::quitsByItself(desktopId, name) ? tr("Turn off auto quit")
                                                                 : tr("Turn on auto quit"),
             .icon = u"timer"_s,
             .run =
                 [this, desktopId, name] {
                     return m_frontWatch.setQuitsByItself(
                         desktopId, name, !FrontWatch::quitsByItself(desktopId, name));
                 },
             .after = After::Stay}};
}

bool Launcher::toggleApp(const QString& id, const std::function<void()>& start) {
    if (!id.startsWith(u"app:") || !preferences::appKeysHide() || !Companion::isRunning() ||
        m_focus.blocks(id.sliced(4))) {
        return false;
    }
    m_companion.survey([start, desktopId = id.sliced(4)](const QList<Companion::Window>& windows,
                                                         const QList<Companion::Screen>&) {
        const auto shown = std::ranges::find_if(windows, [](const Companion::Window& window) {
            return window.here && !window.minimized;
        });
        if (shown != windows.end() && shown->appId == desktopId) {
            (void)Companion::app(desktopId, u"hide"_s);
            return;
        }
        const auto own = std::ranges::find(windows, desktopId, &Companion::Window::appId);
        if (own != windows.end()) {
            (void)Companion::act(own->id, u"activate"_s);
        } else {
            start();
        }
    });
    return true;
}

void Launcher::addAppActions(QList<PaletteItem>& apps) {
    for (PaletteItem& app : apps) {
        const QString id = app.id;
        const QString title = app.title;
        const QString desktopId = id.sliced(4); // After "app:".
        // A focus session keeps blocked apps from starting here (SYS-036).
        app.actions.first().run = [this, desktopId, open = app.actions.first().run] {
            return m_focus.blocks(desktopId)
                       ? tr("Blocked until focus time is over. Ctrl+K snoozes it.")
                       : open();
        };
        for (const auto& [what, label, icon, after, keys] :
             {std::tuple{u"quit"_s, tr("Quit"), u"close"_s, After::Hide, u"Ctrl+Q"_s},
              std::tuple{u"force-quit"_s, tr("Force to quit (unsaved work is lost)"), u"trash"_s,
                         After::Confirm, u"Ctrl+Shift+Q"_s},
              std::tuple{u"restart"_s, tr("Restart"), u"play"_s, After::Hide, u"Ctrl+R"_s},
              std::tuple{u"hide"_s, tr("Hide its windows"), u"close"_s, After::Hide,
                         u"Ctrl+Shift+H"_s}}) {
            app.actions << PaletteAction{
                .title = label,
                .icon = icon,
                .run = [desktopId, what] { return Companion::app(desktopId, what); },
                .after = after,
                .keys = keys};
        }
        // Asked for each time: they say what is on now.
        app.more = [this, desktopId, title] { return restingActions(desktopId, title); };
        app.actions << PaletteAction{.title = tr("Open with arguments..."),
                                     .icon = u"keyboard"_s,
                                     .run =
                                         [this, id, title] {
                                             ask(title, tr("Type the arguments, then press Enter"),
                                                 [id](const QString& text) {
                                                     return launch::start(
                                                         sources::appCommand(id) +
                                                         QProcess::splitCommand(text));
                                                 });
                                             return QString();
                                         },
                                     .after = After::Stay};
        app.actions << PaletteAction{
            .title = tr("Uninstall..."),
            .icon = u"trash"_s,
            .run =
                [id] {
                    const QStringList command = sources::uninstallCommand(id);
                    return command.isEmpty()
                               ? tr("Daylayer does not know how this app was installed.")
                               : launch::inTerminal(command, true);
                },
            .after = After::Confirm};
        app.actions << PaletteAction{
            .title = tr("Find leftover files..."),
            .icon = u"folder"_s,
            .run =
                [this, id, title] {
                    m_model.pushPage(
                        {.title = tr("Leftover files of %1").arg(title),
                         .placeholder = tr("Search folders"),
                         .items = [this, id](const QString&) { return leftoverRows(id); }});
                    return QString();
                },
            .after = After::Stay};
    }
}

QList<PaletteItem> Launcher::toolCommands() {
    const auto has = [](const QString& program) {
        return !QStandardPaths::findExecutable(program).isEmpty();
    };
    const auto simple = [this](const QString& id, const QString& icon, const QString& keywords,
                               const QString& title, const QString& placeholder,
                               const std::function<QList<PaletteItem>()>& items) {
        return pageCommand(id, icon, {keywords},
                           {.title = title,
                            .placeholder = placeholder,
                            .items = [items](const QString&) { return items(); }});
    };
    QList<PaletteItem> result;
    result << simple(u"windows"_s, u"grid"_s, u"switch window alt tab open running focus"_s,
                     tr("Switch windows"), tr("Search open windows"), [this] {
                         return Companion::isRunning() ? m_companion.windows() : Companion::help();
                     });
    if (m_ai.available()) {
        result << pageCommand(u"ask"_s, u"emoji"_s, {u"ai chat question gpt claude ollama llm"_s},
                              {.title = tr("Ask %1").arg(m_ai.nameOf(m_ai.quickModel())),
                               .placeholder = tr("Type a question, then press Enter"),
                               .items = [this](const QString& query) { return askRows(query); },
                               .filtered = false});
    }
    result << pageCommand(
        u"captures"_s, u"camera"_s, {u"screenshots recordings pictures videos"_s},
        {.title = tr("Screenshots and recordings"),
         .placeholder = preferences::readerIndex()
                            ? tr("Search by name or text; text:invoice, date:week")
                            : tr("Search by name; date:today, date:week"),
         .items = [this](const QString& query) { return captureRows(query); },
         .filtered = false,
         .grid = true});
    result << simple(u"old-captures"_s, u"trash"_s, u"clean delete old screenshots recordings"_s,
                     tr("Clean up old screenshots"), tr("How old"),
                     [] { return oldCaptureRows(); });
    if (preferences::paletteHistory()) {
        PaletteItem history = row(
            tr("Browser history"), u"link"_s,
            [this] {
                if (!BrowserHistory::isAvailable()) {
                    return tr("It needs the sqlite3 program: sudo apt install sqlite3");
                }
                m_browserHistory.load();
                m_model.pushPage({.title = tr("Browser history"),
                                  .placeholder = tr("Search visited pages"),
                                  .items = [this](const QString&) { return historyRows(); }});
                return QString();
            },
            After::Stay);
        history.id = u"page.browser-history"_s;
        history.keywords = {u"visited pages web chrome firefox"_s};
        result << history;
    }
    PaletteItem newest =
        item(u"palette.newest-screenshot"_s, tr("Copy the newest screenshot"), u"icon:clipboard"_s,
             {{.title = tr("Copy"), .icon = u"clipboard"_s, .run = copyNewestScreenshot}});
    newest.keywords = {u"paste last latest screenshot picture"_s};
    result << newest;
    if (preferences::extensionOn(u"look"_s)) {
        PaletteItem look = item(u"look.open"_s, tr("Customise the desktop"), u"icon:theme"_s,
                                {{.title = tr("Open"),
                                  .icon = u"play"_s,
                                  .run =
                                      [this] {
                                          m_look.open();
                                          return QString();
                                      },
                                  .after = After::Hide}});
        look.keywords = {u"theme look wallpaper background dock top bar blur font icons cursor "
                         "dark light night accent colour color tweaks appearance"_s};
        result << look;
    }
    result << simple(u"collection"_s, u"layers"_s, u"file buffer basket several zip move"_s,
                     tr("File collection"), tr("Search the collection"),
                     [this] { return collectionRows(); });
    result << m_focus.pages();
    result << simple(u"todo"_s, u"check"_s, u"tasks to do list todo"_s, tr("To-do list"),
                     tr("Search things to do"), [this] { return todoRows(); });
    const PaletteItem notes =
        item(u"palette.notes"_s, tr("Open my notes"), u"icon:pen"_s,
             {{.title = tr("Open"), .icon = u"play"_s, .run = [] {
                   return QFile::exists(notesPath())
                              ? launch::open(QUrl::fromLocalFile(notesPath()))
                              : tr("No notes yet. Type “note” and your text.");
               }}});
    if (!preferences::extensionOn(u"notes"_s)) {
        result << notes;
    }
    result << simple(u"media"_s, u"sound"_s, u"music song now playing spotify player"_s,
                     tr("Now playing"), tr("Search players"), sources::players);
    result << simple(u"sound"_s, u"sound"_s, u"audio output input speaker headphones microphone"_s,
                     tr("Sound devices"), tr("Search sound devices"), sources::soundDevices);
    result << simple(u"drives"_s, u"folder"_s, u"eject usb disk unmount removable"_s,
                     tr("Eject drives"), tr("Search drives"), sources::drives);
    if (has(u"wpctl"_s)) {
        PaletteItem volume = row(
            tr("Set the volume..."), u"sound"_s,
            [this] {
                ask(tr("Set the volume"), tr("A number from 0 to 100"), [](const QString& text) {
                    bool ok = false;
                    const int percent = QString(text).remove(u'%').trimmed().toInt(&ok);
                    constexpr int kMost = 100;
                    return ok && percent >= 0 && percent <= kMost
                               ? sources::setVolume(percent)
                               : tr("Type a number from 0 to 100.");
                });
                return QString();
            },
            After::Stay);
        volume.id = u"page.set-volume"_s;
        volume.keywords = {u"sound audio level loud quiet percent"_s};
        result << volume;
    }
    if (has(u"nmcli"_s)) {
        result << simple(u"wifi"_s, u"link"_s, u"wi-fi wireless network internet connect"_s,
                         tr("Wi-Fi networks"), tr("Search networks"), sources::wifiNetworks);
    }
    if (has(u"bluetoothctl"_s)) {
        result << simple(u"bluetooth"_s, u"sound"_s, u"headphones connect pair"_s,
                         tr("Bluetooth devices"), tr("Search devices"), sources::bluetoothDevices);
    }
    if (has(u"docker"_s)) {
        result << simple(u"docker"_s, u"layers"_s, u"containers docker compose"_s,
                         tr("Docker containers"), tr("Search containers"), sources::containers);
    }
    result << simple(u"services"_s, u"sliders"_s, u"systemd daemon unit restart"_s,
                     tr("Background services"), tr("Search services"), sources::services);
    if (has(u"apt-cache"_s)) {
        result << pageCommand(u"install"_s, u"plus"_s, {u"apt package software app store"_s},
                              {.title = tr("Install software"),
                               .placeholder = tr("Type a package's name"),
                               .items = [this](const QString& query) { return installRows(query); },
                               .filtered = false});
    }
    result << addSiteCommand() << dictationCommands();
    return result;
}

PaletteItem Launcher::addSiteCommand() {
    PaletteItem result = row(
        tr("Add a site to search"), u"plus"_s,
        [this] {
            ask(tr("Add a site to search"), tr("Letters to type after “!”, such as yt"),
                [this](const QString& key) {
                    ask(tr("Add !%1").arg(key),
                        tr("Address of a search there, with {query} for the words"),
                        [this, key](const QString& address) {
                            const QString problem =
                                web::addSite(m_store, key, address, web::QueryKind::Within, {});
                            emit sitesChanged();
                            return problem.isEmpty()
                                       ? tr("Saved. Type !%1 and your words.").arg(key)
                                       : problem;
                        });
                    return QString();
                });
            return QString();
        },
        After::Stay);
    result.id = u"page.new-site"_s;
    result.keywords = {u"bang website shortcut yt custom search engine"_s};
    return result;
}

} // namespace daylayer::app
