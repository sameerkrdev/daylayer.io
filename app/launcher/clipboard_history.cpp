// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboard_history.h"

#include "preferences.h"

#include <QColor>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxText = 100'000;
constexpr qsizetype kMaxRich = 500'000; // Of HTML or RTF; a larger one is left out.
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

void ClipboardHistory::addText(const QString& text, const QString& source, const QString& html,
                               const QString& rtf) {
    update();
    if (!m_paused && !m_folder.isEmpty() && !text.trimmed().isEmpty() && text.size() <= kMaxText) {
        const auto fitting = [](const QString& rich) {
            return rich.size() <= kMaxRich ? rich : QString();
        };
        add({.text = text,
             .image = {},
             .copied = {},
             .source = source,
             .html = fitting(html),
             .rtf = fitting(rtf)});
    }
}

void ClipboardHistory::addFiles(const QStringList& paths, const QString& source) {
    update();
    const QString text = paths.join(u'\n');
    if (!m_paused && !m_folder.isEmpty() && !paths.isEmpty() && text.size() <= kMaxText) {
        add({.text = text, .image = {}, .copied = {}, .files = true, .source = source});
    }
}

void ClipboardHistory::addImage(const QByteArray& png, const QString& source) {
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
    add({.text = {}, .image = path, .copied = {}, .source = source});
}

void ClipboardHistory::add(Clip clip) {
    const auto same = std::ranges::find(m_clips, clip.key(), &Clip::key);
    if (same != m_clips.end()) {
        clip.pinned = same->pinned;
        clip.title = same->title;
        // The same text again without its formatting, as Daylayer itself copies it.
        if (clip.html.isEmpty() && clip.rtf.isEmpty()) {
            clip.html = same->html;
            clip.rtf = same->rtf;
        }
        m_clips.erase(same);
    }
    clip.copied = QDateTime::currentDateTime();
    m_clips.prepend(clip);
    prune();
    save();
}

void ClipboardHistory::merge(const QList<Clip>& clips) {
    update();
    if (m_folder.isEmpty()) {
        return;
    }
    for (const Clip& clip : clips) {
        const bool fits = clip.image.isEmpty() && clip.copied.isValid() &&
                          !clip.text.trimmed().isEmpty() && clip.text.size() <= kMaxText;
        if (fits && std::ranges::find(m_clips, clip.key(), &Clip::key) == m_clips.end()) {
            m_clips.append(clip);
        }
    }
    std::ranges::stable_sort(m_clips, std::ranges::greater(), &Clip::copied);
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

void ClipboardHistory::moveToTop(const QString& key) {
    const auto found = std::ranges::find(m_clips, key, &Clip::key);
    if (found != m_clips.end()) {
        add(Clip(*found));
    }
}

void ClipboardHistory::setTitle(const QString& key, const QString& title) {
    const auto found = std::ranges::find(m_clips, key, &Clip::key);
    if (found != m_clips.end()) {
        found->title = title.trimmed();
        save();
    }
}

void ClipboardHistory::removeSince(const QDateTime& since) {
    const auto gone = [&since](const Clip& clip) { return !clip.pinned && clip.copied >= since; };
    for (const Clip& clip : std::as_const(m_clips)) {
        if (gone(clip)) {
            forget(clip);
        }
    }
    if (m_clips.removeIf(gone) > 0) {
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

bool isEmail(const QString& text) {
    static const QRegularExpression address(
        uR"(^(?:mailto:)?[\w.!#$%&'*+/=?^`{|}~-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)+$)"_s);
    return address.match(text.trimmed()).hasMatch();
}

QString agoText(const QDateTime& when, const QDateTime& now) {
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 60 * kMinute;
    constexpr int kWeek = 7;
    const qint64 seconds = when.secsTo(now);
    const qint64 days = when.date().daysTo(now.date());
    const auto tr = [](const char* text, qint64 n) {
        return QCoreApplication::translate("ClipboardHistory", text, nullptr, static_cast<int>(n));
    };
    if (seconds < kMinute) {
        return tr("Just now", -1);
    }
    if (seconds < kHour) {
        return tr("%n min ago", seconds / kMinute);
    }
    if (days == 0) {
        return tr("%n h ago", seconds / kHour);
    }
    if (days == 1) {
        return tr("Yesterday", -1);
    }
    if (days < kWeek) {
        return tr("%n days ago", days);
    }
    return QLocale().toString(when.date(), QLocale::ShortFormat);
}

QString sizeText(const Clip& clip) {
    // No plural forms without a translation, so English chooses here.
    const auto count = [](qsizetype n, const char* one, const char* many) {
        return QCoreApplication::translate("ClipboardHistory", n == 1 ? one : many).arg(n);
    };
    if (clip.files) {
        return count(clip.text.count(u'\n') + 1, "%1 file", "%1 files");
    }
    if (clip.image.isEmpty()) {
        return count(clip.text.size(), "%1 character", "%1 characters");
    }
    const QSize size = QImageReader(clip.image).size();
    return QCoreApplication::translate("ClipboardHistory", "%1 × %2, %3")
        .arg(size.width())
        .arg(size.height())
        .arg(QLocale().formattedDataSize(QFileInfo(clip.image).size(), 0,
                                         QLocale::DataSizeSIFormat));
}

bool appIgnored(const QString& name, const QString& id, const QString& list) {
    if (name.isEmpty() && id.isEmpty()) {
        return false;
    }
    constexpr QStringView kDesktop = u".desktop";
    const QStringView bareId =
        id.endsWith(kDesktop) ? QStringView(id).chopped(kDesktop.size()) : QStringView(id);
    const auto lines = QStringView(list).split(u'\n');
    return std::ranges::any_of(lines, [&](QStringView line) {
        const QStringView app = line.trimmed();
        return !app.isEmpty() && (app.compare(name, Qt::CaseInsensitive) == 0 ||
                                  app.compare(id, Qt::CaseInsensitive) == 0 ||
                                  app.compare(bareId, Qt::CaseInsensitive) == 0);
    });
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
                  .pinned = entry.value(u"pinned"_s).toBool(),
                  .files = entry.value(u"files"_s).toBool(),
                  .title = entry.value(u"title"_s).toString(),
                  .source = entry.value(u"source"_s).toString(),
                  .html = entry.value(u"html"_s).toString(),
                  .rtf = entry.value(u"rtf"_s).toString()};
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
        if (clip.files) {
            entry.insert(u"files"_s, true);
        }
        if (!clip.title.isEmpty()) {
            entry.insert(u"title"_s, clip.title);
        }
        if (!clip.source.isEmpty()) {
            entry.insert(u"source"_s, clip.source);
        }
        if (!clip.html.isEmpty()) {
            entry.insert(u"html"_s, clip.html);
        }
        if (!clip.rtf.isEmpty()) {
            entry.insert(u"rtf"_s, clip.rtf);
        }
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
