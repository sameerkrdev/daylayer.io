// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/media/tools.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QVariantList>

#include <functional>
#include <memory>

class QProcess;

namespace daylayer::app {

// What the media app works on: programs and pictures, one after the other for each program, with
// their progress. A job writes a file that was not there before; if it fails or is stopped, that
// file goes.
class MediaJobs : public QObject {
    Q_OBJECT

public:
    struct Job {
        QString title;
        core::MediaCommand command;
        // Instead of a command: runs in another thread and gives a problem, empty on success.
        std::function<QString()> work;
        // The file or folder that is made. A download tells its own name when it is done.
        QString target;
        std::shared_ptr<void> keeps; // Lives as long as the job, such as a temporary folder.
        std::function<void(const QString& path)> done;
    };

    using QObject::QObject;
    ~MediaJobs() override;
    Q_DISABLE_COPY_MOVE(MediaJobs)

    int add(const Job& job);
    // Whether a job makes `path`, or will.
    [[nodiscard]] bool takes(const QString& path) const;
    void stop(int id);
    // Forgets those that are over.
    void clear();
    // {id, title, state: "waiting", "running", "done", "failed" or "stopped", part, path, note}.
    [[nodiscard]] QVariantList list() const;

signals:
    void changed();

private:
    struct Entry {
        int id = 0;
        Job job;
        QString state;
        QString note;
        double part = -1; // 0 to 1; negative while nobody knows.
        QPointer<QProcess> process;
        QByteArray error;
        bool again = false; // It was refused once and tried again.
        bool made = false;  // Its file was not there before, so it may go if the job fails.
    };

    [[nodiscard]] Entry* find(int id);
    void next();
    void start(Entry& entry);
    void read(int id, const QByteArray& line);
    void finish(int id, bool ok, const QString& note);

    QList<Entry> m_entries;
    int m_last = 0;
};

} // namespace daylayer::app
