// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/manifest.h"

#include <QByteArray>
#include <QDate>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

// The store's signed list of extensions (ADR 0010). store/scripts/store.py writes it.
namespace daylayer::core {

inline constexpr qsizetype kLargestIndex = 10'000'000;
inline constexpr qsizetype kLargestPicture = 1'000'000;

// Whether `signature` is the Ed25519 signature of `data` by the owner of `key`: 64 and 32 bytes.
// False for a key or signature of another size, an empty key too.
[[nodiscard]] bool isSigned(const QByteArray& data, const QByteArray& signature,
                            const QByteArray& key);

// A file beside the index. What is downloaded is used only when size and checksum are right.
struct StoreFile {
    QString name; // "branch-name-1.0.0.tar".
    qint64 size = 0;
    QByteArray sha256; // As small hexadecimal digits.

    [[nodiscard]] bool isRight(const QByteArray& data) const;
};

struct StoreEntry {
    ExtensionManifest manifest;
    StoreFile package;
    QList<StoreFile> pictures; // PNG.
    QString source;            // Where its code can be read.
    QDate published;
    QString withdrawn; // Why it was taken out; empty for one that can be installed.
};

struct StoreIndex {
    int serial = 0; // Goes up with every list, so that an older one is noticed.
    QDate made;
    QList<StoreEntry> entries;
    // Why, by id: of all that must not run, those left out of `entries` too.
    QHash<QString, QString> withdrawn;
    int skipped = 0; // Those this Daylayer cannot read, such as for a later protocol.
};

// Only after isSigned(). An entry that is wrong is left out; a wrong list is none.
[[nodiscard]] std::optional<StoreIndex> parseIndex(const QByteArray& json, QString& problem);

// Whether the data is a PNG of at most `longest` pixels on a side, by its header.
[[nodiscard]] bool isSmallPng(const QByteArray& data, int longest);

} // namespace daylayer::core
