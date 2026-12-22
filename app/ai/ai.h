// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/answer.h"
#include "core/ai/ai_library.h"
#include "core/ai/chat_store.h"
#include "core/ai/provider.h"
#include "preferences.h"

#include <QColor>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVariantList>
#include <QtQmlIntegration>

#include <optional>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The AI answers feature (doc/modules/ai.md, AI-040 to AI-055): the user's providers and models,
// chats, AI commands and presets, for the palette, the chat window and Settings. Nothing is sent
// but by send(), regenerate(), test(), refreshModels() of an online service and pullModel(), which
// the user starts. A model is named "provider/model"; "provider" alone is its own choice.
class Ai : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(AiBackend)
    QML_UNCREATABLE("Created in C++")
    // Goes up when chats, commands, presets or providers changed.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // Every model there is to choose: [{ref, label, where}].
    Q_PROPERTY(QVariantList models READ models NOTIFY changed)
    // [{id, name, address, keyVariable, hasKey, own, installed, models, where}]; `own` ones the
    // user added.
    Q_PROPERTY(QVariantList providers READ providers NOTIFY changed)
    // Services and local servers to start from: [{name, address, note, local}].
    Q_PROPERTY(QVariantList knownServices READ knownServices CONSTANT)
    // [{id, name, prompt, model, output, own}], the built-in ones first.
    Q_PROPERTY(QVariantList commands READ commandList NOTIFY changed)
    // [{id, name, prompt, model}], `prompt` being the instructions.
    Q_PROPERTY(QVariantList presets READ presetList NOTIFY changed)
    // What the user said about themselves; goes along with every chat.
    Q_PROPERTY(QString profile READ profile WRITE setProfile NOTIFY changed)
    // One fact a line, added with "Remember this".
    Q_PROPERTY(QString remembered READ remembered WRITE setRemembered NOTIFY changed)
    // How a model's download goes; empty when there is none.
    Q_PROPERTY(QString pullStatus READ pullStatus NOTIFY pullChanged)

