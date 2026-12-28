// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/desktop/streams.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <utility>

// Around a dictation: other sound goes down and up again, a short sound tells that it listens, and
// the right microphone is found (AI-200 to AI-202).
namespace daylayer::core {

// The first of `wanted` that is there; empty, which is the desktop's own, when none is.
[[nodiscard]] QString firstMicrophone(const QStringList& wanted, const QStringList& present);

// Sound that was turned down, to put it back.
struct Quieted {
    int id = 0; // The stream's.
    QString app;
    int before = 0; // Percent.
    int now = 0;

    bool operator==(const Quieted&) const = default;
};
// What plays among `streams`, each at `percent` of its volume. `old` is what is still down from
// before: its volume then counts, not the one it has.
[[nodiscard]] QList<Quieted> quieted(const QList<Stream>& streams, int percent,
                                     const QList<Quieted>& old);

struct Restored {
    QList<std::pair<int, int>> volumes; // Stream and percent.
    QList<Quieted> left;                // Their apps play nothing now: to try again later.
};
// What to put back. A volume that the user changed meanwhile stays. PipeWire remembers a volume
// by app, so another stream of the same app that is just as low counts as the same.
[[nodiscard]] Restored restored(const QList<Quieted>& list, const QList<Stream>& streams);

[[nodiscard]] QString quietedText(const QList<Quieted>& list);
[[nodiscard]] QList<Quieted> quietedIn(const QString& text);

// 16-bit samples of one channel as a WAV file.
[[nodiscard]] QByteArray waveFile(QByteArrayView samples, quint32 rate);
// Two short soft tones as a WAV file, going up at the start and down at the end.
[[nodiscard]] QByteArray dictationSound(bool start);

} // namespace daylayer::core
