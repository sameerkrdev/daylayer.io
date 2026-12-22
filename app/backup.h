// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQmlIntegration>

class QQmlEngine;

namespace daylayer::core {
class PaletteStore;
}

namespace daylayer::app {

class Launcher;
class PaletteModel;

// Backups (CMD-080 to CMD-083): writes what the user ticked into one file, shows what a file would
// change, restores it, and makes backups on a schedule. The format is in core/backup/backup.h.
class Backup : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(BackupBackend)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(bool canEncrypt READ canEncrypt CONSTANT)
    // What the last scheduled backup did, for the settings.
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    Backup(QQmlEngine& engine, core::PaletteStore& store, PaletteModel& palette, Launcher& launcher,
           QObject* parent = nullptr);

    [[nodiscard]] static bool canEncrypt();
    [[nodiscard]] QString status() const { return m_status; }

    // What can go in: [{id, title, description, isPrivate}].
    [[nodiscard]] Q_INVOKABLE static QVariantList parts();
    // Writes a file into Downloads; an empty passphrase leaves it readable. {path} or {error}.
    Q_INVOKABLE QVariantMap save(const QStringList& parts, const QString& passphrase);
    // Opens the file chooser; chosen() follows.
    Q_INVOKABLE void choose();
    // Reads a backup and compares it with what is there now, without changing anything: {locked:
    // it needs a passphrase, error, created, parts: [{id, title, isPrivate, note, count, changes:
    // [{sign, text, detail}]}]}.
    Q_INVOKABLE QVariantMap open(const QString& path, const QString& passphrase);
    // Puts these parts of the opened backup in place of what is there, after saving that.
    // {saved: the path of that copy} or {error}.
    Q_INVOKABLE QVariantMap restore(const QStringList& parts);
    Q_INVOKABLE static void showInFolder(const QString& path);
    // Makes a scheduled backup if one is due, or in any case with `now`.
    Q_INVOKABLE void runSchedule(bool now = false);

signals:
    void chosen(const QString& path);
    void statusChanged();
    // Everything that keeps data in memory has to read it again.
    void restored();

private:
    // What is there now, of one part.
    [[nodiscard]] QJsonObject collect(const QString& part) const;
    [[nodiscard]] QJsonObject collect(const QStringList& parts) const;
    // A part from a file, as it will be after a restore: with what is there now for what the file
    // lacks, and without what does not belong in it.
    [[nodiscard]] QJsonObject completed(const QString& part, const QJsonObject& given) const;
    void apply(const QString& part, const QJsonObject& sections);
    [[nodiscard]] QJsonObject preferenceValues(bool themes) const;
    void setPreferences(const QJsonObject& values);
    // A part as the page shows it: with a note and what restoring it changes.
    [[nodiscard]] QVariantMap shownPart(QVariantMap part, const QJsonObject& given) const;
    [[nodiscard]] QString describe(const QString& section, const QString& label) const;
    void setStatus(const QString& status);

    QQmlEngine& m_engine;
    core::PaletteStore& m_store;
    PaletteModel& m_palette;
    Launcher& m_launcher;
    QJsonObject m_opened;
    QString m_status;
    QTimer m_schedule;
};

} // namespace daylayer::app
