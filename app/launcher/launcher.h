// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "clipboard_history.h"
#include "companion.h"
#include "core/palette/palette_store.h"
#include "currency.h"
#include "file_index.h"
#include "lookup.h"
#include "palette_item.h"
#include "picker.h"
#include "program_search.h"
#include "reminders.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <chrono>
#include <functional>
#include <optional>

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

    // The palette's own commands, such as the emoji picker, to list with Daylayer's. Their ids
    // start with "page." when they open a page.
    [[nodiscard]] QList<PaletteItem> commands();
    // Opens the picker on "emoji" or "clipboard" for the app that had the keyboard: at its text
    // cursor, and typing into it, where the companion can (ADR 0015).
    void openPicker(const QString& page, const QString& activationToken);

private:
    void useDesktopIcons();
    void addSources();
    void loadGroups();
    void loadLinks();
    void loadTogether();
    [[nodiscard]] QList<PaletteItem> answers(const QString& query);
    [[nodiscard]] QList<PaletteItem> files(const QString& query);
    [[nodiscard]] PaletteItem linkSearch(const core::PaletteStore::Entry& link,
                                         const QString& query);
    [[nodiscard]] QList<PaletteItem> otherUses(const QString& query);
    // A site and what to look for there: "yt lofi".
    [[nodiscard]] QList<PaletteItem> siteSearch(const QString& typed);
    [[nodiscard]] PaletteAction openWithAction(const QUrl& url);
    // Adds "Open with..." to the files among them.
    [[nodiscard]] QList<PaletteItem> withApps(QList<PaletteItem> items);
    void keepCalculation(const QString& line);
    [[nodiscard]] static QString textPageTitle();
    // What to do with the selected text, or the copied one if nothing is selected.
    [[nodiscard]] QList<PaletteItem> textRows(bool selected);
    [[nodiscard]] QList<PaletteItem> contentRows(const QString& query);
    [[nodiscard]] QList<PaletteItem> awakeRows();
    [[nodiscard]] QList<PaletteItem> helpRows();
    // Stops the screen from turning off; for no length, until letSleep().
    [[nodiscard]] QString keepAwake(std::chrono::minutes length);
    void letSleep();
    [[nodiscard]] QList<PaletteItem> snippets();
    // Asks for a name and then a value, each on a page, and hands both to `save`.
    void askForEntry(const QString& title, const QString& valuePrompt,
                     const std::function<QString(const core::PaletteStore::Entry&)>& save);
    void ask(const QString& title, const QString& prompt,
             const std::function<QString(const QString&)>& next);
    // A command that opens `page`.
    [[nodiscard]] PaletteItem pageCommand(const QString& id, const QString& icon,
                                          const QStringList& keywords, const PalettePage& page);
    // Tools, in launcher_tools.cpp.
    [[nodiscard]] QList<PaletteItem> toolCommands();
    [[nodiscard]] PaletteItem addSiteCommand();
    void showText(const QString& title, const QString& text, const QString& details = {});
    void askAssistant(const QString& title, const QString& question);
    [[nodiscard]] PaletteItem assistantItem(const QString& title, const QString& question);
    [[nodiscard]] QList<PaletteItem> askRows(const QString& query);
    [[nodiscard]] QList<PaletteItem> askAboutRows(const QString& text);
    void pickFolder(const QString& title, const std::function<QString(const QString&)>& next);
    [[nodiscard]] QString transfer(const QStringList& paths, const QString& folder, bool move);
    void work(const QStringList& command, const QString& directory, const QString& done);
    [[nodiscard]] static QString renameFile(const QString& path, const QString& name);
    [[nodiscard]] QList<PaletteItem> oneFileTools(const QString& path);
    [[nodiscard]] QList<PaletteItem> mediaTools(const QString& path);
    [[nodiscard]] QList<PaletteItem> fileTools(const QStringList& paths);
    [[nodiscard]] PalettePage fileToolsPage(const QStringList& paths);
    [[nodiscard]] QList<PaletteItem> collectionRows();
    [[nodiscard]] QString startFocus(std::chrono::minutes length);
    void endFocus();
    [[nodiscard]] static QString setBanners(bool on);
    [[nodiscard]] QList<PaletteItem> focusRows();
    [[nodiscard]] QList<PaletteItem> todoRows();
    [[nodiscard]] QList<PaletteItem> jotRows(const QString& query);
    [[nodiscard]] static QString notesPath();
    [[nodiscard]] QList<PaletteItem> captureRows();
    [[nodiscard]] QList<PaletteItem> installRows(const QString& query);
    void addAppActions(QList<PaletteItem>& apps);
    void askForArgument(const QString& name, const QString& snippet);
    void rememberClip();
    void pickColor();

    Palette& m_palette;
    PaletteModel& m_model;
    core::PaletteStore& m_store;
    FileIndex m_fileIndex;
    ProgramSearch m_content;
    ProgramSearch m_packages;
    Companion m_companion;
    Lookup m_lookup;
    Currency m_currency;
    Reminders m_reminders;
    std::optional<uint> m_awake; // While the screen is kept on: what to give back.
    QTimer m_awakeEnd;
    QTimer m_focusEnd;
    int m_asked = 0; // Questions so far, to know the answer to the last one.
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
    QElapsedTimer m_loaded;
    bool m_withBookmarks = false;
    QString m_extensions; // Which extensions were on when the groups were loaded.
    ClipboardHistory m_history;
    Picker m_picker; // After the history and the companion, which it uses.
    // In memory only.
    QStringList m_calculations;
    QStringList m_collection; // Paths.
};

} // namespace daylayer::app
