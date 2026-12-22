// SPDX-License-Identifier: GPL-3.0-or-later
#include "browser_history.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <memory>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qsizetype kMostVisits = 5000;
constexpr qint64 kMostBytes = qint64{512} * 1024 * 1024; // Of one browser's file.

struct Source {
    QString file;
    QString query;
};

// The last pages, with the time in seconds: Chromium counts microseconds from 1601.
const QString kChromium =
    u"SELECT url, title, last_visit_time / 1000000 - 11644473600 AS seconds FROM urls "
    "WHERE hidden = 0 ORDER BY last_visit_time DESC LIMIT 5000"_s;
const QString kFirefox =
    u"SELECT url, title, last_visit_date / 1000000 AS seconds FROM moz_places "
    "WHERE last_visit_date IS NOT NULL AND hidden = 0 ORDER BY last_visit_date DESC LIMIT 5000"_s;

QList<Source> sources() {
    const QString home = QDir::homePath();
    const QString config = home + u"/.config/"_s;
    const QStringList chromium{config + u"google-chrome"_s,
                               config + u"chromium"_s,
                               config + u"BraveSoftware/Brave-Browser"_s,
                               config + u"microsoft-edge"_s,
                               config + u"vivaldi"_s,
                               home + u"/snap/chromium/common/chromium"_s};
    const QStringList firefox{home + u"/.mozilla/firefox"_s, config + u"mozilla/firefox"_s,
                              home + u"/snap/firefox/common/.mozilla/firefox"_s,
                              home + u"/.var/app/org.mozilla.firefox/.mozilla/firefox"_s};
    QList<Source> result;
    const auto add = [&result](const QStringList& browsers, const QStringList& profiles,
                               const QString& name, const QString& query) {
        for (const QString& browser : browsers) {
            const QFileInfoList folders = QDir(browser).entryInfoList(profiles, QDir::Dirs);
            for (const QFileInfo& folder : folders) {
                const QFileInfo file(folder.filePath() + u'/' + name);
                if (file.isFile() && file.size() <= kMostBytes) {
                    result.append({.file = file.filePath(), .query = query});
                }
            }
        }
    };
    add(chromium, {u"Default"_s, u"Profile *"_s}, u"History"_s, kChromium);
    add(firefox, {u"*.*"_s}, u"places.sqlite"_s, kFirefox);
    return result;
}

} // namespace

QList<Visit> visitsIn(const QByteArray& json) {
    QList<Visit> result;
    const QJsonArray rows = QJsonDocument::fromJson(json).array();
    for (const QJsonValue row : rows) {
        const QJsonObject page = row.toObject();
        const QUrl url(page.value(u"url"_s).toString());
        if (url.scheme() == u"http" || url.scheme() == u"https") {
            result.append({.url = url.toString(),
                           .title = page.value(u"title"_s).toString().simplified(),
                           .when = QDateTime::fromSecsSinceEpoch(
                               static_cast<qint64>(page.value(u"seconds"_s).toDouble()))});
        }
    }
    return result;
}

bool BrowserHistory::isAvailable() {
    return !QStandardPaths::findExecutable(u"sqlite3"_s).isEmpty();
}

void BrowserHistory::load() {
    if (m_running > 0) {
        return;
    }
    m_visits.clear();
    for (const Source& source : sources()) {
        // A copy, as the browser locks its file while it runs. In the runtime folder, which only
        // the user can read and which is in memory.
        auto copy = std::make_shared<QTemporaryDir>(
            QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) +
            u"/daylayer-history-XXXXXX"_s);
        const QString file = copy->filePath(u"history"_s);
        if (!copy->isValid() || !QFile::copy(source.file, file)) {
            continue;
        }
        QFile::copy(source.file + u"-wal"_s, file + u"-wal"_s); // The latest pages, if there.
        auto* process = new QProcess(this);
        process->setStandardErrorFile(QProcess::nullDevice());
        QTimer::singleShot(10s, process, &QProcess::kill);
        ++m_running;
        const auto done = [this, process, copy] {
            process->deleteLater();
            add(process->readAllStandardOutput());
        };
        connect(process, &QProcess::finished, this, done);
        connect(process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                done(); // No finished() follows.
            }
        });
        // "-init /dev/null": without the user's own ~/.sqliterc.
        process->start(u"sqlite3"_s,
                       {u"-batch"_s, u"-init"_s, u"/dev/null"_s, u"-json"_s, file, source.query});
    }
    if (m_running == 0) {
        emit loaded();
    }
}

void BrowserHistory::add(const QByteArray& json) {
    m_visits += visitsIn(json);
    if (--m_running > 0) {
        return;
    }
    std::ranges::stable_sort(m_visits, std::ranges::greater(), &Visit::when);
    QSet<QString> seen;
    m_visits.removeIf([&seen](const Visit& visit) {
        const bool again = seen.contains(visit.url);
        seen.insert(visit.url);
        return again;
    });
    m_visits = m_visits.first(std::min(m_visits.size(), kMostVisits));
    emit loaded();
}

} // namespace daylayer::app
