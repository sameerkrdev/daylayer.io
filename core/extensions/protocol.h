// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/manifest.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

#include <cstdint>
#include <optional>
#include <utility>

// What Daylayer and an extension say to each other (ADR 0033): one JSON object a line, on the
// extension's standard input and output. What the extension says is untrusted.
namespace daylayer::core {

inline constexpr qsizetype kLongestMessage = 1'000'000;

struct ExtensionAction {
    enum class Kind : std::uint8_t { Run, Copy, Open };

    QString title;
    QString icon; // The name of one of Daylayer's icons, or empty.
    Kind kind = Kind::Run;
    QString value; // An id for the extension, the text to copy, or the address to open.
    bool confirm = false;
    QString keys; // "Ctrl+Shift+E", or empty.

    bool operator==(const ExtensionAction&) const = default;
};

struct ExtensionRow {
    QString id;
    QString title;
    QString subtitle;
    QString icon; // As iconSource() gives it.
    QStringList keywords;
    QStringList accessories; // Short texts on the right.
    QString section;
    QString preview; // Plain text for the pane at the side.
    QList<ExtensionAction> actions;
};

struct ExtensionPage {
    enum class Kind : std::uint8_t { List, Detail, Form };

    Kind kind = Kind::List;
    QString name; // The same name replaces the page that shows; another one goes on top.
    QString title;
    QString placeholder;
    // A list.
    QList<ExtensionRow> rows;
    bool grid = false;
    bool asks = false; // The extension searches: it gets what is typed.
    QString empty;     // Shown in place of no rows.
    // A detail.
    QString markdown;
    QList<std::pair<QString, QString>> facts;
    QList<ExtensionAction> actions;
    // A form.
    QList<ExtensionField> fields;
    QHash<QString, QString> problems; // By field.
    QString submit;                   // What its button says.
};

struct ExtensionMessage {
    enum class Kind : std::uint8_t {
        Page,
        Error,  // It could not do it: `text` says why.
        Toast,  // A line under the page.
        Notify, // A notification of the desktop; needs the permission.
        Card,   // For the card of a command: `title`, `text` and `icon`.
        Close,  // It is done; `text` may say what was done.
    };

    Kind kind = Kind::Toast;
    int answers = 0; // The number of the message that this answers; 0 for none.
    QString title;
    QString text;
    QString icon;
    ExtensionPage page;
};

// One line from an extension, or nothing with the problem.
[[nodiscard]] std::optional<ExtensionMessage> parseExtensionMessage(const QByteArray& line,
                                                                    QString& problem);

// What Daylayer says. Each ends with a line break.
struct ExtensionOpening {
    QString command;
    QHash<QString, QString> arguments;
    QHash<QString, QString> preferences;
    QString language; // "en-GB".
    bool dark = false;
    bool card = false; // For its card; nothing shows a page.
};
[[nodiscard]] QByteArray openMessage(int number, const ExtensionOpening& opening);
[[nodiscard]] QByteArray queryMessage(int number, const QString& page, const QString& text);
[[nodiscard]] QByteArray actionMessage(int number, const QString& page, const QString& action,
                                       const QString& item);
[[nodiscard]] QByteArray submitMessage(int number, const QString& page,
                                       const QHash<QString, QString>& values);
// It has some time to end by itself.
[[nodiscard]] QByteArray quitMessage();

// How much an extension says in a while. One that says too much is stopped.
class FloodGuard {
public:
    static constexpr qint64 kWindowMs = 10'000;
    static constexpr int kMostMessages = 200;
    static constexpr qint64 kMostBytes = 16'000'000;

    // Counts what came at `now`, in milliseconds. False when it was too much.
    [[nodiscard]] bool take(qint64 now, int messages, qint64 bytes);

private:
    qint64 m_since = 0;
    int m_messages = 0;
    qint64 m_bytes = 0;
};

} // namespace daylayer::core
