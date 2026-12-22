// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/browser/browser_setup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// Chromium's name for the extension.
QString chromiumOrigin() {
    return u"chrome-extension://"_s + kChromiumExtension + u'/';
}

} // namespace

QList<BrowserPlace> browserPlaces(const QString& home, const QString& config) {
    const auto chromium = [&home, &config](const QString& id, const QString& name,
                                           const QString& folder, const QStringList& confined,
                                           const QStringList& apps) {
        BrowserPlace place{.id = id,
                           .name = name,
                           .firefox = false,
                           .profiles = {config + u'/' + folder},
                           .confined = {},
                           .hosts = config + u'/' + folder + u"/NativeMessagingHosts"_s,
                           .apps = apps};
        for (const QString& one : confined) {
            place.confined.append(home + u'/' + one);
        }
        return place;
    };
    return {
        chromium(u"chrome"_s, u"Google Chrome"_s, u"google-chrome"_s,
                 {u".var/app/com.google.Chrome"_s}, {u"google-chrome.desktop"_s}),
        chromium(u"chromium"_s, u"Chromium"_s, u"chromium"_s,
                 {u"snap/chromium"_s, u".var/app/org.chromium.Chromium"_s},
                 {u"chromium.desktop"_s, u"chromium-browser.desktop"_s,
                  u"chromium_chromium.desktop"_s, u"org.chromium.Chromium.desktop"_s}),
        chromium(u"edge"_s, u"Microsoft Edge"_s, u"microsoft-edge"_s,
                 {u".var/app/com.microsoft.Edge"_s}, {u"microsoft-edge.desktop"_s}),
        chromium(u"brave"_s, u"Brave"_s, u"BraveSoftware/Brave-Browser"_s,
                 {u"snap/brave"_s, u".var/app/com.brave.Browser"_s},
                 {u"brave-browser.desktop"_s, u"brave_brave.desktop"_s}),
        chromium(u"vivaldi"_s, u"Vivaldi"_s, u"vivaldi"_s, {u".var/app/com.vivaldi.Vivaldi"_s},
                 {u"vivaldi-stable.desktop"_s}),
        // Since version 147 its profiles may be in the folder for settings, but these files are
        // still looked for in ~/.mozilla.
        {.id = u"firefox"_s,
         .name = u"Firefox"_s,
         .firefox = true,
         .profiles = {home + u"/.mozilla/firefox"_s, config + u"/mozilla/firefox"_s},
         .confined = {home + u"/snap/firefox"_s, home + u"/.var/app/org.mozilla.firefox"_s},
         .hosts = home + u"/.mozilla/native-messaging-hosts"_s,
         .apps = {u"firefox.desktop"_s, u"firefox_firefox.desktop"_s,
                  u"org.mozilla.firefox.desktop"_s}},
    };
}

QByteArray hostManifest(bool firefox, const QString& program) {
    QJsonObject manifest{{u"name"_s, QString(kBrowserHost)},
                         {u"description"_s, u"Links the browser with Daylayer"_s},
                         {u"path"_s, program},
                         {u"type"_s, u"stdio"_s}};
    if (firefox) {
        manifest.insert(u"allowed_extensions"_s, QJsonArray{QString(kFirefoxExtension)});
    } else {
        manifest.insert(u"allowed_origins"_s, QJsonArray{chromiumOrigin()});
    }
    return QJsonDocument(manifest).toJson();
}

QString hostProgram(const QByteArray& manifest) {
    return QJsonDocument::fromJson(manifest).object().value("path"_L1).toString();
}

BrowserCall browserCall(const QStringList& arguments) {
    const QString first = arguments.value(0);
    if (first.startsWith("chrome-extension://"_L1)) {
        return first == chromiumOrigin() ? BrowserCall::Ours : BrowserCall::Refused;
    }
    if (first.endsWith(u'/' + QString(kBrowserHost) + u".json"_s)) {
        return arguments.value(1) == kFirefoxExtension ? BrowserCall::Ours : BrowserCall::Refused;
    }
    return BrowserCall::None;
}

} // namespace daylayer::core
