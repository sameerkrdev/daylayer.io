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

// The user's own window commands (WRK-050 to WRK-052), saved layouts (WRK-053 to WRK-056), the
// other windows of an app (WRK-057) and key presets (WRK-058). Placing windows needs the
// companion.
class WindowTools : public QObject {
    Q_OBJECT

public:
    explicit WindowTools(ToolHost host);

    // For the "Window" group, together with the companion's own, which get "Make my own from
    // this" where that is possible.
    [[nodiscard]] QList<PaletteItem> commands(QList<PaletteItem> builtIn);

signals:
    void changed();

private:
    // A layout being put on the screen: apps start, their windows come, then they are placed.
    struct Run {
        core::Layout layout;
        QSet<uint> before;     // Windows that were open at first.
        QHash<int, uint> done; // Window ids by the place in layout.windows.
        QStringList missing;   // Names of apps that are not installed.
        QElapsedTimer since;
        int checks = 0; // Looks at the finished layout.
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
    [[nodiscard]] PaletteItem layoutItem(const core::Layout& saved);
    void editLayout(const QString& name);
    [[nodiscard]] QList<PaletteItem> layoutRows(const QString& name);
    [[nodiscard]] PaletteItem windowRow(const QString& name, int index);
    [[nodiscard]] QList<PaletteItem> appRows(const QString& name);
    [[nodiscard]] core::Layout* layout(const QString& name);
    QString changeWindow(const QString& name, int index,
                         const std::function<void(core::LayoutWindow&)>& change);
    void nameLayout(const QString& title, const core::Layout& start);
    QString saveArrangement();

    QString runLayout(const core::Layout& layout);
    void startApps(const Windows& windows);
    void look();
    void assign(const Windows& windows, const Screens& screens);
    void place(const core::LayoutWindow& wanted, const Companion::Window& window,
               const Screens& screens) const;
    // Puts back those that moved by themselves meanwhile; how many are still elsewhere.
    int check(const Windows& windows, const Screens& screens);
    void finish(const Windows& windows, int elsewhere);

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
