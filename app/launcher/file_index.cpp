// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_index.h"

#include "core/palette/fuzzy.h"
#include "preferences.h"

#include <QDir>
#include <QDirIterator>
#include <QMetaObject>
#include <QSet>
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

// What people rarely look for by name: build output and caches of programming tools, programs'
// own data, system folders of Windows and macOS drives, and files no one opens by hand. One per
// line, as in the setting: a name, a path, or a name ending after "*".
const QStringList& usuallyLeftOut() {
    static const QStringList list{
        // Programming: packages, build output, caches, version control.
        u"node_modules"_s, u"bower_components"_s, u"jspm_packages"_s, u"__pycache__"_s,
        u".pytest_cache"_s, u".mypy_cache"_s, u".ruff_cache"_s, u".tox"_s, u".nox"_s, u"venv"_s,
        u".venv"_s, u"site-packages"_s, u".eggs"_s, u"target"_s, u"build"_s, u"dist"_s, u"obj"_s,
        u"CMakeFiles"_s, u".next"_s, u".nuxt"_s, u".svelte-kit"_s, u".turbo"_s, u".parcel-cache"_s,
        u".angular"_s, u".expo"_s, u".dart_tool"_s, u".gradle"_s, u".m2"_s, u".cargo"_s,
        u".rustup"_s, u".npm"_s, u".pnpm-store"_s, u".yarn"_s, u".nvm"_s, u".pyenv"_s, u".conda"_s,
        u".pub-cache"_s, u".ccache"_s, u"Pods"_s, u"DerivedData"_s, u".terraform"_s, u".git"_s,
        u".svn"_s, u".hg"_s, u".idea"_s, u".vscode-server"_s, u"~/go/pkg"_s, u"~/Android/Sdk"_s,
        u"~/.android"_s,
        // Programs' own data: caches, sandboxes, games, the trash.
        u".cache"_s, u"Cache"_s, u"Code Cache"_s, u"GPUCache"_s, u"CachedData"_s, u"DawnCache"_s,
        u"GrShaderCache"_s, u"ShaderCache"_s, u"Service Worker"_s, u"IndexedDB"_s,
        u"blob_storage"_s, u"Crashpad"_s, u"~/.local/share/Trash"_s, u"~/.local/share/flatpak"_s,
        u"~/.local/share/containers"_s, u"~/.local/share/Steam"_s, u"~/.local/lib"_s, u"~/.var"_s,
        u"~/snap"_s, u"~/.wine"_s, u"~/.mozilla"_s, u"~/.steam"_s, u"~/.docker"_s, u"~/.vscode"_s,
        // Drives of other systems.
        u"$Recycle.Bin"_s, u"System Volume Information"_s, u"Windows"_s, u"Program Files"_s,
        u"Program Files (x86)"_s, u"ProgramData"_s, u"AppData"_s, u"Recovery"_s, u"PerfLogs"_s,
        u"$WinREAgent"_s, u".Trashes"_s, u".Spotlight-V100"_s, u".fseventsd"_s, u"lost+found"_s,
        // Files.
        u"*.pyc"_s, u"*.o"_s, u"*.class"_s, u"*.swp"_s, u"*~"_s, u".DS_Store"_s, u"Thumbs.db"_s,
        u"desktop.ini"_s, u"pagefile.sys"_s, u"hiberfil.sys"_s, u"swapfile.sys"_s};
    return list;
}

// What the search leaves out, files and folders: names anywhere ("node_modules"), whole paths
// ("~/Videos") and name endings ("*.pyc"). Under /, the kernel's own folders always are; /run
// only holds the drives, which are places of their own.
struct LeftOut {
    QSet<QString> names;
    QSet<QString> paths{u"/proc"_s, u"/sys"_s, u"/dev"_s, u"/run"_s};
    QStringList endings;

    void add(const QString& line) {
        const QString entry = line.trimmed();
        if (entry.startsWith(u'*')) {
            endings.append(entry.sliced(1));
        } else if (entry.startsWith(u"~/"_s)) {
            paths.insert(QDir::homePath() + entry.sliced(1));
        } else if (entry.startsWith(u'/')) {
            paths.insert(entry);
        } else if (!entry.isEmpty()) {
            names.insert(entry);
        }
    }
    [[nodiscard]] bool has(const QFileInfo& file) const {
        const QString name = file.fileName();
        return names.contains(name) || paths.contains(file.filePath()) ||
               std::ranges::any_of(endings,
                                   [&name](const QString& end) { return name.endsWith(end); });
    }
};

// Where to look: the home folder and mounted drives, or the whole computer.
QStringList roots(bool wholeComputer, const LeftOut& leftOut) {
    QStringList result{wholeComputer ? u"/"_s : QDir::homePath()};
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        const QString path = volume.rootPath();
        const bool drive =
            path.startsWith(u"/run/media/"_s) ||
            (!wholeComputer && (path.startsWith(u"/media/"_s) || path.startsWith(u"/mnt/"_s)));
        if (volume.isValid() && volume.isReady() && drive && !leftOut.paths.contains(path)) {
            result.append(path);
        }
    }
    return result;
}

std::shared_ptr<const FileNames> namesUnder(const QStringList& roots, const LeftOut& leftOut,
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
            if (leftOut.has(file)) {
                continue;
            }
            const QByteArray name = file.fileName().toUtf8();
            const bool isFolder = file.isDir() && !file.isSymLink();
            names->entries.push_back({.folder = static_cast<quint32>(at),
                                      .start = static_cast<quint32>(names->text.size()),
                                      .size = static_cast<quint16>(name.size()),
                                      .isFolder = isFolder});
            names->text += name;
            if (isFolder) {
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
    LeftOut leftOut;
    if (preferences::filesLeaveOutUsual()) {
        for (const QString& line : usuallyLeftOut()) {
            leftOut.add(line);
        }
    }
    for (const QString& line : preferences::filesLeftOut().split(u'\n')) {
        leftOut.add(line);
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
