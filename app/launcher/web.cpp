// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"

#include "launch.h"
#include "preferences.h"
#include "sources.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

namespace daylayer::app::web {

using namespace Qt::StringLiterals;

namespace {

using sources::tr;

const QString kLinkType = u"x-scheme-handler/https"_s;

const QString kGoogle = u"https://www.google.com/search?q={query}"_s;
const QString kBing = u"https://www.bing.com/search?q={query}"_s;
const QString kBrave = u"https://search.brave.com/search?q={query}"_s;
const QString kDuckDuckGo = u"https://duckduckgo.com/?q={query}"_s;

// A browser built on Chromium: where it keeps its settings, in ~/.config, and the search engine
// it comes with.
struct Chromium {
    QString idPart;
    QString folder;
    QString engine;
};

const QList<Chromium>& chromiums() {
    static const QList<Chromium> list{
        {.idPart = u"brave"_s, .folder = u"BraveSoftware/Brave-Browser"_s, .engine = kBrave},
        {.idPart = u"edge"_s, .folder = u"microsoft-edge"_s, .engine = kBing},
        {.idPart = u"chromium"_s, .folder = u"chromium"_s, .engine = kGoogle},
        {.idPart = u"chrome"_s, .folder = u"google-chrome"_s, .engine = kGoogle},
        {.idPart = u"vivaldi"_s, .folder = u"vivaldi"_s, .engine = kDuckDuckGo},
        {.idPart = u"opera"_s, .folder = u"opera"_s, .engine = kGoogle}};
    return list;
}

QJsonObject jsonIn(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object()
                                          : QJsonObject();
}

// The search engine the user chose in a Chromium browser. Reads nothing else from its settings.
QString engineOf(const Chromium& browser) {
    const QString folder = QDir::homePath() + u"/.config/"_s + browser.folder;
    QString profile = jsonIn(folder + u"/Local State"_s)
                          .value(u"profile"_s)
                          .toObject()
                          .value(u"last_used"_s)
                          .toString();
    if (profile.isEmpty() || profile.contains(u'/')) {
        profile = u"Default"_s;
    }
    QString engine = jsonIn(folder + u'/' + profile + u"/Preferences"_s)
                         .value(u"default_search_provider_data"_s)
                         .toObject()
                         .value(u"template_url_data"_s)
                         .toObject()
                         .value(u"url"_s)
                         .toString();
    engine.replace(u"{searchTerms}"_s, u"{query}"_s);
    const bool usable =
        engine.startsWith(u"https://") && engine.contains(u"{query}") && engine.count(u'{') == 1;
    return usable ? engine : browser.engine;
}

QString defaultBrowser() {
    bool ok = false;
    const QString id = launch::output({u"xdg-mime"_s, u"query"_s, u"default"_s, kLinkType}, ok);
    return ok ? id : QString();
}

core::DesktopEntry entryOf(const QString& id) {
    const QList<sources::InstalledEntry> all = sources::desktopEntries();
    for (const sources::InstalledEntry& candidate : all) {
        if (candidate.id == id) {
            return candidate.entry;
        }
    }
    return {};
}

bool isFirefox(const QString& id) {
    static const QRegularExpression pattern(u"firefox|librewolf|zen|floorp|waterfox"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    return id.contains(pattern);
}

const QString kWithin = u"site:"_s; // Search engines look only there.

QString chosenEngine() {
    static const QHash<QString, QString> engines{{u"google"_s, kGoogle},
                                                 {u"bing"_s, kBing},
                                                 {u"brave"_s, kBrave},
                                                 {u"duckduckgo"_s, kDuckDuckGo}};
    return engines.value(preferences::paletteSearch()); // Empty for "browser".
}

// Whether `host` ends as most web addresses do, so that "notes.md" is not taken for one.
bool hasCommonEnding(const QString& host) {
    static const QSet<QString> endings{u"ai"_s, u"app"_s,  u"au"_s,  u"ca"_s, u"co"_s, u"com"_s,
                                       u"de"_s, u"dev"_s,  u"edu"_s, u"eu"_s, u"fr"_s, u"gov"_s,
                                       u"in"_s, u"info"_s, u"io"_s,  u"jp"_s, u"me"_s, u"net"_s,
                                       u"nl"_s, u"org"_s,  u"tv"_s,  u"uk"_s, u"us"_s};
    return host == u"localhost" || endings.contains(host.section(u'.', -1));
}

} // namespace

QList<Browser> browsers() {
    QList<Browser> result;
    QSet<QString> names; // Some browsers install themselves twice.
    const QList<sources::InstalledEntry> all = sources::desktopEntries();
    for (const sources::InstalledEntry& candidate : all) {
        const core::DesktopEntry& entry = candidate.entry;
        if (entry.categories.contains(u"WebBrowser"_s) && entry.mimeTypes.contains(kLinkType) &&
            !names.contains(entry.name)) {
            names.insert(entry.name);
            result.append({.id = candidate.id, .name = entry.name});
        }
    }
    return result;
}

// shortcut: a browser other than the desktop's own gets no activation token, so one that is
// already running may say it is ready instead of coming to the front (see launch::start).
QString open(const QUrl& url) {
    const core::DesktopEntry entry = entryOf(preferences::paletteBrowser());
    if (!entry.exec.isEmpty()) {
        return launch::start(core::execArguments(entry, entry.exec, url));
    }
    return QDesktopServices::openUrl(url) ? QString() : tr("Could not open it.");
}

QString search(const QString& text) {
    if (const QString engine = chosenEngine(); !engine.isEmpty()) {
        return open(filledIn(engine, text));
    }
    QString id = preferences::paletteBrowser();
    if (id.isEmpty()) {
        id = defaultBrowser();
    }
    if (isFirefox(id)) {
        const core::DesktopEntry entry = entryOf(id);
        const QStringList command = core::execArguments(entry, entry.exec);
        if (!command.isEmpty()) {
            return launch::start(command + QStringList{u"--search"_s, text});
        }
    }
    for (const Chromium& browser : chromiums()) {
        if (id.contains(browser.idPart, Qt::CaseInsensitive)) {
            return open(filledIn(engineOf(browser), text));
        }
    }
    return open(filledIn(kDuckDuckGo, text));
}

QUrl filledIn(QString link, const QString& query) {
    link.replace(u"{query}"_s, QString::fromLatin1(QUrl::toPercentEncoding(query)));
    return {link, QUrl::StrictMode};
}

QUrl address(const QString& text) {
    static const QRegularExpression pattern(
        u"^(https?://\\S+|(?:[a-z0-9-]+\\.)+[a-z]{2,}(?::\\d+)?(?:/\\S*)?|localhost(?::\\d+)?(?:/\\S*)?)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    if (!pattern.match(text).hasMatch()) {
        return {};
    }
    if (text.contains(u"://")) {
        return {text, QUrl::StrictMode};
    }
    const QString scheme = text.startsWith(u"localhost") ? u"http://"_s : u"https://"_s;
    const QUrl url(scheme + text, QUrl::StrictMode);
    return hasCommonEnding(url.host()) ? url : QUrl();
}

QList<PaletteItem> searchItems(const QString& query) {
    const QString text = query.trimmed();
    if (text.isEmpty()) {
        return {};
    }
    return {sources::item(
        {}, tr("Search the web for “%1”").arg(text), u"icon:search"_s,
        {{.title = tr("Search"), .icon = u"search"_s, .run = [text] { return search(text); }}})};
}

const QList<Site>& sites() {
    static const QList<Site> list = [] {
        QList<Site> result;
        QFile file(u":/daylayer/sites.tsv"_s);
        if (file.open(QIODevice::ReadOnly)) {
            const QStringList lines =
                QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
            for (const QString& line : lines) {
                const QStringList fields = line.split(u'\t');
                if (fields.size() == 3) {
                    result.append(
                        {.key = fields.at(0), .name = fields.at(1), .link = fields.at(2)});
                }
            }
        }
        return result;
    }();
    return list;
}

QList<Site> ownSites(const core::PaletteStore& store) {
    QList<Site> result;
    for (const core::PaletteStore::Entry& site : store.sites()) {
        const QString host = site.value.startsWith(kWithin) ? site.value.sliced(kWithin.size())
                                                            : QUrl(site.value).host();
        result.append({.key = site.name, .name = host, .link = site.value});
    }
    return result;
}

QString addSite(core::PaletteStore& store, const QString& key, const QString& address,
                QueryKind kind, const QString& parameter) {
    QString name = key.trimmed().toLower();
    if (name.startsWith(u'!')) {
        name.removeFirst();
    }
    static const QRegularExpression letters(u"^[^\\s!]{1,20}$"_s);
    if (!letters.match(name).hasMatch()) {
        return tr("Use a short name without spaces, such as yt.");
    }
    const QString link = siteLink(address, kind, parameter);
    if (link.isEmpty()) {
        return tr("That address does not work. An example: https://example.com/search?q={query}");
    }
    store.addSite({.name = name, .value = link});
    return {};
}

QString searchSite(const Site& site, const QString& query) {
    if (site.link.startsWith(kWithin)) {
        return search(site.link + u' ' + query);
    }
    return open(filledIn(site.link, query));
}

QString siteLink(const QString& typed, QueryKind kind, const QString& parameter) {
    QString text = typed.trimmed();
    if (!text.contains(u"://")) {
        text.prepend(u"https://");
    }
    // {query} would not pass as part of an address.
    const QUrl url(QString(text).replace(u"{query}"_s, u"query"_s), QUrl::StrictMode);
    if (!url.isValid() || !url.host().contains(u'.') ||
        (url.scheme() != u"https" && url.scheme() != u"http")) {
        return {};
    }
    if (text.contains(u"{query}")) {
        return text;
    }
    while (text.endsWith(u'/')) {
        text.chop(1);
    }
    static const QRegularExpression word(u"^[A-Za-z0-9_.\\[\\]-]+$"_s);
    switch (kind) {
    case QueryKind::Parameter:
        if (!word.match(parameter).hasMatch()) {
            return {};
        }
        return text + (url.hasQuery() ? u'&' : u'?') + parameter + u"={query}"_s;
    case QueryKind::Path:
        return text + u"/{query}"_s;
    case QueryKind::Within:
        return kWithin + url.host();
    }
    return {};
}

} // namespace daylayer::app::web
