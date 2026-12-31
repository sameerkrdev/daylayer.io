// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/media_jobs.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

QString sizeText(qint64 bytes) {
    constexpr qint64 kSmall = 10'000'000;
    constexpr qint64 kLarge = 1'000'000'000;
    return bytes <= 0
               ? QString()
               : QLocale().formattedDataSize(bytes, bytes < kSmall || bytes >= kLarge ? 1 : 0,
                                             QLocale::DataSizeSIFormat);
}

QStringList filesIn(const QString& folder) {
    QStringList files;
    if (folder.isEmpty()) {
        return files;
    }
    QDirIterator each(folder, QDir::Files, QDirIterator::Subdirectories);
    while (each.hasNext()) {
        const QString file = each.next();
        if (!file.endsWith(u".part") && !file.endsWith(u".ytdl") && !file.endsWith(u".temp")) {
            files << file;
        }
    }
    files.sort();
    return files;
}

MediaJobs::~MediaJobs() {
    // Half a file is of no use.
    for (const Entry& entry : std::as_const(m_entries)) {
        if (entry.state == u"running" && entry.process != nullptr) {
            entry.process->disconnect(this);
            entry.process->kill();
            entry.process->waitForFinished(1000);
            if (entry.made && QFileInfo(entry.job.target).isFile()) {
                QFile::remove(entry.job.target);
            }
        }
    }
}

int MediaJobs::add(const Job& job) {
    Entry entry;
    entry.id = ++m_last;
    entry.job = job;
    entry.state = u"waiting"_s;
    m_entries << entry;
    next();
    return m_last;
}

bool MediaJobs::takes(const QString& path) const {
    return std::ranges::any_of(m_entries, [&path](const Entry& entry) {
        return entry.job.target == path && (entry.state == u"waiting" || entry.state == u"running");
    });
}

MediaJobs::Entry* MediaJobs::find(int id) {
    const auto found = std::ranges::find(m_entries, id, &Entry::id);
    return found == m_entries.end() ? nullptr : &*found;
}

void MediaJobs::next() {
    // One at a time of each program: FFmpeg uses the whole processor, but a download can go on.
    QStringList busy;
    for (const Entry& entry : std::as_const(m_entries)) {
        if (entry.state == u"running") {
            busy << entry.job.command.program;
        }
    }
    for (Entry& entry : m_entries) {
        if (entry.state == u"waiting" && !busy.contains(entry.job.command.program)) {
            busy << entry.job.command.program;
            entry.state = u"running"_s;
            // Not from inside this loop: a program that is missing is over at once.
            QTimer::singleShot(0, this, [this, id = entry.id] {
                if (Entry* found = find(id); found != nullptr && found->state == u"running") {
                    start(*found);
                }
            });
        }
    }
    emit changed();
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one connection after the other.
void MediaJobs::start(Entry& entry) {
    const int id = entry.id;
    if (QFileInfo(entry.job.target).isFile()) { // Made by someone else while this one waited.
        finish(id, false, tr("There is already a file with this name."));
        return;
    }
    entry.made = !entry.job.target.isEmpty();
    entry.runs.start();
    entry.files = filesIn(entry.job.target).size();
    if (entry.job.work) {
        QThreadPool::globalInstance()->start([guard = QPointer(this), id, work = entry.job.work] {
            const QString problem = work();
            QMetaObject::invokeMethod(
                qApp,
                [guard, id, problem] {
                    if (guard != nullptr) {
                        guard->finish(id, problem.isEmpty(), problem);
                    }
                },
                Qt::QueuedConnection);
        });
        return;
    }
    const QString program = QStandardPaths::findExecutable(entry.job.command.program);
    if (program.isEmpty()) {
        finish(id, false, tr("%1 is not installed.").arg(entry.job.command.program));
        return;
    }
    auto* process = new QProcess(this);
    entry.process = process;
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process, id] {
        while (process->canReadLine()) {
            read(id, process->readLine());
        }
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, process, id] {
        if (Entry* found = find(id)) {
            constexpr qsizetype kMost = 4000;
            // FFmpeg tells the cause first; yt-dlp warns first and tells the error last.
            const QByteArray all = found->error + process->readAllStandardError();
            found->error =
                found->job.command.program == u"ffmpeg" ? all.left(kMost) : all.right(kMost);
        }
    });
    connect(process, &QProcess::finished, this,
            [this, process, id](int code, QProcess::ExitStatus status) {
                process->deleteLater();
                while (process->canReadLine()) {
                    read(id, process->readLine());
                }
                const Entry* found = find(id);
                const bool ffmpeg = found != nullptr && found->job.command.program == u"ffmpeg";
                const QString error =
                    found == nullptr ? QString() : QString::fromUtf8(found->error).trimmed();
                // Websites refuse now and then, and give another address the next time.
                if (Entry* refused = find(id); refused != nullptr && code != 0 && !refused->again &&
                                               refused->state == u"running" &&
                                               refused->job.command.program == u"yt-dlp" &&
                                               error.contains(u"HTTP Error 403")) {
                    refused->again = true;
                    refused->error.clear();
                    constexpr int kWaitMs = 1500;
                    QTimer::singleShot(kWaitMs, this, [this, id] {
                        if (Entry* waited = find(id);
                            waited != nullptr && waited->state == u"running") {
                            start(*waited);
                        }
                    });
                    return;
                }
                finish(id, status == QProcess::NormalExit && code == 0,
                       ffmpeg ? error.section(u'\n', 0, 1) : error.section(u'\n', -1));
            });
    connect(process, &QProcess::errorOccurred, this,
            [this, process, id](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) { // No finished() follows.
                    process->deleteLater();
                    finish(id, false, process->errorString());
                }
            });
    process->setStandardInputFile(QProcess::nullDevice());
    process->start(program, entry.job.command.arguments);
}

