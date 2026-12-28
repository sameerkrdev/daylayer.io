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
    QString keys{};      // NOLINT(readability-redundant-member-init)
    bool copies = false; // Copies something of the row: Ctrl+C, or Ctrl+Shift+C for the second.
    // The heading it is under in the list of actions; empty for what belongs to the row itself.
    QString section{}; // NOLINT(readability-redundant-member-init)
    // Actions of its own, such as the apps of "Open with" (CMD-151): they open in the list of
    // actions, and `run` is not used. Made when they are opened, and again when one runs.
    std::function<QList<PaletteAction>()> submenu{}; // NOLINT(readability-redundant-member-init)

    // Asked for in the list of actions itself: "alias" or "keys" for the row's command (CMD-188).
    QString input{}; // NOLINT(readability-redundant-member-init)
    // Or "text": something to type, with what it is for and what is there now; `take` gets it in
    // place of `run`.
    QString prompt{};                                   // NOLINT(readability-redundant-member-init)
    QString typed{};                                    // NOLINT(readability-redundant-member-init)
    std::function<QString(const QString& text)> take{}; // NOLINT(readability-redundant-member-init)
    // Runs it with what is in the row's fields, for another action than the first.
    std::function<QString(const QStringList& values)>
        runFilled{}; // NOLINT(readability-redundant-member-init)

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
    QVariantList facts{}; // NOLINT(readability-redundant-member-init): [{label, value}] beside it.
    // The web page it opens, whose title and picture the preview may show (WebPictures).
    QString link{};               // NOLINT(readability-redundant-member-init)
    QList<PaletteAction> actions; // The first runs on Enter.
    // Runs it with what was typed, for a script that takes an argument; see Launcher::otherUses().
    std::function<QString(const QString& typed)> runWith;
    // What was asked, for an answer: the first one shows as a card of two halves (CMD-189).
    QString asked{}; // NOLINT(readability-redundant-member-init)
    // What it asks for, and its first action with that: a value for each field, empty for none.
    QList<PaletteField> fields;
    std::function<QString(const QStringList& values)> runFields;
    bool fieldsStay = false; // The palette stays open after runFields().
    // Another command does its work now. It still runs by its id, such as from `daylayer run`, a
    // gesture or a favourite, but it is found only by an alias or hotkey the user gave it.
    bool old = false;
    // Tells the row apart on its page, which stays at it after an action that leaves it open.
    QString key{}; // NOLINT(readability-redundant-member-init)
    // More actions, for a long list: made when they are asked for.
    std::function<QList<PaletteAction>()> more{}; // NOLINT(readability-redundant-member-init)
    // Its preview (see preview.h) with what is in its fields, in place of the one made of `text`
    // and `file`.
    std::function<QVariantMap(const QStringList& values)>
        look{}; // NOLINT(readability-redundant-member-init)
};

// A list that takes the place of the palette's own, such as the emoji picker.
struct PalettePage {
    QString title;
    QString placeholder;
    std::function<QList<PaletteItem>(const QString& query)> items;
    // The palette filters and ranks what items({}) returned. Otherwise items() is asked anew for
    // every query.
    bool filtered = true;
    bool grid = false;    // Large icons in columns.
    bool secret = false;  // What is typed is shown as dots.
    bool preview = false; // The preview is always at the side.
    bool tiles = false;   // Small squares in columns under the sections, for emoji.
    // Keys the page handles itself, such as "Ctrl+P": a message for the user when it took them.
    // The page is then asked for its items again.
    std::function<std::optional<QString>(const QString& keys)> onKeys{};
    // A list at the right of the search to narrow the page with (CMD-190): label and value, the
    // chosen value, and what choosing one does. Ctrl+P opens it.
    QList<std::pair<QString, QString>> filters{}; // NOLINT(readability-redundant-member-init)
    std::function<QString()> filter{};            // NOLINT(readability-redundant-member-init)
    std::function<void(const QString& value)> setFilter{};
    // In place of `filters` where they depend on what is typed; asked after items().
    std::function<QList<std::pair<QString, QString>>()>
        filtersNow{};   // NOLINT(readability-redundant-member-init)
    bool paths = false; // What is typed may be a path: Tab goes into the chosen folder.
    // A name for PaletteModel::replacePage(), for a page whose content comes later.
    QString id{}; // NOLINT(readability-redundant-member-init)
    // Drawn over the rows by ExtensionPage.qml, while its first row has the actions; and what
    // happens there: "submit" with the values of its fields, "link" with an address. Gives a
    // message, or nothing.
    QVariantMap cover{}; // NOLINT(readability-redundant-member-init)
    std::function<QString(const QString& event, const QVariant& value)> onCover{};
};

} // namespace daylayer::app
