// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/extensions/store_index.h"

#include "core/ai/tools/tool.h"
#include "core/extensions/field_reader.h"
#include "core/extensions/package.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QtEndian>

#include <openssl/evp.h>

#include <memory>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Need = FieldReader::Need;

constexpr qsizetype kKeySize = 32;
constexpr qsizetype kSignatureSize = 64;
constexpr qsizetype kMostEntries = 5'000;
constexpr qsizetype kMostPictures = 6;
constexpr qsizetype kLongestText = 500;

StoreFile parseFile(const QJsonObject& object, const QString& where, qint64 largest,
                    QString& problem) {
    FieldReader reader(object, where, problem);
    StoreFile file;
    file.name = reader.raw("name"_L1, kLongestText, Need::Required);
    file.size = reader.number("size"_L1, 1, static_cast<int>(largest));
    file.sha256 = reader.raw("sha256"_L1, kLongestText, Need::Required).toLatin1();
    // One plain name: it becomes the end of an address.
    static const QRegularExpression plain(u"^[a-z0-9][a-z0-9.-]{0,99}$"_s);
    static const QRegularExpression sum(u"^[0-9a-f]{64}$"_s);
    if (!plain.match(file.name).hasMatch() || file.name.contains(u".."_s)) {
        reader.failField("name"_L1, u"is not a plain name"_s);
    }
    if (!sum.match(QString::fromLatin1(file.sha256)).hasMatch()) {
        reader.failField("sha256"_L1, u"is not a checksum"_s);
    }
    reader.finish();
    return file;
}

QDate parseDay(FieldReader& reader, QLatin1StringView name) {
    const QDate day =
        QDate::fromString(reader.raw(name, kLongestText, Need::Required), Qt::ISODate);
    if (!day.isValid()) {
        reader.failField(name, u"must be a date such as 2026-12-22"_s);
    }
    return day;
}

std::optional<StoreEntry> parseEntry(const QJsonObject& object) {
    QString problem;
    const std::optional<ExtensionManifest> manifest =
        parseManifest(object.value("manifest"_L1).toObject(), problem);
    if (!manifest) {
        return std::nullopt;
    }
    FieldReader reader(object, {}, problem);
    StoreEntry entry;
    entry.manifest = *manifest;
    (void)reader.object("manifest"_L1); // Read above.
    entry.package = parseFile(reader.object("package"_L1), u"package"_s, kLargestPackage, problem);
    const QJsonArray pictures = reader.array("pictures"_L1, kMostPictures);
    for (const QJsonValueConstRef picture : pictures) {
        entry.pictures.append(
            parseFile(picture.toObject(), u"pictures"_s, kLargestPicture, problem));
    }
    entry.source = reader.raw("source"_L1, kLongestText, Need::Required);
    const QUrl source(entry.source, QUrl::StrictMode);
    if (source.scheme() != u"https" || !mayOpen({u"*"_s}, source)) {
        reader.failField("source"_L1, u"must be an https address"_s);
    }
    entry.published = parseDay(reader, "published"_L1);
    entry.withdrawn = reader.line("withdrawn"_L1, kLongestText);
    reader.finish();
    return problem.isEmpty() ? std::optional(entry) : std::nullopt;
}

} // namespace

bool isSigned(const QByteArray& data, const QByteArray& signature, const QByteArray& key) {
    if (key.size() != kKeySize || signature.size() != kSignatureSize) {
        return false;
    }
    const auto bytes = [](const QByteArray& array) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): as OpenSSL wants bytes.
        return reinterpret_cast<const unsigned char*>(array.constData());
    };
    const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> known(
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, bytes(key), kKeySize),
        &EVP_PKEY_free);
    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> check(EVP_MD_CTX_new(),
                                                                        &EVP_MD_CTX_free);
    return known && check &&
           EVP_DigestVerifyInit(check.get(), nullptr, nullptr, nullptr, known.get()) == 1 &&
           EVP_DigestVerify(check.get(), bytes(signature), kSignatureSize, bytes(data),
                            static_cast<std::size_t>(data.size())) == 1;
}

bool StoreFile::isRight(const QByteArray& data) const {
    return data.size() == size &&
           QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() == sha256;
}

std::optional<StoreIndex> parseIndex(const QByteArray& json, QString& problem) {
    problem.clear();
    const std::optional<QJsonObject> object = readObject(json, kLargestIndex, problem);
    if (!object) {
        return std::nullopt;
    }
    FieldReader reader(*object, {}, problem);
    StoreIndex index;
    if (reader.number("format"_L1, 1, 1'000) != 1 && problem.isEmpty()) {
        problem = u"the list needs a newer Daylayer"_s;
        return std::nullopt;
    }
    index.serial = reader.number("serial"_L1, 1, 1'000'000'000);
    index.made = parseDay(reader, "made"_L1);
    const QJsonArray entries = reader.array("extensions"_L1, kMostEntries);
    QSet<QString> seen;
    for (const QJsonValueConstRef value : entries) {
        // Also of an entry that this Daylayer cannot read: what must not run is still turned off.
        const QString id = value["manifest"_L1]["id"_L1].toString();
        const QString why = value["withdrawn"_L1].toString();
        if (isExtensionId(id) && !why.isEmpty()) {
            index.withdrawn.insert(id, visibleText(why.left(kLongestText)));
        }
        const std::optional<StoreEntry> entry = parseEntry(value.toObject());
        if (!entry || seen.contains(entry->manifest.id)) {
            ++index.skipped;
            continue;
        }
        seen.insert(entry->manifest.id);
        index.entries.append(*entry);
    }
    reader.finish();
    return problem.isEmpty() ? std::optional(index) : std::nullopt;
}

bool isSmallPng(const QByteArray& data, int longest) {
    constexpr qsizetype kHead = 24; // The signature, then length, "IHDR", width and height.
    if (data.size() < kHead || !data.startsWith("\x89PNG\r\n\x1a\n") ||
        data.sliced(12, 4) != "IHDR") {
        return false;
    }
    const auto width = qFromBigEndian<quint32>(data.sliced(16).constData());
    const auto height = qFromBigEndian<quint32>(data.sliced(20).constData());
    const auto most = static_cast<quint32>(longest);
    return width > 0 && height > 0 && width <= most && height <= most;
}

} // namespace daylayer::core
