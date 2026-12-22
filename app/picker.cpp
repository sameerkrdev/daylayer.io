// SPDX-License-Identifier: GPL-3.0-or-later
#include "picker.h"

#include "core/palette/palette_store.h"
#include "core/palette/snippet.h"
#include "launcher/clipboard_history.h"
#include "launcher/companion.h"
#include "preferences.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QLocale>
#include <QMimeData>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <array>
#include <functional>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

struct Group {
    const char* name;
    QStringView first; // Its first emoji in Unicode's order, which emoji.tsv keeps.
};

// Unicode's emoji groups, then the symbols that emoji.tsv adds (their words are "symbol").
// NOLINTBEGIN(modernize-use-designated-initializers): a table.
const std::array kGroups{
    Group{QT_TRANSLATE_NOOP("Picker", "Smileys"), u"😀"},
    Group{QT_TRANSLATE_NOOP("Picker", "People"), u"👋"},
    Group{QT_TRANSLATE_NOOP("Picker", "Animals and nature"), u"🐵"},
    Group{QT_TRANSLATE_NOOP("Picker", "Food and drink"), u"🍇"},
    Group{QT_TRANSLATE_NOOP("Picker", "Travel and places"), u"🌍"},
    Group{QT_TRANSLATE_NOOP("Picker", "Activities"), u"🎃"},
    Group{QT_TRANSLATE_NOOP("Picker", "Objects"), u"👓"},
    Group{QT_TRANSLATE_NOOP("Picker", "Symbols"), u"🏧"},
    Group{QT_TRANSLATE_NOOP("Picker", "Flags"), u"🏁"},
    Group{QT_TRANSLATE_NOOP("Picker", "Characters"), u"→"},
};
// NOLINTEND(modernize-use-designated-initializers)
constexpr int kCharacters = static_cast<int>(kGroups.size()) - 1;

constexpr qsizetype kFrequent = 32; // Emoji in the "Frequently used" group.

QString kindOf(const Clip& clip, const QString& colour) {
    if (!clip.image.isEmpty()) {
        return u"picture"_s;
    }
    if (clip.files) {
        return u"files"_s;
    }
    if (!colour.isEmpty()) {
        return u"colour"_s;
    }
    if (isLink(clip.text)) {
        return u"link"_s;
    }
    return isEmail(clip.text) ? u"email"_s : u"text"_s;
}

bool hasEvery(const QStringList& terms, const QString& text) {
    return std::ranges::all_of(
        terms, [&text](const QString& term) { return text.contains(term, Qt::CaseInsensitive); });
}

} // namespace

Picker::Picker(QQmlEngine& engine, ClipboardHistory& history, Companion& companion,
               core::PaletteStore& store, QObject* parent)
    : QObject(parent), m_engine(engine), m_history(history), m_companion(companion),
      m_store(store) {}

void Picker::readAgain() {
    m_uses = EmojiUses();
    refresh();
}

