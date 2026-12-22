// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/desktop/games.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString encoded(const QString& text) {
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

// "Tom's game", without the quotes that YAML puts around some texts.
QString unquoted(QString text) {
    text = text.trimmed();
    if (text.size() > 1 && text.startsWith(u'\'') && text.endsWith(u'\'')) {
        return text.sliced(1, text.size() - 2).replace(u"''"_s, u"'"_s);
    }
    if (text.size() > 1 && text.startsWith(u'"') && text.endsWith(u'"')) {
        return text.sliced(1, text.size() - 2).replace(u"\\\""_s, u"\""_s);
    }
    return text;
}

// The games in a list that is the file itself, or its "games", "library" or "installed".
QJsonArray gamesIn(const QByteArray& json) {
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (document.isArray()) {
        return document.array();
    }
    const QJsonObject root = document.object();
    for (const QString& key : {u"games"_s, u"library"_s, u"installed"_s}) {
        if (root.value(key).isArray()) {
            return root.value(key).toArray();
        }
    }
    return {};
}

QString idOf(const QJsonObject& game) {
    for (const QString& key : {u"app_name"_s, u"appName"_s, u"id"_s}) {
        if (const QString id = game.value(key).toString(); !id.isEmpty()) {
            return id;
        }
    }
    return {};
}

} // namespace

QList<Game> lutrisGames(const QByteArray& json) {
    QList<Game> result;
    const QJsonArray games = QJsonDocument::fromJson(json).array();
    for (const QJsonValue value : games) {
        const qint64 id = value[u"id"].toInteger();
        const QString name = value[u"name"].toString();
        if (id > 0 && !name.isEmpty()) {
            result.append({.name = name, .link = u"lutris:rungameid/%1"_s.arg(id)});
        }
    }
    return result;
}

QList<Game> heroicGames(const QString& runner, const QByteArray& installed,
                        const QByteArray& library) {
    QHash<QString, QString> names;
    QStringList ids;
    const QJsonArray known = gamesIn(library);
    for (const QJsonValue value : known) {
        const QJsonObject game = value.toObject();
        names.insert(idOf(game), game.value(u"title"_s).toString());
        if (runner == u"sideload" && game.value(u"is_installed"_s).toBool()) {
            ids.append(idOf(game));
        }
    }
    // Epic's file is an object with a game under each id; the others have a list.
    const QJsonObject byId = QJsonDocument::fromJson(installed).object();
    if (runner == u"legendary") {
        for (auto it = byId.begin(); it != byId.end(); ++it) {
            ids.append(it.key());
            if (const QString title = it.value()[u"title"].toString(); !title.isEmpty()) {
                names.insert(it.key(), title);
            }
        }
    } else {
        const QJsonArray games = gamesIn(installed);
        for (const QJsonValue value : games) {
            ids.append(idOf(value.toObject()));
        }
    }
    QList<Game> result;
    for (const QString& id : std::as_const(ids)) {
        if (const QString name = names.value(id); !id.isEmpty() && !name.isEmpty()) {
            result.append(
                {.name = name, .link = u"heroic://launch/%1/%2"_s.arg(runner, encoded(id))});
        }
    }
    return result;
}

QList<Game> bottlesGames(const QByteArray& yaml) {
    QList<Game> result;
    QString name;
    QString bottle;
    bool inBottle = false;
    const auto finish = [&] {
        if (!name.isEmpty() && !bottle.isEmpty()) {
            result.append(
                {.name = name, .link = u"bottles:run/%1/%2"_s.arg(encoded(bottle), encoded(name))});
        }
        name.clear();
        bottle.clear();
        inBottle = false;
    };
    const QStringList lines = QString::fromUtf8(yaml).split(u'\n');
    for (const QString& line : lines) {
        const auto* const start = std::ranges::find_if(line, [](QChar c) { return c != u' '; });
        const qsizetype indent = start - line.begin();
        const QString key = line.section(u':', 0, 0).trimmed();
        const QString value = unquoted(line.section(u':', 1));
        if (key.isEmpty() || key.startsWith(u'#')) {
            continue;
        }
        if (indent == 0) {
            finish();
        } else if (indent <= 2) {
            inBottle = key == u"bottle";
            if (key == u"name") {
                name = value;
            }
        } else if (inBottle && key == u"name") {
            bottle = value;
        }
    }
    finish();
    return result;
}

} // namespace daylayer::core
