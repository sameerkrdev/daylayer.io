// SPDX-License-Identifier: GPL-3.0-or-later
#include "picker.h"

#include "core/palette/snippet.h"
#include "launcher/clip_data.h"
#include "launcher/companion.h"
#include "preferences.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QLocale>
#include <QMimeData>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <tuple>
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
constexpr int kUsed = -1;           // That group.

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

Picker::Picker(ClipboardHistory& history, Companion& companion, core::PaletteStore& store,
               std::function<void()> hide, QObject* parent)
    : QObject(parent), m_history(history), m_companion(companion), m_store(store),
      m_hide(std::move(hide)) {}

void Picker::begin() {
    m_replacing = false;
    m_gathered.clear();
    m_history.update();
    m_canType = Companion::canTypeNow();
    m_canPaste = Companion::canPaste();
}

void Picker::leaveOutLast() {
    if (!m_gathered.isEmpty()) {
        m_gathered.removeLast();
    }
}

void Picker::readAgain() {
    m_uses = EmojiUses();
    refresh();
}

void Picker::loadEmoji() {
    if (!m_emoji.isEmpty()) {
        return;
    }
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
    for (Known& emoji : m_emoji) {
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
    emit argumentsWanted(keyword); // Opens the page, which begins anew.
    m_replacing = true;
    m_canType = true;
}

QStringList Picker::emojiGroups() {
    QStringList result;
    for (const Group& group : kGroups) {
        result.append(tr(group.name));
    }
    return result;
}

QList<Picker::Emoji> Picker::findEmoji(const QString& query, int group, int tone) {
    loadEmoji();
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    const QDateTime now = QDateTime::currentDateTime();
    QList<const Known*> found;
    if (group == kUsed && terms.isEmpty()) {
        for (const QString& text : m_uses.frequent(now, kFrequent)) {
            const auto emoji = std::ranges::find(m_emoji, text, &Known::text);
            if (emoji != m_emoji.end()) {
                found.append(&*emoji);
            }
        }
    } else {
        for (const Known& emoji : std::as_const(m_emoji)) {
            const bool inGroup = group < 0 || emoji.group == group;
            if (inGroup && hasEvery(terms, emoji.words + u' ' + m_uses.words(emoji.text))) {
                found.append(&emoji);
            }
        }
        if (!terms.isEmpty()) {
            // Pinned, the most used, names that start with it; the rest keep Unicode's order.
            const auto rank = [this, &now, &query](const Known* emoji) {
                return std::tuple(m_uses.pinned(emoji->text), m_uses.score(emoji->text, now),
                                  emoji->name.startsWith(query, Qt::CaseInsensitive));
            };
            std::ranges::stable_sort(found, std::ranges::greater{}, rank);
        }
    }
    QList<Emoji> result;
    for (const Known* emoji : found) {
        result.append({.text = emoji->tone ? withTone(emoji->text, tone) : emoji->text,
                       .base = emoji->text,
                       .name = emoji->name,
                       .group = emoji->group,
                       .tone = emoji->tone,
                       .pinned = m_uses.pinned(emoji->text),
                       .words = m_uses.words(emoji->text)});
    }
    return result;
}

QList<Picker::Emoji> Picker::suggest(const QString& query, int tone) {
    const bool none = m_uses.frequent(QDateTime::currentDateTime(), 1).isEmpty();
    return findEmoji(query, query.trimmed().isEmpty() && none ? 0 : kUsed, tone);
}

void Picker::countEmoji(const QStringList& bases) {
    for (const QString& base : bases) {
        m_uses.use(base, QDateTime::currentDateTime());
    }
}

void Picker::pinEmoji(const QString& base, bool pinned) {
    m_uses.setPinned(base, pinned);
}

void Picker::setEmojiWords(const QString& base, const QString& words) {
    m_uses.setWords(base, words);
}

QList<Picker::FoundClip> Picker::findClips(const QString& query, const QString& kind) const {
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    QList<FoundClip> result;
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
        if (kind.isEmpty() || kind == clipKind) {
            result.append({.clip = clip, .kind = clipKind, .colour = colour, .page = page});
        }
    }
    return result;
}