public:
    explicit Ai(QQmlEngine& engine, QObject* parent = nullptr);

    // Whether AI answers are on and something can answer.
    [[nodiscard]] bool available() const;
    // Who answers with this model, such as "Claude", and where the text goes, such as "Goes to
    // Anthropic". Empty when nobody does.
    [[nodiscard]] QString nameOf(const QString& model) const;
    Q_INVOKABLE [[nodiscard]] QString whereOf(const QString& model) const;
    [[nodiscard]] QList<core::AiCommand> commands() const;
    [[nodiscard]] const QList<core::AiPreset>& allPresets() const { return m_library.presets(); }
    // Asks `question` in a new chat and returns its id. A `passing` one, as an AI command's, is
    // neither listed nor saved, and does not get the profile, until it goes on in the window.
    QString ask(const QString& title, const QString& question, const QString& model, bool passing);
    // Shows the chat window: with the chat `id`, or a new one with the preset `preset`.
    void openWindow(const QString& id, const QString& preset, const QString& activationToken);

    // Reads again who answers by default. Between two readings what is shown and what is done stay
    // the same.
    Q_INVOKABLE void readDefault();

    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] QVariantList models() const;
    [[nodiscard]] QVariantList providers() const;
    [[nodiscard]] static QVariantList knownServices();
    [[nodiscard]] QVariantList commandList() const;
    [[nodiscard]] QVariantList presetList() const;
    [[nodiscard]] QString profile() const { return m_library.profile(); }
    void setProfile(const QString& profile);
    [[nodiscard]] QString remembered() const { return m_library.remembered().join(u'\n'); }
    void setRemembered(const QString& facts);
    [[nodiscard]] QString pullStatus() const { return m_pullStatus; }

    // Chats with every word of `query`, pinned ones first, then the latest: [{id, title, pinned,
    // busy}].
    Q_INVOKABLE [[nodiscard]] QVariantList findChats(const QString& query);
    // {title, pinned, model, modelLabel, where, preset, presetName, busy, started}.
    Q_INVOKABLE [[nodiscard]] QVariantMap chat(const QString& id) const;
    // [{role, text, model, problem}].
    Q_INVOKABLE [[nodiscard]] QVariantList turns(const QString& id) const;
    // The answer that is arriving, or nothing.
    Q_INVOKABLE [[nodiscard]] QString arriving(const QString& id) const;
    // An answer in pieces to show: [{code, language, text, html}].
    Q_INVOKABLE [[nodiscard]] static QVariantList blocks(const QString& answer, const QColor& link);
    // An empty chat, listed once something was asked in it.
    Q_INVOKABLE QString newChat(const QString& preset);
    // Asks in the chat. With `from`, that message and all after it go first (an edited one).
    Q_INVOKABLE void send(const QString& id, const QString& text, int from = -1);
    Q_INVOKABLE void regenerate(const QString& id);
    Q_INVOKABLE void stop(const QString& id);
    // The palette no longer shows the chat; a passing one is gone.
    Q_INVOKABLE void leave(const QString& id);
    // Goes on with the palette's chat in the window.
    Q_INVOKABLE void continueInWindow(const QString& id);
    Q_INVOKABLE void rename(const QString& id, const QString& title);
    Q_INVOKABLE void setPinned(const QString& id, bool pinned);
    Q_INVOKABLE void setChatModel(const QString& id, const QString& model);
    Q_INVOKABLE void setChatPreset(const QString& id, const QString& preset);
    Q_INVOKABLE void removeChat(const QString& id);
    Q_INVOKABLE void removeAllChats();
    Q_INVOKABLE static void copy(const QString& text);
    Q_INVOKABLE void copyChat(const QString& id) const;
    // Opens a link of an answer that the user clicked.
    Q_INVOKABLE static void openLink(const QString& link);
    // Whether an answer may go into another app; otherwise it is copied.
    Q_INVOKABLE [[nodiscard]] static bool canType();
    // The user takes the answer: into the app they came from.
    Q_INVOKABLE void typeText(const QString& text) { emit typeWanted(text); }
    // Adds a line to what is remembered, on the user's word only.
    Q_INVOKABLE void remember(const QString& text);

    // An empty `id` adds one. `key` goes to the keyring unless empty. Returns a problem, or
    // nothing.
    Q_INVOKABLE QString saveProvider(const QString& id, const QString& name, const QString& address,
                                     const QString& keyVariable, const QString& key);
    Q_INVOKABLE void removeProvider(const QString& id);
    // Lists its models and, with a chosen model, asks it for one word; tested() follows.
    Q_INVOKABLE void test(const QString& id, const QString& model);
    // Reads the models of what runs on this computer again. No service is asked.
    Q_INVOKABLE void refreshModels();
    // Downloads a model with Ollama.
    Q_INVOKABLE void pullModel(const QString& name);
    // An empty `id` adds one.
    Q_INVOKABLE QString saveCommand(const QString& id, const QString& name, const QString& prompt,
                                    const QString& model, const QString& output);
    Q_INVOKABLE QString savePreset(const QString& id, const QString& name,
                                   const QString& instructions, const QString& model);
    // A command or preset of the user's.
    Q_INVOKABLE void removeEntry(const QString& id);
    // Each tells in message() what came of it.
    Q_INVOKABLE void exportEntries();
    Q_INVOKABLE void importEntries();

signals:
    void changed();
    void pullChanged();
    // More of the chat's answer arrived.
    void grew(const QString& id);
    void finished(const QString& id, bool ok);
    void tested(const QString& provider, bool ok, const QString& result);
    void message(const QString& text);
    void typeWanted(const QString& text);

private:
    struct Choice {
        core::AiProvider provider;
        QString model;
    };
    void change();
    [[nodiscard]] QList<core::AiProvider> allProviders() const;
    [[nodiscard]] std::optional<Choice> choose(QString model) const;
    [[nodiscard]] static QString whereOf(const Choice& choice);
    [[nodiscard]] QString modelOf(const core::Chat& chat) const;
    [[nodiscard]] QString systemText(const core::Chat& chat) const;
    void answer(const QString& id);
    void answered(const QString& id, const QString& name, const QString& problem);
    void loadChats();
    void save(const core::Chat& chat);
    void keepModels(const core::AiProvider& provider, const QStringList& models);
    void lookForKeys();
    // Unless another provider is at the same server.
    void forgetKey(const QString& server);
    [[nodiscard]] const core::AiPreset* preset(const QString& id) const;

    QQmlEngine& m_engine;
    AiNetwork m_network;
    core::AiLibrary m_library;
    core::ChatStore m_store;
    QHash<QString, core::Chat> m_chats;
    QSet<QString> m_passing;
    QHash<QString, AiAnswer*> m_answers; // Those on their way, by chat.
    QStringList m_ollamaModels;
    QSet<QString> m_keys; // Providers with a key in the keyring.
    QPointer<QObject> m_test;
    QPointer<QQuickWindow> m_window;
    QString m_pullStatus;
    QString m_default = preferences::paletteAssistant();
    int m_revision = 0;
    bool m_loaded = false;
    bool m_pulling = false;
};

} // namespace daylayer::app
