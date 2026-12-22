// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "launcher/emoji_uses.h"

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::core {
class PaletteStore;
}

namespace daylayer::app {

class ClipboardHistory;
class Companion;

// The emoji, clipboard and snippet picker (CMD-012, CLP), a small window of its own, as Windows'
// Win+. and Win+V are: emoji by group, the clipboard history, and the user's snippets. It opens at
// the text cursor and types what is picked into the app where the companion can (ADR 0015), and
// copies otherwise. The window is built the first time and kept, hidden, to open fast.
class Picker : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(PickerBackend)
    QML_UNCREATABLE("Created in C++")
    // The emoji groups: [{name, icon}], icon being an emoji.
    Q_PROPERTY(QVariantList groups READ groups CONSTANT)
    // Goes up when the clipboard history changed.
    Q_PROPERTY(int revision READ revision NOTIFY clipsChanged)
    Q_PROPERTY(bool historyOn READ historyOn NOTIFY clipsChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY clipsChanged)
    // Whether a pick is typed into the app; otherwise it is copied.
    Q_PROPERTY(bool canType READ canType NOTIFY canTypeChanged)
    // Whether there are pinned or used emoji, for the "Frequently used" group.
    Q_PROPERTY(bool hasFrequent READ hasFrequent NOTIFY clipsChanged)
    // The clip to paste next, one after another (startSequence()); empty when there is none.
    Q_PROPERTY(QString nextClip READ nextClip NOTIFY clipsChanged)
    // How many clips are left to paste one after another, the next one included.
    Q_PROPERTY(int sequenceLeft READ sequenceLeft NOTIFY clipsChanged)

public:
    Picker(QQmlEngine& engine, ClipboardHistory& history, Companion& companion,
           core::PaletteStore& store, QObject* parent = nullptr);

    // `tab` is "emoji", "clipboard" or "snippets".
    void show(const QString& tab, const QString& activationToken);
    // The clipboard history or the snippets changed.
    void refresh();

    [[nodiscard]] static QVariantList groups();
    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] static bool historyOn();
    [[nodiscard]] bool paused() const;
    [[nodiscard]] bool canType() const { return m_canType; }
    [[nodiscard]] bool hasFrequent() const;
    [[nodiscard]] QString nextClip() const { return m_sequence.value(0); }
    [[nodiscard]] int sequenceLeft() const { return static_cast<int>(m_sequence.size()); }

    // Emoji whose name, words or the user's own words have every word of `query`, pinned and
    // most used first; or with no query those of `group`, -1 being the pinned and most used:
    // [{text, base, name, tone, pinned, words}]. `tone` 1 to 5 is a skin tone, put on the emoji
    // that take one (`tone` true); `base` is the emoji without it.
    Q_INVOKABLE [[nodiscard]] QVariantList findEmoji(const QString& query, int group,
                                                     int tone) const;
    // The emoji `base` with each skin tone, none first.
    Q_INVOKABLE [[nodiscard]] static QStringList tones(const QString& base);
    // Types or copies an emoji, as pick() or copy() do, and counts it as used.
    Q_INVOKABLE void pickEmoji(const QString& base, const QString& text, bool copy);
    Q_INVOKABLE void pinEmoji(const QString& base, bool pinned);
    // The user's own search words for an emoji; empty ones take them away.
    Q_INVOKABLE void setEmojiWords(const QString& base, const QString& words);
    // Code points, such as "U+1F44B U+1F3FB".
    Q_INVOKABLE [[nodiscard]] static QString codePoints(const QString& text);
    // Clips with every word of `query` in their text or name, pinned first, of one `kind`
    // ("text", "link", "colour", "picture", "files"; empty for all): [{key, text, image, pinned,
    // kind, colour, title, details}], `details` being when, how big and where from.
    Q_INVOKABLE [[nodiscard]] QVariantList findClips(const QString& query,
                                                     const QString& kind) const;
    // Snippets with every word of `query` in their name, keyword, tags or text, a "#word" being a
    // tag, pinned first, then the one whose keyword is the query: [{name, text, keyword, tags,
    // pinned, arguments}], `arguments` being [{name, fallback, options}] to ask for in turn.
    Q_INVOKABLE [[nodiscard]] QVariantList findSnippets(const QString& query) const;
    // Types or copies `text`, then closes.
    Q_INVOKABLE void pick(const QString& text);
    // Copies `text`, then closes.
    Q_INVOKABLE void copy(const QString& text);
    // A clip: what the user chose for Enter (paste or copy), or the other one when `other`. A
    // text is pasted as pick() does; pictures and files are always copied.
    Q_INVOKABLE void pickClip(const QString& key, bool other);
    // Pastes `keys` one clip at a time: the first now, the next one the next time a clip is
    // picked (nextClip).
    Q_INVOKABLE void startSequence(const QStringList& keys);
    Q_INVOKABLE void renameClip(const QString& key, const QString& title);
    // Saves a text clip as a snippet named `name`.
    Q_INVOKABLE void saveSnippet(const QString& key, const QString& name);
    // Removes the clips of the last `minutes`, but the pinned ones.
    Q_INVOKABLE void removeRecent(int minutes);
    // A snippet, filled in ({date}, {clipboard}, `arguments` by name...), as pick() does.
    Q_INVOKABLE void pickSnippet(const QString& name, const QVariantMap& arguments);
    // The same, always copied.
    Q_INVOKABLE void copySnippet(const QString& name, const QVariantMap& arguments);
    Q_INVOKABLE void removeSnippet(const QString& name);
    Q_INVOKABLE void pinSnippet(const QString& name, bool pinned);
    // Adds "<name> copy".
    Q_INVOKABLE void duplicateSnippet(const QString& name);
    // Closes, and edits the snippet in the palette.
    Q_INVOKABLE void editSnippet(const QString& name);
    Q_INVOKABLE void pin(const QString& key, bool pinned);
    Q_INVOKABLE void remove(const QString& key);
    // All clips but the pinned ones.
    Q_INVOKABLE void clear();
    Q_INVOKABLE void setPaused(bool paused);
    // Closes, and runs a palette command, such as "app.settings".
    Q_INVOKABLE void runCommand(const QString& id);

signals:
    void clipsChanged();
    void canTypeChanged();
    void commandWanted(const QString& id);
    void editWanted(const QString& snippet);

private:
    struct Emoji {
        QString text;
        QString name;
        QString words; // The name and search words, in lower case.
        int group = 0;
        bool tone = false; // It takes a skin tone.
    };
    void hide();
    void copyClip(const QString& text, const QString& image, bool files);
    [[nodiscard]] QString fillSnippet(const QString& name, const QVariantMap& arguments) const;

    QQmlEngine& m_engine;
    ClipboardHistory& m_history;
    Companion& m_companion;
    core::PaletteStore& m_store;
    QList<Emoji> m_emoji;
    EmojiUses m_uses;
    QStringList m_sequence;
    QPointer<QQuickWindow> m_window;
    int m_revision = 0;
    bool m_canType = false;
};

} // namespace daylayer::app
