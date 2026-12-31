// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/desktop_entry.h"
#include "core/palette/script_file.h"
#include "palette_item.h"

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

#include <sys/types.h>

#include <functional>

// Where the palette's items come from, apart from those in launcher.cpp, which need the palette.
namespace daylayer::app::sources {

inline QString tr(const char* text) {
    return QCoreApplication::translate("palette", text);
}

inline PaletteItem item(const QString& id, const QString& title, const QString& icon,
                        const QList<PaletteAction>& actions) {
    PaletteItem result;
    result.id = id;
    result.title = title;
    result.icon = icon;
    result.actions = actions;
    return result;
}

// Puts the text on the clipboard and closes the palette.
[[nodiscard]] PaletteAction copyAction(const QString& title, const QString& text);
// "Use in…", with the tools that take a file of this kind, or a "text"; `what` is its path or the
// text. Adds nothing when there are none.
void addUseIn(QList<PaletteAction>& actions, const QString& kind, const QString& what);

struct InstalledEntry {
    QString id; // The .desktop file's name.
    core::DesktopEntry entry;
};
// Every app's .desktop file, hidden ones too.
[[nodiscard]] QList<InstalledEntry> desktopEntries();
// Apps that open `target`, a file or a link; Enter opens it there.
[[nodiscard]] QList<PaletteItem> openWith(const QUrl& target);

// What an app's item id starts, without a file; empty if it is gone.
[[nodiscard]] QStringList appCommand(const QString& itemId);
// How to remove the app again, where that is known (Debian and Snap packages).
[[nodiscard]] QStringList uninstallCommand(const QString& itemId);

struct Apps {
    QList<PaletteItem> apps;
    QList<PaletteItem> settings; // Pages of GNOME Settings.
};
[[nodiscard]] Apps installedApps();
[[nodiscard]] QStringList appFolders();

// Lock, sleep, sound, appearance and so on, where the desktop has them.
[[nodiscard]] QList<PaletteItem> systemCommands();
// Whether the state behind a "Toggle ..." command is on, such as "Dark" or "Off"; `done` is not
// called for another command, or when it cannot be read.
void readState(const QString& id, QObject* context,
               const std::function<void(const QString& state)>& done);
// Mounted removable drives, to eject (SYS-034).
[[nodiscard]] QList<PaletteItem> drives();
// Sets the speaker's volume, 0 to 100 (SYS-030).
[[nodiscard]] QString setVolume(int percent);
// Hosts named in ~/.ssh/config.
[[nodiscard]] QList<PaletteItem> sshHosts();
// A script whose first line of output is shown beside its name (CMD-147).
struct InlineScript {
    QString path;
    QString directory;
    int every = 0; // Seconds until it runs again; 0 for only when it is chosen.
};
// What a script needs from the palette: to ask for an argument, and to show text or one line.
struct ScriptHost {
    using Next = std::function<QString(const QString&)>;
    using Choices = QList<std::pair<QString, QString>>; // Label and value.
    std::function<void(const QString& title, const QString& prompt, const Next& next,
                       const Choices& choices, bool secret)>
        ask;
    std::function<void(const QString& title, const QString& text)> show;
    std::function<void(const QString& text)> tell;
    // What an inline script printed last, and to run it now.
    std::function<QString(const InlineScript& script)> line;
    std::function<void(const InlineScript& script)> runInline;
    QObject* context = nullptr;
};
// Executable files in scriptFolders(), with Raycast's script-command comments.
[[nodiscard]] QList<PaletteItem> scripts(const ScriptHost& host);
[[nodiscard]] QString scriptFolder();
// That one and those the user added.
[[nodiscard]] QStringList scriptFolders();
// Writes a script to start from and opens it. A message, empty on success.
[[nodiscard]] QString newScript(const QString& title, core::ScriptLanguage language);
// Bookmarks of Chromium-based browsers.
[[nodiscard]] QList<PaletteItem> bookmarks();
[[nodiscard]] PaletteItem file(const QString& path, bool folder);
// The contents of a folder, for a path being typed: "~/Doc" lists ~/Documents. Hidden files are
// there when `hidden`, or when a dot is typed.
[[nodiscard]] QList<PaletteItem> filesAt(const QString& typed, bool hidden);
// A command typed after ">".
[[nodiscard]] QList<PaletteItem> terminalCommand(const QString& typed);

// The user's own running programs.
[[nodiscard]] QList<PaletteItem> processes();
// Sends a signal such as SIGTERM to one of the user's own processes, if it is still the one that
// started at `started` (core::ProcessStat).
[[nodiscard]] QString stopProcess(pid_t pid, qint64 started, int signal);
// Network ports that programs of this computer listen on.
[[nodiscard]] QList<PaletteItem> ports();
// The computer's name, memory, disk, battery, addresses and so on.
[[nodiscard]] QList<PaletteItem> systemInfo();
[[nodiscard]] QList<PaletteItem> wifiNetworks();
[[nodiscard]] QList<PaletteItem> bluetoothDevices();
// Speakers and microphones.
[[nodiscard]] QList<PaletteItem> soundDevices();
// Docker's.
[[nodiscard]] QList<PaletteItem> containers();
// The user's own systemd services.
[[nodiscard]] QList<PaletteItem> services();
// A media player: its name on the bus and its properties (MPRIS).
[[nodiscard]] PaletteItem player(const QString& service, const QVariantMap& properties);
// Media players and what they play.
[[nodiscard]] QList<PaletteItem> players();
// Folders with a Git repository, not deep in the home folder.
[[nodiscard]] QList<PaletteItem> projects();
// Files that apps opened lately, from the desktop's own list.
[[nodiscard]] QList<PaletteItem> recentFiles();
[[nodiscard]] QString recentFilesList(); // The desktop's list, a file.

} // namespace daylayer::app::sources
