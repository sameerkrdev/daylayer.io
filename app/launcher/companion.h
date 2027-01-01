// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "core/window/zones.h"
#include "palette_item.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QRect>

#include <functional>

class QDBusMessage;

namespace daylayer::app {

// Windows, and every copied text, through Daylayer's optional GNOME extension (ADR 0004, ADR
// 0009). Without it, there are none, and the rest of Daylayer works as before.
class Companion : public QObject {
    Q_OBJECT

public:
    Companion();

    [[nodiscard]] static bool isRunning();
    // Whether the extension is turned on in GNOME, even while GNOME has not started it yet (at
    // login) or has stopped it for a while (on the lock screen).
    [[nodiscard]] static bool isTurnedOn();
    [[nodiscard]] static QString busName();
    // For when an answer shows that GNOME still runs the extension from before an update.
    [[nodiscard]] static QString oldExtension();
    // Asks for the list of windows; windowsChanged() follows.
    void refresh();
    // Open windows as of the last refresh(), last used first.
    [[nodiscard]] QList<PaletteItem> windows() const { return m_windows; }
    // The desktop file ids of the apps they belong to.
    [[nodiscard]] QSet<QString> openApps() const { return m_openApps; }
    // What can be done with the window used last: left half, next workspace and so on. `ask`
    // asks for a size or place on a page of its own.
    using Ask = std::function<void(const QString& title, const QString& prompt,
                                   const std::function<QString(const QString&)>& next)>;
    [[nodiscard]] QList<PaletteItem> commands(const Ask& ask);
    // Puts window `id` (0 for the one used last) where `what` says: a name that
    // core::windowFrame() knows, "restore", or "size:1280x720" and "place:100,50".
    [[nodiscard]] QString arrange(uint id, const QString& what);
    struct Window {
        uint id = 0;
        QString title;
        QString app;
        QString appId; // Empty from an extension older than 2026-12-22, as all below.
        qint64 process = 0;
        QRect frame;
        int screen = 0;
        bool here = false; // On the workspace shown now.
        bool minimized = false;
        bool maximized = false;
        bool dialog = false;  // It has another window in front, such as "Save changes?".
        bool belongs = false; // It is such a window of another one.
        int desktop = 0;      // GNOME's, from 0.
        bool above = false;
        bool everywhere = false;
    };
    struct Screen {
        QString name; // Its connector, "HDMI-1", or its number from 1.
        QRect area;   // Free of panels.
        QString key;  // As core::monitorKeys() names it; `name` from an older extension.
        QString model;
        int desktop = 0; // The one of GNOME's that is shown, from 0.
    };
    // Looks at all windows, last used first, and the screens. No screens: an older extension, or
    // none.
    using Survey = std::function<void(const QList<Window>&, const QList<Screen>&)>;
    void survey(const Survey& done);
    // One of the extension's own actions, such as "close"; 0 for the window used last.
    static QString act(uint id, const QString& what);
    // Settings and layouts for tiling inside GNOME (ADR 0028), none for an empty object. `done`
    // tells whether the extension knows how.
    void setTiling(const QJsonObject& config, const std::function<void(bool)>& done);
    // The look of the top bar, the dock and blur (ADR 0040), GNOME's own for an empty object.
    // `done` as for setTiling().
    // A mouse tool, once (ADR 0042): "find" or "next-screen".
    void mouse(const QString& what, const std::function<void(bool)>& done);
    void setLook(const QJsonObject& config, const std::function<void(bool)>& done);
    // Shows the layout "picker", the keyboard mode's "keys", the free "grid", a "layout" to try, or
    // a workspace's "progress"; `done` gets false when it could not.
    void show(const QString& what, const QJsonObject& details,
              const std::function<void(bool)>& done = {});
    // Desktops by mouse (ADR 0037) and gestures (ADR 0038), GNOME's own for an empty object;
    // `method` is "SetDesktops" or "SetGestures". `done` tells whether the extension knows how.
    void setPart(const QString& method, const QJsonObject& config,
                 const std::function<void(bool)>& done);
    QString quitApps(bool others);
    // One of act()'s for the window used last, and says so when nothing could be done.
    QString doOrSay(const QString& what);
    // Turns off another GNOME extension, which the user asked for; `done` gets whether it did.
    void turnOff(const QString& uuid, const std::function<void(bool)>& done);
    // The words about the next meeting in the top bar (NOT-081); empty for none. `done` gets false
    // when the extension is an older one.
    void setMeeting(const QString& words, const std::function<void(bool)>& done);
    // The monitor's numbers in the top bar (SYS-103); empty for none. `done` gets whether the
    // extension knows how, and whether the bar is in sight.
    // Each number has an icon: [{icon, text}]. An older extension shows `words`.
    void setNumbers(const QString& words, const QJsonArray& readings,
                    const std::function<void(bool known, bool seen)>& done);
    // What is in the top bar now, [{key, name, box}]; `known` is false for an older extension.
    void barItems(const std::function<void(bool known, const QJsonArray& items)>& done);
    // The widgets on the desktop (ADR 0039): all of them with their settings, or an empty object
    // for none. `done` gets a problem that GNOME had, empty when it went well.
    void setWidgets(const QJsonObject& config, const std::function<void(const QString&)>& done);
    // What widgets show, by their ids.
    static void widgetData(const QJsonObject& contents);
    // Brings the widgets above the windows: "edit" or "peek"; `done` gets false when it could not.
    void showWidgets(const QString& what, const std::function<void(bool)>& done);
    // To GNOME's desktop `index`, from 0; it makes more of them where it has fewer.
    static void toDesktop(uint id, int index);
    // Puts a window at `target`; "restore" takes it back.
    void moveTo(uint id, const QRect& frame, const QRect& target);
    // Whether front() reports the app in use.
    static void watchFront(bool on);
    // Whether the extension that GNOME runs now has this D-Bus method: an older one goes on until
    // the user logs out. `done` runs in `context`; false without the extension.
    static void knows(const QString& method, QObject* context,
                      const std::function<void(bool)>& done);
    // Quits, force-quits, hides or restarts the app of a .desktop file name (CMD-046, CMD-047).
    [[nodiscard]] static QString app(const QString& desktopId, const QString& what);
    // Quits these apps now and whenever they start, until it is called with none (SYS-036).
    static void blockApps(const QStringList& desktopIds);
    // Whether copied() reports what is copied.
    static void watchClipboard(bool on);
    // GNOME does not flash for the next screenshot.
    static void skipFlash();
    // Puts the frozen screen of a capture over all windows, also those that are kept above.
    static void keepCaptureAbove(bool above);
    // Ends the busy cursor of an activation token that no window will use.
    static void started(const QString& token);
    // Lets the extension take these keys in place of the ones so far (ADR 0014); keysGrabbed()
    // follows.
    void grabKeys(const QList<core::PaletteStore::Shortcut>& shortcuts);
    // While a dictation listens: Enter finishes and Escape cancels it in any app, as keyPressed()
    // "dictate-finish" and "dictate-cancel". `keys` is as preferences::dictationKeys(); empty gives
    // them back (ADR 0045).
    static void listening(const QString& keys);
    // Shows what a dictation has understood so far as unfinished text in the text box that type()
    // will type into; empty takes it away (ADR 0047). `done` gets whether it shows there.
    void dictated(const QString& text, const std::function<void(bool)>& done = {});
    // canType(), waiting for the answer for a moment.
    [[nodiscard]] static bool canTypeNow();
    // Whether paste() has a window to go to.
    [[nodiscard]] static bool canPaste();
    // Presses Ctrl+V in the window that had the keyboard when the shortcut was pressed, for what
    // was just picked and copied (ADR 0041). Nothing happens if that window does not come back.
    static void paste();
    // Copies `data`, picked from an icon in the top bar, and pastes it into the window the user is
    // in. `failed` runs when the extension did not take it.
    void pasteThis(const QString& type, const QByteArray& data,
                   const std::function<void()>& failed);
    // Types `text` into that app through GNOME's input method (ADR 0015, ADR 0022); when it could
    // not, `failed` is called, or typeFailed() follows if there is none.
    void type(const QString& text, const std::function<void()>& failed = {});
    // Keeps Daylayer's notes window over the others (NOT-050). `tooOld` runs when GNOME still
    // runs an extension that cannot; without one at all, nothing happens.
    void keepNotesAbove(const std::function<void()>& tooOld);
    // The same for the AI chat window (AI-088), or no longer when not `above`.
    void keepChatAbove(bool above, const std::function<void()>& tooOld);
    // Whether type() can type into the app used last, once the window that has the keyboard now is
    // gone (ADR 0024). `done` gets false without the extension or with an older one.
    void canType(const std::function<void(bool)>& done);
    // Reports keywordTyped() when one of `keywords` is typed in an app that is not in `apps`
    // (names or ids); no keywords end it (ADR 0023). `done` tells whether the extension knows how.
    struct Expansion {
        QStringList keywords;
        QStringList apps;
        bool afterSpace = false;  // Only once a space or a punctuation mark follows.
        bool dropEnd = false;     // What followed the keyword is left out.
        bool insideWords = false; // Also at the end of a longer word.

