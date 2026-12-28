// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/files/file_search.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QTimer>

#include <atomic>
#include <memory>

namespace daylayer::app {

struct FileNames;

struct FileHit {
    QString path;
    bool folder = false;
};

// Finds files and folders by name, hidden ones too if turned on, in the home folder, on
// mounted drives and in folders the user adds, or on the whole computer. The names are read when
// the first search asks for them and kept in memory only, for as long as the palette is in use.
// Links to folders, the folders that the user leaves out in Settings and what ignore files name
// (ignoreFile(), and .daylayerignore or .ignore in any folder) are not followed. Work happens on
// other threads.
class FileIndex : public QObject {
    Q_OBJECT

public:
    explicit FileIndex(QObject* parent = nullptr);
    ~FileIndex() override;
    Q_DISABLE_COPY_MOVE(FileIndex)

    // The best hits for `query` if it was the last search, and nothing otherwise; found() then
    // follows when there are some. "report .pdf" or "ext:pdf" keeps names that end in .pdf.
    QList<FileHit> search(const QString& query, core::FileType type = core::FileType::All);
    // Forgets the names and reads them again now, after a setting or an ignore file changed.
    void readAgain();
    // ~/.config/daylayer/ignore, lines as in .gitignore for the whole computer; "~/" is the home
    // folder.
    [[nodiscard]] static QString ignoreFile();
    // What "Leave out system and build files" leaves out.
    [[nodiscard]] static const QStringList& usuallyLeftOut();

signals:
    void found();

private:
    void readNames();
    void startSearch();

    std::shared_ptr<const FileNames> m_names;
    QElapsedTimer m_age;
    bool m_reading = false;
    QTimer m_forget;
    QString m_wanted;
    QString m_hitsFor;
    QList<FileHit> m_hits;
    std::atomic<bool> m_stop = false;
    QThreadPool m_threads; // Last: waits for the threads before the rest goes.
};

} // namespace daylayer::app
