// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QTime>

namespace daylayer::core {

// A list of texts as `gsettings` writes it: "['a', 'b']", or "@as []" for none.
[[nodiscard]] QStringList textList(const QString& written);
[[nodiscard]] QString writtenList(const QStringList& texts);

// The keyboard options with Caps Lock as the Hyper modifier, in place of another job for it.
[[nodiscard]] QStringList withHyper(const QStringList& options);
// Without it, and with what withHyper() took out of `before`.
[[nodiscard]] QStringList withoutHyper(const QStringList& options, const QStringList& before);
[[nodiscard]] bool hasHyper(const QStringList& options);

// Whether it is dark at `now` when it is from `from` until `until`, past midnight if need be.
[[nodiscard]] bool isDark(QTime now, QTime from, QTime until);
// When that next changes.
[[nodiscard]] QDateTime nextChange(const QDateTime& now, QTime from, QTime until);

struct SteamGame {
    QString id;
    QString name;
};
// Reads one of Steam's appmanifest_*.acf files. Its id is empty for anything that is no game.
[[nodiscard]] SteamGame steamGame(const QString& manifest);

} // namespace daylayer::core
