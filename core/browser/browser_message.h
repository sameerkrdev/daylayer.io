// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

namespace daylayer::core {

// Messages between Daylayer and its browser extension (CMD-180, ADR 0035). What comes from the
// browser may have been written by any website: it is data, and nothing in it runs anything.
inline constexpr int kBrowserProtocol = 1; // As in extensions/browser/logic.js.
inline constexpr qsizetype kMostBrowserBytes = qsizetype{4} * 1024 * 1024; // Of one message.
inline constexpr qsizetype kMostBrowserTabs = 1000;

struct BrowserTab {
    int id = 0;
    int window = 0; // From 1.
    QString title;
    QString url;        // Empty when it is too long.
    bool front = false; // Shown in the browser's window that was used last.
    qint64 used = 0;    // When, in milliseconds since 1970; 0 when the browser does not say.

    bool operator==(const BrowserTab&) const = default;
};

struct BrowserPage {
    QString title;
    QString url;
    QString text;
    bool selection = false; // The text is what was selected.

    bool operator==(const BrowserPage&) const = default;
};

struct BrowserMessage {
    enum class Type : std::uint8_t {
        Hello, // The first one: `protocol`, `browser` (an id or empty) and `version`.
        Tabs,  // Answers a request.
        Page,  // The same, or request 0: the user pressed the extension's button.
        Done,  // Answers a request: `problem` is empty, "gone", "permission" or "unreadable".
        Pause, // The user wants `site` for a moment in focus time.
    };
    Type type = Type::Hello;
    int request = 0;
    int protocol = 0;
    QString browser{};
    QString version{};
    QList<BrowserTab> tabs{};
    BrowserPage page{};
    QString problem{};
    QString site{};
};
// Nothing for a message that is not exactly as it should be.
[[nodiscard]] std::optional<BrowserMessage> parseBrowserMessage(const QByteArray& json);

// Native messaging: each message is its length, four bytes in the computer's order, and JSON.
class BrowserFrames {
public:
    void add(const QByteArray& bytes) { m_bytes += bytes; }
    // The next whole message, if it is there.
    [[nodiscard]] std::optional<QByteArray> next();
    // A length that is not allowed came: nothing after it can be read.
    [[nodiscard]] bool isBroken() const { return m_broken; }
    [[nodiscard]] static QByteArray framed(const QJsonObject& message);

private:
    QByteArray m_bytes;
    bool m_broken = false;
};

// The sites in `lines`, one per line, as "youtube.com" or an address, without what is none: lower
// case, in the letters of the network, without "www.".
[[nodiscard]] QStringList websitesIn(const QString& lines);

// Whether `address` is on one of `sites`, as websitesIn() gives them, or on a part of one:
// "youtube.com" also stands for "m.youtube.com".
[[nodiscard]] bool isOnSite(const QString& address, const QStringList& sites);

// The message that tells which sites rest: those in `sites` with the mode "block", all others with
// "allow". `paused` ones are free for now. Without a site nothing is blocked, in both modes.
// `pause` is how many minutes a site may be opened for, 0 for never.
[[nodiscard]] QJsonObject focusMessage(const QString& mode, const QStringList& sites,
                                       const QStringList& paused, const QString& goal, int pause);

} // namespace daylayer::core
