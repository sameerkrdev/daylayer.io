// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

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

    // Emoji whose name or words have every word of `query`, or with no query those of `group`:
    // [{text, name}]. `tone` 1 to 5 is a skin tone, put on the emoji that take one.
    Q_INVOKABLE [[nodiscard]] QVariantList findEmoji(const QString& query, int group,
                                                     int tone) const;
    // Clips with every word of `query` in their text, pinned first, of one `kind` ("text",
    // "link", "colour", "picture"; empty for all): [{key, text, image, pinned, kind, colour}].
    Q_INVOKABLE [[nodiscard]] QVariantList findClips(const QString& query,
                                                     const QString& kind) const;
    // Snippets with every word of `query` in their name or text: [{name, text, asks}], `asks`
    // when the snippet has an {argument} to fill in.
    Q_INVOKABLE [[nodiscard]] QVariantList findSnippets(const QString& query) const;
    // Types or copies `text`, then closes.
    Q_INVOKABLE void pick(const QString& text);
    // A clip: its text as pick() does; a picture is copied.
    Q_INVOKABLE void pickClip(const QString& key);
    // A snippet, filled in ({date}, {clipboard}, `argument` for {argument}...), as pick() does.
    Q_INVOKABLE void pickSnippet(const QString& name, const QString& argument);
    Q_INVOKABLE void removeSnippet(const QString& name);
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

private:
    struct Emoji {
        QString text;
        QString name;
        QString words; // The name and search words, in lower case.
        int group = 0;
        bool tone = false; // It takes a skin tone.
    };
    void hide();

    QQmlEngine& m_engine;
    ClipboardHistory& m_history;
    Companion& m_companion;
    core::PaletteStore& m_store;
    QList<Emoji> m_emoji;
    QPointer<QQuickWindow> m_window;
    int m_revision = 0;
    bool m_canType = false;
};

} // namespace daylayer::app
