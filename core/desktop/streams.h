// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace daylayer::core {

// Sound that an app plays or records, or video it takes from a camera or a shared screen, as
// PipeWire's `pw-dump` lists it.
struct Stream {
    int id = 0;
    QString app;          // The program's name for people.
    QString appId;        // Of a sandboxed app: its .desktop file name without the ending.
    QString title;        // Such as the song; may be empty.
    bool playing = false; // Sound that comes out, whose volume can be set.
    bool running = false;
    int volume = 100; // Percent, as the desktop shows it.
    bool muted = false;
    QList<qint64> processes; // Who may own it, the most likely first.
};
[[nodiscard]] QList<Stream> streamsOf(const QByteArray& pwDump);
// The names of the microphones and other sources of sound in it.
[[nodiscard]] QStringList soundSources(const QByteArray& pwDump);

// Which apps play or record now. `unknown` when a stream's app cannot be told: then any app may.
struct BusyApps {
    QStringList apps; // Ids from `appOfProcess`, or .desktop file names.
    bool unknown = false;
};
// `parents` gives a process and its parents, nearest first; `appOfProcess` the app whose window a
// process owns.
[[nodiscard]] BusyApps busyApps(const QList<Stream>& streams,
                                const std::function<QList<qint64>(qint64)>& parents,
                                const QHash<qint64, QString>& appOfProcess);

} // namespace daylayer::core
