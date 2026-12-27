// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QString>

namespace daylayer::core {

// What a JSON file says; nothing if there is none. One that cannot be read is put aside, as the
// next change would write over it.
[[nodiscard]] inline QJsonDocument readKeptFile(const QString& path) {
    QFile file(path);
    if (!file.exists()) {
        return {};
    }
    const bool opened = file.open(QIODevice::ReadOnly);
    const QJsonDocument document = QJsonDocument::fromJson(opened ? file.readAll() : QByteArray());
    file.close();
    if (document.isNull()) {
        const QString stamp =
            QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
        qWarning("A file of Daylayer's is damaged. It was put aside, with .damaged in its name.");
        QFile::rename(path, path + QStringLiteral(".damaged-") + stamp);
    }
    return document;
}

// Writes a file that only the user can read, whole or not at all.
[[nodiscard]] inline bool writePrivateFile(const QString& path, const QByteArray& data) {
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) &&
           file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) &&
           file.write(data) == data.size() && file.commit();
}

// Makes a folder that only the user can open.
inline void makePrivateFolder(const QString& path) {
    QDir().mkpath(path);
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

} // namespace daylayer::core
