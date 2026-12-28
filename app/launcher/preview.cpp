// SPDX-License-Identifier: GPL-3.0-or-later
#include "preview.h"

#include "core/files/file_search.h"
#include "core/text/qr_code.h"
#include "sources.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QLocale>
#include <QMimeDatabase>
#include <QStandardPaths>
#include <QUrl>

namespace daylayer::app::preview {

using namespace Qt::StringLiterals;

namespace {

using sources::tr;

constexpr qint64 kMaxText = 16'384;
constexpr qsizetype kMaxListed = 40;

QString thumbnailUrl(const QString& path) {
    const QString file = thumbnailFile(path);
    return file.isEmpty() ? QString() : QUrl::fromLocalFile(file).toString(QUrl::FullyEncoded);
}

QString folderListing(const QString& path) {
    const QStringList names =
        QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::DirsFirst);
    const QStringList shown = names.first(std::min(names.size(), kMaxListed));
    return shown.join(u'\n') + (names.size() > kMaxListed ? u"\n..."_s : QString());
}

QString startOf(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray start = file.read(kMaxText);
    return start.contains('\0') ? QString() : QString::fromUtf8(start);
}

QVariantMap ofFile(const QString& path) {
    const QFileInfo info(path);
    QStringList details;
    QString image;
    QString text;
    core::FileFacts facts;
    facts.name = info.fileName();
    facts.where = core::homeShortened(info.path(), QDir::homePath());
    facts.created = info.birthTime();
    facts.modified = info.lastModified();
    if (info.isDir()) {
        text = folderListing(path);
        facts.kind = tr("Folder");
        facts.items = static_cast<int>(
            QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden).size());
    } else {
        const QMimeType type = QMimeDatabase().mimeTypeForFile(info);
        details << type.comment() << QLocale().formattedDataSize(info.size());
        facts.kind = type.comment();
        facts.size = info.size();
        if (QImageReader::supportedMimeTypes().contains(type.name().toLatin1())) {
            image = QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded);
            const QSize size = QImageReader(path).size();
            if (size.isValid()) {
                details << u"%1 × %2"_s.arg(size.width()).arg(size.height());
                facts.dimensions = size;
            }
        } else {
            image = thumbnailUrl(path);
        }
        if (image.isEmpty()) {
            text = startOf(path);
        }
    }
    details << tr("Changed %1").arg(QLocale().toString(info.lastModified(), QLocale::ShortFormat));
    return {{u"title"_s, info.fileName()},
            {u"image"_s, image},
            {u"text"_s, text},
            {u"details"_s, details.join(u" · "_s)},
            {u"metadata"_s, core::fileMetadata(facts)}};
}

} // namespace

QString thumbnailFile(const QString& path) {
    const QByteArray url = QUrl::fromLocalFile(path).toEncoded();
    const QString name =
        QString::fromLatin1(QCryptographicHash::hash(url, QCryptographicHash::Md5).toHex());
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    for (const QString& size : {u"xx-large"_s, u"x-large"_s, u"large"_s, u"normal"_s}) {
        const QString file = cache + u"/thumbnails/"_s + size + u'/' + name + u".png"_s;
        if (QFile::exists(file)) {
            return file;
        }
    }
    return {};
}

QVariantMap of(const PaletteItem& item) {
    if (!item.file.isEmpty()) {
        return ofFile(item.file);
    }
    if (!item.text.isEmpty()) {
        return {{u"title"_s, item.title},
                {u"text"_s, item.text.left(kMaxText)},
                {u"metadata"_s, item.facts},
                {u"link"_s, item.link}};
    }
    return {{u"title"_s, item.title}, {u"text"_s, item.subtitle}};
}

QVariantMap largeText(const QString& text) {
    return {{u"text"_s, text.left(kMaxText)}, {u"large"_s, true}};
}

QVariantMap fullText(const QString& title, const QString& text, const QString& details) {
    return {{u"title"_s, title}, {u"text"_s, text}, {u"details"_s, details}, {u"full"_s, true}};
}

QVariantMap qrCode(const QString& text) {
    const QList<QByteArray> rows = core::qrCode(text.toUtf8());
    if (rows.isEmpty()) {
        return {};
    }
    constexpr int kBorder = 4; // Readers need it.
    const int size = static_cast<int>(rows.size()) + (2 * kBorder);
    QImage image(size, size, QImage::Format_Grayscale8);
    image.fill(Qt::white);
    for (int y = 0; y < rows.size(); ++y) {
        for (int x = 0; x < rows.size(); ++x) {
            if (rows.at(y).at(x) != 0) {
                image.setPixelColor(x + kBorder, y + kBorder, Qt::black);
            }
        }
    }
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return {{u"title"_s, tr("Scan with a phone")},
            {u"image"_s, u"data:image/png;base64,"_s + QString::fromLatin1(png.toBase64())},
            {u"details"_s, text.simplified().left(kMaxListed * 2)},
            {u"large"_s, true}};
}

} // namespace daylayer::app::preview
