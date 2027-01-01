// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/ai.h"
#include "browser_history.h"
#include "browser_link.h"
#include "calculator_history.h"
#include "calendar.h"
#include "clipboard_history.h"
#include "clipboard_vault.h"
#include "companion.h"
#include "core/answers/answers.h"
#include "core/palette/palette_store.h"
#include "currency.h"
#include "customiser.h"
#include "desktop/desktop_widgets.h"
#include "desktop_extras.h"
#include "desktop_parts.h"
#include "dictation/dictation.h"
#include "dictation/dictation_history.h"
#include "dictation/media_pause.h"
#include "dictation/media_quiet.h"
#include "entry_form.h"
#include "extensions/extensions.h"
#include "file_index.h"
#include "focus_time.h"
#include "front_watch.h"
#include "local_tools.h"
#include "lookup.h"
#include "meeting_bar.h"
#include "monitor/monitor.h"
#include "notes.h"
#include "palette_item.h"
#include "picker.h"
#include "program_search.h"
#include "recording_toolbar.h"
#include "reminders.h"
#include "script_lines.h"
#include "tiling.h"
#include "tool_host.h"
#include "translate_window.h"
#include "vision/picture_reader.h"
#include "vision/text_index.h"
#include "window_tools.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <chrono>
#include <functional>
#include <optional>
#include <utility>

namespace daylayer::app {

class Palette;
class PaletteModel;

// Fills the palette with everything that is not a Daylayer module: apps, files, answers, web
// searches, system commands and the palette's own pages.
class Launcher : public QObject {
    Q_OBJECT

public:
    Launcher(Palette& palette, core::PaletteStore& store);

    [[nodiscard]] Companion& companion() { return m_companion; }
    [[nodiscard]] Calendar& calendar() { return m_calendar; }
    [[nodiscard]] FrontWatch& frontWatch() { return m_frontWatch; }
    [[nodiscard]] ClipboardHistory& history() { return m_history; }
    [[nodiscard]] CalculatorHistory& calculations() { return m_calculations; }
    Q_INVOKABLE void clearCalculations();
    // Reads everything again, after a backup was put back.
    void readAgain();
    [[nodiscard]] Notes& notes() { return m_notes; }
    [[nodiscard]] bool isAwake() const { return m_awake.has_value(); }
    // How long the screen is kept on, as one line of text.
    [[nodiscard]] QString awakeUntil() const;
    void letSleep();
    // Screenshots and recordings, newest first; with `others`, also what is in the folders the user
    // added.
    [[nodiscard]] static QFileInfoList captures(bool others);
    // Whether one of these is a screenshot and not a recording.
    [[nodiscard]] static bool isPicture(const QFileInfo& capture);

    // The palette's own commands, such as the emoji picker, to list with Daylayer's. Their ids
    // start with "page." when they open a page.
    [[nodiscard]] QList<PaletteItem> commands();
    // The feature (an ExtensionCatalog.qml id) a command belongs to; empty when there is none.
    [[nodiscard]] static QString featureOf(const QString& id);
    // Whether the settings show a command with `feature`. Desktops and gestures share some with
    // the windows, to do by keys what they do by mouse and fingers (INP-125).
    [[nodiscard]] static bool belongsTo(const QString& id, const QString& feature);
    // Opens the palette on "emoji", "clipboard" or "snippets", for the app that had the keyboard;
    // closes it when it shows that page.
    void openPicker(const QString& page, const QString& activationToken);
    // Opens what is not a page of the palette, such as the AI chat, and the pages that openPicker()
    // shows. False for other ids.
    [[nodiscard]] bool openOwnWindow(const QString& id, const QString& activationToken);
    // Opens the AI chat window for "ai.chat" or "ai.preset.<id>"; false for other ids, or while
    // AI answers are off.
    [[nodiscard]] bool openChat(const QString& id, const QString& activationToken);
    [[nodiscard]] Ai& ai() { return m_ai; }
    [[nodiscard]] Tiling& tiling() { return m_tiling; }
    // Reads the desktop's icon theme.
    void useDesktopIcons();
    [[nodiscard]] Customiser& look() { return m_look; }
    [[nodiscard]] DesktopParts& desktopParts() { return m_desktopParts; }
    [[nodiscard]] BrowserLink& browser() { return m_browser; }
    [[nodiscard]] Extensions& extensions() { return m_installed; }
    [[nodiscard]] Monitor& monitor() { return m_monitor; }
    [[nodiscard]] FocusTime& focus() { return m_focus; }
    [[nodiscard]] DesktopWidgets& desktopWidgets() { return m_desktop; }
    // For a key given to an app (CMD-136): hides it when it is in front, or brings its window
    // there; `start` runs when it has none. False when this is not about an app that is to be
    // hidden.
    [[nodiscard]] bool toggleApp(const QString& id, const std::function<void()>& start);
    // Starts to listen, or finishes and writes it down (ADR 0022). `use` gets the text in place of
    // the app that has the keyboard, such as a field of Daylayer's own.
    void dictate(const QString& activationToken, const Dictation::Use& use = {});
    // To give it a Rewriter, an AI model that changes the text before it is used.
    [[nodiscard]] Dictation& dictation() { return m_dictation; }
    // A page with what was read in a picture; the palette is open.
    void showReading(const QString& title, const Reading& reading);

