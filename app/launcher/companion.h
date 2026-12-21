// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "palette_item.h"

#include <QObject>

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
    // What can be done with the window used last: left half, next workspace and so on.
    [[nodiscard]] static QList<PaletteItem> commands();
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
    void copied(const QString& text);
    void copiedImage(const QByteArray& png);
    // The ids whose keys something else already has.
    void keysGrabbed(const QStringList& taken);
    void keyPressed(const QString& id, const QString& activationToken);
    // The extension did not answer grabKeys(), as an older one does not know it.
    void keysRefused();
    void typeFailed();

private slots:
    void onClipboardText(const QString& text) { emit copied(text); }
    void onClipboardImage(const QByteArray& png) { emit copiedImage(png); }
    void onKeyPressed(const QString& id, const QString& token) { emit keyPressed(id, token); }

private: // NOLINT(readability-redundant-access-specifiers)
    QList<PaletteItem> m_windows;
};

} // namespace daylayer::app