QList<core::PaletteStore::Entry> Picker::findSnippets(const QString& query,
                                                      const QString& tag) const {
    QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    QStringList tags = terms.filter(QRegularExpression(u"^#."_s));
    for (QString& one : tags) {
        terms.removeOne(one);
        one = one.sliced(1);
    }
    if (!tag.isEmpty()) {
        tags.append(tag);
    }
    QList<core::PaletteStore::Entry> found;
    for (const core::PaletteStore::Entry& snippet : m_store.snippets()) {
        const bool tagged = std::ranges::all_of(tags, [&snippet](const QString& one) {
            return snippet.tags.contains(one, Qt::CaseInsensitive);
        });
        if (tagged && hasEvery(terms, snippet.name + u' ' + snippet.keyword + u' ' +
                                          snippet.tags.join(u' ') + u' ' + snippet.value)) {
            found.append(snippet);
        }
    }
    const QString typed = query.trimmed();
    std::ranges::stable_sort(found, std::greater(), [&typed](const core::PaletteStore::Entry& s) {
        return std::pair(!s.keyword.isEmpty() && s.keyword.compare(typed, Qt::CaseInsensitive) == 0,
                         s.pinned);
    });
    return found;
}

void Picker::use(const QString& text, bool copy) {
    if (!copy && m_canType) {
        m_canType = false; // The companion types once per shortcut.
        m_canPaste = false;
        m_hide();
        m_companion.type(text);
        return;
    }
    QGuiApplication::clipboard()->setText(text); // While the palette has the keyboard.
    m_hide();
    if (!copy) {
        paste();
    }
}

void Picker::paste() {
    if (std::exchange(m_canPaste, false)) {
        Companion::paste();
    }
}

void Picker::useClip(const QString& key, bool copy, bool plain) {
    const QList<Clip> clips = m_history.clips();
    const auto clip = std::ranges::find(clips, key, &Clip::key);
    if (clip == clips.end()) {
        return;
    }
    if (m_sequence.value(0) == key) {
        m_sequence.removeFirst();
        m_lastPaste = QDateTime::currentDateTime();
    } else {
        m_sequence.clear(); // Another clip ends pasting one after another.
    }
    // It is no new copy, and stays where it is unless the user wants it at the top.
    // shortcut: a picture is reported back packed in another way and goes to the top in any case;
    // compare what it shows if someone minds.
    setOwn(clip->text.toUtf8());
    if (preferences::clipboardToTop() && m_sequence.isEmpty()) {
        m_history.moveToTop(key);
    }
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): refresh() makes the list anew.
    const Clip chosen = *clip;
    refresh();
    if (chosen.image.isEmpty() && (plain || (!chosen.files && !copy && m_canType))) {
        use(chosen.text, copy);
        return;
    }
    copyClip(chosen);
    m_hide();
    if (!copy) {
        paste();
    }
}

void Picker::useJoined(const QStringList& keys, bool copy) {
    const QList<Clip> clips = m_history.clips();
    QStringList texts;
    for (const QString& key : keys) {
        const auto clip = std::ranges::find(clips, key, &Clip::key);
        if (clip != clips.end() && clip->image.isEmpty()) {
            texts.append(clip->text);
        }
    }
    if (!texts.isEmpty()) {
        use(texts.join(u'\n'), copy);
    }
}

void Picker::readText(const QString& key) {
    if (m_reading) {
        return;
    }
    m_reading = true;
    // A picture clip's key is its file.
    readPictureFile(key, this, [this](const Reading& reading) {
        m_reading = false;
        emit pictureRead(reading);
    });
}