    // Home's search: what has every word of `query`, in whichever tool, a few of each kind:
    // [{icon, tint, title, detail, label, place, what, use}]. UseIn opens `what` at `place`;
    // `label` is for that button, and `use` is its kind for "Use in…". foundMore() follows when
    // files or events come later.
    [[nodiscard]] Q_INVOKABLE QVariantList findEverywhere(const QString& query);

    // Tells UseIn which of the palette's features take a file or a text from the other tools.
    void offerPlaces();

    // What can take any typed text, in its order, for the settings: [{key, title, icon, offered}].
    [[nodiscard]] Q_INVOKABLE QVariantList fallbackUses();
    Q_INVOKABLE void offerUse(const QString& key, bool offer);
    // Puts one where another one is.
    Q_INVOKABLE void moveUse(const QString& key, const QString& to);

    // For the Translator's settings: [{value, label}], and its commands for fixed pairs.
    [[nodiscard]] Q_INVOKABLE static QVariantList languages();
    Q_INVOKABLE void addTranslation(const QString& from, const QString& to);
    Q_INVOKABLE void removeTranslation(const QString& commandId);

    // For the settings of quick links: the action of one, "edit", "duplicate", "copy" or
    // "delete", and a new one.
    Q_INVOKABLE void changeLinkAs(const QString& commandId, const QString& action);
    Q_INVOKABLE void newLink() { editLink({}); }

signals:
    void sitesChanged(); // One was added in the palette.
    void foundMore();    // For findEverywhere().
    void awakeChanged();
    // Opens the settings of a feature.
    void settingsWanted(const QString& feature);
    // A picture of `area` of the desktop for the AI, or of one that the user draws when it is
    // empty.
    void pictureWanted(const QRect& area, const QString& title);
    // Files for a page of the media app, "tools" or "editor".
    void mediaWanted(const QString& page, const QStringList& paths);

private slots:
    // Tells the companion which snippet keywords to look for (CLP-032).
    void watchSnippets();
    void connectClipboard();
    void connectSnippets();
    void changeProxy();

private: // NOLINT(readability-redundant-access-specifiers)
    // A preference that C++ changes: for QML, which writes it later, and for C++, which reads it
    // now.
    void setPreference(const QString& name, const QVariant& value);
    void addSources();
    [[nodiscard]] QList<PaletteItem> offRows(const QString& query, const QString& only = {});
    void loadGroups();
    void loadLinks();
    void loadScripts();
    void readRecentFiles();
    // "New script" and "Switch theme".
    [[nodiscard]] QList<PaletteItem> desktopWidgetCommands();
    [[nodiscard]] QList<PaletteItem> mouseCommands();
    [[nodiscard]] PaletteItem newScriptCommand();
    [[nodiscard]] QList<PaletteItem> themeRows();
    void loadTogether();
    void loadWindowCommands();
    // The commands and cards of installed extensions (ADR 0033).
    void loadExtensions();
    void connectExtensions();
    // What the tools below do when a setting changes.
    void watchSwitches(DesktopExtras& settings);
    void connectTools();
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);
    [[nodiscard]] PaletteItem answerItem(const core::Answer& answer, const QString& question);
    [[nodiscard]] QList<PaletteItem> files(const QString& query, core::FileType type);
    // Adds `path` to the ignore file and reads the names again.
    [[nodiscard]] QString leaveOut(const QString& path);
    [[nodiscard]] static QString fileTypeName(core::FileType type);
    // "Search files", with a type that Ctrl+P changes.
    [[nodiscard]] QList<PaletteItem> fileRows(const QString& query);
    [[nodiscard]] PalettePage fileSearchPage();
    [[nodiscard]] QList<PaletteItem> moneyRows(const QString& text);
    void connectCompanion();
    void connectPicker();
    // What a folder being browsed holds, with actions to sort it and show hidden files.
    [[nodiscard]] QList<PaletteItem> browseRows(const QString& typed);
    // A command after ">", and the ones run before.
    [[nodiscard]] QList<PaletteItem> terminalRows(const QString& typed);
    // Types `text` into the app that was used last, where the companion can (ADR 0024).
    [[nodiscard]] PaletteAction pasteAction(const QString& text);
    [[nodiscard]] PaletteItem linkSearch(const core::PaletteStore::Entry& link,
                                         const QString& query);
    [[nodiscard]] QList<PaletteItem> otherUses(const QString& query);
    // One thing to do with any typed text: a script, the web, the AI, a quick link with fields.
    struct Use {
        QString key; // Of PaletteStore::fallbackOrder().
        QString title;
        QString icon;
        bool chosen = false; // Only offered when the user chose it.
        std::function<QList<PaletteItem>(const QString& query)> rows;
    };
    [[nodiscard]] QList<Use> usesInOrder();
    [[nodiscard]] bool isOffered(const Use& use) const;
    [[nodiscard]] PalettePage usesPage();
    // One of its rows, the one at `i` of all `keys`.
    [[nodiscard]] PaletteItem useRow(const Use& use, const QStringList& keys, qsizetype i);
    // A site and what to look for there: "yt lofi".
    [[nodiscard]] QList<PaletteItem> siteSearch(const QString& typed);
    [[nodiscard]] static PaletteAction openWithAction(const QUrl& url);
    // Adds "Open with..." to the files among them.
    [[nodiscard]] QList<PaletteItem> withApps(QList<PaletteItem> items);
    // What `query` works out to, then the past answers, pinned ones first.
    [[nodiscard]] QList<PaletteItem> calculationRows(const QString& query);
    // The keys an answer and its row in the history share.
    [[nodiscard]] QList<PaletteAction> calculationActions(const Calculation& entry);
    [[nodiscard]] static QString textPageTitle();
    // What to do with the selected text, or the copied one if nothing is selected.
    [[nodiscard]] QList<PaletteItem> textRows(bool selected);
    [[nodiscard]] QList<PaletteItem> contentRows(const QString& query);
    [[nodiscard]] QList<PaletteItem> awakeRows();
    // The parts of findEverywhere().
    struct Finds;
    void findNotes(const QString& query, Finds& found);
    static void findThings(Finds& found);
    void findCaptures(Finds& found);
    void findClips(const QString& query, Finds& found);
    void findEvents(Finds& found);
    void findFiles(const QString& query, Finds& found);
    [[nodiscard]] QList<PaletteItem> helpRows();
    // Stops the screen from turning off; for no length, until letSleep(). Both say so.
    [[nodiscard]] QString keepAwake(std::chrono::minutes length);
    void releaseAwake();
    // One page with one row that takes what is typed, and with nothing typed the `suggestions`
    // (label, value), such as what is there now; Enter hands the text to `next`.
    // `secret`: what is typed is shown as dots.
    void ask(const QString& title, const QString& prompt,
             const std::function<QString(const QString&)>& next,
             const QList<std::pair<QString, QString>>& suggestions = {}, bool secret = false);
    // The commands and forms of snippets and quick links, in snippets.cpp. Without `old`, a new one
    // with `value`.
    [[nodiscard]] QList<PaletteItem> snippetCommands();
    void editSnippet(const QString& old, const QString& value = {});
    void editLink(const QString& old, const core::PaletteStore::Entry& start = {});
    // Asks for the link's fields from the one numbered `at` on, then opens it (CMD-113).
    void askFields(const core::PaletteStore::Entry& link, qsizetype at,
                   const QHash<QString, QString>& values);
    void changeLink(const QString& name,
                    const std::function<void(core::PaletteStore::Entry&)>& change);
    // Opens it in its own app or the default one; `words` fill its fields.
    [[nodiscard]] static QString openLink(const core::PaletteStore::Entry& link,
                                          const QString& words);
    [[nodiscard]] static QString openAddress(const core::PaletteStore::Entry& link,
                                             const QString& address);
    void chooseLinkApp(const core::PaletteStore::Entry& link);
    [[nodiscard]] QList<PaletteAction> linkActions(const core::PaletteStore::Entry& link);
    [[nodiscard]] PaletteItem linkItem(const core::PaletteStore::Entry& link);
    void importInto(bool snippets);
    [[nodiscard]] QList<PaletteItem> libraryRows();
    [[nodiscard]] PalettePage linkPage();
    [[nodiscard]] QList<PaletteItem> linkRows(const QString& query);
    [[nodiscard]] static QString freeName(const QList<core::PaletteStore::Entry>& entries,
                                          const QString& name);
    // A palette row's icon for a snippet's or link's: "icon:" and a name, or a character.
    [[nodiscard]] static QString rowIcon(const QString& icon);
    // Snippets as a page, in snippets_page.cpp.
    [[nodiscard]] static QList<std::pair<QString, QString>>
    tagFilters(const QList<core::PaletteStore::Entry>& entries);
    [[nodiscard]] PalettePage snippetPage();
    [[nodiscard]] QList<PaletteItem> snippetRows(const QString& query);
    [[nodiscard]] PaletteItem snippetRow(const core::PaletteStore::Entry& snippet);
    [[nodiscard]] QList<PaletteAction> snippetActions(const core::PaletteStore::Entry& snippet);
    // The clipboard history, in clipboard_page.cpp.
    [[nodiscard]] QList<PaletteItem> clipboardCommands();
    [[nodiscard]] PalettePage clipboardPage();
    [[nodiscard]] QList<PaletteItem> clipRows(const QString& query);
    [[nodiscard]] QList<PaletteAction> clipUses(const Clip& clip);
    std::function<QString()> changeClips(const std::function<void()>& what);
    [[nodiscard]] QList<PaletteAction> clipUseActions(const Clip& clip);
    [[nodiscard]] QList<PaletteAction> clipHistoryActions(const QString& key);
    [[nodiscard]] QList<PaletteAction> clipActions(const Picker::FoundClip& found);
    [[nodiscard]] PaletteAction pauseAction();
    void editThenPaste(const QString& text);
    // Emoji, in emoji_page.cpp.
    [[nodiscard]] int emojiTone() const;
    [[nodiscard]] PalettePage emojiPage();
    [[nodiscard]] QList<PaletteItem> emojiTiles(const QString& query);
    [[nodiscard]] QList<PaletteAction> emojiActions(const Picker::Emoji& emoji);
    [[nodiscard]] QString useEmoji(const Picker::Emoji& emoji, const QString& text, bool copy);
    [[nodiscard]] QList<PaletteItem> emojiRows(const QString& typed);
    // Opens one of those pages in the palette that shows, or offers to turn its feature on.
    void openListPage(const QString& id);
    // Notes, in notes_page.cpp.
    [[nodiscard]] QList<PaletteItem> noteCommands();
    [[nodiscard]] QList<PaletteItem> noteRows(const QString& query);
    [[nodiscard]] QList<PaletteItem> deletedNoteRows();
    // The notes that `text` can go to; an empty `text` is what is selected or copied when one is
    // chosen.
    [[nodiscard]] PalettePage addToNotePage(const QString& text);
    // A command that opens `page`.
    [[nodiscard]] PaletteItem pageCommand(const QString& id, const QString& icon,
                                          const QStringList& keywords, const PalettePage& page);
    // Tools, in launcher_tools.cpp.
    [[nodiscard]] QList<PaletteItem> toolCommands();
    // The translation window and the pairs of languages saved as commands.
    [[nodiscard]] QList<PaletteItem> translateCommands();
    [[nodiscard]] QList<PaletteItem> historyRows() const;
    [[nodiscard]] static QList<PaletteItem> oldCaptureRows();
    [[nodiscard]] PaletteItem addSiteCommand();
    void showText(const QString& title, const QString& text, const QString& details = {});
    // AI answers, in ai_rows.cpp.
    void loadAi();
    [[nodiscard]] QList<PaletteItem> askServerRows();
    [[nodiscard]] PaletteItem aiCommandRow(const core::AiCommand& command);
    [[nodiscard]] QList<PaletteItem> askRows(const QString& query);
    [[nodiscard]] QList<PaletteItem> mentionRows(const QString& typed);
    // The AI commands that work on a text.
    [[nodiscard]] QList<PaletteItem> askAboutRows(const QString& text);
    // Asks for the command's arguments one by one, then shows what it would send and where.
    void openAiCommand(const core::AiCommand& command, const QHash<QString, QString>& arguments);
    // Asks the AI and shows its answer.
    void startAiCommand(const core::AiCommand& command, const QString& text,
                        const QHash<QString, QString>& arguments);
    // Corrects the selected text at once (AI-085).
    void quickFix();
    // What the user can attach to a message, and pictures of the screen for it.
    void setUpAttachments();
    // What the user says, for the chat's message box (AI-166).
    void dictateToChat(const QString& chat);
    [[nodiscard]] QList<Ai::Offer> aiOffers(const QString& kind, const QString& query);
    [[nodiscard]] QList<Ai::Offer> noteOffers(const QString& query);
    [[nodiscard]] QList<Ai::Offer> clipOffers(const QString& query);
    [[nodiscard]] QList<Ai::Offer> eventOffers(const QString& query);
    void lookAtScreen(const QString& what);
    // The palette with a question about something: "selection", "file", "area", "window" or
    // "screen".
    void askAbout(const QString& what);
    [[nodiscard]] PaletteItem aiCommandRow(const core::AiCommand& command, const QString& title,
                                           const QString& text,
                                           const QHash<QString, QString>& arguments);
    void typeAnswer(const QString& text);
    void cancelDictation();
    void pickFolder(const QString& title, const std::function<QString(const QString&)>& next);
    [[nodiscard]] QString transfer(const QStringList& paths, const QString& folder, bool move);
    void work(const QStringList& command, const QString& directory, const QString& done);
    [[nodiscard]] static QString renameFile(const QString& path, const QString& name);
    [[nodiscard]] QList<PaletteItem> oneFileTools(const QString& path);
    [[nodiscard]] QList<PaletteItem> mediaTools(const QString& path);
    [[nodiscard]] QList<PaletteItem> fileTools(const QStringList& paths);
    [[nodiscard]] PalettePage fileToolsPage(const QStringList& paths);
    [[nodiscard]] QList<PaletteItem> collectionRows();
    [[nodiscard]] static QList<PaletteItem> leftoverRows(const QString& itemId);
    void moveIntoNotes();
    [[nodiscard]] QList<PaletteItem> todoRows();
    [[nodiscard]] QList<PaletteItem> jotRows(const QString& query);
    [[nodiscard]] static QString notesPath();
    // Adds a line to the notes; gives what went wrong.
    [[nodiscard]] QString writeNote(const QString& text);
    [[nodiscard]] static QStringList capturedPictures();
    // Text in pictures and dictation, in launcher_local.cpp.
    void setUpLocalTools();
    void countLocal();
    void indexPictures();
    [[nodiscard]] static QList<PaletteItem> missingProgramRows(const QStringList& programs);
    [[nodiscard]] QString readInPalette(const QString& path);
    void useInPalette(const PalettePage& page);
    [[nodiscard]] PaletteAction readAction(const QString& path);
    void showPill();
    void stopListening();
    // The words so far in the text box they are for.
    void showWordsInApp();
    void showDictated(const QString& text);
    [[nodiscard]] QList<PaletteItem> dictationRows();
    void rewriteDictation(const QString& text, const std::function<void(const QString&)>& done);
    void findDictationStyle();
    [[nodiscard]] QList<PaletteItem> dictationCommands();
    [[nodiscard]] QList<PaletteItem> captureRows(const QString& query);
    [[nodiscard]] QList<PaletteItem> installRows(const QString& query);
    void addAppActions(QList<PaletteItem>& apps);
    // The browser extension (CMD-180), in browser_rows.cpp.
    void connectBrowser();
    [[nodiscard]] QList<PaletteItem> browserCommands();
    void openTabsPage();
    [[nodiscard]] PaletteItem tabItem(const BrowserLink::Tab& tab);
    void switchToTab(const BrowserLink::Tab& tab);
    void newLinkFrom(const BrowserLink::Tab& tab);
    // A chat in the palette with a page: one read before, or that of `tab` or of the tab in front.
    // With a `question` it is sent at once. A message for the user.
    [[nodiscard]] QString askAboutPage(const std::optional<BrowserLink::Tab>& tab,
                                       const QString& question);
    void showPageChat(const core::BrowserPage& page, const QString& question);
    // The dictation style for the website in the browser `appId`, if there is one.
    void findWebsiteStyle(const QString& appId);
    // The calendar, in schedule.cpp.
    [[nodiscard]] QList<PaletteItem> calendarCommands();
    [[nodiscard]] static QString dayAndTime(const core::CalendarEvent& event);
    static void showDay(QDate day); // In the calendar app.
    [[nodiscard]] PaletteItem eventItem(const core::CalendarEvent& event);
    // "in 12 min", "now".
    [[nodiscard]] static QString startsText(const core::CalendarEvent& event);
    // Meetings about to start, for the top of the empty palette.
    [[nodiscard]] QList<PaletteItem> soonRows();
    [[nodiscard]] QList<PaletteItem> scheduleRows();
    [[nodiscard]] QList<PaletteItem> newEventRows(const QString& query);
    // The form for an event, with `event` filled in.
    [[nodiscard]] PalettePage eventForm(const core::NewEvent& event);
    QString submitEvent(const QVariantMap& values);
    void addEvent(const core::CalendarSource& calendar, const core::NewEvent& event);
    [[nodiscard]] QString freeTimesText() const;
    // The cards above the empty palette, in widgets.cpp.
    [[nodiscard]] QList<PaletteItem> widgets();
    [[nodiscard]] std::optional<PaletteItem> cardOf(const QString& id);
    // To size, move and remove a card with its keys.
    [[nodiscard]] QList<PaletteAction> cardActions(const QString& id);
    // The settings as they are now: QML writes them to the file a moment later.
    [[nodiscard]] QString cardSetting(const char* name) const;
    [[nodiscard]] PaletteAction openPageAction(const QString& title, const QString& page);
    [[nodiscard]] PaletteItem nextEventCard();
    [[nodiscard]] PaletteItem scheduleCard();
    [[nodiscard]] PaletteItem notesCard();
    [[nodiscard]] PaletteItem mediaCard();
    [[nodiscard]] PaletteItem focusCard();
    [[nodiscard]] PaletteItem reminderCard();
    [[nodiscard]] PaletteItem weatherCard();
    [[nodiscard]] static PaletteItem clockCard();
    void updateWidgets();
    void readPlayer();
    // The media player that plays, or else one that is paused: its name on the bus and its
    // properties; both empty when there is none.
    using PlayerFound = std::function<void(const QString& service, const QVariantMap& properties)>;
    void findPlayer(const PlayerFound& found);
    // Focus time's snooze and Auto Quit for one app (SYS-055, SYS-058).
    [[nodiscard]] QList<PaletteAction> restingActions(const QString& desktopId,
                                                      const QString& name);
    void rememberClip();
    void pickColor();

