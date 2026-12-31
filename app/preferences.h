// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QLocale>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace daylayer::app::preferences {

// User preferences are written by qml/Preferences.qml (QML Settings, category "preferences").
// C++ reads the same QSettings keys here; each fallback must match the default in that file.
inline QVariant value(const char* key, const QVariant& fallback) {
    return QSettings().value(QStringLiteral("preferences/") + QLatin1StringView(key), fallback);
}

// Whether the palette extension `id` is on (ADR 0012); its switch is "<id>Enabled". Only the
// system extensions start on; the list must match the defaults in qml/Preferences.qml.
inline bool extensionOn(const QString& id) {
    static const QStringList system{QStringLiteral("apps"), QStringLiteral("files"),
                                    QStringLiteral("systemSettings"),
                                    QStringLiteral("systemCommands"), QStringLiteral("calculator")};
    return value((id + QStringLiteral("Enabled")).toUtf8().constData(), system.contains(id))
        .toBool();
}
inline bool screenshotEnabled() {
    return extensionOn(QStringLiteral("screenshot"));
}
inline bool recordingEnabled() {
    return extensionOn(QStringLiteral("recording"));
}
inline bool screenshotCopy() {
    return value("screenshotCopy", true).toBool();
}
inline bool screenshotCard() {
    return value("screenshotCard", true).toBool();
}
inline bool screenshotSave() {
    return value("screenshotSave", true).toBool();
}
// Screenshots older than this many days go to the trash by themselves (CAP-060); 0 for never.
inline int screenshotTidyDays() {
    return value("screenshotTidyDays", 0).toInt();
}
inline bool screenshotCursor() {
    return value("screenshotCursor", false).toBool();
}
inline bool screenshotToolbar() {
    return value("screenshotToolbar", false).toBool();
}
inline bool recordingCursor() {
    return value("recordingCursor", true).toBool();
}
// Whose sign-in the downloader uses, such as "firefox"; empty for none.
inline QString downloadBrowser() {
    return value("downloadBrowser", QString()).toString();
}
inline bool paletteFiles() {
    return value("paletteFiles", true).toBool();
}
// Whether the empty palette lists the files opened last (CMD-135).
inline bool paletteRecentFiles() {
    return value("paletteRecentFiles", false).toBool();
}
// Whether a key given to an app hides the app when it is in front (CMD-136).
inline bool appKeysHide() {
    return value("appKeysHide", true).toBool();
}
// Whether the file search leaves out what people rarely look for: build output, caches, program
// data and system folders (see file_index.cpp).
inline bool filesLeaveOutUsual() {
    return value("filesLeaveOutUsual", true).toBool();
}
// More files and folders the search leaves out, one per line: a name, a path that may start with
// ~/, or a name ending after "*".
inline QString filesLeftOut() {
    return value("filesAlsoLeftOut", QString()).toString();
}
inline bool filesWholeComputer() {
    return value("filesWholeComputer", false).toBool();
}
// More folders to search, one per line, such as a folder outside the home folder.
inline QString filesAlsoSearch() {
    return value("filesAlsoSearch", QString()).toString();
}
// Mounted drives are searched too (FIL-082).
inline bool filesDrives() {
    return value("filesDrives", true).toBool();
}
inline bool filesHidden() {
    return value("filesHidden", false).toBool();
}
// How a folder being browsed is sorted: "name", or "modified" or "created" (newest first).
// Folders come first.
inline QString filesSort() {
    return value("filesSort", QStringLiteral("name")).toString();
}
// Whether the page Search files looks into documents too, in GNOME's index.
inline bool filesInside() {
    return value("filesInside", false).toBool();
}
// The folders in a setting that has one per line: full paths, or ones that start with ~/. Those
// that are not there are left out.
inline QStringList foldersIn(const QString& lines) {
    QStringList folders;
    const QStringList all = lines.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& line : all) {
        const QString typed = line.trimmed();
        const QString folder =
            QDir::cleanPath(typed.startsWith(u'~') ? QDir::homePath() + typed.sliced(1) : typed);
        if (folder.startsWith(u'/') && QFileInfo(folder).isDir()) {
            folders.append(folder);
        }
    }
    return folders;
}
// More folders with .desktop files and AppImages (CMD-093, CMD-120) and with scripts (CMD-101), one
// per line.
inline QString appsAlsoIn() {
    return value("appsAlsoIn", QString()).toString();
}
inline QString scriptsAlsoIn() {
    return value("scriptsAlsoIn", QString()).toString();
}
// How much a typed name may differ: "exact", "normal" or "loose" (CMD-094).
inline QString paletteMatching() {
    return value("paletteMatching", QStringLiteral("normal")).toString();
}
// Suggested keys the user does not want, by command id, one per line (CMD-088).
inline QString suggestionsDismissed() {
    return value("suggestionsDismissed", QString()).toString();
}
// Backups on a schedule (CMD-082): "off", "daily", "weekly" or "monthly", where, and how many to
// keep.
inline QString backupEvery() {
    return value("backupEvery", QStringLiteral("off")).toString();
}
inline QString backupFolder() {
    return value("backupFolder", QString()).toString();
}
inline int backupKeep() {
    return value("backupKeep", 5).toInt();
}
// More folders whose pictures and videos the captures page lists, one per line (FIL-084).
inline QString capturesAlsoIn() {
    return value("capturesAlsoIn", QString()).toString();
}
// Whether the palette may read the browsers' history (CMD-119).
inline bool paletteHistory() {
    return value("paletteHistory", false).toBool();
}
// The Browser feature (CMD-180): what the extension may show Daylayer, and which websites rest in
// focus time: "off", "block" (those in the list) or "allow" (all but those), one per line.
inline bool browserTabs() {
    return value("browserTabs", true).toBool();
}
inline bool browserPages() {
    return value("browserPages", true).toBool();
}
inline bool browserDictation() {
    return value("browserDictation", false).toBool();
}
inline QString browserSiteMode() {
    return value("browserSiteMode", QStringLiteral("off")).toString();
}
inline QString browserSites() {
    return value("browserSites", QString()).toString();
}
// Websites that no AI may read, one per line.
inline QString browserPrivateSites() {
    return value("browserPrivateSites", QString()).toString();
}
inline bool paletteBookmarks() {
    return value("paletteBookmarks", false).toBool();
}
inline bool paletteClipboard() {
    return extensionOn(QStringLiteral("clipboard"));
}
// Until 2026-12-27 the history had a switch of its own besides the feature's. Where only the
// feature was on, nothing was remembered, and an update must not start that by itself.
inline void joinClipboardSwitches() {
    QSettings settings;
    const QString joined = QStringLiteral("clipboardJoined");
    if (settings.value(joined).toBool()) {
        return;
    }
    if (!value("paletteClipboard", false).toBool()) {
        settings.remove(QStringLiteral("preferences/clipboardEnabled"));
    }
    settings.remove(QStringLiteral("preferences/paletteClipboard"));
    settings.setValue(joined, true);
}
// Until 2026-12-27 emoji and focus time were part of the feature "everyday": they stay on for those
// who had it.
inline void splitEveryday() {
    QSettings settings;
    for (const char* key : {"emojiEnabled", "focusEnabled"}) {
        const QString path = QStringLiteral("preferences/") + QLatin1StringView(key);
        if (!settings.contains(path)) {
            settings.setValue(path, extensionOn(QStringLiteral("everyday")));
        }
    }
    if (!settings.contains(QStringLiteral("everydaySplit"))) {
        settings.setValue(QStringLiteral("everydaySplit"), true);
        QStringList icons =
            value("barIcons", QString()).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        icons.replaceInStrings(QStringLiteral("everyday"), QStringLiteral("focus"));
        if (!icons.isEmpty()) {
            settings.setValue(QStringLiteral("preferences/barIcons"), icons.join(QLatin1Char(' ')));
        }
        // Its Docker monitor belongs to Docker now.
        if (extensionOn(QStringLiteral("developer"))) {
            settings.setValue(QStringLiteral("preferences/dockerEnabled"), true);
        }
    }
}
// Until 2026-12-28 translation was part of the feature "web": it stays on for those who had it.
inline void splitTranslate() {
    QSettings settings;
    const QString path = QStringLiteral("preferences/translateEnabled");
    if (!settings.contains(path)) {
        settings.setValue(path, extensionOn(QStringLiteral("web")));
    }
}
// Until 2026-12-28 snippets were part of the feature "emoji" and quick links of "web": they stay on
// for those who had these.
inline void splitSnippets() {
    QSettings settings;
    for (const auto& [feature, was] : {std::pair("snippets", "emoji"), std::pair("links", "web")}) {
        const QString path =
            QStringLiteral("preferences/%1Enabled").arg(QLatin1StringView(feature));
        if (!settings.contains(path)) {
            settings.setValue(path, extensionOn(QLatin1StringView(was)));
        }
    }
}
// Whether the clipboard history is saved, to be there after a restart.
inline bool clipboardKeep() {
    return value("clipboardKeep", false).toBool();
}
// Clips kept, pinned ones aside.
inline int clipboardMost() {
    return value("clipboardMost", 100).toInt();
}
// Days a clip is kept, or 0 for as long as there is room.
inline int clipboardDays() {
    return value("clipboardDays", 30).toInt();
}
// Apps whose copies the history leaves out, one per line, by name or desktop id. Needs the
// companion, which says where a copy came from.
inline QString clipboardIgnoredApps() {
    return value("clipboardIgnoredApps", QString()).toString();
}
// What Enter does with a clip: "paste" (types it in where it can) or "copy".
inline QString clipboardPrimary() {
    return value("clipboardPrimary", QStringLiteral("paste")).toString();
}
// The calendar (CMD-060 to CMD-069). GNOME calendars that are left out, by id, and .ics files that
// are read as well, one per line.
inline QString calendarsOff() {
    return value("calendarsOff", QString()).toString();
}
inline QString calendarFiles() {
    return value("calendarFiles", QString()).toString();
}
// Minutes before its start that a meeting is on top of the empty palette; 0 for never.
inline int calendarBefore() {
    return value("calendarBefore", 10).toInt();
}
// Minutes after its start that it stays there.
inline int calendarAfter() {
    return value("calendarAfter", 10).toInt();
}
// Minutes before its start that a notification comes; 0 for none.
inline int calendarRemind() {
    return value("calendarRemind", 0).toInt();
}
// The next meeting in GNOME's top bar (NOT-081), and whether its title is there too.
inline bool calendarInBar() {
    return value("calendarInBar", false).toBool();
}
// From how many minutes before its start.
inline int calendarBarBefore() {
    return value("calendarBarBefore", 480).toInt();
}
inline bool calendarInBarTitle() {
    return value("calendarInBarTitle", true).toBool();
}
// Whether the schedule lists events that last whole days.
inline bool calendarWholeDays() {
    return value("calendarWholeDays", true).toBool();
}
// Whether only events with a call are on top, on the card and in notifications.
inline bool calendarOnlyCalls() {
    return value("calendarOnlyCalls", false).toBool();
}
// The palette's cards in their order (CMD-070): next, media, focus, reminders, weather, clock,
// schedule, notes.
inline QString widgets() {
    return value("widgets", QStringLiteral("next media focus")).toString();
}
inline bool widgetsShown() {
    return value("widgetsShown", true).toBool();
}
// "media:2 next:1", how wide a card is beside the others; 1 for one that is not named.
inline QString widgetSizes() {
    return value("widgetSizes", QString()).toString();
}
inline QString widgetWeatherPlace() {
    return value("widgetWeatherPlace", QString()).toString();
}
inline QString widgetClockPlace() {
    return value("widgetClockPlace", QString()).toString();
}
// Whether a clip that is used goes to the top, as if it was copied again (CLP-066).
inline bool clipboardToTop() {
    return value("clipboardToTop", true).toBool();
}
// Clips go into the app without their formatting.
inline bool clipboardPlain() {
    return value("clipboardPlain", false).toBool();
}
// Pasting clips one after another (ADR 0046) starts anew after so long without it.
inline int sequenceSeconds() {
    return value("sequenceSeconds", 60).toInt();
}
// And each text brings a new line.
inline bool sequenceNewLine() {
    return value("sequenceNewLine", true).toBool();
}
// What Enter does with an emoji: "paste" or "copy".
inline QString emojiPrimary() {
    return value("emojiPrimary", QStringLiteral("paste")).toString();
}
// A quick link with something to fill in takes the selected text, or the copied one.
inline bool linkSelection() {
    return value("linkSelection", true).toBool();
}
// What Enter does with a snippet: "paste" or "copy" (CLP-067).
inline QString snippetPrimary() {
    return value("snippetPrimary", QStringLiteral("paste")).toString();
}
// Pixels around and between windows that the window commands tile (WRK-042).
inline int windowsGap() {
    return value("windowsGap", 0).toInt();
}
// Whether running a half again makes it two thirds, then one third (WRK-039).
inline bool windowsCycleHalves() {
    return value("windowsCycleHalves", true).toBool();
}
// Pixels at the screen's edges. Before 2026-12-28 there was only a switch for the same gap.
inline int windowsScreenGap() {
    const int own = value("windowsScreenGap", -1).toInt();
    if (own >= 0) {
        return own;
    }
    return value("windowsGapEdges", true).toBool() ? windowsGap() : 0;
}
// "none", "sizes" or "screens": what a half does when the window fills it already.
inline QString windowsCycling() {
    QString chosen = value("windowsCycling", QString()).toString();
    if (!chosen.isEmpty()) {
        return chosen;
    }
    return windowsCycleHalves() ? QStringLiteral("sizes") : QStringLiteral("none");
}
// Whether quitting all apps asks first, and the apps it leaves open, one per line.
inline bool quitAsks() {
    return value("quitAsks", true).toBool();
}
inline QString quitLeaves() {
    return value("quitLeaves", QString()).toString();
}
inline bool trashAsks() {
    return value("trashAsks", true).toBool();
}
// Apps that a focus session quits and does not start, one name or .desktop file per line
// (SYS-036).
inline QString focusBlockedApps() {
    return value("focusBlockedApps", QString()).toString();
}
// "block" (the apps above) or "allow" (all but these, SYS-053).
inline QString focusMode() {
    return value("focusMode", QStringLiteral("block")).toString();
}
inline QString focusAllowedApps() {
    return value("focusAllowedApps", QString()).toString();
}
// The user's own groups of apps, "Work: Firefox, Files" on each line (SYS-052).
inline QString focusOwnCategories() {
    return value("focusOwnCategories", QString()).toString();
}
inline int focusBreakMinutes() {
    return value("focusBreakMinutes", 5).toInt();
}
// How long a blocked app may run when snoozed; 0 for never.
inline int focusSnoozeMinutes() {
    return value("focusSnoozeMinutes", 3).toInt();
}
// Whether apps that focus time quit are started again afterwards.
inline bool focusRestoreApps() {
    return value("focusRestoreApps", false).toBool();
}
inline bool focusBar() {
    return value("focusBar", true).toBool();
}
// Apps asked to close after some minutes without the keyboard, one per line: a name, and
// "= 10" for minutes of its own (SYS-058).
inline QString autoQuitApps() {
    return value("autoQuitApps", QString()).toString();
}
inline void setAutoQuitApps(const QString& apps) {
    QSettings().setValue(QStringLiteral("preferences/autoQuitApps"), apps);
}
inline int autoQuitMinutes() {
    return value("autoQuitMinutes", 3).toInt();
}
// The dark appearance between two times, "20:00" (SYS-061).
inline bool darkSchedule() {
    return value("darkSchedule", false).toBool();
}
inline QString darkFrom() {
    return value("darkFrom", QStringLiteral("20:00")).toString();
}
inline QString darkUntil() {
    return value("darkUntil", QStringLiteral("07:00")).toString();
}
// From sunset to sunrise instead, at a place such as "Berlin" or "52.5, 13.4" (SYS-113). Without
// one it is the city of the time zone.
inline bool darkBySun() {
    return value("darkBySun", false).toBool();
}
inline QString darkPlace() {
    return value("darkPlace", QString()).toString();
}
// Daylayer's keys rest while an app fills the screen (SYS-062).
inline bool gameMode() {
    return value("gameMode", false).toBool();
}
// Whether uses are counted for "My year" (SYS-063).
inline bool yearCounts() {
    return value("yearCounts", false).toBool();
}
// "auto" (as the computer's language), "c" or "f" (CMD-139).
inline bool fahrenheit() {
    const QString unit = value("temperatureUnit", QStringLiteral("auto")).toString();
    return unit == QLatin1StringView("f") ||
           (unit != QLatin1StringView("c") &&
            QLocale().measurementSystem() == QLocale::ImperialUSSystem);
}
// What "20 usd" is turned into, such as "EUR"; empty in the settings for the computer's own.
inline QString ownCurrency() {
    const QString code = value("ownCurrency", QString()).toString().trimmed().toUpper();
    return code.isEmpty() ? QLocale().currencySymbol(QLocale::CurrencyIsoCode) : code;
}
// An icon in the panel, where the desktop shows them (CMD-140).
inline bool trayIcon() {
    return value("trayIcon", false).toBool();
}
// The features with an icon of their own in the panel, where they are on (CMD-187).
inline bool barIcon(const QString& id) {
    return value("barIcons", QStringLiteral("clipboard notes monitor calendar"))
        .toString()
        .split(QLatin1Char(' '))
        .contains(id);
}
// How Daylayer reaches the network (CMD-141): "system", "none", or "http://host:port" or
// "socks5://host:port".
inline QString networkProxy() {
    return value("networkProxy", QStringLiteral("system")).toString();
}
// "browser" (the browser's own search engine), "duckduckgo", "google", "bing" or "brave".
inline QString paletteSearch() {
    return value("paletteSearchWith", QStringLiteral("browser")).toString();
}
// Who answers questions: "auto" (the first that is installed), "off", or a model as ai/ai.h names
// them, such as "claude", "ollama/llama3.2" or "<provider's id>/<model>".
inline QString paletteAssistant() {
    return value("paletteAssistant", QStringLiteral("auto")).toString();
}
// The model for "aiQuickModel" (questions in the palette), "aiChatModel" (new chats in the window)
// or "aiCommandModel" (AI commands); empty for paletteAssistant()'s.
inline QString aiModelFor(const char* key) {
    return value(key, QString()).toString();
}
// Whether a notification says that a chat has its answer, while nobody looks at it.
inline bool aiNotify() {
    return value("aiNotify", true).toBool();
}
// Whether the screen stays on while a chat waits for its answer.
inline bool aiStayAwake() {
    return value("aiStayAwake", true).toBool();
}
// Whether the chat window stays over the others.
inline bool aiOnTop() {
    return value("aiOnTop", false).toBool();
}
// Minutes after which the AI opens with a new chat instead of the last one: 0 for always, -1 for
// never (AI-160).
inline int aiNewChatAfter() {
    return value("aiNewChatAfter", 5).toInt();
}
// Days after which a chat that nobody used goes to the archive; 0 for never (AI-161).
inline int aiArchiveAfter() {
    return value("aiArchiveAfter", 0).toInt();
}
// Whether AI chats are saved on this computer.
inline bool aiHistory() {
    return value("aiHistory", true).toBool();
}
// The .desktop file of the browser that opens links; empty for the desktop's default.
inline QString paletteBrowser() {
    return value("paletteBrowser", QString()).toString();
}
// Where the notes are; empty means "Daylayer Notes" in Documents.
// The monitor's numbers in GNOME's top bar (SYS-103) and the limits it warns about, in percent or
// degrees and 0 for none (SYS-104); `what` is Processor, Memory, Temperature or, in the bar only,
// Network.
inline bool monitorBar(const char* what) {
    return value((QByteArray("monitorBar") + what).constData(), false).toBool();
}
inline int monitorLimit(const char* what) {
    return value((QByteArray("monitorLimit") + what).constData(), 0).toInt();
}
inline QString notesFolder() {
    return value("notesFolder", QString()).toString();
}
// The languages to read pictures in, as Tesseract's codes, "eng+deu"; empty for the system's.
inline QString readerLanguages() {
    return value("readerLanguages", QString()).toString();
}
// Whether the text of screenshots and copied pictures is kept, to find them by it (AI-005).
inline bool readerIndex() {
    return extensionOn(QStringLiteral("reader")) && value("readerIndex", false).toBool();
}
// Dictation: a model of core::speechModels(), a language code or "auto", the user's own words, one
// per line, whether the text is tidied, "type" or "copy", and whether there is a history.
inline QString dictationModel() {
    return value("dictationModel", QStringLiteral("base")).toString();
}
inline QString dictationLanguage() {
    return value("dictationLanguage", QStringLiteral("auto")).toString();
}
// Microphones in the user's order; the first one that is there is used, or else the desktop's.
inline QStringList dictationMicrophones() {
    const QStringList list = value("dictationMicrophones", QString())
                                 .toString()
                                 .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    const QString one = value("dictationMicrophone", QString()).toString(); // Before 2026-12-22.
    return list.isEmpty() && !one.isEmpty() ? QStringList{one} : list;
}
inline QString dictationVocabulary() {
    return value("dictationVocabulary", QString()).toString();
}
inline bool dictationTidy() {
    return value("dictationTidy", true).toBool();
}
inline QString dictationOutput() {
    return value("dictationOutput", QStringLiteral("type")).toString();
}
// "none", "light" or "strong": whether an AI model rewrites it (AI-150), which one ("" is the
// default of AI answers), the user's instructions, and a style per app, "Slack: short" a line.
inline QString dictationRewrite() {
    return value("dictationRewrite", QStringLiteral("none")).toString();
}
inline QString dictationRewriteModel() {
    return value("dictationRewriteModel", QString()).toString();
}
inline QString dictationInstructions() {
    return value("dictationInstructions", QString()).toString();
}
inline QString dictationStyles() {
    return value("dictationStyles", QString()).toString();
}
inline bool dictationPauseMedia() {
    return value("dictationPauseMedia", true).toBool();
}
// Turns it down instead (AI-201). It goes before the other, which is on by default since
// 2026-12-28.
inline bool dictationLowerMedia() {
    return value("dictationLowerMedia", false).toBool();
}
// The keys that finish and cancel while it listens (ADR 0045): "enter" (Enter and Esc), "control"
// (Ctrl with them) or "none".
inline QString dictationKeys() {
    return value("dictationKeys", QStringLiteral("enter")).toString();
}
// Shows the words while the user still speaks (AI-224).
inline bool dictationLive() {
    return value("dictationLive", true).toBool();
}
inline bool dictationSounds() {
    return value("dictationSounds", false).toBool();
}
inline bool dictationHistory() {
    return value("dictationHistory", false).toBool();
}
// CSS pixels to the rem, for "2 rem in px".
inline int calculatorRemPixels() {
    return value("calculatorRemPixels", 16).toInt();
}
// Whether numbers have a decimal comma: "auto" (as the computer's language), "point" or "comma"
// (CMD-117).
inline bool calculatorComma() {
    const QString choice = value("calculatorDecimal", QStringLiteral("auto")).toString();
    return choice == QLatin1StringView("comma") ||
           (choice != QLatin1StringView("point") &&
            QLocale().decimalPoint() == QLatin1StringView(","));
}
// "mymemory", or "offline" for Argos Translate on this computer (CMD-157).
inline bool translateOffline() {
    return value("translateWith", QStringLiteral("mymemory")).toString() ==
           QLatin1StringView("offline");
}
// What may be fetched from websites without being asked for (ADR 0032).
inline bool webIcons() {
    return value("webIcons", false).toBool();
}
inline bool webPreviews() {
    return value("webPreviews", false).toBool();
}
// The languages translations go from and to when none is named (ISO 639-1 codes); "auto" guesses.
inline QString translateFrom() {
    return value("translateFrom", QStringLiteral("auto")).toString();
}
inline QString translateTo() {
    return value("translateTo", QStringLiteral("de")).toString();
}
// Whether the window Translate opens with the selected text.
inline bool translateSelection() {
    return value("translateSelection", true).toBool();
}
// Empty means the default folder.
inline QString screenshotFolder() {
    return value("screenshotFolder", QString()).toString();
}
inline QString recordingFolder() {
    return value("recordingFolder", QString()).toString();
}
// "auto" or "software".
inline QString recordingEncoder() {
    return value("recordingEncoder", QStringLiteral("auto")).toString();
}

