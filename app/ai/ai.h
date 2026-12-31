// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/answer.h"
#include "ai/tools/ai_tools.h"
#include "ai/tools/automations.h"
#include "core/ai/ai_library.h"
#include "core/ai/attachment.h"
#include "core/ai/chat_store.h"
#include "core/ai/provider.h"
#include "preferences.h"

#include <QColor>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>
#include <optional>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The AI answers feature (doc/modules/ai.md, AI-040 to AI-055, AI-080 to AI-180): the user's
// providers and models, chats, AI commands and presets, for the palette, the chat window and
// Settings. Nothing is sent but by send(), steer(), sendQueued(), regenerate(), summarise(),
// test(), learnNow() and pullModel(), which the user starts; learning from chats runs by itself
// only when the user turned it on with a model on this computer. A model is named "provider/model";
// "provider" alone is its own choice.
// The class is in ai.cpp, ai_attachments.cpp, ai_chats.cpp, ai_models.cpp and ai_memory.cpp.
class Ai : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(AiBackend)
    QML_UNCREATABLE("Created in C++")
    // Goes up when chats, commands, presets or providers changed.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // Every model there is to choose: [{ref, label, where, provider, model, icon}], those of one
    // provider together.
    Q_PROPERTY(QVariantList models READ models NOTIFY changed)
    // [{id, name, address, keyVariable, hasKey, own, installed, models, where, keyPage}];
    // `own` ones the user added.
    Q_PROPERTY(QVariantList providers READ providers NOTIFY changed)
    // Services and local servers to start from: [{name, address, note, local, keyPage}], `keyPage`
    // being where the service gives out keys, if it does.
    Q_PROPERTY(QVariantList knownServices READ knownServices CONSTANT)
    // [{id, name, prompt, model, output, icon, tags, effort, creativity, own}], the built-in ones
    // first.
    Q_PROPERTY(QVariantList commands READ commandList NOTIFY changed)
    // [{id, name, prompt, model, icon, tags, locked, own}], `prompt` being the instructions.
    Q_PROPERTY(QVariantList presets READ presetList NOTIFY changed)
    // What the user said about themselves; goes along with every chat.
    Q_PROPERTY(QString profile READ profile WRITE setProfile NOTIFY changed)
    // One fact a line, added with "Remember this".
    Q_PROPERTY(QString remembered READ remembered WRITE setRemembered NOTIFY changed)
    // What a model found out about the user in their chats, one fact a line (AI-095).
    Q_PROPERTY(QString memory READ memory WRITE setMemory NOTIFY changed)
    // The model that looks for it, by the user's choice; empty while that is off.
    Q_PROPERTY(QString memoryModel READ memoryModel WRITE setMemoryModel NOTIFY changed)
    Q_PROPERTY(bool learning READ learning NOTIFY learningChanged)
    // Dictation listens or writes down what it heard.
    Q_PROPERTY(bool dictating READ dictating NOTIFY dictatingChanged)
    Q_PROPERTY(daylayer::app::AiTools* tools READ tools CONSTANT)
    Q_PROPERTY(daylayer::app::Automations* automations READ automations CONSTANT)
    // How a model's download goes; empty when there is none.
    Q_PROPERTY(QString pullStatus READ pullStatus NOTIFY pullChanged)

