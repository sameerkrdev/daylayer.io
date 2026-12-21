// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboard_history.h"

#include "preferences.h"

#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxText = 100'000;
constexpr qsizetype kMaxImage = qsizetype{20} * 1024 * 1024; // Bytes of PNG.
constexpr auto kPrivate = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QString folderFor(bool keep) {
    return keep ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                      u"/daylayer/clipboard"_s
                : QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) +
                      u"/daylayer-clipboard"_s;
}

bool makePrivate(const QString& folder) {
    return QDir().mkpath(folder) && QFile::setPermissions(folder, kPrivate | QFileDevice::ExeOwner);
}

} // namespace

ClipboardHistory::ClipboardHistory() {
    // A history that lasted until Daylayer ended leaves nothing behind.
    QDir(folderFor(false)).removeRecursively();
    update();
}

void ClipboardHistory::addText(const QString& text) {
    update();
    if (!m_paused && !m_folder.isEmpty() && !text.trimmed().isEmpty() && text.size() <= kMaxText) {
        add({.text = text, .image = {}, .copied = {}});
    }
}

void ClipboardHistory::addImage(const QByteArray& png) {
    update();
    if (m_paused || m_folder.isEmpty() || png.isEmpty() || png.size() > kMaxImage) {
        return;
    }
    // Named by its content: the same picture copied again is the same file.
    const QString path =
        m_folder + u'/' +
        QString::fromLatin1(QCryptographicHash::hash(png, QCryptographicHash::Sha256).toHex()) +
        u".png"_s;
    if (!QFileInfo::exists(path)) {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(png) != png.size() || !file.commit()) {
            return;
        }
        QFile::setPermissions(path, kPrivate);
    }
    add({.text = {}, .image = path, .copied = {}});
}

void ClipboardHistory::add(Clip clip) {
    const auto same = std::ranges::find(m_clips, clip.key(), &Clip::key);
    if (same != m_clips.end()) {
        clip.pinned = same->pinned;
        m_clips.erase(same);
    }
    clip.copied = QDateTime::currentDateTime();
    m_clips.prepend(clip);
    prune();
    save();
}

void ClipboardHistory::remove(const QString& key) {
    const auto found = std::ranges::find(m_clips, key, &Clip::key);
    if (found != m_clips.end()) {
        forget(*found);
        m_clips.erase(found);
        save();
    }
}

void ClipboardHistory::setPinned(const QString& key, bool pinned) {
    const auto found = std::ranges::find(m_clips, key, &Clip::key);
    if (found != m_clips.end()) {
        found->pinned = pinned;
        save();
    }
}

void ClipboardHistory::clear() {
    for (const Clip& clip : std::as_const(m_clips)) {
        if (!clip.pinned) {
            forget(clip);
        }
    }
    m_clips.removeIf([](const Clip& clip) { return !clip.pinned; });
    save();
}