// The setting that remembers what the user shared, so that the desktop asks only once. `shared` is
// a monitor's name, or "desktop" for all of them.
// shortcut: by the monitor's name; a monitor that moves to another socket is asked for again.
inline QString castTokenKey(const QString& shared) {
    return QStringLiteral("capture/screencastToken-") + shared;
}

// Daylayer's own global shortcuts, with their keys before the user changes them (ADR 0014).
struct BuiltInShortcut {
    QString id;
    QString description;
    QString keys;
    QString command; // The palette's command that does the same, if there is one.
};
inline QList<BuiltInShortcut> builtInShortcuts() {
    return {{.id = QStringLiteral("toggle-palette"),
             .description = QStringLiteral("Show or hide the Daylayer palette"),
             .keys = QStringLiteral("Ctrl+Alt+Space"),
             .command = {}},
            {.id = QStringLiteral("capture-screenshot"),
             .description = QStringLiteral("Take a screenshot"),
             .keys = QStringLiteral("Ctrl+Alt+S"),
             .command = QStringLiteral("capture.screenshot")},
            {.id = QStringLiteral("capture-record"),
             .description = QStringLiteral("Start or stop screen recording"),
             .keys = QStringLiteral("Ctrl+Alt+R"),
             .command = QStringLiteral("capture.record")},
            {.id = QStringLiteral("emoji"),
             .description = QStringLiteral("Pick an emoji or symbol"),
             .keys = QStringLiteral("Ctrl+Alt+E"),
             .command = QStringLiteral("page.emoji")},
            {.id = QStringLiteral("clipboard"),
             .description = QStringLiteral("Show the clipboard history"),
             .keys = QStringLiteral("Ctrl+Alt+V"),
             .command = QStringLiteral("page.clipboard")},
            {.id = QStringLiteral("read-text"),
             .description = QStringLiteral("Copy text from the screen"),
             .keys = QStringLiteral("Ctrl+Alt+O"),
             .command = QStringLiteral("capture.read-text")},
            {.id = QStringLiteral("dictate"),
             .description = QStringLiteral("Start or finish dictating"),
             .keys = QStringLiteral("Ctrl+Alt+M"),
             .command = QStringLiteral("palette.dictate")}};
}
// How long the second step of a shortcut is waited for, in milliseconds (INP-122).
inline int shortcutWait() {
    constexpr int kUsual = 1500;
    return QSettings().value(QStringLiteral("shortcutWait"), kUsual).toInt();
}
// Keys such as "Ctrl+Alt+S" or "Meta+W, T", or empty for none.
inline QString shortcutKeys(const BuiltInShortcut& shortcut) {
    return QSettings().value(QStringLiteral("shortcuts/") + shortcut.id, shortcut.keys).toString();
}

} // namespace daylayer::app::preferences