void Picker::show(const QString& tab, const QString& activationToken) {
    if (m_emoji.isEmpty()) {
        QFile file(u":/daylayer/emoji.tsv"_s);
        if (file.open(QIODevice::ReadOnly)) {
            int group = 0;
            for (const QString& line : QString::fromUtf8(file.readAll()).split(u'\n')) {
                const QStringList fields = line.split(u'\t');
                if (fields.size() < 3) {
                    continue;
                }
                const auto* const next = std::ranges::find(kGroups, fields.at(0), &Group::first);
                if (fields.at(2) == u"symbol") {
                    group = kCharacters;
                } else if (next != kGroups.end()) {
                    group = static_cast<int>(next - kGroups.begin());
                }
                m_emoji.append({.text = fields.at(0),
                                .name = fields.at(1),
                                .words = (fields.at(1) + u' ' + fields.at(2)).toLower(),
                                .group = group,
                                .tone = fields.value(3) == u"tone"});
            }
        }
        addEmojiWords();
    }
    m_replacing = false;
    if (m_window.isNull()) {
        QQmlComponent component(&m_engine, "Daylayer", "PickerWindow");
        QObject* object =
            component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
        m_window = qobject_cast<QQuickWindow*>(object);
        if (m_window.isNull()) {
            qWarning().noquote() << "Could not load the picker:" << component.errorString();
            delete object;
            return;
        }
    }
    m_history.update();
    Companion::watchClipboard(preferences::paletteClipboard());
    refresh();
    m_window->setProperty("tab", tab);
    if (!activationToken.isEmpty()) {
        // Qt's Wayland plugin consumes and clears this variable in requestActivate().
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
    // After show(): the companion places the window when it takes the keyboard.
    m_canType = Companion::placeAtCursor();
    m_canPaste = Companion::canPaste();
    emit canTypeChanged();
}

void Picker::addEmojiWords() {
    QStringList languages;
    for (const QString& name : QLocale::system().uiLanguages()) {
        languages.append(name.section(u'-', 0, 0));
    }
    languages.removeDuplicates();
    QHash<QString, QString> words;
    for (const QString& language : std::as_const(languages)) {
        QFile file(u":/daylayer/words/%1.tsv"_s.arg(language)); // Not there for English.
        if (file.open(QIODevice::ReadOnly)) {
            for (const QString& line : QString::fromUtf8(file.readAll()).split(u'\n')) {
                words[line.section(u'\t', 0, 0)] += u' ' + line.section(u'\t', 1);
            }
        }
    }
    for (Emoji& emoji : m_emoji) {
        emoji.words += words.value(emoji.text).toLower();
    }
}

void Picker::expand(const QString& keyword) {
    const QList<core::PaletteStore::Entry>& snippets = m_store.snippets();
    const auto snippet = std::ranges::find(snippets, keyword, &core::PaletteStore::Entry::keyword);
    if (keyword.isEmpty() || snippet == snippets.end()) {
        return;
    }
    if (core::snippetArguments(snippet->value).isEmpty()) {
        m_companion.replaceKeyword(fillSnippet(snippet->name, {}, false));
        return;
    }
    show(u"snippets"_s, {});
    if (!m_window.isNull()) {
        m_replacing = true;
        m_canType = true;
        emit canTypeChanged();
        QMetaObject::invokeMethod(m_window, "askSnippet", Q_ARG(QVariant, QVariant(snippet->name)));
    }
}

void Picker::refresh() {
    ++m_revision;
    emit clipsChanged();
}

QVariantList Picker::groups() {
    QVariantList result;
    for (const Group& group : kGroups) {
        result.append(
            QVariantMap{{u"name"_s, tr(group.name)}, {u"icon"_s, group.first.toString()}});
    }
    return result;
}

bool Picker::historyOn() {
    return preferences::paletteClipboard();
}

bool Picker::paused() const {
    return m_history.paused();
}

bool Picker::hasFrequent() const {
    return !m_uses.frequent(QDateTime::currentDateTime(), 1).isEmpty();
}

QVariantList Picker::findEmoji(const QString& query, int group, int tone) const {
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    const QDateTime now = QDateTime::currentDateTime();
    QList<const Emoji*> found;
    if (group < 0 && terms.isEmpty()) {
        for (const QString& text : m_uses.frequent(now, kFrequent)) {
            const auto emoji = std::ranges::find(m_emoji, text, &Emoji::text);
            if (emoji != m_emoji.end()) {
                found.append(&*emoji);
            }
        }
    } else {
        for (const Emoji& emoji : m_emoji) {
            if (terms.isEmpty() ? emoji.group == group
                                : hasEvery(terms, emoji.words + u' ' + m_uses.words(emoji.text))) {
                found.append(&emoji);
            }
        }
        if (!terms.isEmpty()) {
            // Pinned, then the most used; the rest keep Unicode's order.
            const auto rank = [this, &now](const Emoji* emoji) {
                return std::pair(m_uses.pinned(emoji->text), m_uses.score(emoji->text, now));
            };
            std::ranges::stable_sort(found, std::ranges::greater{}, rank);
        }
    }
    QVariantList result;
    for (const Emoji* emoji : found) {
        result.append(
            QVariantMap{{u"text"_s, emoji->tone ? withTone(emoji->text, tone) : emoji->text},
                        {u"base"_s, emoji->text},
                        {u"name"_s, emoji->name},
                        {u"tone"_s, emoji->tone},
                        {u"pinned"_s, m_uses.pinned(emoji->text)},
                        {u"words"_s, m_uses.words(emoji->text)}});
    }
    return result;
}

QStringList Picker::tones(const QString& base) {
    QStringList result;
    constexpr int kTones = 5;
    for (int tone = 0; tone <= kTones; ++tone) {
        result.append(withTone(base, tone));
    }
    return result;
}

void Picker::pickEmoji(const QString& base, const QString& text, bool copy) {
    m_uses.use(base, QDateTime::currentDateTime());
    refresh();
    if (copy) {
        this->copy(text);
    } else {
        pick(text);
    }
}

void Picker::pickAllEmoji(const QStringList& bases, const QString& text, bool copy) {
    for (const QString& base : bases) {
        m_uses.use(base, QDateTime::currentDateTime());
    }
    refresh();
    if (copy) {
        this->copy(text);
    } else {
        pick(text);
    }
}

void Picker::pinEmoji(const QString& base, bool pinned) {
    m_uses.setPinned(base, pinned);
    refresh();
}

void Picker::setEmojiWords(const QString& base, const QString& words) {
    m_uses.setWords(base, words);
    refresh();
}

QString Picker::codePoints(const QString& text) {
    return app::codePoints(text);
}

QVariantList Picker::findClips(const QString& query, const QString& kind) const {
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    const QDateTime now = QDateTime::currentDateTime();
    QVariantList result;
    for (const Clip& clip : m_history.clips()) {
        const QString page = m_pageTitles.value(clip.text.trimmed());
        if (!terms.isEmpty()) {
            const QString inPicture =
                clip.image.isEmpty() || !m_textOf ? QString() : m_textOf(clip.image);
            const QString everything =
                clip.title + u' ' + page + u' ' + clip.text + u' ' + inPicture;
            const bool found = std::ranges::all_of(terms, [&](const QString& term) {
                const bool textOnly = term.startsWith(u"text:"_s, Qt::CaseInsensitive);
                return textOnly ? (clip.text + u' ' + inPicture)
                                      .contains(term.sliced(5), Qt::CaseInsensitive)
                                : everything.contains(term, Qt::CaseInsensitive);
            });
            if (!found) {
                continue;
            }
        }
        const QString colour = colourOf(clip.text);
        const QString clipKind = kindOf(clip, colour);
        if (!kind.isEmpty() && kind != clipKind && (kind != u"link" || clipKind != u"email")) {
            continue;
        }
        QStringList details{agoText(clip.copied, now), sizeText(clip)};
        if (!clip.source.isEmpty()) {
            details.append(clip.source);
        }
        result.append(QVariantMap{{u"key"_s, clip.key()},
                                  {u"text"_s, clip.text},
                                  {u"image"_s, clip.image.isEmpty()
                                                   ? QString()
                                                   : QUrl::fromLocalFile(clip.image).toString()},
                                  {u"pinned"_s, clip.pinned},
                                  {u"kind"_s, clipKind},
                                  {u"colour"_s, colour},
                                  {u"title"_s, clip.title},
                                  {u"page"_s, page},
                                  {u"html"_s, !clip.html.isEmpty()},
                                  {u"details"_s, details.join(u"  ·  "_s)}});
    }
    return result;
}

QVariantList Picker::findSnippets(const QString& query) const {
    QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    const QStringList tags = terms.filter(QRegularExpression(u"^#."_s));
    for (const QString& tag : tags) {
        terms.removeOne(tag);
    }
    QList<core::PaletteStore::Entry> found;
    for (const core::PaletteStore::Entry& snippet : m_store.snippets()) {
        const bool tagged = std::ranges::all_of(tags, [&snippet](const QString& tag) {
            return snippet.tags.contains(tag.sliced(1), Qt::CaseInsensitive);
        });
        if (tagged && hasEvery(terms, snippet.name + u' ' + snippet.keyword + u' ' +
                                          snippet.tags.join(u' ') + u' ' + snippet.value)) {
            found.append(snippet);
        }
    }
    const QString typed = query.trimmed();
    std::ranges::stable_sort(found, std::greater(), [&typed](const core::PaletteStore::Entry& s) {
        return std::pair(s.pinned, !s.keyword.isEmpty() &&
                                       s.keyword.compare(typed, Qt::CaseInsensitive) == 0);
    });
    QVariantList result;
    for (const core::PaletteStore::Entry& snippet : std::as_const(found)) {
        QVariantList arguments;
        for (const core::SnippetArgument& argument : core::snippetArguments(snippet.value)) {
            arguments.append(QVariantMap{{u"name"_s, argument.name},
                                         {u"fallback"_s, argument.fallback},
                                         {u"options"_s, argument.options}});
        }
        result.append(QVariantMap{{u"name"_s, snippet.name},
                                  {u"text"_s, snippet.value},
                                  {u"keyword"_s, snippet.keyword},
                                  {u"tags"_s, snippet.tags},
                                  {u"pinned"_s, snippet.pinned},
                                  {u"arguments"_s, arguments}});
    }
    return result;
}

void Picker::pick(const QString& text) {
    if (m_canType) {
        m_canType = false; // The companion types once per shortcut.
        m_canPaste = false;
        hide();
        m_companion.type(text);
        return;
    }
    copy(text);
    paste();
}

void Picker::paste() {
    if (std::exchange(m_canPaste, false)) {
        Companion::paste();
    }
}

void Picker::copy(const QString& text) {
    QGuiApplication::clipboard()->setText(text); // While this window has the keyboard.
    hide();
}

void Picker::pickClip(const QString& key, bool other) {
    const QList<Clip> clips = m_history.clips();
    const auto clip = std::ranges::find(clips, key, &Clip::key);
    if (clip == clips.end()) {
        return;
    }
    if (m_sequence.value(0) == key) {
        m_sequence.removeFirst();
    } else {
        m_sequence.clear(); // Another clip ends pasting one after another.
    }
    if (preferences::clipboardToTop() && m_sequence.isEmpty()) {
        m_history.moveToTop(key);
    }
    refresh();
    const bool copy = (preferences::clipboardPrimary() == u"copy") != other;
    if (clip->image.isEmpty() && !clip->files && !copy) {
        pick(clip->text);
        return;
    }
    copyClip(*clip);
    if (!copy) {
        paste();
    }
}

void Picker::pickJoined(const QStringList& keys, bool copy) {
    const QList<Clip> clips = m_history.clips();
    QStringList texts;
    for (const QString& key : keys) {
        const auto clip = std::ranges::find(clips, key, &Clip::key);
        if (clip != clips.end() && clip->image.isEmpty()) {
            texts.append(clip->text);
        }
    }
    if (texts.isEmpty()) {
        return;
    }
    if (copy) {
        this->copy(texts.join(u'\n'));
    } else {
        pick(texts.join(u'\n'));
    }
}

void Picker::copyHtml(const QString& key) {
    const QList<Clip> clips = m_history.clips();
    const auto clip = std::ranges::find(clips, key, &Clip::key);
    if (clip != clips.end()) {
        copy(clip->html);
    }
}

void Picker::readText(const QString& key) {
    if (m_reading) {
        return;
    }
    m_reading = true;
    refresh();
    // A picture clip's key is its file.
    readPictureFile(key, this, [this](const Reading& reading) {
        m_reading = false;
        refresh();
        if (m_window.isNull() || !m_window->isVisible()) {
            return; // Closed meanwhile.
        }
        if (reading.onlyText()) {
            copy(reading.text);
            return;
        }
        hide();
        emit pictureRead(reading);
    });
}

void Picker::copyClip(const Clip& clip) {
    const QString& text = clip.text;
    if (!clip.image.isEmpty()) {
        QGuiApplication::clipboard()->setImage(QImage(clip.image));
    } else if (clip.files) {
        auto* data = new QMimeData; // The clipboard owns it.
        QList<QUrl> urls;
        QStringList uris;
        for (const QString& path : text.split(u'\n')) {
            urls.append(QUrl::fromLocalFile(path));
            uris.append(urls.last().toString(QUrl::FullyEncoded));
        }
        data->setUrls(urls);
        // What GNOME Files pastes as files.
        data->setData(u"x-special/gnome-copied-files"_s, (u"copy\n"_s + uris.join(u'\n')).toUtf8());
        data->setText(text);
        QGuiApplication::clipboard()->setMimeData(data);
    } else {
        auto* data = new QMimeData; // With the formatting it was copied with (CLP-061).
        data->setText(text);
        if (!clip.html.isEmpty()) {
            data->setHtml(clip.html);
        }
        if (!clip.rtf.isEmpty()) {
            data->setData(u"text/rtf"_s, clip.rtf.toUtf8());
        }
        QGuiApplication::clipboard()->setMimeData(data);
    }
    hide();
}

void Picker::startSequence(const QStringList& keys) {
    m_sequence = keys;
    if (!keys.isEmpty()) {
        pickClip(keys.first(), false);
    }
}

void Picker::renameClip(const QString& key, const QString& title) {
    m_history.setTitle(key, title);
    refresh();
}

void Picker::saveSnippet(const QString& key, const QString& name) {
    const QList<Clip> clips = m_history.clips();
    const auto clip = std::ranges::find(clips, key, &Clip::key);
    if (clip != clips.end() && clip->image.isEmpty() && !name.trimmed().isEmpty()) {
        m_store.addSnippet({.name = name.trimmed(), .value = clip->text});
        refresh();
    }
}

void Picker::removeRecent(int minutes) {
    m_history.removeSince(QDateTime::currentDateTime().addSecs(-qint64{minutes} * 60));
    refresh();
}

QString Picker::fillSnippet(const QString& name, const QVariantMap& arguments, bool focused) const {
    const QList<core::PaletteStore::Entry>& snippets = m_store.snippets();
    const auto find = [&snippets](const QString& wanted) {
        auto at = std::ranges::find(snippets, wanted, &core::PaletteStore::Entry::name);
        return at != snippets.end()
                   ? at
                   : std::ranges::find(snippets, wanted, &core::PaletteStore::Entry::keyword);
    };
    const auto snippet = find(name);
    if (snippet == snippets.end()) {
        return {};
    }
    const QClipboard* clipboard = QGuiApplication::clipboard();
    // {clipboard offset=N}: the copied text now, then older texts of the history.
    QList<Clip> clips = m_history.clips();
    std::ranges::stable_sort(clips, std::greater(), &Clip::copied);
    QStringList texts;
    if (focused) {
        texts.append(clipboard->text());
    }
    for (const Clip& clip : std::as_const(clips)) {
        if (clip.image.isEmpty() && (texts.size() != 1 || clip.text != texts.constFirst())) {
            texts.append(clip.text);
        }
    }
    core::SnippetContext context{.now = QDateTime::currentDateTime(),
                                 .clipboard = texts,
                                 .selection = focused && clipboard->supportsSelection()
                                                  ? clipboard->text(QClipboard::Selection)
                                                  : QString(),
                                 .snippet = [find, &snippets](const QString& other) {
                                     const auto at = find(other);
                                     return at == snippets.end() ? QString() : at->value;
                                 }};
    for (auto it = arguments.cbegin(); it != arguments.cend(); ++it) {
        context.arguments.insert(it.key(), it.value().toString());
    }
    return core::expandSnippet(snippet->value, context);
}

void Picker::pickSnippet(const QString& name, const QVariantMap& arguments, bool copy) {
    const QString text = fillSnippet(name, arguments, true);
    if (text.isEmpty()) {
        return;
    }
    if (copy) {
        this->copy(text);
    } else if (std::exchange(m_replacing, false)) {
        hide();
        m_companion.replaceKeyword(text);
    } else {
        pick(text);
    }
}

void Picker::removeSnippet(const QString& name) {
    m_store.removeSnippet(name);
    refresh();
}

void Picker::pinSnippet(const QString& name, bool pinned) {
    const QList<core::PaletteStore::Entry>& snippets = m_store.snippets();
    const auto at = std::ranges::find(snippets, name, &core::PaletteStore::Entry::name);
    if (at != snippets.end()) {
        core::PaletteStore::Entry changed = *at;
        changed.pinned = pinned;
        m_store.replaceSnippet(name, changed);
        refresh();
    }
}

void Picker::duplicateSnippet(const QString& name) {
    const QList<core::PaletteStore::Entry>& snippets = m_store.snippets();
    const auto at = std::ranges::find(snippets, name, &core::PaletteStore::Entry::name);
    if (at == snippets.end()) {
        return;
    }
    core::PaletteStore::Entry copy = *at;
    copy.keyword.clear(); // A keyword finds one snippet.
    copy.name = tr("%1 copy").arg(name);
    for (int number = 2;
         std::ranges::find(snippets, copy.name, &core::PaletteStore::Entry::name) != snippets.end();
         ++number) {
        copy.name = tr("%1 copy %2").arg(name).arg(number);
    }
    m_store.importSnippets({copy});
    refresh();
}

void Picker::editSnippet(const QString& name) {
    hide();
    emit editWanted(name);
}

void Picker::pin(const QString& key, bool pinned) {
    m_history.setPinned(key, pinned);
    refresh();
}

void Picker::remove(const QString& key) {
    m_history.remove(key);
    refresh();
}

void Picker::clear() {
    m_history.clear();
    refresh();
}

void Picker::setPaused(bool paused) {
    m_history.setPaused(paused);
    refresh();
}

void Picker::runCommand(const QString& id) {
    hide();
    emit commandWanted(id);
}

void Picker::hide() {
    if (!m_window.isNull()) {
        m_window->hide();
    }
}

} // namespace daylayer::app
