// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/media/media_info.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdlib>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QStringList probeArguments(const QString& path) {
    return {u"-v"_s,   u"error"_s,       u"-show_format"_s, u"-show_streams"_s, u"-print_format"_s,
            u"json"_s, u"file:"_s + path};
}

MediaInfo mediaInfo(const QByteArray& json) {
    const QJsonObject all = QJsonDocument::fromJson(json).object();
    const QJsonObject format = all.value(u"format").toObject();
    MediaInfo info;
    info.seconds = format.value(u"duration").toString().toDouble();
    info.bytes = format.value(u"size").toString().toLongLong();
    const QJsonArray streams = all.value(u"streams").toArray();
    for (const QJsonValue value : streams) {
        const QJsonObject stream = value.toObject();
        const QString kind = stream.value(u"codec_type").toString();
        const bool cover =
            stream.value(u"disposition").toObject().value(u"attached_pic").toInt() == 1;
        if (kind == u"audio") {
            info.audio = true;
        } else if (kind == u"subtitle") {
            ++info.subtitles;
        } else if (kind == u"video" && !cover && !info.video) {
            info.video = true;
            info.size = {stream.value(u"width").toInt(), stream.value(u"height").toInt()};
            const QJsonArray sides = stream.value(u"side_data_list").toArray();
            for (const QJsonValue side : sides) {
                if (std::abs(side.toObject().value(u"rotation").toInt()) % 180 == 90) {
                    info.size.transpose();
                }
            }
        }
    }
    return info;
}

} // namespace daylayer::core
