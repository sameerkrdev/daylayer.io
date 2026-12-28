// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "launcher/clipboard_history.h"
#include "launcher/emoji_uses.h"
#include "vision/picture_reader.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QStringList>

#include <functional>

namespace daylayer::app {

class Companion;

// What the palette's pages for emoji, the clipboard history and snippets find and pick (CMD-012,
// CLP). A pick is typed into the app that had the keyboard where the companion can (ADR 0015),
// pasted there with Ctrl+V where it cannot (ADR 0041), and copied otherwise.
class Picker : public QObject {
    Q_OBJECT

public:
    // `hide` closes the palette, so that the app gets the keyboard back.
    Picker(ClipboardHistory& history, Companion& companion, core::PaletteStore& store,
           std::function<void()> hide, QObject* parent = nullptr);

    // One of the pages opens, or the palette opens with one: whether a pick can be pasted.
    void begin();
    void closed() { m_replacing = false; }
    // Puts the snippet with this keyword in place of the keyword, which was typed in an app
    // (CLP-032). argumentsWanted() comes first if it has something to ask.
    void expand(const QString& keyword);
    // Titles of web pages, by their address, for clips that are links (CLP-065).
    void setPageTitles(const QHash<QString, QString>& titles) { m_pageTitles = titles; }
    // The clipboard history or the snippets changed.
    void refresh() { emit clipsChanged(); }
    // The text known of a picture's file, to find it by (TextIndex).
    void setTextOf(const std::function<QString(const QString&)>& textOf) { m_textOf = textOf; }
    // Whether a pick goes into the app that had the keyboard: a text, or a picture or file.
    [[nodiscard]] bool canType() const { return m_canType || m_canPaste; }
    [[nodiscard]] bool canPaste() const { return m_canPaste; }
    // Reads the used, pinned and named emoji again, after a backup was put back.
    void readAgain();

    // What was gathered to use as one, in order: clips by their keys, or emoji.
    [[nodiscard]] const QStringList& gathered() const { return m_gathered; }
    void gather(const QString& one) { m_gathered.append(one); }
    void leaveOut(const QString& one) { m_gathered.removeOne(one); }
    void leaveOutLast();

    struct Emoji {
        QString text; // With the skin tone asked for.
        QString base; // Without one.
        QString name;
        int group = 0;
        bool tone = false; // It takes one.
        bool pinned = false;
        QString words; // The user's own search words.
    };
    // Unicode's emoji groups, then the symbols.
    [[nodiscard]] static QStringList emojiGroups();
    // Emoji whose name, words or the user's own words have every word of `query`, pinned and
    // most used first; or with no query those of `group`, -1 being the pinned and most used, -2
    // all. `tone` 1 to 5 is a skin tone, put on the emoji that take one.
    [[nodiscard]] QList<Emoji> findEmoji(const QString& query, int group, int tone);
    // For ":" and a word in the palette: the used ones for no word, else as findEmoji().
    [[nodiscard]] QList<Emoji> suggest(const QString& query, int tone);
    void countEmoji(const QStringList& bases); // As used.
    void pinEmoji(const QString& base, bool pinned);
    void setEmojiWords(const QString& base, const QString& words);

    struct FoundClip {
        Clip clip;
        QString kind;   // "text", "link", "email", "colour", "picture" or "files".
        QString colour; // "#aarrggbb" of a colour.
        QString page;   // The title of a link's web page, where a bookmark has it.
    };
    // Clips with every word of `query` in their text or name, or in the text read in a picture,
    // where alone a word after "text:" counts, pinned first, of one `kind`; empty for all.
    [[nodiscard]] QList<FoundClip> findClips(const QString& query, const QString& kind) const;
    // Pastes or copies a clip; `plain` without its formatting, and files as their paths.
    void useClip(const QString& key, bool copy, bool plain);
    // The texts of `keys`, one per line (CLP-063).
    void useJoined(const QStringList& keys, bool copy);
    // Copies the text in a clip's picture. pictureRead() follows instead when there is a code in
    // it, or no text.
    void readText(const QString& key);

    // Pastes `keys` one clip at a time: the first now, the others when they are picked, or with
    // pasteNext().
    void startSequence(const QStringList& keys);
    // The clip to paste next after startSequence(); empty when there is none.
    [[nodiscard]] QString nextClip() const {
        return m_chosenOrder ? m_sequence.value(0) : QString();
    }
    // Pastes the newest clip, and the one before it the next time (ADR 0046). `inPalette`: the
    // palette is open and has the keyboard. A message when it could not.
    [[nodiscard]] QString pasteNext(bool inPalette);
    void resetSequence();
    // Whether this was copied by picking it from the history, so that it is no new copy: just now,
    // or at any time for what is found on the clipboard rather than reported.
    [[nodiscard]] bool isOwn(const QByteArray& copied, bool justNow = true) const;

    // Snippets with every word of `query` in their name, keyword, tags or text, a "#word" being a
    // tag, and with `tag` when it is not empty: the one whose keyword is the query, then pinned.
    [[nodiscard]] QList<core::PaletteStore::Entry> findSnippets(const QString& query,
                                                                const QString& tag) const;
    // A snippet filled in ({date}, {clipboard}, `arguments` by name...). `focused`: a Daylayer
    // window has the keyboard, without which GNOME does not say what is copied; then the
    // clipboard history does, if it is on.
    [[nodiscard]] QString fillSnippet(const QString& name, const QHash<QString, QString>& arguments,
                                      bool focused = true) const;
    void useSnippet(const QString& name, const QHash<QString, QString>& arguments, bool copy);

    // Types, pastes or copies `text`, and closes the palette.
    void use(const QString& text, bool copy);

signals:
    void clipsChanged();
    void pictureRead(const Reading& reading);
    // The palette is to show the snippet with this keyword and ask for its arguments.
    void argumentsWanted(const QString& keyword);

private:
    struct Known {
        QString text;
        QString name;
        QString words; // The name and search words, in lower case.
        int group = 0;
        bool tone = false;
    };
    static void copyClip(const Clip& clip);
    // What was just copied, into the app that had the keyboard.
    void paste();
    void setOwn(const QByteArray& copied);
    void loadEmoji();
    // What the user's languages call the emoji, after the English words.
    void addEmojiWords();

    ClipboardHistory& m_history;
    Companion& m_companion;
    core::PaletteStore& m_store;
    std::function<void()> m_hide;
    QList<Known> m_emoji;
    EmojiUses m_uses;
    QStringList m_gathered;
    QStringList m_sequence;
    QDateTime m_lastPaste;      // Of the sequence.
    bool m_chosenOrder = false; // The sequence is one that the user started from a clip.
    QByteArray m_own;
    QElapsedTimer m_ownSince;
    QHash<QString, QString> m_pageTitles;
    std::function<QString(const QString&)> m_textOf;
    bool m_reading = false;
    bool m_canType = false;   // Through the input method.
    bool m_canPaste = false;  // By pressing Ctrl+V.
    bool m_replacing = false; // The snippet asked for goes in place of the keyword just typed.
};

} // namespace daylayer::app
