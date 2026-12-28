// SPDX-License-Identifier: GPL-3.0-or-later
#include "browser_link.h"

#include "ai/tools/tool_server.h"
#include "instance_server.h"
#include "launch.h"
#include "preferences.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalSocket>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <memory>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr int kMostClients = 8;
constexpr auto kHelloTime = 5s;
constexpr auto kAnswerTime = 4s;

QString socketPath() {
    const QString dir = InstanceServer::runtimeDir();
    return dir.isEmpty() ? QString() : dir + u"/browser.sock"_s;
}

bool anyFolder(const QStringList& folders) {
    return std::ranges::any_of(folders,
                               [](const QString& folder) { return QFileInfo(folder).isDir(); });
}

QString programIn(const QString& manifest) {
    QFile file(manifest);
    return file.open(QIODevice::ReadOnly) ? core::hostProgram(file.readAll()) : QString();
}

// What the browser is to start: this program. An AppImage is mounted elsewhere each time.
QString ownProgram() {
    const QString image = qEnvironmentVariable("APPIMAGE");
    return image.isEmpty() ? QCoreApplication::applicationFilePath() : image;
}

// The settings may name websites that no AI may read.
bool isPrivate(const QString& address) {
    return core::isOnSite(address, core::websitesIn(preferences::browserPrivateSites()));
}

QString privateText() {
    return BrowserLink::tr("This website is on your list of those that the AI may not read, in "
                           "Settings, Browser.");
}

} // namespace

BrowserLink::BrowserLink(QObject* parent) : QObject(parent) {
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, &BrowserLink::welcome);
}

void BrowserLink::start() {
    m_started = true;
    update();
}

void BrowserLink::update() {
    if (!m_started) {
        return;
    }
    const bool wanted = preferences::extensionOn(u"browser"_s);
    if (!wanted && m_server.isListening()) {
        m_server.close();
        const QList<int> links = m_clients.keys();
        for (const int link : links) {
            drop(link); // The extension then blocks nothing.
        }
    } else if (wanted && !m_server.isListening()) {
        const QString path = socketPath();
        if (!path.isEmpty()) {
            QLocalServer::removeServer(path); // Only one Daylayer runs (InstanceServer's lock).
            if (!m_server.listen(path)) {
                qWarning() << "Could not open the socket for the browser extension.";
            }
        }
    }
    for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
        if (it->fits) {
            greet(it.key());
        }
    }
    tellFocus();
    emit changed();
}

void BrowserLink::welcome() {
    while (QLocalSocket* socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        if (!InstanceServer::peerIsCurrentUser(*socket) || m_clients.size() >= kMostClients) {
            socket->abort();
            continue;
        }
        const int link = ++m_lastLink;
        m_clients.insert(link,
                         {.socket = socket, .frames = {}, .browser = {}, .id = {}, .fits = false});
        connect(socket, &QLocalSocket::disconnected, this, [this, link] { drop(link); });
        connect(socket, &QLocalSocket::readyRead, this, [this, link] { receive(link); });
        QTimer::singleShot(kHelloTime, socket, [this, link] {
            if (m_clients.contains(link) && m_clients.value(link).browser.isEmpty()) {
                drop(link);
            }
        });
    }
}

void BrowserLink::receive(int link) {
    const auto client = m_clients.find(link);
    if (client == m_clients.end() || client->socket.isNull()) {
        return;
    }
    client->frames.add(client->socket->readAll());
    QList<QByteArray> messages;
    while (const auto message = client->frames.next()) {
        messages.append(*message);
    }
    const bool broken = client->frames.isBroken();
    for (const QByteArray& json : std::as_const(messages)) {
        const auto message = core::parseBrowserMessage(json);
        if (!message || !take(link, *message)) {
            drop(link); // Never with what was in it.
            return;
        }
        if (!m_clients.contains(link)) {
            return;
        }
    }
    if (broken) {
        drop(link);
    }
}

