// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_index.h"

#include "core/palette/fuzzy.h"
#include "preferences.h"

#include <QDir>
#include <QDirIterator>
#include <QMetaObject>
#include <QStorageInfo>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

// The names, in one block of memory: hundreds of thousands of separate strings would be large.
struct FileNames {
    struct Entry {
        quint32 folder = 0; // Index into `folders`.
        quint32 start = 0;  // Into `text`.
        quint16 size = 0;
        bool isFolder = false;
    };
    std::vector<QString> folders;
    std::vector<Entry> entries;
    QByteArray text;
};

namespace {

constexpr auto kMaxAge = 60s; // Read the names again after this.
constexpr auto kForgetAfter = 5min;
constexpr std::size_t kMaxEntries = 1'000'000;
constexpr std::size_t kMaxHits = 30;
constexpr qsizetype kMinQuery = 2;
constexpr int kFolderTermScore = 20;
constexpr qsizetype kDepthPenalty = 400;

constexpr qsizetype kHiddenPenalty = 2000;

// Where to look: the home folder and mounted drives, or the whole computer. Drives that are left
// out by their path are not.
QStringList roots(bool wholeComputer, const QStringList& leftOut) {
    QStringList result{wholeComputer ? u"/"_s : QDir::homePath()};
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        const QString path = volume.rootPath();
        const bool drive =
            path.startsWith(u"/run/media/"_s) ||
            (!wholeComputer && (path.startsWith(u"/media/"_s) || path.startsWith(u"/mnt/"_s)));
        if (volume.isValid() && volume.isReady() && drive && !leftOut.contains(path)) {
            result.append(path);
        }
    }
    return result;
}

// A folder left out: by its name anywhere ("node_modules"), or by its whole path ("~/Videos").
// Under /, the kernel's own folders are always left out; /run only holds the drives, which are
// roots of their own.
bool isLeftOut(const QFileInfo& folder, const QStringList& leftOut) {
    static const QStringList system{u"/proc"_s, u"/sys"_s, u"/dev"_s, u"/run"_s};
    const QString path = folder.filePath();
    return system.contains(path) || leftOut.contains(folder.fileName()) || leftOut.contains(path);
}

std::shared_ptr<const FileNames> namesUnder(const QStringList& roots, const QStringList& leftOut,
                                            const std::atomic<bool>& stop) {
    auto names = std::make_shared<FileNames>();
    for (const QString& root : roots) {
        names->folders.push_back(root == u"/" ? QString() : root); // No "//" in paths below.
    }
    // `folders` grows while this goes through it.
    for (std::size_t at = 0; at < names->folders.size() && !stop; ++at) {
        const QString folder = names->folders.at(at);
        QDirIterator files(folder.isEmpty() ? u"/"_s : folder,
                           QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
        while (files.hasNext() && names->entries.size() < kMaxEntries) {
            const QFileInfo file = files.nextFileInfo();
            const QByteArray name = file.fileName().toUtf8();
            const bool isFolder = file.isDir() && !file.isSymLink();
            names->entries.push_back({.folder = static_cast<quint32>(at),
                                      .start = static_cast<quint32>(names->text.size()),
                                      .size = static_cast<quint16>(name.size()),
                                      .isFolder = isFolder});
            names->text += name;
            if (isFolder && !isLeftOut(file, leftOut)) {
                names->folders.push_back(file.filePath());
            }
        }
    }
    return names;
}

// Every term must be in the name, or, for some of them, in the folder's path.
int fileScore(const QStringList& terms, const QString& name, const QString& folder) {
    int total = 0;
    bool inName = false;
    for (const QString& term : terms) {
        // "readme" fits README.md as well as README.
        const int score =
            std::max(core::matchScore(term, name, core::Match::Strict),
                     core::matchScore(term, name.section(u'.', 0, 0), core::Match::Strict));
        if (score > 0) {
            total += score;
            inName = true;
        } else if (folder.contains(term, Qt::CaseInsensitive)) {
            total += kFolderTermScore;
        } else {
            return 0;
        }
    }
    return inName ? total : 0;
}

QList<FileHit> hitsIn(const FileNames& names, const QString& query) {
    struct Scored {
        qsizetype score;
        const FileNames::Entry* entry;
    };
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    std::vector<Scored> scored;
    for (const FileNames::Entry& entry : names.entries) {
        const QString name =
            QString::fromUtf8(QByteArrayView(names.text).sliced(entry.start, entry.size));
        const QString& folder = names.folders.at(entry.folder);
        if (const int score = fileScore(terms, name, folder); score > 0) {
            // Among equals: near the top first, and hidden ones last.
            const bool hidden = name.startsWith(u'.') || folder.contains(u"/."_s);
            scored.push_back({.score = (qsizetype{score} * 100) -
                                       (folder.count(u'/') * kDepthPenalty) - name.size() -
                                       (hidden ? kHiddenPenalty : 0),
                              .entry = &entry});
        }
    }
    const std::size_t count = std::min(scored.size(), kMaxHits);
    std::ranges::partial_sort(scored, scored.begin() + static_cast<std::ptrdiff_t>(count),
                              std::ranges::greater(), &Scored::score);
    QList<FileHit> hits;
    for (std::size_t i = 0; i < count; ++i) {
        const FileNames::Entry& entry = *scored.at(i).entry;
        hits.append(
            {.path = names.folders.at(entry.folder) + u'/' +
                     QString::fromUtf8(QByteArrayView(names.text).sliced(entry.start, entry.size)),
             .folder = entry.isFolder});
    }
    return hits;
}

} // namespace

