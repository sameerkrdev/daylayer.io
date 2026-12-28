// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dictation/quiet.h"

#include <QDataStream>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// Plays dictationSound(); PipeWire may name it by either name of the program.
bool isOwnPlayer(const QString& app) {
    return app == u"pw-play" || app == u"pw-cat";
}

// The stream that `entry` is about, or one of the same app that took over its volume.
const Stream* streamOf(const Quieted& entry, const QList<Stream>& streams) {
    const auto same = std::ranges::find_if(streams, [&entry](const Stream& stream) {
        return stream.playing && stream.id == entry.id && stream.app == entry.app;
    });
    if (same != streams.end()) {
        return &*same;
    }
    const auto other = std::ranges::find_if(streams, [&entry](const Stream& stream) {
        return stream.playing && stream.app == entry.app;
    });
    return other == streams.end() ? nullptr : &*other;
}

// Rounding on the way to PipeWire and back.
bool isStillLow(const Quieted& entry, const Stream& stream) {
    return std::abs(stream.volume - entry.now) <= 1;
}

} // namespace

QString firstMicrophone(const QStringList& wanted, const QStringList& present) {
    const auto found = std::ranges::find_if(
        wanted, [&present](const QString& name) { return present.contains(name); });
    return found == wanted.end() ? QString() : *found;
}

QList<Quieted> quieted(const QList<Stream>& streams, int percent, const QList<Quieted>& old) {
    QList<Quieted> result;
    for (const Stream& stream : streams) {
        if (!stream.playing || !stream.running || stream.muted || isOwnPlayer(stream.app)) {
            continue;
        }
        int before = stream.volume;
        for (const Quieted& entry : old) {
            if (streamOf(entry, streams) == &stream && isStillLow(entry, stream)) {
                before = entry.before;
            }
        }
        const int now = before * percent / 100;
        if (now < before) {
            result.append({.id = stream.id, .app = stream.app, .before = before, .now = now});
        }
    }
    return result;
}

Restored restored(const QList<Quieted>& list, const QList<Stream>& streams) {
    Restored result;
    for (const Quieted& entry : list) {
        const Stream* stream = streamOf(entry, streams);
        if (stream == nullptr) {
            result.left.append(entry);
        } else if (isStillLow(entry, *stream)) {
            result.volumes.append({stream->id, entry.before});
        }
    }
    return result;
}

QString quietedText(const QList<Quieted>& list) {
    QJsonArray rows;
    for (const Quieted& entry : list) {
        rows.append(QJsonObject{{u"id"_s, entry.id},
                                {u"app"_s, entry.app},
                                {u"before"_s, entry.before},
                                {u"now"_s, entry.now}});
    }
    return rows.isEmpty() ? QString()
                          : QString::fromUtf8(QJsonDocument(rows).toJson(QJsonDocument::Compact));
}

QList<Quieted> quietedIn(const QString& text) {
    constexpr int kLoudest = 150; // More than any desktop sets.
    QList<Quieted> list;
    const QJsonArray rows = QJsonDocument::fromJson(text.toUtf8()).array();
    for (const QJsonValue row : rows) {
        list.append({.id = row[u"id"].toInt(),
                     .app = row[u"app"].toString(),
                     .before = std::clamp(row[u"before"].toInt(), 0, kLoudest),
                     .now = row[u"now"].toInt()});
    }
    return list;
}

QByteArray waveFile(QByteArrayView samples, quint32 rate) {
    const auto bytes = static_cast<quint32>(samples.size());
    QByteArray file;
    QDataStream out(&file, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << (36 + bytes);
    out.writeRawData("WAVEfmt ", 8);
    // 16 bytes that follow, PCM, one channel, bytes a second, bytes and bits of a sample.
    out << quint32{16} << quint16{1} << quint16{1} << rate << (2 * rate) << quint16{2}
        << quint16{16};
    out.writeRawData("data", 4);
    out << bytes;
    file.append(samples);
    return file;
}

QByteArray dictationSound(bool start) {
    constexpr quint32 kRate = 48'000;
    constexpr int kTone = 3'840; // Samples: 80 ms.
    constexpr double kLow = 587.33;
    constexpr double kHigh = 880.0;
    constexpr double kLoudness = 4'000; // Of 32767: soft.
    QByteArray samples;
    QDataStream out(&samples, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    for (const double tone : {start ? kLow : kHigh, start ? kHigh : kLow}) {
        for (int i = 0; i < kTone; ++i) {
            // It swells and fades, so that it does not click.
            const double swell = std::sin(std::numbers::pi * i / kTone);
            const double wave = std::sin(2 * std::numbers::pi * tone * i / kRate);
            out << static_cast<qint16>(std::lround(kLoudness * swell * wave));
        }
    }
    return waveFile(samples, kRate);
}

} // namespace daylayer::core