        bool operator==(const Expansion&) const = default;
    };
    void watchKeywords(const Expansion& expansion, const std::function<void(bool)>& done);
    // Puts `text` in place of the keyword reported last; typeFailed() follows when it could not.
    void replaceKeyword(const QString& text);
    // For when the extension is not there: what it is, and how to turn it on.
    [[nodiscard]] static QList<PaletteItem> help();
    // Turns the extension on, when the user asks for it. A message.
    static QString turnOn();

signals:
    void windowsChanged();
    // `app` and `appId` are the name and desktop id of the app it was copied from, when the
    // extension says (newer ones do); otherwise empty.
    // `html` and `rtf` are the text with its formatting, where it has some.
    void copied(const QString& text, const QString& app, const QString& appId, const QString& html,
                const QString& rtf);
    void copiedImage(const QByteArray& png, const QString& app, const QString& appId);
    // Local files, by their paths.
    void copiedFiles(const QStringList& paths, const QString& app, const QString& appId);
    // The ids whose keys something else already has.
    void keysGrabbed(const QStringList& taken);
    void keyPressed(const QString& id, const QString& activationToken);
    // The extension did not answer grabKeys(), as an older one does not know it.
    void keysRefused();
    void typeFailed();
    // The extension is there: at login, after unlocking the screen, or when it is turned on. It
    // has forgotten what it was told before.
    void came();
    // An app of blockApps() started and was asked to quit.
    void appBlocked(const QString& desktopId);
    // The app with the keyboard now, empty for none, and whether its window fills the screen.
    void front(const QString& desktopId, bool fullscreen);
    void keywordTyped(const QString& keyword);
    // While setTiling() asks for them: a window was "opened", "closed", "moved" by the user or
    // "placed" by Daylayer.
    void windowEvent(const QString& what, uint window, const QString& appId);
    void screensChanged();
    // The user chose a layout for the screen with this connector.
    void layoutPicked(const QString& connector, const QString& layout);
    // The same for one of GNOME's desktops, from 0.
    void layoutPickedOn(const QString& connector, int desktop, const QString& layout);
    // A key of the keyboard mode was pressed.
    void modeKey(const QString& id);
    // The user did something with a widget on the desktop.
    void widgetEvent(const QJsonObject& event);

private slots:
    void onWindowEvent(const QString& what, uint window, const QString& appId) {
        emit windowEvent(what, window, appId);
    }
    void onScreensChanged() { emit screensChanged(); }
    void onLayoutPicked(const QString& connector, const QString& layout) {
        emit layoutPicked(connector, layout);
    }
    void onLayoutPickedOn(const QString& connector, int desktop, const QString& layout) {
        emit layoutPickedOn(connector, desktop, layout);
    }
    void onModeKey(const QString& id) { emit modeKey(id); }
    void onWidgetEvent(const QString& json);
    void onAppBlocked(const QString& id) { emit appBlocked(id); }
    void onFront(const QString& id, bool fullscreen) { emit front(id, fullscreen); }
    void onSnippetTyped(const QString& keyword) { emit keywordTyped(keyword); }
    void onClipboardRich(const QString& html, const QString& rtf) {
        m_html = html;
        m_rtf = rtf;
    }
    void onClipboardFrom(const QString& app, const QString& appId) {
        m_app = app;
        m_appId = appId;
        m_html.clear();
        m_rtf.clear();
    }
    void onClipboardText(const QString& text);
    void onClipboardImage(const QByteArray& png);
    void onClipboardFiles(const QString& uriList);
    void onKeyPressed(const QString& id, const QString& token) { emit keyPressed(id, token); }

private: // NOLINT(readability-redundant-access-specifiers)
    void keepAbove(const QString& action, const std::function<void()>& tooOld);
    void place(const QString& what, const QString& json);
    // Calls a method that answers whether the text was typed; typeFailed() follows when not.
    void typeThrough(const QString& method, const QString& text,
                     const std::function<void()>& failed);
    static void moveResize(uint id, const QRect& frame, const QRect& target);
    void restore(uint id, const QRect& frame);
    void grabPairs(const QJsonArray& pairs, const QStringList& taken);
    // Calls a method that answers yes or no; no when it fails.
    void askYesNo(const QDBusMessage& call, const std::function<void(bool)>& done);

    QList<PaletteItem> m_windows;
    QSet<QString> m_openApps;
    int m_grabs = 0; // Counts grabKeys(): only the answer to the last one matters.
    // Where the next copy came from: ClipboardFrom comes just before each copy.
    QString m_app;
    QString m_appId;
    // The formatting of the next text: ClipboardRich comes between the two.
    QString m_html;
    QString m_rtf;
    // Where Daylayer last put each window, and where it was before (WRK-043). In memory only.
    struct Tiled {
        QRect before;
        QRect placed;
    };
    QHash<uint, Tiled> m_tiled;
};

} // namespace daylayer::app