bool BrowserLink::take(int link, const core::BrowserMessage& message) {
    using Type = core::BrowserMessage::Type;
    Client& client = m_clients[link];
    if (client.browser.isEmpty()) {
        if (message.type != Type::Hello) {
            return false;
        }
        client.browser = tr("A browser");
        const QList<core::BrowserPlace> known = places();
        const auto place = std::ranges::find(known, message.browser, &core::BrowserPlace::id);
        if (place != known.end()) {
            client.browser = place->name;
            client.id = place->id;
        }
        client.fits = message.protocol == core::kBrowserProtocol;
        greet(link); // Also to an old one, which then says so.
        tellFocus();
        emit changed();
        return true;
    }
    if (!client.fits) {
        return true; // It has nothing to say.
    }
    switch (message.type) {
    case Type::Hello:
        return false; // Once is enough.
    case Type::Pause:
        pauseSite(message.site);
        return true;
    case Type::Page:
        if (message.request == 0) {
            if (m_asks && preferences::browserPages()) {
                if (isPrivate(message.page.url)) {
                    launch::notify(tr("Daylayer did not read this page"), privateText());
                } else {
                    emit pageGiven(message.page);
                }
            }
            return true;
        }
        break;
    case Type::Tabs:
    case Type::Done:
        break;
    }
    const auto asked = m_requests.constFind(message.request);
    if (asked != m_requests.cend() && asked->link == link) {
        answer(message.request, message);
    }
    return true; // An answer that came too late is no offence.
}

void BrowserLink::drop(int link) {
    const auto client = m_clients.find(link);
    if (client == m_clients.end()) {
        return;
    }
    const QPointer<QLocalSocket> socket = client->socket;
    m_clients.erase(client);
    if (!socket.isNull()) {
        socket->abort();
    }
    const QList<int> numbers = m_requests.keys();
    for (const int number : numbers) {
        const auto asked = m_requests.constFind(number);
        if (asked != m_requests.cend() && asked->link == link) {
            answer(number, std::nullopt);
        }
    }
    emit changed();
}

void BrowserLink::send(int link, const QJsonObject& message) {
    const QPointer<QLocalSocket> socket = m_clients.value(link).socket;
    if (!socket.isNull()) {
        socket->write(core::BrowserFrames::framed(message));
    }
}

void BrowserLink::request(int link, QJsonObject message, const Reply& reply) {
    const int number = ++m_lastRequest;
    m_requests.insert(number, {.link = link, .reply = reply});
    message.insert(u"request"_s, number);
    send(link, message);
    QTimer::singleShot(kAnswerTime, this, [this, number] { answer(number, std::nullopt); });
}

void BrowserLink::answer(int number, const std::optional<core::BrowserMessage>& message) {
    const Request asked = m_requests.take(number);
    if (asked.reply) {
        asked.reply(message);
    }
}

void BrowserLink::greet(int link) {
    send(link, {{u"type"_s, u"welcome"_s},
                {u"protocol"_s, core::kBrowserProtocol},
                {u"asks"_s, m_asks && preferences::browserPages()}});
}

void BrowserLink::test() {
    if (!isLinked()) {
        emit tested(false, hasOld() ? tr("The extension in the browser does not fit this "
                                         "Daylayer. Load it again.")
                                    : tr("No browser is connected. Is one open, with the "
                                         "extension loaded?"));
        return;
    }
    tabs(true, [this](const QList<Tab>& front) {
        if (front.isEmpty()) {
            emit tested(false, tr("The browser did not answer, or no tab is open in it."));
        } else {
            emit tested(true, tr("%1 answered.").arg(front.constFirst().browser));
        }
    });
}

bool BrowserLink::isLinked() const {
    return std::ranges::any_of(m_clients, &Client::fits);
}

QString BrowserLink::help() {
    return tr("No browser is connected. See Settings, Browser.");
}