void MediaJobs::read(int id, const QByteArray& line) {
    Entry* entry = find(id);
    if (entry == nullptr) {
        return;
    }
    constexpr QByteArrayView kSaved("saved:");
    if (line.startsWith(kSaved)) {
        entry->job.target = QString::fromUtf8(line.sliced(kSaved.size())).trimmed();
        entry->made = false; // It may have been there from an earlier download.
        return;
    }
    if (const auto place = core::downloadPlace(line); place.second > 0) {
        entry->place = place;
        return;
    }
    double part = core::downloadPart(line);
    if (part >= 0 && entry->place.second > 0) {
        // The picture and the sound of a video come one after the other, each from 0.
        part = std::max(entry->part, (entry->place.first - 1 + part) / entry->place.second);
    }
    if (entry->job.command.program == u"gallery-dl" && entry->job.command.count > 0) {
        part =
            static_cast<double>(++entry->place.first) / entry->job.command.count; // A file a line.
    }
    if (part < 0 && entry->job.command.seconds > 0) {
        part = core::progressSeconds(line) / entry->job.command.seconds;
    }
    if (part >= 0) {
        entry->part = std::min(part, 1.0);
        emit changed();
    }
}

void MediaJobs::finish(int id, bool ok, const QString& note) {
    Entry* entry = find(id);
    if (entry == nullptr) {
        return;
    }
    const bool stopped = entry->state == u"stopped";
    // FFmpeg can say that all is well and have written nothing.
    const QFileInfo made(entry->job.target);
    const bool some = made.isDir() && filesIn(entry->job.target).size() > entry->files;
    const bool there = made.isDir() || (made.isFile() && made.size() > 0);
    if (!stopped) {
        entry->state = ok && there ? u"done"_s : u"failed"_s;
        if (entry->state == u"failed") {
            entry->note = note.isEmpty() ? tr("Nothing was made.") : note;
            if (some) {
                entry->note = tr("Not everything was saved. %1").arg(entry->note);
            }
        }
    }
    if (entry->state != u"done" && entry->made && made.isFile()) {
        QFile::remove(entry->job.target);
    }
    entry->job.keeps.reset();
    const auto done = entry->state == u"done" || some ? entry->job.done : nullptr;
    const QString path = entry->job.target;
    next();
    if (done) {
        done(path);
    }
}

void MediaJobs::stop(int id) {
    Entry* entry = find(id);
    if (entry == nullptr || (entry->state != u"waiting" && entry->state != u"running")) {
        return;
    }
    // A picture that is being made cannot be stopped; its file goes when it is done.
    entry->state = u"stopped"_s;
    if (entry->process != nullptr) {
        constexpr int kPatienceMs = 3000;
        entry->process->terminate();
        QTimer::singleShot(kPatienceMs, entry->process, &QProcess::kill);
    }
    next();
}

void MediaJobs::forget(int id) {
    m_entries.removeIf(
        [id](const Entry& entry) { return entry.id == id && entry.state == u"done"; });
    emit changed();
}

void MediaJobs::clear(bool downloads) {
    m_entries.removeIf([downloads](const Entry& entry) {
        return entry.job.download == downloads && entry.state != u"waiting" &&
               entry.state != u"running" && entry.process == nullptr;
    });
    emit changed();
}

QVariantList MediaJobs::list() const {
    QVariantList result;
    for (const Entry& entry : m_entries) {
        // The first seconds say little about how long it takes.
        constexpr double kEnough = 0.05;
        const double left =
            entry.state == u"running" && entry.part > kEnough
                ? static_cast<double>(entry.runs.elapsed()) / 1000 * (1 - entry.part) / entry.part
                : 0;
        const QFileInfo made(entry.job.target);
        result.prepend(QVariantMap{{u"id"_s, entry.id},
                                   {u"title"_s, entry.job.title},
                                   {u"state"_s, entry.state},
                                   {u"part"_s, entry.part},
                                   {u"left"_s, left},
                                   {u"path"_s, entry.job.target},
                                   {u"before"_s, sizeText(entry.job.before)},
                                   {u"size"_s, sizeText(made.isFile() ? made.size() : 0)},
                                   {u"download"_s, entry.job.download},
                                   {u"picture"_s, entry.job.picture},
                                   {u"note"_s, entry.note}});
    }
    return result;
}

} // namespace daylayer::app
