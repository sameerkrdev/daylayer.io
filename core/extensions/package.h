// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

// The file an extension comes in (ADR 0010): a plain tar, not compressed, with files and folders
// only. store/scripts/store.py writes it.
namespace daylayer::core {

inline constexpr qint64 kLargestPackage = 10'000'000;
inline constexpr qsizetype kMostPackageFiles = 1'000;

struct PackageFile {
    QString path; // "src/main.py".
    QByteArray data;
    bool runs = false; // The user may start it.
};

// Whether a path in a package, a manifest or a pull request stays in its folder: "a/b.txt", without
// empty, hidden, "." or ".." parts, backslashes or characters that are not to be seen.
[[nodiscard]] bool isSafePath(const QString& path);

// Every file, or nothing with the problem. Links, devices, paths that leave the folder, a path that
// comes twice, and more than the limits are problems.
[[nodiscard]] std::optional<QList<PackageFile>> readPackage(const QByteArray& tar,
                                                            QString& problem);

// Writes them below `folder`, which is made new: it must not exist. Gives what went wrong, and
// leaves nothing behind then.
[[nodiscard]] QString writePackage(const QList<PackageFile>& files, const QString& folder);

// Puts the finished folder `fresh` in the place of `target`: whole, or not at all.
[[nodiscard]] QString swapFolder(const QString& fresh, const QString& target);
// Brings back what a swap that was cut off left behind in `folder`.
void mendFolders(const QString& folder);

} // namespace daylayer::core