QString BrowserLink::nameOf(const QString& desktopId) {
    const QList<core::BrowserPlace> all = places();
    const auto place = std::ranges::find_if(
        all, [&desktopId](const core::BrowserPlace& one) { return one.apps.contains(desktopId); });
    return place == all.end() ? QString() : place->name;
}

void BrowserLink::tabs(bool front, const std::function<void(const QList<Tab>&)>& done) {
    struct Gathered {
        QList<Tab> tabs;
        int waiting = 1; // One for this function, until all are asked.
    };
    const auto gathered = std::make_shared<Gathered>();
    const auto finish = [gathered, done] {
        if (--gathered->waiting == 0) {
            std::ranges::stable_sort(gathered->tabs, std::ranges::greater(),
                                     [](const Tab& one) { return one.tab.used; });
            done(gathered->tabs);
        }
    };
    if (preferences::browserTabs() || front) {
        const QList<int> links = m_clients.keys();
        for (const int link : links) {
            const Client client = m_clients.value(link);
            if (!client.fits) {
                continue;
            }
            ++gathered->waiting;
            request(link, {{u"type"_s, u"tabs"_s}, {u"front"_s, front}},
                    [gathered, finish, link,
                     name = client.browser](const std::optional<core::BrowserMessage>& message) {
                        if (message) {
                            for (const core::BrowserTab& tab : message->tabs) {
                                gathered->tabs.append({.tab = tab, .link = link, .browser = name});
                            }
                        }
                        finish();
                    });
        }
    }
    finish();
}

QString BrowserLink::problemText(const std::optional<core::BrowserMessage>& message) {
    if (!message) {
        return tr("The browser did not answer.");
    }
    if (message->problem == u"permission") {
        return tr("Press Daylayer's button in the browser and allow it for the palette, or ask "
                  "about the page from there.");
    }
    if (message->problem == u"unreadable") {
        return tr("The browser does not let this page be read.");
    }
    return message->problem.isEmpty() ? QString() : tr("The tab is gone.");
}

void BrowserLink::act(const Tab& tab, const QString& what,
                      const std::function<void(const QString&)>& done) {
    request(
        tab.link, {{u"type"_s, what}, {u"tab"_s, tab.tab.id}},
        [done](const std::optional<core::BrowserMessage>& message) { done(problemText(message)); });
}

void BrowserLink::read(const Tab& tab, const PageDone& done) {
    if (!preferences::browserPages()) {
        done({}, tr("Pages for the AI are off in Settings, Browser."));
        return;
    }
    if (isPrivate(tab.tab.url)) {
        done({}, privateText()); // Without asking the browser for its text.
        return;
    }
    request(tab.link, {{u"type"_s, u"read"_s}, {u"tab"_s, tab.tab.id}},
            [done](const std::optional<core::BrowserMessage>& message) {
                const core::BrowserPage page = message ? message->page : core::BrowserPage();
                // The tab may have gone to another address meanwhile.
                if (isPrivate(page.url)) {
                    done({}, privateText());
                    return;
                }
                QString problem = problemText(message);
                if (problem.isEmpty() && page.text.trimmed().isEmpty()) {
                    problem = tr("This page has no text that can be read.");
                }
                done(page, problem);
            });
}

void BrowserLink::readFront(const PageDone& done) {
    if (!isLinked()) {
        done({}, help());
        return;
    }
    tabs(true, [this, done](const QList<Tab>& front) {
        if (front.isEmpty()) {
            done({}, tr("No page is open in the browser."));
        } else {
            read(front.first(), done);
        }
    });
}

void BrowserLink::setFocus(bool working, const QString& goal) {
    if (working != m_working) {
        m_paused.clear();
    }
    m_working = working;
    m_goal = goal;
    tellFocus();
}

void BrowserLink::setAsks(bool asks) {
    if (asks != m_asks) {
        m_asks = asks;
        update();
    }
}