QString colourOf(const QString& text) {
    const QString trimmed = text.trimmed();
    static const QRegularExpression hex(u"^#(?:[0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$"_s,
                                        QRegularExpression::CaseInsensitiveOption);
    if (hex.match(trimmed).hasMatch()) {
        constexpr qsizetype kWithAlpha = 9;
        // CSS writes the alpha last, Qt first.
        return QColor(trimmed.size() == kWithAlpha ? u'#' + trimmed.mid(7) + trimmed.mid(1, 6)
                                                   : trimmed)
            .name(QColor::HexArgb);
    }
    static const QRegularExpression function(
        uR"(^(rgb|hsl)a?\(\s*(\d{1,3})\s*,\s*(\d{1,3})(%?)\s*,\s*(\d{1,3})(%?)\s*(?:,\s*(?:0|1|0?\.\d+|\d{1,3}%)\s*)?\)$)"_s,
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = function.match(trimmed);
    if (!match.hasMatch()) {
        return {};
    }
    const int first = match.captured(2).toInt();
    const int second = match.captured(3).toInt();
    const int third = match.captured(5).toInt();
    constexpr int kByte = 255;
    constexpr int kPercent = 100;
    constexpr int kDegrees = 360;
    if (match.captured(1).compare(u"rgb", Qt::CaseInsensitive) == 0) {
        if (!match.captured(4).isEmpty() || !match.captured(6).isEmpty() || first > kByte ||
            second > kByte || third > kByte) {
            return {};
        }
        return QColor(first, second, third).name(QColor::HexArgb);
    }
    if (first > kDegrees || second > kPercent || third > kPercent) {
        return {};
    }
    return QColor::fromHslF(static_cast<float>(first % kDegrees) / kDegrees,
                            static_cast<float>(second) / kPercent,
                            static_cast<float>(third) / kPercent)
        .name(QColor::HexArgb);
}

bool isLink(const QString& text) {
    const QString trimmed = text.trimmed();
    static const QRegularExpression space(u"\\s"_s);
    if (trimmed.contains(space)) {
        return false;
    }
    const QUrl url(trimmed, QUrl::StrictMode);
    return url.isValid() && (url.scheme() == u"http" || url.scheme() == u"https") &&
           !url.host().isEmpty();
}

QList<Clip> ClipboardHistory::clips() const {
    QList<Clip> result = m_clips;
    std::ranges::stable_partition(result, &Clip::pinned);
    return result;
}

void ClipboardHistory::update() {
    if (!preferences::paletteClipboard()) {
        m_clips.clear();
        QDir(folderFor(true)).removeRecursively();
        QDir(folderFor(false)).removeRecursively();
        m_folder.clear();
        return;
    }
    const bool keep = preferences::clipboardKeep();
    const QString folder = folderFor(keep);
    bool changed = false;
    if (folder != m_folder) {
        if (!makePrivate(folder)) {
            return;
        }
        for (Clip& clip : m_clips) {
            if (!clip.image.isEmpty()) {
                const QString moved = folder + u'/' + QFileInfo(clip.image).fileName();
                QFile::rename(clip.image, moved);
                clip.image = moved;
            }
        }
        const bool first = m_folder.isEmpty();
        if (!first) {
            QDir(m_folder).removeRecursively(); // The old place, with its list of texts.
        }
        m_folder = folder;
        m_keep = keep;
        if (first && keep) {
            load();
        }
        changed = true;
    }
    if (prune() || changed) {
        save();
    }
}

void ClipboardHistory::forget(const Clip& clip) {
    if (!clip.image.isEmpty()) {
        QFile::remove(clip.image);
    }
}

bool ClipboardHistory::prune() {
    const int most = preferences::clipboardMost();
    const int days = preferences::clipboardDays();
    const QDateTime oldest = QDateTime::currentDateTime().addDays(-days);
    int kept = 0;
    bool changed = false;
    for (auto clip = m_clips.begin(); clip != m_clips.end();) {
        if (!clip->pinned && (++kept > most || (days > 0 && clip->copied < oldest))) {
            forget(*clip);
            clip = m_clips.erase(clip);
            changed = true;
        } else {
            ++clip;
        }
    }
    return changed;
}

void ClipboardHistory::load() {
    QFile file(m_folder + u"/history.json"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonArray saved = QJsonDocument::fromJson(file.readAll()).array();
    for (const auto& value : saved) {
        const QJsonObject entry = value.toObject();
        Clip clip{.text = entry.value(u"text"_s).toString(),
                  .image = {},
                  .copied = QDateTime::fromString(entry.value(u"copied"_s).toString(), Qt::ISODate),
                  .pinned = entry.value(u"pinned"_s).toBool()};
        if (const QString image = entry.value(u"image"_s).toString(); !image.isEmpty()) {
            clip.image = m_folder + u'/' + QFileInfo(image).fileName(); // A name, not a path.
            if (!QFileInfo::exists(clip.image)) {
                continue;
            }
        } else if (clip.text.isEmpty()) {
            continue;
        }
        m_clips.append(clip);
    }
}

void ClipboardHistory::save() const {
    if (!m_keep || m_folder.isEmpty()) {
        return;
    }
    QJsonArray saved;
    for (const Clip& clip : m_clips) {
        QJsonObject entry{{u"copied"_s, clip.copied.toString(Qt::ISODate)},
                          {u"pinned"_s, clip.pinned}};
        if (clip.image.isEmpty()) {
            entry.insert(u"text"_s, clip.text);
        } else {
            entry.insert(u"image"_s, QFileInfo(clip.image).fileName());
        }
        saved.append(entry);
    }
    const QString path = m_folder + u"/history.json"_s;
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) &&
        file.write(QJsonDocument(saved).toJson(QJsonDocument::Compact)) >= 0 && file.commit()) {
        QFile::setPermissions(path, kPrivate);
    }
}

} // namespace daylayer::app
