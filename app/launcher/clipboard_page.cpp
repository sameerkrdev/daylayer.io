// SPDX-License-Identifier: GPL-3.0-or-later
// The clipboard history as a page of the palette (CLP), and its commands. What a pick does is in
// app/picker.cpp.
#include "clipboard_history.h"
#include "core/vision/picture_text.h"
#include "launch.h"
#include "launcher.h"
#include "media/media.h"
#include "output_files.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "preview.h"
#include "sources.h"

#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QMimeDatabase>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

// Adds one action to `actions` by its words.
auto adderTo(QList<PaletteAction>& actions) {
    return [&actions](const QString& title, const QString& icon, const QString& keys,
                      const std::function<QString()>& run, After after = After::Stay) {
        actions.append({.title = title, .icon = icon, .run = run, .after = after, .keys = keys});
    };
}

QVariantMap fact(const QString& label, const QString& value) {
    return {{u"label"_s, label}, {u"value"_s, value}};
}

QString kindName(const QString& kind) {
    static const QHash<QString, const char*> names{
        {u"text"_s, QT_TRANSLATE_NOOP("Launcher", "Text")},
        {u"link"_s, QT_TRANSLATE_NOOP("Launcher", "Link")},
        {u"email"_s, QT_TRANSLATE_NOOP("Launcher", "Email")},
        {u"colour"_s, QT_TRANSLATE_NOOP("Launcher", "Colour")},
        {u"picture"_s, QT_TRANSLATE_NOOP("Launcher", "Picture")},
        {u"files"_s, QT_TRANSLATE_NOOP("Launcher", "Files")}};
    return Launcher::tr(names.value(kind, "Text"));
}

QString pictureTitle(const Clip& clip) {
    const QSize size = QImageReader(clip.image).size();
    return Launcher::tr("Picture (%1 × %2)").arg(size.width()).arg(size.height());
}

QString titleOf(const Clip& clip) {
    constexpr qsizetype kShown = 160;
    if (!clip.title.isEmpty()) {
        return clip.title;
    }
    if (!clip.image.isEmpty()) {
        return pictureTitle(clip);
    }
    if (clip.files) {
        const QStringList paths = clip.text.split(u'\n');
        const QString first = QFileInfo(paths.constFirst()).fileName();
        return paths.size() == 1 ? first
                                 : Launcher::tr("%1 and %2 more").arg(first).arg(paths.size() - 1);
    }
    return clip.text.trimmed().left(kShown).simplified();
}

QString iconOf(const Picker::FoundClip& found) {
    const Clip& clip = found.clip;
    if (found.kind == u"picture") {
        return u"app:"_s + clip.image;
    }
    if (found.kind == u"files") {
        const QString first = clip.text.section(u'\n', 0, 0);
        return QFileInfo(first).isDir()
                   ? u"icon:folder"_s
                   : u"app:"_s + QMimeDatabase()
                                     .mimeTypeForFile(first, QMimeDatabase::MatchExtension)
                                     .iconName();
    }
    if (found.kind == u"colour") {
        return u"color:"_s + found.colour;
    }
    if (found.kind == u"link") {
        return u"site:"_s + QUrl(clip.text.trimmed()).host();
    }
    return found.kind == u"email" ? u"text:@"_s : u"icon:text"_s;
}

QVariantMap previewOf(const Picker::FoundClip& found) {
    const Clip& clip = found.clip;
    constexpr qsizetype kMostText = 20'000;
    QVariantList facts;
    if (!clip.source.isEmpty()) {
        facts << fact(Launcher::tr("Source"), clip.source);
    }
    facts << fact(Launcher::tr("Type"), kindName(found.kind));
    QVariantMap look{{u"title"_s, clip.title}};
    if (found.kind == u"picture") {
        const QSize size = QImageReader(clip.image).size();
        look.insert(u"image"_s, QUrl::fromLocalFile(clip.image).toString(QUrl::FullyEncoded));
        facts << fact(Launcher::tr("Dimensions"), u"%1 × %2"_s.arg(size.width()).arg(size.height()))
              << fact(Launcher::tr("Size"),
                      QLocale().formattedDataSize(QFileInfo(clip.image).size(), 1,
                                                  QLocale::DataSizeSIFormat));
    } else if (found.kind == u"files" && !clip.text.contains(u'\n')) {
        PaletteItem file;
        file.file = clip.text;
        look = preview::of(file);
        facts << fact(Launcher::tr("Path"), clip.text);
    } else {
        look.insert(u"text"_s, clip.text.left(kMostText));
        if (found.kind == u"files") {
            facts << fact(Launcher::tr("Files"), QString::number(clip.text.count(u'\n') + 1));
        } else if (found.kind == u"link") {
            facts << fact(Launcher::tr("URL"), clip.text.trimmed());
            if (!found.page.isEmpty()) {
                facts << fact(Launcher::tr("Title"), found.page);
            }
            look.insert(u"link"_s, clip.text.trimmed());
        } else if (found.kind == u"email") {
            facts << fact(Launcher::tr("Email"), clip.text.trimmed());
        } else if (found.kind == u"colour") {
            look.insert(u"color"_s, found.colour);
        } else {
            facts << fact(Launcher::tr("Characters"), QLocale().toString(clip.text.size()))
                  << fact(Launcher::tr("Words"), QLocale().toString(core::wordCount(clip.text)));
        }
    }
    const auto when = [](const QDateTime& time) {
        return QLocale().toString(time, QLocale::ShortFormat);
    };
    facts << fact(Launcher::tr("Times copied"), QString::number(clip.times))
          << fact(Launcher::tr("Last copied"), when(clip.copied));
    if (clip.first.isValid() && clip.times > 1) {
        facts << fact(Launcher::tr("First copied"), when(clip.first));
    }
    look.insert(u"metadata"_s, facts);
    return look;
}

} // namespace

