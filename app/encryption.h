// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

// A file locked with a passphrase, by GnuPG (the `gpg` program, when it is installed): AES-256 with
// GnuPG's own integrity check. The passphrase goes in through standard input, never on the
// command line. `gpg --decrypt` opens the file without Daylayer too.
namespace daylayer::app::encryption {

struct Result {
    QByteArray data;
    QString error; // Empty when it worked.
};

[[nodiscard]] bool available();
[[nodiscard]] Result lock(const QByteArray& data, const QString& passphrase);
[[nodiscard]] Result unlock(const QByteArray& data, const QString& passphrase);

} // namespace daylayer::app::encryption