void BrowserLink::tellFocus() {
    const QJsonObject message =
        core::focusMessage(m_working ? preferences::browserSiteMode() : u"off"_s,
                           core::websitesIn(preferences::browserSites()), m_paused, m_goal,
                           preferences::focusSnoozeMinutes());
    const QList<int> links = m_clients.keys();
    for (const int link : links) {
        Client& client = m_clients[link];
        if (client.fits && client.told != message) {
            client.told = message;
            send(link, message);
        }
    }
}

// The block page waited some seconds before it asked; here only the time is kept.
void BrowserLink::pauseSite(const QString& site) {
    const int minutes = preferences::focusSnoozeMinutes();
    if (!m_working || minutes <= 0 || m_paused.contains(site)) {
        return;
    }
    m_paused.append(site);
    tellFocus();
    QTimer::singleShot(std::chrono::minutes(minutes), this, [this, site] {
        m_paused.removeAll(site);
        tellFocus();
    });
}

QList<core::BrowserPlace> BrowserLink::places() {
    return core::browserPlaces(
        QDir::homePath(), QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
}

QVariantList BrowserLink::browsers() const {
    QVariantList result;
    const QList<core::BrowserPlace> all = places();
    for (const core::BrowserPlace& place : all) {
        const bool installed = anyFolder(place.profiles);
        const bool confined = !installed && anyFolder(place.confined);
        const bool linked = std::ranges::any_of(m_clients, [&place](const Client& client) {
            return client.fits && client.id == place.id;
        });
        const QString program = programIn(place.manifest());
        if (installed || confined || linked || !program.isEmpty()) {
            result.append(QVariantMap{{u"id"_s, place.id},
                                      {u"name"_s, place.name},
                                      {u"path"_s, place.manifest()},
                                      {u"allowed"_s, program == ownProgram()},
                                      {u"confined"_s, confined},
                                      {u"linked"_s, linked}});
        }
    }
    return result;
}

bool BrowserLink::hasOld() const {
    return std::ranges::any_of(
        m_clients, [](const Client& client) { return !client.fits && !client.browser.isEmpty(); });
}

QString BrowserLink::folder() {
    QString installed = QStringLiteral(DAYLAYER_BROWSER_DIR);
    if (QFileInfo::exists(installed + u"/manifest.json"_s)) {
        return installed;
    }
    return QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"daylayer/browser"_s,
                                  QStandardPaths::LocateDirectory);
}

QString BrowserLink::allow(const QString& id) {
    const QList<core::BrowserPlace> all = places();
    const auto place = std::ranges::find(all, id, &core::BrowserPlace::id);
    if (place == all.end()) {
        return tr("Daylayer does not know this browser.");
    }
    const QString path = place->manifest();
    QSaveFile file(path);
    if (!QDir().mkpath(place->hosts) || !file.open(QIODevice::WriteOnly) ||
        file.write(core::hostManifest(place->firefox, ownProgram())) < 0 || !file.commit()) {
        return tr("Could not write %1.").arg(path);
    }
    emit changed();
    return {};
}

QString BrowserLink::forbid(const QString& id) {
    const QList<core::BrowserPlace> all = places();
    const auto place = std::ranges::find(all, id, &core::BrowserPlace::id);
    if (place == all.end()) {
        return {};
    }
    if (QFile file(place->manifest()); file.exists() && !file.remove()) {
        return tr("Could not remove %1.").arg(file.fileName());
    }
    // A browser that started Daylayer before stays linked otherwise.
    const QList<int> links = m_clients.keys();
    for (const int link : links) {
        if (m_clients.value(link).id == id) {
            drop(link);
        }
    }
    emit changed();
    return {};
}

void BrowserLink::openFolder() {
    const QString problem = launch::open(QUrl::fromLocalFile(folder()));
    if (!problem.isEmpty()) {
        qWarning().noquote() << problem;
    }
}

void BrowserLink::copy(const QString& text) {
    launch::copy(text);
}

int runBrowserHost() {
    // Nobody reads this but a developer who starts it by hand.
    return passStandardIo(socketPath(), u"Daylayer does not run, or its Browser feature is off."_s);
}

} // namespace daylayer::app