PalettePage Launcher::clipboardPage() {
    return {.title = tr("Clipboard history"),
            .placeholder = tr("Type to filter what you copied"),
            .items = [this](const QString& query) { return clipRows(query); },
            .filtered = false,
            .preview = true,
            .filters = {{tr("All types"), {}},
                        {tr("Text"), u"text"_s},
                        {tr("Pictures"), u"picture"_s},
                        {tr("Files"), u"files"_s},
                        {tr("Links"), u"link"_s},
                        {tr("Emails"), u"email"_s},
                        {tr("Colours"), u"colour"_s}},
            .filter = [this] { return m_clipKind; },
            .setFilter = [this](const QString& value) { m_clipKind = value; },
            .id = u"clipboard"_s};
}

QList<PaletteItem> Launcher::clipRows(const QString& query) {
    QList<PaletteItem> rows;
    if (m_history.paused() && query.isEmpty()) {
        rows << item({}, tr("The history is paused"), u"icon:pause"_s, {pauseAction()});
    }
    const QDateTime now = QDateTime::currentDateTime();
    const QString next = query.isEmpty() ? m_picker.nextClip() : QString();
    for (const Picker::FoundClip& found : m_picker.findClips(query, m_clipKind)) {
        const Clip& clip = found.clip;
        const bool gathered = m_picker.gathered().contains(clip.key());
        PaletteItem row =
            item({}, titleOf(clip), gathered ? u"icon:check"_s : iconOf(found), clipUses(clip));
        row.key = clip.key();
        row.section = clip.pinned ? tr("Pinned") : dayGroup(clip.copied, now);
        row.look = [found](const QStringList&) { return previewOf(found); };
        row.more = [this, found] { return clipActions(found); };
        if (clip.key() == next) {
            row.section = tr("Next to paste");
            rows.prepend(row);
        } else {
            rows << row;
        }
    }
    if (rows.isEmpty() && query.isEmpty() && m_clipKind.isEmpty()) {
        rows << item({}, tr("Nothing copied yet"), u"icon:info"_s, {pauseAction()});
    }
    return rows;
}

// Paste and copy, in the order the user chose. With gathered clips, all of these.
QList<PaletteAction> Launcher::clipUses(const Clip& clip) {
    const bool plain = preferences::clipboardPlain();
    const QStringList several = m_picker.gathered();
    const auto use = [this, key = clip.key(), plain, several](bool copy) {
        return [this, key, plain, several, copy] {
            if (several.isEmpty()) {
                m_picker.useClip(key, copy, plain);
            } else {
                m_picker.useJoined(several, copy);
            }
            return QString();
        };
    };
    const bool one = several.isEmpty();
    QList<PaletteAction> uses;
    if (m_picker.canType()) {
        uses << PaletteAction{.title =
                                  one ? tr("Paste") : tr("Paste %1 together").arg(several.size()),
                              .icon = u"clipboard"_s,
                              .run = use(false)};
    }
    uses << PaletteAction{.title = one ? tr("Copy") : tr("Copy %1 together").arg(several.size()),
                          .icon = u"duplicate"_s,
                          .run = use(true)};
    if (preferences::clipboardPrimary() == u"copy") {
        std::ranges::reverse(uses);
    }
    return uses;
}

PaletteAction Launcher::pauseAction() {
    const bool paused = m_history.paused();
    return {.title = paused ? tr("Go on remembering what is copied") : tr("Pause the history"),
            .icon = paused ? u"play"_s : u"pause"_s,
            .run =
                [this, paused] {
                    m_history.setPaused(!paused);
                    m_picker.refresh();
                    return paused ? QString() : tr("Paused until you go on or Daylayer ends.");
                },
            .after = After::Stay};
}