public:
    explicit Ai(QQmlEngine& engine, QObject* parent = nullptr);

    // Whether AI answers are on and something can answer.
    Q_INVOKABLE [[nodiscard]] bool available() const;
    // Who answers with this model, such as "Claude", and where the text goes, such as "Goes to
    // Anthropic". Empty when nobody does.
    [[nodiscard]] QString nameOf(const QString& model) const;
    Q_INVOKABLE [[nodiscard]] QString whereOf(const QString& model) const;
    [[nodiscard]] QList<core::AiCommand> commands() const;
    // The built-in ones first.
    [[nodiscard]] QList<core::AiPreset> allPresets() const;
    // The models of the user's choice for questions in the palette and for AI commands (AI-094).
    [[nodiscard]] const QString& quickModel() const { return m_quick; }
    [[nodiscard]] QString commandModel(const core::AiCommand& command) const {
        return command.model.isEmpty() ? m_command : command.model;
    }
    // Asks `question` in a new chat and returns its id. A `passing` one, as an AI command's, is
    // neither listed nor saved, and does not get the profile, until it goes on in the window.
    QString ask(const QString& title, const QString& question, const QString& model, bool passing,
                const core::AiOptions& options = {});
    // Asks once, without a chat and without the profile, and keeps nothing. `done` gets the answer
    // or a problem, but not once the object returned is deleted, which stops it. Null when nobody
    // answers.
    QObject* askOnce(const QString& question, const QString& model,
                     const std::function<void(const QString& text, const QString& problem)>& done);
    // An empty chat for the palette, to attach something to before the question.
    Q_INVOKABLE [[nodiscard]] QString newQuickChat();
    // As send(), for the palette: a message that names a tool goes on in the window, where tools
    // can be used and ask first. "sent", "window", or nothing when it was not taken.
    Q_INVOKABLE QString sendQuick(const QString& id, const QString& text);
    // The chat for the palette to open with: the last one while it is in use, or an empty one
    // (AI-160).
    Q_INVOKABLE [[nodiscard]] QString openQuick();
    // `original` is the text that the chat's answer corrects: changes() compares them (AI-085).
    void setOriginal(const QString& id, const QString& original) { m_originals[id] = original; }

    // What the user can attach, from the parts of Daylayer that have it (AI-080). `make` runs when
    // it is chosen.
    struct Offer {
        QString title;
        QString details;
        std::function<core::AiAttachment()> make;
    };
    // Finds offers of a kind, "note", "clip" or "event", that fit the query.
    using Offers = std::function<QList<Offer>(const QString& kind, const QString& query)>;
    void setOffers(const Offers& offers) { m_findOffers = offers; }
    // Adds it to the message being written in the chat.
    // `cut` says that its text is only the beginning.
    void attach(const QString& id, core::AiAttachment attachment, bool cut = false);
    // What screenWanted() asked for, or a null picture with or without a `problem`; the chat shows
    // again.
    void takeScreen(const QImage& picture, const QString& title, const QString& problem);
    // The same picture for a tool that the user allowed (AI-194): `done` gets it, and no chat.
    void look(const QString& what, const ToolSources::Seen& done);

    // Asks in a new chat of the window, where tools can be used (AI-117).
    void askInWindow(const QString& question);
    // A new chat in the window with this file attached, for the user to ask about.
    void openWithFile(const QString& path);
    // Opens the window with `text` in the message box; it is not sent.
    Q_INVOKABLE void writeInWindow(const QString& text);
    // For dictationWanted(): whether the chat shows in the window, and the text for its box.
    [[nodiscard]] bool isInWindow(const QString& id) const;
    void setDictating(bool dictating);
    [[nodiscard]] bool dictating() const { return m_dictating; }
    [[nodiscard]] AiTools* tools() { return &m_tools; }
    [[nodiscard]] Automations* automations() { return &m_automations; }
    // Shows the chat window: with the chat `id`, a new one with the preset `preset`, or without
    // both the last chat while it is in use, else a new one.
    void openWindow(const QString& id, const QString& preset, const QString& activationToken);
    // Those that are listed or in the archive, not the passing ones.
    [[nodiscard]] QList<core::Chat> keptChats() const;
    void loadChats();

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
    [[nodiscard]] QString memory() const { return m_library.memory().facts.join(u'\n'); }
    void setMemory(const QString& facts) { setFacts({}, facts); }
    [[nodiscard]] QString memoryModel() const { return m_library.memory().model; }
    void setMemoryModel(const QString& model) { setLearner({}, model); }
    [[nodiscard]] bool learning() const { return !m_learning.isNull(); }

    // Chats with every word of `query`, pinned ones first, then the latest: [{id, title, section,
    // pinned, busy, unread}]. `shelf` is "archived" or "deleted" for those, which are not in the
    // others. With a `project`, only its own.
    Q_INVOKABLE [[nodiscard]] QVariantList
    findChats(const QString& query, const QString& shelf = {}, const QString& project = {});
    // {title, pinned, model, modelLabel, where, preset, presetName, busy, started, archived,
    // deleted, efforts, effort, creative, creativity, sees, summary, summarised, summarising,
    // queued, project, tools, toolsProblem, locked, notes}; `tools` is whether it uses them,
    // `toolsProblem` why it cannot, `locked` whether its preset keeps it to one model, and `notes`
    // whether something noted in its project goes along.
    Q_INVOKABLE [[nodiscard]] QVariantMap chat(const QString& id) const;
    // [{role, text, model, problem, attachments, steps}].
    Q_INVOKABLE [[nodiscard]] QVariantList turns(const QString& id) const;
    // The answer that is arriving, or nothing.
    Q_INVOKABLE [[nodiscard]] QString arriving(const QString& id) const;
    // What tools did for it so far (AI-116).
    Q_INVOKABLE [[nodiscard]] QStringList steps(const QString& id) const;
    // An answer in pieces to show: [{code, language, text, html}].
    Q_INVOKABLE [[nodiscard]] static QVariantList blocks(const QString& answer, const QColor& link);
    // An empty chat, listed once something was asked in it.
    Q_INVOKABLE QString newChat(const QString& preset);
    // Asks in the chat, with what is attached. With `from`, that message and all after it go first
    // (an edited one). While an answer runs the message waits for it. False when nothing was
    // taken; message() then says why.
    Q_INVOKABLE bool send(const QString& id, const QString& text, int from = -1);
    // As send(), but while an answer runs it is stopped, what came of it is kept, and the message
    // goes at once, after what waited already. An empty `text` sends only that (AI-162).
    Q_INVOKABLE bool steer(const QString& id, const QString& text);
    // The message that waits: sends it now, after a stop or a problem, or drops it.
    Q_INVOKABLE void sendQueued(const QString& id);
    Q_INVOKABLE void dropQueued(const QString& id);
    Q_INVOKABLE void regenerate(const QString& id);
    // Replaces the older messages with a summary, for the model; the user still sees them.
    Q_INVOKABLE void summarise(const QString& id);
    // A new chat with the messages up to `turn`; its id.
    Q_INVOKABLE QString branch(const QString& id, int turn);
    // The user looks at the chat.
    Q_INVOKABLE void seen(const QString& id);
    // Until the user opens it again (AI-169).
    Q_INVOKABLE void markUnread(const QString& id);
    // The chat `step` places older than this one, or newer when negative; empty when there is
    // none (AI-171).
    Q_INVOKABLE [[nodiscard]] QString recentChat(const QString& id, int step);
    // Starts to listen for the chat's message box, or finishes; dictated() follows (AI-166).
    Q_INVOKABLE void dictate(const QString& id) { emit dictationWanted(id); }
    // An AI command's prompt for the message box, filled in as far as it can be (AI-173).
    Q_INVOKABLE [[nodiscard]] QString commandText(const QString& id, const QString& command);
    // What the answer changed in the original, as HTML: {html, changes}; empty without one.
    Q_INVOKABLE [[nodiscard]] QVariantMap changes(const QString& id, const QString& answer,
                                                  const QColor& removed, const QColor& added) const;
    Q_INVOKABLE void stop(const QString& id);
    // The palette no longer shows the chat; a passing one is gone.
    Q_INVOKABLE void leave(const QString& id);
    // Goes on with the palette's chat in the window.
    Q_INVOKABLE void continueInWindow(const QString& id);
    Q_INVOKABLE void rename(const QString& id, const QString& title);
    Q_INVOKABLE void setPinned(const QString& id, bool pinned);
    Q_INVOKABLE void setChatModel(const QString& id, const QString& model);
    Q_INVOKABLE void setChatPreset(const QString& id, const QString& preset);
    Q_INVOKABLE void setChatProject(const QString& id, const QString& project);
    Q_INVOKABLE void setChatTools(const QString& id, bool on);
    // Whether the chat may use the tools of a group or server that is on anyway (AI-192).
    Q_INVOKABLE void setChatGroup(const QString& id, const QString& group, bool on);
    // Reads which version of Claude Code there is; changed() follows when it is too old.
    Q_INVOKABLE void lookForClaude();
    Q_INVOKABLE void setArchived(const QString& id, bool archived);
    // See core::AiOptions.
    Q_INVOKABLE void setEffort(const QString& id, const QString& effort);
    Q_INVOKABLE void setCreativity(const QString& id, const QString& creativity);
    // Puts the chat with the recently deleted ones for 30 days; from there it goes for good.
    Q_INVOKABLE void removeChat(const QString& id);
    Q_INVOKABLE void restoreChat(const QString& id);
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

    // What goes along with the next message (AI-080, AI-081): [{title, icon, details, picture,
    // text}].
    Q_INVOKABLE [[nodiscard]] QVariantList attached(const QString& id) const;
    Q_INVOKABLE void detach(const QString& id, int index);
    // Opens the file chooser.
    Q_INVOKABLE void attachFile(const QString& id);
    // Files that were dropped on the chat.
    Q_INVOKABLE void attachUrls(const QString& id, const QList<QUrl>& urls);
    // The picture on the clipboard, or false when there is none.
    Q_INVOKABLE bool attachCopiedPicture(const QString& id);
    // False when nothing is selected.
    Q_INVOKABLE bool attachSelection(const QString& id);
    // [{title, details}]; attachOffer() takes one of the last list by its place.
    Q_INVOKABLE [[nodiscard]] QVariantList offers(const QString& kind, const QString& query);
    Q_INVOKABLE void attachOffer(const QString& id, int index);
    // Takes a picture of the "area" that the user draws, the "window" used last or the "screen",
    // without Daylayer's windows, and attaches it. It is never saved.
    Q_INVOKABLE void attachScreen(const QString& id, const QString& what);
    // The page in the browser that was used last (AI-220), with Daylayer's browser extension.
    Q_INVOKABLE void attachPage(const QString& id) { emit pageWanted(id); }

    // All models: [{ref, name, provider, size, context, abilities, local, on, sees, asksSees}].
    Q_INVOKABLE [[nodiscard]] QVariantList modelList() const;
    Q_INVOKABLE void setModelOn(const QString& ref, bool on);
    // For services that do not say whether the model takes pictures.
    Q_INVOKABLE void setModelSees(const QString& ref, bool sees);
    // Deletes a model of Ollama's from this computer.
    Q_INVOKABLE void deleteModel(const QString& name);
    Q_INVOKABLE void startOllama();

    // What a model noted about the user, or with a `project` in that project's chats (AI-168), one
    // fact a line, and the model that does it: empty while that is off.
    Q_INVOKABLE void setFacts(const QString& project, const QString& facts);
    Q_INVOKABLE void setLearner(const QString& project, const QString& model);
    // Looks for facts now, with whatever model was chosen. message() says what came of it.
    Q_INVOKABLE void learnNow(const QString& project = {});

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
    // As in `commands` and `presets`. An empty `id` adds one. A problem, or nothing.
    Q_INVOKABLE QString saveCommand(const QVariantMap& entry);
    Q_INVOKABLE QString savePreset(const QVariantMap& entry);
    // Presets to add, as in `presets` (AI-177).
    Q_INVOKABLE [[nodiscard]] static QVariantList presetLibrary();
    // A command or preset of the user's.
    Q_INVOKABLE void removeEntry(const QString& id);
    // Each tells in message() what came of it.
    Q_INVOKABLE void exportEntries();
    Q_INVOKABLE void importEntries();

