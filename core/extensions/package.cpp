// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/extensions/package.h"

#include "core/ai/private_file.h"
#include "core/ai/tools/tool.h"

#include <QByteArrayView>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringList>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kBlock = 512;
constexpr qsizetype kLongestPath = 200;

// Octal digits, as tar writes numbers. Nothing for anything else, the binary form too.
std::optional<qint64> octal(QByteArrayView field) {
    qint64 value = 0;
    bool any = false;
    for (const char c : field) {
        if (c == '\0' || c == ' ') {
            if (any) {
                break;
            }
            continue;
        }
        if (c < '0' || c > '7') {
            return std::nullopt;
        }
        any = true;
        value = (value * 8) + (c - '0'); // 12 digits at most.
    }
    return any ? std::optional(value) : std::nullopt;
}

QByteArray text(QByteArrayView field) {
    const qsizetype end = field.indexOf('\0');
    return field.first(end < 0 ? field.size() : end).toByteArray();
}

bool sumFits(QByteArrayView header) {
    constexpr qsizetype kSumAt = 148;
    constexpr qsizetype kSumSize = 8;
    qint64 sum = 0;
    for (qsizetype i = 0; i < kBlock; ++i) {
        const bool own = i >= kSumAt && i < kSumAt + kSumSize;
        sum += own ? ' ' : static_cast<unsigned char>(header.at(i));
    }
    return octal(header.sliced(kSumAt, kSumSize)) == sum;
}

} // namespace

bool isSafePath(const QString& path) {
    if (path.isEmpty() || path.size() > kLongestPath || path.contains(u'\\') ||
        path.contains(u'\n') || path != visibleText(path)) {
        return false;
    }
    const QStringList parts = path.split(u'/');
    return std::ranges::none_of(
        parts, [](const QString& part) { return part.isEmpty() || part.startsWith(u'.'); });
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one refusal per rule of the format.
std::optional<QList<PackageFile>> readPackage(const QByteArray& tar, QString& problem) {
    const auto refuse = [&problem](const QString& why) {
        problem = why;
        return std::nullopt;
    };
    if (tar.size() > kLargestPackage || tar.size() % kBlock != 0) {
        return refuse(u"The package is too large or cut off."_s);
    }
    QList<PackageFile> files;
    QSet<QString> taken; // Paths, without case.
    const QByteArrayView all(tar);
    for (qsizetype at = 0; at + kBlock <= all.size();) {
        const QByteArrayView header = all.sliced(at, kBlock);
        at += kBlock;
        if (std::ranges::all_of(header, [](char c) { return c == '\0'; })) {
            return files.isEmpty() ? refuse(u"The package is empty."_s) : std::optional(files);
        }
        const std::optional<qint64> size = octal(header.sliced(124, 12));
        const std::optional<qint64> mode = octal(header.sliced(100, 8));
        if (!sumFits(header) || !size || !mode || *size > all.size() - at) {
            return refuse(u"The package is damaged."_s);
        }
        const QByteArray above = text(header.sliced(345, 155));
        const QByteArray name = text(header.first(100));
        QString path = QString::fromUtf8(above.isEmpty() ? name : above + '/' + name);
        const char type = header.at(156);
        if (type == '5' && path.endsWith(u'/')) {
            path.chop(1);
        }
        if (!isSafePath(path)) {
            return refuse(u"The package has a path that is not allowed: %1"_s.arg(
                visibleText(path.left(kLongestPath))));
        }
        if (type == '5' && *size == 0) {
            continue; // Folders are made for their files.
        }
        if (type != '0' && type != '\0') {
            return refuse(u"The package holds something other than files: %1"_s.arg(path));
        }
        const QString key = path.toCaseFolded();
        if (taken.contains(key) || files.size() >= kMostPackageFiles) {
            return refuse(u"The package has too many files, or one of them twice."_s);
        }
        taken.insert(key);
        constexpr qint64 kOwnerRuns = 0100;
        files.append({.path = path,
                      .data = all.sliced(at, static_cast<qsizetype>(*size)).toByteArray(),
                      .runs = (*mode & kOwnerRuns) != 0});
        at += static_cast<qsizetype>((*size + kBlock - 1) / kBlock * kBlock);
    }
    return refuse(u"The package is cut off."_s);
}

QString writePackage(const QList<PackageFile>& files, const QString& folder) {
    if (QFileInfo::exists(folder) || QFileInfo(folder).isSymLink()) {
        return u"The folder %1 is in the way."_s.arg(folder);
    }
    makePrivateFolder(folder);
    for (const PackageFile& file : files) {
        const QString path = folder + u'/' + file.path;
        const bool safe = isSafePath(file.path) && QDir().mkpath(QFileInfo(path).path());
        QFile::Permissions permissions = QFile::ReadOwner | QFile::WriteOwner;
        if (file.runs) {
            permissions |= QFile::ExeOwner;
        }
        // The folder is new and holds no links, so nothing is written outside it.
        QFile out(path);
        if (!safe || !out.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
            !out.setPermissions(permissions) || out.write(file.data) != file.data.size() ||
            !out.flush()) {
            QDir(folder).removeRecursively();
            return u"Could not write %1."_s.arg(path);
        }
    }
    return {};
}

QString swapFolder(const QString& fresh, const QString& target) {
    const QString old = QFileInfo(target).path() + u"/.old-"_s + QFileInfo(target).fileName();
    QDir(old).removeRecursively();
    const bool had = QFileInfo::exists(target);
    // NOLINTNEXTLINE(readability-suspicious-call-argument): the old version steps aside.
    if (had && !QDir().rename(target, old)) {
        QDir(fresh).removeRecursively();
        return u"Could not replace %1."_s.arg(target);
    }
    if (!QDir().rename(fresh, target)) {
        if (had) {
            QDir().rename(old, target);
        }
        QDir(fresh).removeRecursively();
        return u"Could not write %1."_s.arg(target);
    }
    QDir(old).removeRecursively();
    return {};
}

void mendFolders(const QString& folder) {
    const QStringList left = QDir(folder).entryList({u".old-*"_s, u".new-*"_s},
                                                    QDir::Dirs | QDir::Hidden | QDir::NoSymLinks);
    for (const QString& name : left) {
        const QString path = folder + u'/' + name;
        const QString target = folder + u'/' + name.sliced(5);
        if (name.startsWith(u".old-") && !QFileInfo::exists(target)) {
            QDir().rename(path, target);
        } else {
            QDir(path).removeRecursively();
        }
    }
}

} // namespace daylayer::core
