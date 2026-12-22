// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "palette_item.h"

#include <QHash>
#include <QObject>
#include <QRect>

#include <functional>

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
    // Asks for the list of windows; windowsChanged() follows.
    void refresh();
    // Open windows as of the last refresh(), last used first.
    [[nodiscard]] QList<PaletteItem> windows() const { return m_windows; }
    // What can be done with the window used last: left half, next workspace and so on. `ask`
    // asks for a size or place on a page of its own.
    using Ask = std::function<void(const QString& title, const QString& prompt,
                                   const std::function<QString(const QString&)>& next)>;
    [[nodiscard]] QList<PaletteItem> commands(const Ask& ask);
    // Puts window `id` (0 for the one used last) where `what` says: a name that
    // core::windowFrame() knows, "restore", or "size:1280x720" and "place:100,50".
    [[nodiscard]] QString arrange(uint id, const QString& what);
    // Quits, force-quits, hides or restarts the app of a .desktop file name (CMD-046, CMD-047).
    [[nodiscard]] static QString app(const QString& desktopId, const QString& what);
    // Quits these apps now and whenever they start, until it is called with none (SYS-036).
    static void blockApps(const QStringList& desktopIds);
    // Whether copied() reports what is copied.
    static void watchClipboard(bool on);
    // GNOME does not flash for the next screenshot.
    static void skipFlash();
    // Lets the extension take these keys in place of the ones so far (ADR 0014); keysGrabbed()
    // follows.
    void grabKeys(const QList<core::PaletteStore::Shortcut>& shortcuts);
    // Places the next Daylayer window at the text cursor of the app that had the keyboard when
    // the last shortcut was pressed, or at the pointer. Whether type() can type into that app.
    [[nodiscard]] static bool placeAtCursor();
    // Types `text` into that app through GNOME's input method (ADR 0015); typeFailed() follows
    // when it could not.
    void type(const QString& text);
    // For when the extension is not there: what it is, and how to turn it on.
    [[nodiscard]] static QList<PaletteItem> help();

signals:
    void windowsChanged();
    // `app` and `appId` are the name and desktop id of the app it was copied from, when the
    // extension says (newer ones do); otherwise empty.
    void copied(const QString& text, const QString& app, const QString& appId);
    void copiedImage(const QByteArray& png, const QString& app, const QString& appId);
    // Local files, by their paths.
    void copiedFiles(const QStringList& paths, const QString& app, const QString& appId);
    // The ids whose keys something else already has.
    void keysGrabbed(const QStringList& taken);
    void keyPressed(const QString& id, const QString& activationToken);
    // The extension did not answer grabKeys(), as an older one does not know it.
    void keysRefused();
    void typeFailed();

private slots:
    void onClipboardFrom(const QString& app, const QString& appId) {
        m_app = app;
        m_appId = appId;
    }
    void onClipboardText(const QString& text);
    void onClipboardImage(const QByteArray& png);
    void onClipboardFiles(const QString& uriList);
    void onKeyPressed(const QString& id, const QString& token) { emit keyPressed(id, token); }

private: // NOLINT(readability-redundant-access-specifiers)
    void place(const QString& what, const QString& json);
    static void moveResize(uint id, const QRect& frame, const QRect& target);

    QList<PaletteItem> m_windows;
    // Where the next copy came from: ClipboardFrom comes just before each copy.
    QString m_app;
    QString m_appId;
    // Where Daylayer last put each window, and where it was before (WRK-043). In memory only.
    struct Tiled {
        QRect before;
        QRect placed;
    };
    QHash<uint, Tiled> m_tiled;
};

} // namespace daylayer::app