void Picker::copyClip(const Clip& clip) {
    if (!clip.image.isEmpty()) {
        QGuiApplication::clipboard()->setImage(QImage(clip.image));
        return;
    }
    auto* data = new QMimeData; // The clipboard owns it.
    if (clip.files) {
        QList<QUrl> urls;
        QStringList uris;
        for (const QString& path : clip.text.split(u'\n')) {
            urls.append(QUrl::fromLocalFile(path));
            uris.append(urls.last().toString(QUrl::FullyEncoded));
        }
        data->setUrls(urls);
        // What GNOME Files pastes as files.
        data->setData(u"x-special/gnome-copied-files"_s, (u"copy\n"_s + uris.join(u'\n')).toUtf8());
    } else { // With the formatting it was copied with (CLP-061).
        if (!clip.html.isEmpty()) {
            data->setHtml(clip.html);
        }
        if (!clip.rtf.isEmpty()) {
            data->setData(u"text/rtf"_s, clip.rtf.toUtf8());
        }
    }
    data->setText(clip.text);
    QGuiApplication::clipboard()->setMimeData(data);
}

void Picker::setOwn(const QByteArray& copied) {
    m_own = copied;
    m_ownSince.start();
}

bool Picker::isOwn(const QByteArray& copied, bool justNow) const {
    constexpr int kMs = 2000; // For it to come back from the desktop.
    return !m_own.isEmpty() && m_own == copied && !(justNow && m_ownSince.hasExpired(kMs));
}

void Picker::startSequence(const QStringList& keys) {
    if (!keys.isEmpty()) {
        m_sequence = keys;
        m_chosenOrder = true;
        useClip(keys.first(), false, preferences::clipboardPlain());
    }
}

void Picker::resetSequence() {
    m_sequence.clear();
    m_lastPaste = {};
    m_chosenOrder = false;
}

QString Picker::pasteNext(bool inPalette) {
    if (!Companion::isRunning()) {
        return tr("This needs Daylayer's GNOME extension.");
    }
    QList<Clip> clips = m_history.clips();
    std::ranges::stable_sort(clips, std::greater(), &Clip::copied);
    if (clips.isEmpty()) {
        return tr("The clipboard history is empty.");
    }
    const QDateTime now = QDateTime::currentDateTime();
    const bool running = m_chosenOrder && !m_sequence.isEmpty();
    if (!running && sequenceRestarts(m_lastPaste, clips.constFirst().copied, now,
                                     preferences::sequenceSeconds())) {
        resetSequence();
        for (const Clip& clip : std::as_const(clips)) {
            m_sequence.append(clip.key());
        }
    }
    auto clip = clips.cend();
    while (clip == clips.cend() && !m_sequence.isEmpty()) { // Some may be deleted since.
        clip = std::ranges::find(std::as_const(clips), m_sequence.takeFirst(), &Clip::key);
    }
    m_lastPaste = now;
    if (clip == clips.cend()) {
        return tr("That was the oldest clip.");
    }
    std::optional<ClipData> data = clipData(*clip);
    if (!data) {
        return tr("The picture is gone.");
    }
    const bool isText = clip->image.isEmpty() && !clip->files;
    if (isText && preferences::sequenceNewLine()) {
        data->data += '\n';
    }
    setOwn(clip->files ? clip->text.toUtf8() : data->data);
    if (!inPalette) {
        m_companion.pasteThis(data->type, data->data, [] {});
        return {};
    }
    if (isText) {
        use(QString::fromUtf8(data->data), false);
        return {};
    }
    copyClip(*clip);
    m_hide();
    paste();
    return {};
}

QString Picker::fillSnippet(const QString& name, const QHash<QString, QString>& arguments,
                            bool focused) const {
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
    context.arguments = arguments;
    return core::expandSnippet(snippet->value, context);
}

void Picker::useSnippet(const QString& name, const QHash<QString, QString>& arguments, bool copy) {
    const QString text = fillSnippet(name, arguments);
    if (text.isEmpty()) {
        return;
    }
    if (!copy && std::exchange(m_replacing, false)) {
        m_hide();
        m_companion.replaceKeyword(text);
    } else {
        use(text, copy);
    }
}

} // namespace daylayer::app