FileIndex::FileIndex(QObject* parent) : QObject(parent) {
    m_threads.setMaxThreadCount(2);
    m_forget.setSingleShot(true);
    m_forget.setInterval(kForgetAfter);
    connect(&m_forget, &QTimer::timeout, this, [this] {
        m_names.reset();
        m_hits.clear();
        m_hitsFor.clear();
        m_wanted.clear();
    });
}

FileIndex::~FileIndex() {
    m_stop = true;
    m_threads.waitForDone();
}

QList<FileHit> FileIndex::search(const QString& query) {
    const QString wanted = query.simplified();
    if (wanted.size() < kMinQuery) {
        return {};
    }
    if (wanted == m_hitsFor) {
        return m_hits;
    }
    m_forget.start();
    const bool searching = wanted == m_wanted;
    m_wanted = wanted;
    if (m_names == nullptr || m_age.durationElapsed() > kMaxAge) {
        readNames();
    }
    if (m_names != nullptr && !searching) {
        startSearch();
    }
    return {};
}

void FileIndex::readNames() {
    if (std::exchange(m_reading, true)) {
        return;
    }
    // Settings are read here, on this thread.
    QStringList leftOut;
    for (const QString& line : preferences::filesLeftOut().split(u'\n', Qt::SkipEmptyParts)) {
        const QString folder = line.trimmed();
        leftOut.append(folder.startsWith(u"~/"_s) ? QDir::homePath() + folder.sliced(1) : folder);
    }
    m_threads.start([this, places = roots(preferences::filesWholeComputer(), leftOut), leftOut] {
        auto names = namesUnder(places, leftOut, m_stop);
        QMetaObject::invokeMethod(this, [this, names = std::move(names)] {
            m_names = names;
            m_age.start();
            m_reading = false;
            if (!m_wanted.isEmpty()) {
                startSearch();
            }
        });
    });
}

void FileIndex::startSearch() {
    m_threads.start([this, names = m_names, query = m_wanted] {
        QList<FileHit> hits = hitsIn(*names, query);
        QMetaObject::invokeMethod(this, [this, query, hits = std::move(hits)] {
            if (query != m_wanted) {
                return; // Something else has been typed since.
            }
            const bool changed = !hits.isEmpty() || !m_hits.isEmpty();
            m_hitsFor = query;
            m_hits = hits;
            if (changed) {
                emit found();
            }
        });
    });
}

} // namespace daylayer::app
