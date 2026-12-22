// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>

// The backup file (CMD-080 to CMD-082): JSON with one object per part, such as "snippets", and in
// it one list or object per section. {"daylayerBackup": 1, "created": ..., "version": ...,
// "parts": {"names": {"aliases": {...}}}}
namespace daylayer::core {

struct BackupPart {
    QString id;
    bool isPrivate = false; // Goes in only when the user ticks it.
    QStringList lists;      // Its sections that are lists: of texts, or of objects with a name.
    QStringList objects;    // Its sections that are objects.
};
[[nodiscard]] const QList<BackupPart>& backupParts();

[[nodiscard]] QByteArray writeBackup(const QJsonObject& parts, const QString& version,
                                     const QDateTime& now);

struct BackupFile {
    QJsonObject parts;
    QDateTime created;
    QString error; // Empty when it could be read.
};
// Checks the shape of everything in it; the file may come from anyone. Parts and sections that
// this version does not know are left out.
[[nodiscard]] BackupFile readBackup(const QByteArray& json);

struct BackupChange {
    enum class Kind : std::uint8_t { Added, Changed, Removed };
    Kind kind = Kind::Added;
    QString section;
    QString label;
    QString detail; // For a single value: "9 → 12".
};
// What replacing one part, `now`, by `then` does.
[[nodiscard]] QList<BackupChange> backupChanges(const QJsonObject& now, const QJsonObject& then);

// Backups made on a schedule. The computer's name is in the file's name, so that several can
// share one synced folder without touching each other's files.
[[nodiscard]] QString scheduledBackupName(const QString& host, const QDateTime& when);
// When the newest of this computer's among `names` was made; invalid for none.
[[nodiscard]] QDateTime newestBackup(const QStringList& names, const QString& host);
// This computer's oldest ones past the newest `keep`.
[[nodiscard]] QStringList backupsPast(const QStringList& names, const QString& host,
                                      qsizetype keep);

} // namespace daylayer::core
