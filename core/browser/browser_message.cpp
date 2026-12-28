// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/browser/browser_message.h"

#include "core/ai/attachment.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kLength = sizeof(quint32); // Before each message.
constexpr qsizetype kMostWords = 400;          // Characters of a title or a name.
constexpr qsizetype kMostAddress = 2000;
constexpr qsizetype kMostSite = 253;
constexpr qsizetype kMostSites = 500;

// Reads the fields of a message and remembers whether one was missing or of another kind.
class Fields {
public:
    explicit Fields(QJsonObject object) : m_object(std::move(object)) {}

    QString text(QLatin1StringView name, qsizetype most) {
        const QJsonValue value = m_object.value(name);
        const QString text = value.toString();
        m_good = m_good && value.isString() && text.size() <= most;
        return text;
    }
    int number(QLatin1StringView name, int least = 0) {
        const int number = m_object.value(name).toInt(-1);
        m_good = m_good && number >= least;
        return number;
    }
    qint64 time(QLatin1StringView name) {
        const qint64 time = m_object.value(name).toInteger(-1);
        m_good = m_good && time >= 0;
        return time;
    }
    bool yes(QLatin1StringView name) {
        const QJsonValue value = m_object.value(name);
        m_good = m_good && value.isBool();
        return value.toBool();
    }
    [[nodiscard]] bool good() const { return m_good; }

private:
    QJsonObject m_object;
    bool m_good = true;
};

std::optional<QList<BrowserTab>> tabsIn(const QJsonValue& value) {
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.size() > kMostBrowserTabs) {
        return std::nullopt;
    }
    QList<BrowserTab> tabs;
    for (const QJsonValue one : list) {
        Fields fields(one.toObject());
        tabs.append({.id = fields.number("id"_L1),
                     .window = fields.number("window"_L1, 1),
                     .title = fields.text("title"_L1, kMostWords).simplified(),
                     .url = fields.text("url"_L1, kMostAddress),
                     .front = fields.yes("front"_L1),
                     .used = fields.time("used"_L1)});
        if (!fields.good()) {
            return std::nullopt;
        }
    }
    return tabs;
}

} // namespace

std::optional<BrowserMessage> parseBrowserMessage(const QByteArray& json) {
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return std::nullopt;
    }
    using Type = BrowserMessage::Type;
    const QJsonObject object = document.object();
    const QString type = object.value("type"_L1).toString();
    Fields fields(object);
    BrowserMessage message;
    if (type == "hello"_L1) {
        message.type = Type::Hello;
        message.protocol = fields.number("protocol"_L1, 1);
        message.browser = fields.text("browser"_L1, kMostWords);
        message.version = fields.text("version"_L1, kMostWords);
    } else if (type == "tabs"_L1) {
        message.type = Type::Tabs;
        message.request = fields.number("request"_L1, 1);
        const auto tabs = tabsIn(object.value("tabs"_L1));
        if (!tabs) {
            return std::nullopt;
        }
        message.tabs = *tabs;
    } else if (type == "page"_L1) {
        message.type = Type::Page;
        message.request = fields.number("request"_L1);
        message.page = {.title = fields.text("title"_L1, kMostWords).simplified(),
                        .url = fields.text("url"_L1, kMostAddress),
                        .text = fields.text("text"_L1, kMostAttachedText),
                        .selection = fields.yes("selection"_L1)};
    } else if (type == "done"_L1) {
        message.type = Type::Done;
        message.request = fields.number("request"_L1, 1);
        message.problem = fields.text("problem"_L1, kMostWords);
        constexpr std::array kProblems{""_L1, "gone"_L1, "permission"_L1, "unreadable"_L1};
        if (std::ranges::none_of(kProblems, [&message](QLatin1StringView problem) {
                return message.problem == problem;
            })) {
            return std::nullopt;
        }
    } else if (type == "pause"_L1) {
        message.type = Type::Pause;
        message.site = fields.text("site"_L1, kMostSite);
        const QStringList site = websitesIn(message.site);
        if (site.size() != 1) {
            return std::nullopt;
        }
        message.site = site.first();
    } else {
        return std::nullopt;
    }
    return fields.good() ? std::optional(message) : std::nullopt;
}

std::optional<QByteArray> BrowserFrames::next() {
    quint32 length = 0;
    if (m_broken || m_bytes.size() < kLength) {
        return std::nullopt;
    }
    std::memcpy(&length, m_bytes.constData(), sizeof(length));
    if (length == 0 || length > kMostBrowserBytes) {
        m_broken = true;
        m_bytes.clear();
        return std::nullopt;
    }
    const auto size = static_cast<qsizetype>(length);
    if (m_bytes.size() < kLength + size) {
        return std::nullopt;
    }
    QByteArray message = m_bytes.sliced(kLength, size);
    m_bytes.remove(0, kLength + size);
    return message;
}

QByteArray BrowserFrames::framed(const QJsonObject& message) {
    const QByteArray json = QJsonDocument(message).toJson(QJsonDocument::Compact);
    const auto length = static_cast<quint32>(json.size());
    QByteArray result(kLength, '\0');
    std::memcpy(result.data(), &length, sizeof(length));
    return result + json;
}

QStringList websitesIn(const QString& lines) {
    QStringList result;
    const QStringList all = lines.split(u'\n', Qt::SkipEmptyParts);
    for (const QString& line : all) {
        const QString typed = line.trimmed();
        const QUrl url(typed.contains("://"_L1) ? typed : u"http://"_s + typed, QUrl::StrictMode);
        QString site = QString::fromLatin1(QUrl::toAce(url.host())).toLower();
        if (site.startsWith("www."_L1)) {
            site = site.sliced(4);
        }
        // One word is what the user began to type, not a site; it would do nothing or too much.
        if ((site.contains(u'.') || site == "localhost"_L1) && !site.startsWith(u'.') &&
            !site.endsWith(u'.') && !site.contains(u'_') && !result.contains(site) &&
            result.size() < kMostSites) {
            result.append(site);
        }
    }
    return result;
}

bool isOnSite(const QString& address, const QStringList& sites) {
    QString host = QString::fromLatin1(QUrl::toAce(QUrl(address).host())).toLower();
    while (host.endsWith(u'.')) {
        host.chop(1); // "example.com." is the same site.
    }
    return std::ranges::any_of(
        sites, [&host](const QString& site) { return host == site || host.endsWith(u'.' + site); });
}

QJsonObject focusMessage(const QString& mode, const QStringList& sites, const QStringList& paused,
                         const QString& goal, int pause) {
    QStringList listed = sites;
    if (mode == "allow"_L1 && !sites.isEmpty()) {
        listed += paused;
        listed.removeDuplicates();
    } else {
        // Also a line that stands for the paused site, as "youtube.com" does for its parts.
        listed.removeIf([&paused](const QString& line) {
            return std::ranges::any_of(paused, [&line](const QString& site) {
                return site == line || site.endsWith(u'.' + line);
            });
        });
    }
    const bool on = !listed.isEmpty() && (mode == "allow"_L1 || mode == "block"_L1);
    return {{u"type"_s, u"focus"_s},
            {u"mode"_s, on ? mode : u"off"_s},
            {u"sites"_s, on ? QJsonArray::fromStringList(listed) : QJsonArray()},
            {u"goal"_s, on ? goal : QString()},
            {u"pause"_s, on ? pause : 0}};
}

} // namespace daylayer::core