// A change of the history: its page is made anew.
std::function<QString()> Launcher::changeClips(const std::function<void()>& what) {
    return [this, what] {
        what();
        m_picker.refresh();
        return QString();
    };
} // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): the function owns its copy.

// Ways to use the clip besides Enter.
QList<PaletteAction> Launcher::clipUseActions(const Clip& clip) {
    const QString key = clip.key();
    const bool picture = !clip.image.isEmpty();
    const bool isText = !picture && !clip.files;
    QList<PaletteAction> actions;
    const auto add = adderTo(actions);
    if (!picture) {
        const bool paste = m_picker.canType();
        add(
            paste ? tr("Paste as plain text") : tr("Copy as plain text"), u"text"_s,
            u"Alt+Shift+Return"_s,
            [this, key, paste] {
                m_picker.useClip(key, !paste, true);
                return QString();
            },
            After::Hide);
        const bool in = m_picker.gathered().contains(key);
        add(in ? tr("Leave out of what is used together") : tr("Use together with others"),
            in ? u"close"_s : u"plus"_s, u"Shift+Return"_s, changeClips([this, key, in] {
                if (in) {
                    m_picker.leaveOut(key);
                } else {
                    m_picker.gather(key);
                }
            }));
    }
    if (!m_picker.gathered().isEmpty()) {
        add(tr("Take the last one out again"), u"undo"_s, u"Backspace"_s,
            changeClips([this] { m_picker.leaveOutLast(); }));
    }
    if (!clip.html.isEmpty()) {
        add(
            tr("Copy as HTML"), u"code"_s, {},
            [this, html = clip.html] {
                m_picker.use(html, true);
                return QString();
            },
            After::Hide);
    }
    if (isText) {
        add(tr("Edit, then paste..."), u"pen"_s, u"Ctrl+E"_s, [this, text = clip.text] {
            editThenPaste(text);
            return QString();
        });
    }
    if (m_picker.canType()) {
        add(
            tr("Paste one after another, from here to the newest"), u"numbers"_s, {},
            [this, key] {
                QList<Clip> clips = m_history.clips();
                std::ranges::stable_sort(clips, {}, &Clip::copied);
                QStringList keys;
                for (const Clip& one : std::as_const(clips)) {
                    if (!keys.isEmpty() || one.key() == key) {
                        keys << one.key();
                    }
                }
                m_picker.startSequence(keys);
                return QString();
            },
            After::Hide);
    }
    return actions;
}

// To forget it, or the whole history.
QList<PaletteAction> Launcher::clipHistoryActions(const QString& key) {
    QList<PaletteAction> actions;
    const auto add = adderTo(actions);
    const QString history = tr("History");
    add(tr("Delete"), u"trash"_s, u"Ctrl+X"_s, changeClips([this, key] { m_history.remove(key); }));
    actions.append(
        {.title = tr("Delete what was copied lately..."),
         .icon = u"timer"_s,
         .run = {},
         .keys = u"Ctrl+Shift+X"_s,
         .submenu = [this] {
             QList<PaletteAction> choices;
             for (const auto& [title, minutes] :
                  {std::pair(tr("The last 5 minutes"), 5), std::pair(tr("The last 15 minutes"), 15),
                   std::pair(tr("The last 30 minutes"), 30), std::pair(tr("The last hour"), 60),
                   std::pair(tr("The last 24 hours"), 24 * 60)}) {
                 choices.append({.title = title,
                                 .icon = u"trash"_s,
                                 .run =
                                     [this, minutes] {
                                         m_history.removeSince(
                                             QDateTime::currentDateTime().addSecs(-60LL * minutes));
                                         m_picker.refresh();
                                         return tr("Deleted, but for the pinned ones.");
                                     },
                                 .after = After::Stay});
             }
             return choices;
         }});
    add(
        tr("Delete the history"), u"trash"_s, {},
        [this] {
            m_history.clear();
            m_picker.refresh();
            return tr("Deleted, but for the pinned ones.");
        },
        After::Confirm);
    actions << pauseAction();
    for (PaletteAction& action : actions) {
        action.section = history;
    }
    return actions;
}

