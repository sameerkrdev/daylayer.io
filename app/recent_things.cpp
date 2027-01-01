// SPDX-License-Identifier: GPL-3.0-or-later
#include "recent_things.h"

#include "launcher/clipboard_history.h"

#include <QFileInfo>
#include <QHash>
#include <QMimeDatabase>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <functional>

namespace daylayer::app {

using namespace Qt::StringLiterals;

QList<RecentThing> newestOfEach(QList<RecentThing> things, qsizetype most) {
    std::ranges::stable_sort(things, std::ranges::greater(), &RecentThing::when);
    // How many of its kind are newer: 0 for the newest of each.
    QHash<QString, int> seen;
    QList<std::pair<int, qsizetype>> order;
    for (qsizetype i = 0; i < things.size(); ++i) {
        order.emplaceBack(seen[things.at(i).kind]++, i);
    }
    std::ranges::sort(order);
    order.resize(std::min(order.size(), most));
    std::ranges::sort(order, {}, &std::pair<int, qsizetype>::second);
    QList<RecentThing> result;
    for (const auto& [rank, index] : std::as_const(order)) {
        result << things.at(index);
    }
    return result;
}

RecentThings& RecentThings::instance() {
    static RecentThings only;
    return only;
}

RecentThings* RecentThings::create(QQmlEngine* /*engine*/, QJSEngine* /*scripts*/) {
    QJSEngine::setObjectOwnership(&instance(), QJSEngine::CppOwnership);
    return &instance();
}

namespace {

QVariantMap mapOf(const RecentThing& thing) {
    return {{u"kind"_s, thing.kind},
            {u"path"_s, thing.path},
            {u"title"_s, thing.title},
            {u"what"_s, thing.what},
            {u"when"_s, agoText(thing.when, QDateTime::currentDateTime())},
            {u"place"_s, thing.place},
            {u"picture"_s, thing.picture},
            {u"film"_s, thing.film}};
}

} // namespace

QList<RecentThing> RecentThings::all() const {
    QList<RecentThing> things;
    for (const Source& source : m_sources) {
        things += source();
    }
    return things;
}

QVariantList RecentThings::newest(const QStringList& kinds, int most) const {
    QList<RecentThing> things = all();
    if (!kinds.isEmpty()) {
        things.removeIf([&kinds](const RecentThing& thing) { return !kinds.contains(thing.kind); });
    }
    QVariantList result;
    for (const RecentThing& thing : newestOfEach(things, most)) {
        result << mapOf(thing);
    }
    return result;
}

QList<RecentThing> RecentThings::named(const QStringList& words, const QStringList& kinds,
                                       qsizetype most) const {
    QList<RecentThing> things = all();
    things.removeIf([&](const RecentThing& thing) {
        return !kinds.contains(thing.kind) ||
               std::ranges::any_of(words, [&thing](const QString& word) {
                   return !thing.title.contains(word, Qt::CaseInsensitive);
               });
    });
    std::ranges::stable_sort(things, std::ranges::greater(), &RecentThing::when);
    things.resize(std::min(things.size(), most));
    return things;
}

QVariantMap RecentThings::about(const QString& path) const {
    const QList<RecentThing> things = all();
    const auto known = std::ranges::find(things, path, &RecentThing::path);
    if (known != things.end()) {
        return mapOf(*known);
    }
    const QFileInfo file(path);
    const QString type = file.isFile() ? QMimeDatabase().mimeTypeForFile(file).name() : QString();
    const bool picture = type.startsWith(u"image/");
    const bool film = type.startsWith(u"video/");
    if (!picture && !film && !type.startsWith(u"audio/") && type != u"application/pdf") {
        return {};
    }
    QString what = tr("Sound");
    if (picture) {
        what = tr("Picture");
    } else if (film) {
        what = tr("Video");
    } else if (type == u"application/pdf") {
        what = tr("PDF");
    }
    return mapOf({.kind = {},
                  .path = path,
                  .title = file.completeBaseName(),
                  .what = what,
                  .when = file.lastModified(),
                  .place = picture ? u"open-picture"_s : u"open-file"_s,
                  .picture = picture ? QUrl::fromLocalFile(path).toString() : QString(),
                  .film = film ? path : QString()});
}

void RecentThings::addCover(const QString& film) {
    if (m_previews.find(film) == nullptr) {
        m_previews.add(film, u"video"_s, 0, false);
    }
}

} // namespace daylayer::app
