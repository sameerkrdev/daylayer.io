// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "companion.h"
#include "core/window/layout.h"
#include "palette_item.h"
#include "tool_host.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <memory>

namespace daylayer::app {

// The user's own window commands (WRK-050 to WRK-052), workspaces (WRK-053 to WRK-056, WRK-077 to
// WRK-079, WRK-087), the other windows of an app (WRK-057) and key presets (WRK-058). Placing
// windows needs the companion. It also holds the file that the layouts of tiling.h are in.
class WindowTools : public QObject {
    Q_OBJECT

public:
    explicit WindowTools(ToolHost host);

    // For the "Window" group, together with the companion's own, which get "Make my own from
    // this" where that is possible.
    [[nodiscard]] QList<PaletteItem> commands(QList<PaletteItem> builtIn);

    [[nodiscard]] const core::WindowBook& book() const { return m_book; }
    // Changes the book and saves it; a message when it could not.
    QString changeBook(const std::function<void(core::WindowBook&)>& change);
    [[nodiscard]] QList<PaletteItem> workspaceRows();
    // These give a message, empty when there is nothing to say.
    QString openWorkspace(const QString& name);
    QString runWorkspace(const core::Workspace& workspace);
    QString saveArrangement();
    // Saves what is open now into a workspace that is there, for the screens there are now.
    QString updateWorkspace(const QString& name);
    // The app windows on the desktop shown now, or on all of them.
    [[nodiscard]] static QList<core::WorkspaceWindow>
    openWindows(const QList<Companion::Window>& windows, const QList<Companion::Screen>& screens,
                bool allDesktops);
    // Daylayer's own keys for all of this (WRK-005).
    [[nodiscard]] bool hasDefaultKeys() const;
    QString setDefaultKeys(bool on);
    // Forgets the keys of all built-in window commands; Daylayer's own come back if they were on.
    QString resetKeys();

signals:
    void changed();

private:
    // A workspace being opened: apps start, their windows come, then they are placed.
    struct Run {
        core::Workspace layout;
        QSet<uint> before;     // Windows that were open at first.
        QHash<int, uint> done; // Window ids by the place in layout.windows; 0 for none.
        QSet<int> elsewhere;   // Those that are not where they should be.
        QSet<int> large;       // Those whose app does not get smaller.
        bool panel = false;    // GNOME shows how it is getting on.
        QStringList missing;   // Names of apps that are not installed.
        QElapsedTimer since;
        int checks = 0; // Looks at the finished workspace.
    };
    using Screens = QList<Companion::Screen>;
    using Windows = QList<Companion::Window>;

    [[nodiscard]] static QString path();
    void load();
    // Saves and tells changed(); a message when it could not.
    QString save();
    [[nodiscard]] QString nameProblem(const QString& name, const QString& old) const;

    [[nodiscard]] PaletteItem ownCommand(const core::WindowBook::Command& command);
    void editCommand(const QString& old, const core::WindowBook::Command& start);
    QString runCommand(const QString& name, const core::OwnPlace& place);
    [[nodiscard]] PaletteItem layoutItem(const core::Workspace& saved);
    void editLayout(const QString& name);
    [[nodiscard]] QList<PaletteItem> layoutRows(const QString& name);
    [[nodiscard]] PaletteItem windowRow(const QString& name, int index);
    [[nodiscard]] QList<PaletteItem> appRows(const QString& name);
    [[nodiscard]] core::Workspace* layout(const QString& name);
    QString changeWindow(const QString& name, int index,
                         const std::function<void(core::WorkspaceWindow&)>& change);
    void nameLayout(const QString& title, const core::Workspace& start);

    void startApps(const Windows& windows);
    void look();
    // The windows that did not come count as missing.
    void giveUp();
    void assign(const Windows& windows, const Screens& screens);
    void place(const core::WorkspaceWindow& wanted, const Companion::Window& window,
               const Screens& screens) const;
    // Puts back those that moved by themselves meanwhile, and notes which are still elsewhere.
    void sortDesktops();
    void check(const Windows& windows, const Screens& screens);
    void finish(const Windows& windows);
    // For Companion::show().
    [[nodiscard]] QJsonObject progress(bool finished) const;
    void showProgress(bool finished);

    [[nodiscard]] QString cycle(int step) const;
    [[nodiscard]] QString restartFront() const;
    [[nodiscard]] QList<PaletteItem> presetRows();
    [[nodiscard]] QList<PaletteItem> presetKeys(int preset);
    QString setPreset(int preset);
    [[nodiscard]] QString removePreset(int preset) const;
    // The other command that has these keys; empty for none.
    [[nodiscard]] QString ownerOf(const QString& keys, const QString& id) const;
    // By id.
    [[nodiscard]] QHash<QString, QString> windowTitles() const;

    ToolHost m_host;
    core::WindowBook m_book;
    bool m_broken = false; // The file is there but cannot be read; it is not written over.
    std::unique_ptr<Run> m_run;
    QTimer m_look;
};

} // namespace daylayer::app
