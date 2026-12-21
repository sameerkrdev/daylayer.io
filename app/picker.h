// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

class ClipboardHistory;
class Companion;

// The emoji and clipboard picker (CMD-012, CLP), a small window of its own, as Windows' Win+.
// and Win+V are: emoji by group, and the clipboard history. It opens at the text cursor and
// types what is picked into the app where the companion can (ADR 0015), and copies otherwise.
// The window is built the first time and kept, hidden, to open fast.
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
           QObject* parent = nullptr);

    // `tab` is "emoji" or "clipboard".
    void show(const QString& tab, const QString& activationToken);
    // The clipboard history changed.
    void refresh();

    [[nodiscard]] static QVariantList groups();
    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] static bool historyOn();
    [[nodiscard]] bool paused() const;
    [[nodiscard]] bool canType() const { return m_canType; }

    // Emoji whose name or words have every word of `query`, or with no query those of `group`:
    // [{text, name}].
    Q_INVOKABLE [[nodiscard]] QVariantList findEmoji(const QString& query, int group) const;
    // Clips with every word of `query` in their text, pinned first: [{key, text, image, pinned}].
    Q_INVOKABLE [[nodiscard]] QVariantList findClips(const QString& query) const;
    // Types or copies `text`, then closes.
    Q_INVOKABLE void pick(const QString& text);
    // A clip: its text as pick() does; a picture is copied.
    Q_INVOKABLE void pickClip(const QString& key);
    Q_INVOKABLE void pin(const QString& key, bool pinned);
    Q_INVOKABLE void remove(const QString& key);
    // All clips but the pinned ones.
    Q_INVOKABLE void clear();
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void openSettings();

signals:
    void clipsChanged();
    void canTypeChanged();
    // The clipboard history is off and the user wants to turn it on.
    void settingsWanted();

private:
    struct Emoji {
        QString text;
        QString name;
        QString words; // The name and search words, in lower case.
        int group = 0;
    };
    void hide();

    QQmlEngine& m_engine;
    ClipboardHistory& m_history;
    Companion& m_companion;
    QList<Emoji> m_emoji;
    QPointer<QQuickWindow> m_window;
    int m_revision = 0;
    bool m_canType = false;
};

} // namespace daylayer::app
