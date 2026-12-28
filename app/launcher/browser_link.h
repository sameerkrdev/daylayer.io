// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/browser/browser_message.h"
#include "core/browser/browser_setup.h"

#include <QHash>
#include <QLocalServer>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>
#include <optional>

class QLocalSocket;

namespace daylayer::app {

// The link to Daylayer's browser extension (CMD-180, ADR 0035): a socket that exists only while
// the user has the Browser feature on. A browser with the extension starts `daylayer` as its
// native messaging host, which passes messages between the two. Tabs and pages are asked for when
// the user wants them, and are not kept here. Also what the Browser page of the settings needs.
class BrowserLink : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(BrowserBackend)
    QML_UNCREATABLE("Created in C++")
    // Those that were found: [{id, name, path, allowed, confined, linked}]. `allowed`: the file
    // that lets it start this Daylayer is at `path`. `confined`: only as a Flatpak or Snap.
    Q_PROPERTY(QVariantList browsers READ browsers NOTIFY changed)
    // The folder to load in the browser; empty when it is not installed.
    Q_PROPERTY(QString folder READ folder CONSTANT)
    // An extension of another version tries to connect.
    Q_PROPERTY(bool old READ hasOld NOTIFY changed)

public:
    explicit BrowserLink(QObject* parent = nullptr);

    // Opens and closes the socket as the settings say, from the first call on.
    void start();

    struct Tab {
        core::BrowserTab tab;
        int link = 0; // Which browser has it.
        QString browser;
    };
    [[nodiscard]] bool isLinked() const;
    // What to do when no browser is linked.
    [[nodiscard]] static QString help();
    // The browser with this .desktop file, by the name that tabs() gives; empty for other apps.
    [[nodiscard]] static QString nameOf(const QString& desktopId);
    // Asks every browser, or only for the tab in front of each. `done` gets them with the last used
    // first; none when nobody answers in time.
    void tabs(bool front, const std::function<void(const QList<Tab>&)>& done);
    // "switch" or "close"; `done` gets a problem, or nothing.
    void act(const Tab& tab, const QString& what, const std::function<void(const QString&)>& done);
    using PageDone = std::function<void(const core::BrowserPage&, const QString& problem)>;
    // The text of a page.
    void read(const Tab& tab, const PageDone& done);
    // The same for the tab in front of the browser that was used last.
    void readFront(const PageDone& done);
    // Whether focus time is on and not in a break or pause, and its goal: the sites in the
    // settings rest until it is not.
    void setFocus(bool working, const QString& goal);
    // Whether the extension's button may hand over a page: an AI can answer.
    void setAsks(bool asks);

    [[nodiscard]] QVariantList browsers() const;
    [[nodiscard]] static QString folder();
    [[nodiscard]] bool hasOld() const;
    // Lets the browser start Daylayer, or no longer, by one file in its folder. Only the user's
    // press in the settings does this. A problem, or nothing.
    Q_INVOKABLE QString allow(const QString& id);
    Q_INVOKABLE QString forbid(const QString& id);
    Q_INVOKABLE static void openFolder();
    Q_INVOKABLE static void copy(const QString& text);

    // NOLINTNEXTLINE(readability-redundant-access-specifiers): these are slots.
public slots:
    // Asks a linked browser for the tab in front, whose title is not shown; tested() follows.
    void test();
    // Reads the settings again.
    void update();

signals:
    void changed();
    void tested(bool ok, const QString& message);
    // The user pressed the extension's button on this page.
    void pageGiven(const core::BrowserPage& page);

private:
    struct Client {
        QPointer<QLocalSocket> socket;
        core::BrowserFrames frames;
        QString browser;    // Its name; empty before its first message.
        QString id;         // Empty when it is none that Daylayer knows.
        bool fits = false;  // It speaks the same protocol.
        QJsonObject told{}; // The last message about focus time.
    };
    using Reply = std::function<void(const std::optional<core::BrowserMessage>&)>;
    struct Request {
        int link = 0;
        Reply reply;
    };

    void welcome();
    void receive(int link);
    // False when the message was not expected: the link ends.
    [[nodiscard]] bool take(int link, const core::BrowserMessage& message);
    void drop(int link);
    void send(int link, const QJsonObject& message);
    // Sends `message` with a number and waits for the answer, for some seconds.
    void request(int link, QJsonObject message, const Reply& reply);
    void answer(int number, const std::optional<core::BrowserMessage>& message);
    void greet(int link);
    void tellFocus();
    void pauseSite(const QString& site);
    [[nodiscard]] static QList<core::BrowserPlace> places();
    [[nodiscard]] static QString problemText(const std::optional<core::BrowserMessage>& message);

    QLocalServer m_server;
    bool m_started = false;
    QHash<int, Client> m_clients;
    int m_lastLink = 0;
    QHash<int, Request> m_requests;
    int m_lastRequest = 0;
    bool m_working = false;
    QString m_goal;
    bool m_asks = false;
    QStringList m_paused; // Sites that may be opened for a moment in this session.
};

// `daylayer browser-host`, and what a browser starts: passes messages between it and the running
// app. Needs a QCoreApplication; returns the exit code.
int runBrowserHost();

} // namespace daylayer::app
