// SPDX-License-Identifier: GPL-3.0-or-later
#include "streams.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// The first of `keys` that the stream or its client has.
QString property(const QJsonObject& node, const QJsonObject& client, const QStringList& keys) {
    for (const QString& key : keys) {
        for (const QJsonObject& object : {node, client}) {
            if (const QString value = object.value(key).toVariant().toString(); !value.isEmpty()) {
                return value;
            }
        }
    }
    return {};
}

void readVolume(Stream& stream, const QJsonObject& info) {
    for (const QJsonValue props : info[u"params"][u"Props"].toArray()) {
        const QJsonArray channels = props[u"channelVolumes"].toArray();
        if (!channels.isEmpty()) {
            // PipeWire keeps the cube of what volume controls show.
            stream.volume =
                static_cast<int>(std::lround(std::cbrt(channels.at(0).toDouble()) * 100));
            stream.muted = props[u"mute"].toBool();
        }
    }
}

} // namespace

QList<Stream> streamsOf(const QByteArray& pwDump) {
    const QJsonArray objects = QJsonDocument::fromJson(pwDump).array();
    QHash<int, QJsonObject> clients;
    for (const QJsonValue object : objects) {
        if (object[u"type"].toString() == u"PipeWire:Interface:Client") {
            clients.insert(object[u"id"].toInt(), object[u"info"][u"props"].toObject());
        }
    }
    QList<Stream> result;
    for (const QJsonValue object : objects) {
        const QJsonObject info = object[u"info"].toObject();
        const QJsonObject node = info[u"props"].toObject();
        const QString kind = node[u"media.class"].toString();
        // "Internal" ones belong to PipeWire itself, such as those of a headset.
        if (!kind.startsWith(u"Stream/") || kind.endsWith(u"/Internal")) {
            continue;
        }
        const QJsonObject client = clients.value(node[u"client.id"].toVariant().toInt());
        Stream stream{.id = object[u"id"].toInt(),
                      .app = property(node, client, {u"application.name"_s, u"node.name"_s}),
                      .appId = property(node, client,
                                        {u"pipewire.access.portal.app_id"_s, u"application.id"_s}),
                      .title = node[u"media.name"].toString(),
                      .playing = kind == u"Stream/Output/Audio",
                      .running = info[u"state"].toString() == u"running",
                      .processes = {}};
        for (const QString& key : {u"application.process.id"_s, u"pipewire.sec.pid"_s}) {
            if (const qint64 pid = property(node, client, {key}).toLongLong(); pid > 0) {
                stream.processes.append(pid);
            }
        }
        readVolume(stream, info);
        result.append(stream);
    }
    return result;
}

QStringList soundSources(const QByteArray& pwDump) {
    QStringList names;
    const QJsonArray objects = QJsonDocument::fromJson(pwDump).array();
    for (const QJsonValue object : objects) {
        const QJsonValue node = object[u"info"][u"props"];
        if (node[u"media.class"].toString().startsWith(u"Audio/Source")) {
            names.append(node[u"node.name"].toString());
        }
    }
    return names;
}

BusyApps busyApps(const QList<Stream>& streams, const std::function<QList<qint64>(qint64)>& parents,
                  const QHash<qint64, QString>& appOfProcess) {
    const auto owner = [&](const Stream& stream) {
        for (const qint64 process : stream.processes) {
            for (const qint64 parent : parents(process)) {
                if (const QString app = appOfProcess.value(parent); !app.isEmpty()) {
                    return app;
                }
            }
        }
        // A sandboxed app names itself; it need not have a window.
        const QString id = stream.appId + u".desktop"_s;
        return appOfProcess.values().contains(id) ? id : QString();
    };
    BusyApps busy;
    for (const Stream& stream : streams) {
        if (!stream.running) {
            continue;
        }
        const QString app = owner(stream);
        busy.unknown = busy.unknown || app.isEmpty();
        if (!app.isEmpty() && !busy.apps.contains(app)) {
            busy.apps.append(app);
        }
    }
    return busy;
}

} // namespace daylayer::core