QList<PaletteAction> Launcher::clipActions(const Picker::FoundClip& found) {
    const Clip& clip = found.clip;
    const QString key = clip.key();
    const bool picture = !clip.image.isEmpty();
    const bool isText = !picture && !clip.files;
    QList<PaletteAction> actions = clipUseActions(clip);
    const auto add = adderTo(actions);
    actions.append({.title = tr("Rename..."),
                    .icon = u"text"_s,
                    .run = {},
                    .keys = u"Ctrl+Shift+E"_s,
                    .input = u"text"_s,
                    .prompt = tr("A name to find it by"),
                    .typed = clip.title,
                    .take = [this, key](const QString& name) {
                        m_history.setTitle(key, name);
                        m_picker.refresh();
                        return QString();
                    }});
    const bool oneFile = clip.files && !clip.text.contains(u'\n');
    if (picture || oneFile || found.kind == u"link") {
        QUrl url(clip.text.trimmed());
        if (picture || oneFile) {
            url = QUrl::fromLocalFile(picture ? clip.image : clip.text);
        }
        PaletteAction open = openWithAction(url);
        open.keys = u"Ctrl+O"_s;
        actions << open;
    }
    if (clip.files) {
        add(
            tr("Show in the folder"), u"folder"_s, u"Ctrl+Shift+O"_s,
            [path = clip.text.section(u'\n', 0, 0)] { return launch::showInFolder(path); },
            After::Hide);
    }
    add(clip.pinned ? tr("Unpin") : tr("Pin"), u"star"_s, u"Ctrl+."_s,
        changeClips([this, key, pinned = clip.pinned] { m_history.setPinned(key, !pinned); }));
    if (picture) {
        if (preferences::extensionOn(u"reader"_s)) {
            add(tr("Copy the text in the picture"), u"text"_s, {}, [this, key] {
                m_picker.readText(key);
                return tr("Reading...");
            });
        }
        add(tr("Save as a file"), u"download"_s, {}, [image = clip.image] {
            const QString path = outputPath({}, QStandardPaths::PicturesLocation, {}, u".png"_s);
            return QFile::copy(image, path) ? tr("Saved %1").arg(path)
                                            : tr("Could not write %1.").arg(path);
        });
    }
    if (isText) {
        sources::addUseIn(actions, u"text"_s, clip.text);
    } else if (picture || oneFile) {
        const QString path = picture ? clip.image : clip.text;
        sources::addUseIn(actions, Media::kindOf(path), path);
    }
    if (isText && preferences::extensionOn(u"snippets"_s)) {
        add(
            tr("Save as a snippet..."), u"plus"_s, {},
            [this, text = clip.text] {
                editSnippet({}, text);
                return QString();
            },
            After::Hide);
    }
    return actions + clipHistoryActions(key);
}

void Launcher::editThenPaste(const QString& text) {
    const bool paste = m_picker.canType();
    const PaletteItem row = item({}, tr("Edit"), u"icon:pen"_s, {});
    m_model.pushPage(
        {.title = tr("Edit, then paste"),
         .placeholder = tr("Edit the text"),
         .items = [row](const QString&) { return QList<PaletteItem>{row}; },
         .cover = {{u"kind"_s, u"form"_s},
                   {u"title"_s, tr("Edit, then paste")},
                   {u"submit"_s, paste ? tr("Paste") : tr("Copy")},
                   {u"fields"_s, QVariantList{QVariantMap{{u"name"_s, u"text"_s},
                                                          {u"title"_s, tr("Text")},
                                                          {u"description"_s, QString()},
                                                          {u"type"_s, u"lines"_s},
                                                          {u"choices"_s, QVariantList()},
                                                          {u"value"_s, text},
                                                          {u"required"_s, false},
                                                          {u"problem"_s, QString()}}}}},
         .onCover =
             [this, paste](const QString& event, const QVariant& values) {
                 if (event == u"submit") {
                     m_picker.use(values.toMap().value(u"text"_s).toString(), !paste);
                 }
                 return QString();
             }});
}

QList<PaletteItem> Launcher::clipboardCommands() {
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QString& keywords, const std::function<QString()>& run) {
        PaletteItem result =
            item(id, title, u"icon:"_s + icon,
                 {{.title = tr("Run"), .icon = u"play"_s, .run = run, .after = After::Hide}});
        result.keywords = {keywords};
        return result;
    };
    // By a hotkey the palette is not there to tell.
    const auto tell = [this](const QString& title, const QString& text) {
        if (m_palette.isVisible() || text.isEmpty()) {
            return text;
        }
        launch::notify(title, text);
        return QString();
    };
    return {command(u"clipboard.paste-next"_s, tr("Paste one after another"), u"numbers"_s,
                    u"sequentially sequence clipboard queue stack next"_s,
                    [this, tell] {
                        if (m_palette.isVisible()) {
                            m_picker.begin();
                        }
                        return tell(tr("Nothing pasted"),
                                    m_picker.pasteNext(m_palette.isVisible()));
                    }),
            command(u"clipboard.paste-reset"_s, tr("Start pasting at the newest again"), u"undo"_s,
                    u"reset sequence sequentially clipboard"_s, [this, tell] {
                        m_picker.resetSequence();
                        return tell(tr("Paste one after another"),
                                    tr("The next paste is the newest clip."));
                    })};
}

} // namespace daylayer::app
