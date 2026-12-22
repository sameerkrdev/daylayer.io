// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

// Installed games in the files of Lutris, Heroic and Bottles (SYS-072).
namespace daylayer::core {

struct Game {
    QString name;
    QString link; // An address that the launcher itself opens: "lutris:rungameid/12".

    bool operator==(const Game&) const = default;
};

// What `sqlite3 -json` gives for "select id, name from games" in Lutris's pga.db.
[[nodiscard]] QList<Game> lutrisGames(const QByteArray& json);
// Heroic's games of one `runner`: "legendary" (Epic), "gog", "nile" (Amazon) or "sideload".
// `installed` is the runner's installed.json, `library` the list with the names; sideloaded games
// are only in the library.
[[nodiscard]] QList<Game> heroicGames(const QString& runner, const QByteArray& installed,
                                      const QByteArray& library);
// Bottles' library.yml: only what Bottles itself writes there, not YAML at large.
[[nodiscard]] QList<Game> bottlesGames(const QByteArray& yaml);

} // namespace daylayer::core