signals:
    void changed();
    void pullChanged();
    void learningChanged();
    // More of the chat's answer arrived.
    void grew(const QString& id);
    void finished(const QString& id, bool ok);
    void tested(const QString& provider, bool ok, const QString& result);
    void message(const QString& text);
    void typeWanted(const QString& text);
    void attachmentsChanged(const QString& id);
    // For attachScreen(); takeScreen() answers.
    void screenWanted(const QString& what);
    // For attachPage(); attach() or message() follows.
    void pageWanted(const QString& id);
    // A chat of the palette's is to show there again.
    void quickWanted(const QString& id);
    // The user wants to dictate into the chat's message box; dictated() brings the text, for the
    // window or else for the palette.
    void dictationWanted(const QString& id);
    void dictated(const QString& id, const QString& text, bool window);
    void dictatingChanged();
    // Only for the window: it is to stay over the others, or no longer (AI-088).
    void aboveWanted(bool above);

private:
    struct Choice {
        core::AiProvider provider;
        QString model;
    };
    // Something that goes along with a message that is still being written.
    struct Draft {
        core::AiAttachment item;
        QString size;
        bool reading = false; // Its text is being read.
        QString problem{};
        int ticket = 0; // Which document it is, while that is read.
    };
    struct Waiting {
        QString text;
        QList<core::AiAttachment> attachments;
    };
    void change();
    [[nodiscard]] QList<core::AiProvider> allProviders() const;
    [[nodiscard]] std::optional<Choice> choose(QString model) const;
    [[nodiscard]] static QString whereOf(const Choice& choice);
    [[nodiscard]] QString modelOf(const core::Chat& chat) const;
    [[nodiscard]] QString systemText(const core::Chat& chat) const;
    [[nodiscard]] core::AiModelInfo infoOf(const Choice& choice) const;
    [[nodiscard]] static QString refOf(const Choice& choice);
    [[nodiscard]] core::AiOptions optionsOf(const core::Chat& chat, const Choice& choice) const;
    [[nodiscard]] static bool isLocal(const Choice& choice);
    [[nodiscard]] static QList<core::AiPreset> builtInPresets();
    // Asks, after a summary when the chat no longer fits, unless there just was one.
    void answer(const QString& id, bool summarised = false);
    void askForSummary(const QString& id, const Choice& choice, qsizetype count, bool thenAnswer);
    // Runs the model for the chat, with `tools` if it may use them; `done` gets its name and a
    // problem.
    void run(const QString& id, const Choice& choice, const QList<core::AiMessage>& messages,
             const std::function<void(const QString&, const QString&)>& done,
             const ToolChat* tools = nullptr);
    void stayAwake();
    void drop(const QString& id);
    void readPictures(const QString& id);
    void showAgain(const QString& id);
    [[nodiscard]] core::AiMemory memoryOf(const QString& project) const;
    void keepMemory(const QString& project, const core::AiMemory& memory);
    // What models noted that goes along with the chat, as instructions; empty when nothing does.
    [[nodiscard]] QStringList notesFor(const core::Chat& chat) const;
    void learn(const QString& project, bool asked);
    // Keeps what the answer says, or tells why not when the user `asked` for it.
    void learnt(const QString& project, const AiAnswer& answer, const QString& problem,
                const QDateTime& began, bool asked);
    [[nodiscard]] QString shownInWindow() const;
    [[nodiscard]] QString chatForWindow();
    void archiveOld();
    [[nodiscard]] bool canAttach(const QString& id);
    void attachPath(const QString& id, const QString& path);
    void attachDocument(const QString& id, const QString& path);
    void lookAtModels();
    // Why this model cannot use tools; empty when it may.
    [[nodiscard]] static QString toolsProblem(const std::optional<Choice>& choice);
    void runAutomation(const core::Automation& automation);
    // The chat that it goes on in, if there still is one.
    [[nodiscard]] QString chatFor(const core::Automation& automation);
    void answered(const QString& id, const QString& name, const QString& problem);
    void save(const core::Chat& chat);
    void keepModels(const core::AiProvider& provider, const AiNetwork::Models& models);
    void lookForKeys();
    // Unless another provider is at the same server.
    void forgetKey(const QString& server);
    [[nodiscard]] std::optional<core::AiPreset> preset(const QString& id) const;

    QQmlEngine& m_engine;
    AiNetwork m_network;
    core::AiLibrary m_library;
    core::ChatStore m_store;
    AiTools m_tools;
    Automations m_automations;
    QHash<QString, core::Chat> m_chats;
    QSet<QString> m_passing;
    // Chats that an automation is asking in, with the tools it may use beyond reading.
    QHash<QString, QStringList> m_automated;
    QHash<QString, AiAnswer*> m_answers; // Those on their way, by chat.
    QHash<QString, QString> m_originals;
    QHash<QString, QList<Draft>> m_drafts;
    QHash<QString, Waiting> m_queue;
    QSet<QString> m_summarising;
    QSet<QString> m_steered; // Stopped for the message that waits.
    Offers m_findOffers;
    QList<Offer> m_offers;
    ToolSources::Seen m_look; // The tool that waits for a picture.
    bool m_oldClaude = false;
    QString m_waiting; // The chat whose window is gone while something is chosen for it.
    std::optional<uint> m_awake;
    QPointer<QObject> m_learning;
    QString m_learnsFor; // The project it is about, or empty.
    QStringList m_ollamaModels;
    QHash<QString, core::AiModelInfo> m_ollamaInfos;
    QSet<QString> m_keys; // Providers with a key in the keyring.
    QPointer<QObject> m_test;
    QPointer<QQuickWindow> m_window;
    QString m_pullStatus;
    QString m_default = preferences::paletteAssistant();
    QString m_quick = preferences::aiModelFor("aiQuickModel");
    QString m_chat = preferences::aiModelFor("aiChatModel");
    QString m_command = preferences::aiModelFor("aiCommandModel");
    int m_revision = 0;
    int m_ticket = 0;
    bool m_dictating = false;
    bool m_loaded = false;
    bool m_pulling = false;
};

} // namespace daylayer::app
