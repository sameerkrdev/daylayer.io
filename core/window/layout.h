// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "zones.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMap>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QStringList>

#include <optional>

namespace daylayer::core {

// Pixels, or a part of the screen.
struct Length {
    double value = 0;
    bool percent = false;

    bool operator==(const Length&) const = default;
};

// One of the user's own window commands (WRK-050, WRK-051), typed as "50% x 100% right",
// "800x600 center +20 -10%", "* x 100%" or "60%x60% center screen 2".
struct OwnPlace {
    std::optional<Length> width; // Nothing: as it is.
    std::optional<Length> height;
    QString anchor; // "top-left", "top", "center" and so on; empty: where it is.
    Length x;       // Moved by this much from there.
    Length y;
    QString screen; // A connector such as "HDMI-1", or a number from 1; empty: the window's own.
};
// Empty for anything it does not understand.
[[nodiscard]] std::optional<OwnPlace> parsePlace(const QString& text);
// The same from three values, each checked on its own: a size "50%x100%", a place "right" with or
// without an offset "+10 -5%", and a screen "2" or "HDMI-1". Any may be empty, not all (WRK-091).
[[nodiscard]] std::optional<OwnPlace> placeFromValues(const QString& size, const QString& place,
                                                      const QString& screen);
// Where it puts a window whose frame is `frame`, inside `area`.
[[nodiscard]] QRect placedFrame(const OwnPlace& place, const QRect& frame, const QRect& area);
// The text for a built-in command, such as "50%x100% top left" for "left"; empty for commands
// that depend on the window (WRK-052).
[[nodiscard]] QString placeOf(const QString& builtIn);

// One window of a workspace.
struct WorkspaceWindow {
    QString app;      // A .desktop file name.
    QString argument; // What to open in it: a link, a path or program arguments.
    QString screen;   // As in OwnPlace, or a monitorKeys() name; empty for the first.
    QRectF place;     // As parts of the screen's free area, 0 to 1.
    bool maximized = false;
    int desktop = 0; // GNOME's, from 1; 0 for the one shown now.

    bool operator==(const WorkspaceWindow&) const = default;
};
// The user's saved set of apps with their places (WRK-053): what the app calls a workspace. A
// layout is only places: see ZoneLayout.
struct Workspace {
    QString name;
    QString others; // What happens to all other windows: "minimize", "close" or nothing.
    QList<WorkspaceWindow> windows;
    QStringList monitors; // The screens it was saved with, by monitorKeys(); empty: not known.
    // The windows for other sets of screens (WRK-078).
    struct Variant {
        QStringList monitors;
        QList<WorkspaceWindow> windows;

        bool operator==(const Variant&) const = default;
    };
    QList<Variant> variants;

    bool operator==(const Workspace&) const = default;
};
// The windows of `workspace` for these screens, in any order: the variant saved with them, or
// those it was first saved with.
[[nodiscard]] QList<WorkspaceWindow> windowsFor(const Workspace& workspace,
                                                const QStringList& monitors);

// The user's own window commands, workspaces and layouts, as saved in one JSON file; the last
// session is a file of the same kind. Unknown fields are ignored when they are read.
struct WindowBook {
    struct Command {
        QString name;
        QString place;

        bool operator==(const Command&) const = default;
    };
    QList<Command> commands;
    QList<Workspace> workspaces;
    QList<ZoneLayout> layouts;
    QHash<QString, QString> screenLayouts; // The id of a layout by monitorKeys() name.
    // The same for GNOME's desktops of a screen, from 0 (WRK-104). They win over the screen's.
    // shortcut: by number, so closing a desktop moves them; use an id if GNOME ever has one.
    QHash<QString, QMap<int, QString>> deskLayouts;

    bool operator==(const WindowBook&) const = default;
};
[[nodiscard]] QByteArray toJson(const WindowBook& book);
// Nothing when it is not such a file, so that a broken file is not written over.
[[nodiscard]] std::optional<WindowBook> windowBook(const QByteArray& json);
// The id of the layout for desktop `desktop` of a screen; empty when none was chosen.
[[nodiscard]] QString layoutFor(const WindowBook& book, const QString& screen, int desktop,
                                bool perDesktop);

// Layouts as a file to give to others (WRK-106): names and places, nothing about this computer.
[[nodiscard]] QByteArray layoutsToJson(const QList<ZoneLayout>& layouts);
// What of such a file can be used, without ids; it may come from anyone.
[[nodiscard]] QList<ZoneLayout> layoutsFromJson(const QByteArray& json);

[[nodiscard]] QRectF partOf(const QRect& frame, const QRect& area);
[[nodiscard]] QRect partIn(const QRectF& part, const QRect& area);

// For each of the `wanted` apps, the place in `open` of a window of that app which no other has
// taken, or -1. Those marked in `fresh` are taken first.
[[nodiscard]] QList<int> matchWindows(const QStringList& wanted, const QStringList& open,
                                      const QList<bool>& fresh);

} // namespace daylayer::core