    Palette& m_palette;
    PaletteModel& m_model;
    core::PaletteStore& m_store;
    FileIndex m_fileIndex;
    core::FileType m_fileType = core::FileType::All; // Of "Search files", until Daylayer ends.
    ProgramSearch m_content;
    ProgramSearch m_packages;
    Companion m_companion;
    Lookup m_lookup;
    Currency m_currency;
    Reminders m_reminders;
    Calendar m_calendar;
    MeetingBar m_meetingBar{m_calendar, m_companion};
    std::pair<QString, QVariantMap> m_player; // The media player on the card: service, properties.
    QTimer m_widgetTick;
    std::optional<uint> m_awake; // While the screen is kept on: what to give back.
    QTimer m_awakeEnd;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
    QElapsedTimer m_loaded;
    bool m_withBookmarks = false;
    QList<PaletteItem> m_scripts; // Those that can take what was typed; see usesInOrder().
    QString m_extensions;         // Which extensions were on when the groups were loaded.
    Ai m_ai;
    QString m_aiPage;            // The title of the page of the AI command opened last.
    bool m_typingAnswer = false; // The companion types an AI's answer, which is also copied.
    ClipboardHistory m_history;
    ClipboardVault m_vault{&m_history};
    Picker m_picker;    // After the history and the companion, which it uses.
    QString m_clipKind; // What the pages are narrowed to.
    QString m_emojiGroup;
    QString m_snippetTag;
    QString m_linkTag;
    Notes m_notes;
    ToolHost m_tools;
    QSet<QString> m_statesRead; // Ids of system commands.
    WindowTools m_windowTools;
    Tiling m_tiling; // After the tools, whose layouts it uses.
    DesktopParts m_desktopParts;
    ScriptLines m_scriptLines;
    QList<PaletteItem> m_filesFound;  // Of the search that runs now, not shown yet.
    QList<PaletteItem> m_recentFiles; // For the empty palette.
    QDateTime m_recentRead;           // When the desktop's list of them had changed.
    FocusTime m_focus;
    FrontWatch m_frontWatch;
    DarkSchedule m_darkSchedule;
    EntryForm m_form;
    TranslateWindow m_translate;
    Customiser m_look;
    BrowserHistory m_browserHistory;
    BrowserLink m_browser;
    QTimer m_browserLater;          // QML writes the settings a moment after a change.
    QList<BrowserLink::Tab> m_tabs; // While their page is open.
    bool m_tabsAsked = false;       // They are on their way.
    QObject* m_preferences;         // The QML singleton.
    std::optional<Companion::Expansion> m_watched; // What the companion looks for.
    bool m_toldOld = false;                        // That the extension is too old for it.
    bool m_canPaste = false;                       // Whether pasteAction() has an app to type into.
    bool m_browseHidden = false; // Hidden files in a folder being browsed, until Daylayer ends.
    QStringList m_commands;      // Run after ">", newest first.
    LocalTools m_localTools{nullptr};
    TextIndex m_textIndex;
    QTimer m_indexTimer;
    Dictation m_dictation;
    DictationHistory m_dictations;
    MediaPause m_mediaPause;
    MediaQuiet m_mediaQuiet;
    bool m_dictatesIntoApp = false; // The words go into the app that had the keyboard,
    QString m_dictatedText;         // these so far (ADR 0047),
    bool m_dictatedShows = false;   // and it shows them.
    bool m_listens = false;         // From the first sound of a dictation to its last one.
    bool m_keysTaken = false;       // Enter and Escape are for the dictation (ADR 0045).
    QPointer<QObject> m_rewriting;  // The question to the AI.
    QString m_dictationStyle;       // For the app that had the keyboard.
    QVariantList m_features;        // ExtensionCatalog.qml's, read when first searched.
    RecordingToolbar m_pill;        // Dictation's.
    QTimer m_pillEnd;
    Extensions m_installed;
    Monitor m_monitor;
    DesktopWidgets m_desktop; // After everything that its widgets show.
    int m_asked = 0;          // Questions to a local program so far, to know the last one's answer.
    QString m_dictationToken; // Of the last press, to open the palette with.
    CalculatorHistory m_calculations;
    bool m_browsing = false; // "Search files" shows a folder.
    // In memory only.
    QStringList m_collection; // Paths.
};

} // namespace daylayer::app
