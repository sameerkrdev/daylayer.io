// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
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
// Where it puts a window whose frame is `frame`, inside `area`.
[[nodiscard]] QRect placedFrame(const OwnPlace& place, const QRect& frame, const QRect& area);
// The text for a built-in command, such as "50%x100% top left" for "left"; empty for commands
// that depend on the window (WRK-052).
[[nodiscard]] QString placeOf(const QString& builtIn);

// One window of a saved arrangement.
struct LayoutWindow {
    QString app;      // A .desktop file name.
    QString argument; // What to open in it: a link, a path or program arguments.
    QString screen;   // As in OwnPlace; empty for the first.
    QRectF place;     // As parts of the screen's free area, 0 to 1.
    bool maximized = false;

    bool operator==(const LayoutWindow&) const = default;
};
// A saved arrangement of windows (WRK-053).
struct Layout {
    QString name;
    QString others; // What happens to all other windows: "minimize", "close" or nothing.
    QList<LayoutWindow> windows;

    bool operator==(const Layout&) const = default;
};
// The user's own window commands and layouts, as saved in one JSON file. ADR 0016's sessions can
// use the same window entries: unknown fields are ignored when they are read.
struct WindowBook {
    struct Command {
        QString name;
        QString place;

        bool operator==(const Command&) const = default;
    };
    QList<Command> commands;
    QList<Layout> layouts;

    bool operator==(const WindowBook&) const = default;
};
[[nodiscard]] QByteArray toJson(const WindowBook& book);
// Nothing when it is not such a file, so that a broken file is not written over.
[[nodiscard]] std::optional<WindowBook> windowBook(const QByteArray& json);

[[nodiscard]] QRectF partOf(const QRect& frame, const QRect& area);
[[nodiscard]] QRect partIn(const QRectF& part, const QRect& area);

// For each of the `wanted` apps, the place in `open` of a window of that app which no other has
// taken, or -1. Those marked in `fresh` are taken first.
[[nodiscard]] QList<int> matchWindows(const QStringList& wanted, const QStringList& open,
                                      const QList<bool>& fresh);

} // namespace daylayer::core
