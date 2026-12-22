// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

namespace daylayer::app {

struct PaletteAction {
    enum class After : std::uint8_t {
        Hide,    // The palette closes, unless the action left a message.
        Stay,    // The palette stays open.
        Confirm, // Like Hide, but asks once more before it runs.
        Delete,  // Like Confirm, unless the user turned that question off for deleting.
    };

    QString title;
    QString icon; // An Icon.qml name.
    // Returns a message for the user, or nothing.
    std::function<QString()> run;
    After after = After::Hide;
    // Keys that run it while its row is chosen, such as "Ctrl+Shift+D".
    QString keys{}; // NOLINT(readability-redundant-member-init)
    // The heading it is under in the list of actions; empty for what belongs to the row itself.
    QString section{}; // NOLINT(readability-redundant-member-init)
    // Actions of its own, such as the apps of "Open with" (CMD-151): they open in the list of
    // actions, and `run` is not used. Made when they are opened, and again when one runs.
    std::function<QList<PaletteAction>()> submenu{}; // NOLINT(readability-redundant-member-init)

    [[nodiscard]] bool asks() const { return after == After::Confirm || after == After::Delete; }
};

// Something to type beside the search text before a row runs (CMD-133), such as a script's
// argument.
struct PaletteField {
    QString name; // Shown while it is empty.
    // Label and value; anything may be typed when there are none.
    QList<std::pair<QString, QString>> choices{}; // NOLINT(readability-redundant-member-init)
    bool secret = false;                          // Shown as dots, and not remembered.
    bool optional = false;
};

// One row of the palette.
struct PaletteItem {
    QString id; // Stable, for favourites, aliases and ranking; empty for rows that come and go.
    QString title;
    QString subtitle;
    QString kind; // What sort of thing it is, shown on the right.
    // "icon:" and an Icon.qml name, "app:" and an icon theme name or file, "text:" and a
    // character, or "site:" and the host of a website.
    QString icon;
    QStringList keywords;
    QString section; // The heading it is under, on a page that is not being searched.
    // What a preview shows: a file or folder, or a text. Both may be empty.
    QString file;
    QString text;
    // The web page it opens, whose title and picture the preview may show (WebPictures).
    QString link{};               // NOLINT(readability-redundant-member-init)
    QList<PaletteAction> actions; // The first runs on Enter.
    // Runs it with what was typed, for a script that takes an argument; see Launcher::otherUses().
    std::function<QString(const QString& typed)> runWith;
    // What it asks for, and its first action with that: a value for each field, empty for none.
    QList<PaletteField> fields;
    std::function<QString(const QStringList& values)> runFields;
    bool fieldsStay = false; // The palette stays open after runFields().
};

// A list that takes the place of the palette's own, such as the emoji picker.
struct PalettePage {
    QString title;
    QString placeholder;
    std::function<QList<PaletteItem>(const QString& query)> items;
    // The palette filters and ranks what items({}) returned. Otherwise items() is asked anew for
    // every query.
    bool filtered = true;
    bool grid = false;   // Large icons in columns.
    bool keys = false;   // Takes a key combination, such as Ctrl+Alt+E, in place of text.
    bool secret = false; // What is typed is shown as dots.
    // Keys the page handles itself, such as "Ctrl+P": a message for the user when it took them.
    // The page is then asked for its items again.
    std::function<std::optional<QString>(const QString& keys)> onKeys{};
    // A name for PaletteModel::replacePage(), for a page whose content comes later.
    QString id{}; // NOLINT(readability-redundant-member-init)
    // Drawn over the rows by ExtensionPage.qml, while its first row has the actions; and what
    // happens there: "submit" with the values of its fields, "link" with an address. Gives a
    // message, or nothing.
    QVariantMap cover{}; // NOLINT(readability-redundant-member-init)
    std::function<QString(const QString& event, const QVariant& value)> onCover{};
};

} // namespace daylayer::app
