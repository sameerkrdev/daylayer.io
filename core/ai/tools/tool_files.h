// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <atomic>
#include <optional>

// Which files a tool may see (AI-120, ADR 0026): those in folders that the user chose, never
// hidden ones and never names that usually hold keys. Links are resolved first.
namespace daylayer::core {

// Whether the user may choose this folder for tools: it is in the home folder or on a mounted
// drive, and no part of its path is hidden.
[[nodiscard]] bool canBeToolFolder(const QString& folder, const QString& home);
// Names such as "id_rsa", "cert.pem" and "passwords.kdbx".
[[nodiscard]] bool isSecretName(const QString& name);
// The real path of `path` when it is in one of `folders` and may be seen; empty otherwise. A
// relative path is looked for in each folder.
[[nodiscard]] QString allowedPath(const QString& path, const QStringList& folders);
// The file, at most `most` bytes of it. Nothing when it may not be seen or cannot be read.
struct ToolFile {
    QString path;
    QByteArray data;
    qint64 size = 0; // Of the whole file.
};
[[nodiscard]] std::optional<ToolFile> readAllowed(const QString& path, const QStringList& folders,
                                                  qint64 most);
// Files and folders with every one of `words` in their name, the last changed first.
[[nodiscard]] QStringList findAllowed(const QString& words, const QStringList& folders,
                                      qsizetype most, const std::atomic<bool>& stop);

} // namespace daylayer::core
