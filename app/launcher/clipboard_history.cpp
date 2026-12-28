// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboard_history.h"

#include "core/crypto/sealed.h"
#include "preferences.h"

#include <QColor>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMessageAuthenticationCode>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <optional>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxText = 100'000;
constexpr qsizetype kMaxRich = 500'000; // Of HTML or RTF; a larger one is left out.
constexpr qsizetype kMaxImage = qsizetype{20} * 1024 * 1024; // Bytes of PNG.
constexpr auto kPrivate = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QString pictureFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) +
           u"/daylayer-clipboard"_s;
}
QString vaultFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/clipboard"_s;
}
QString vaultFile() {
    return vaultFolder() + u"/history.sealed"_s;
}
QString plainFile() { // Before ADR 0031.
    return vaultFolder() + u"/history.json"_s;
}

constexpr QByteArrayView kListKind("clipboard history");

QByteArray pictureKind(const QString& name) {
    return "clipboard picture " + name.toLatin1();
}

std::optional<QByteArray> readFile(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    return file.readAll();
}

bool writeFile(const QString& path, const QByteArray& bytes) {
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.setPermissions(kPrivate) &&
           file.write(bytes) == bytes.size() && file.commit();
}

QJsonObject toJson(const Clip& clip) {
    QJsonObject entry{{u"copied"_s, clip.copied.toString(Qt::ISODate)}, {u"pinned"_s, clip.pinned}};
    const auto add = [&entry](const QString& name, const QString& value) {
        if (!value.isEmpty()) {
            entry.insert(name, value);
        }
    };
    if (clip.files) {
        entry.insert(u"files"_s, true);
    }
    if (clip.times > 1) {
        entry.insert(u"times"_s, clip.times);
    }
    add(u"first"_s, clip.first.toString(Qt::ISODate));
    add(u"title"_s, clip.title);
    add(u"source"_s, clip.source);
    add(u"html"_s, clip.html);
    add(u"rtf"_s, clip.rtf);
    if (clip.image.isEmpty()) {
        entry.insert(u"text"_s, clip.text);
    } else {
        entry.insert(u"image"_s, QFileInfo(clip.image).fileName());
    }
    return entry;
}

Clip clipFrom(const QJsonObject& entry, const QString& folder) {
    // A name, not a path.
    const QString image = QFileInfo(entry.value(u"image"_s).toString()).fileName();
    return {.text = entry.value(u"text"_s).toString(),
            .image = image.isEmpty() ? QString() : folder + u'/' + image,
            .copied = QDateTime::fromString(entry.value(u"copied"_s).toString(), Qt::ISODate),
            .pinned = entry.value(u"pinned"_s).toBool(),
            .files = entry.value(u"files"_s).toBool(),
            .title = entry.value(u"title"_s).toString(),
            .source = entry.value(u"source"_s).toString(),
            .html = entry.value(u"html"_s).toString(),
            .rtf = entry.value(u"rtf"_s).toString(),
            .times = std::max(1, entry.value(u"times"_s).toInt(1)),
            .first = QDateTime::fromString(entry.value(u"first"_s).toString(), Qt::ISODate)};
}

bool makePrivate(const QString& folder) {
    return QDir().mkpath(folder) && QFile::setPermissions(folder, kPrivate | QFileDevice::ExeOwner);
}

} // namespace

ClipboardHistory::ClipboardHistory() {
    // A history that lasted until Daylayer ended leaves nothing behind.
    QDir(pictureFolder()).removeRecursively();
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
    // Named by what it shows: the same picture copied again is the same file, also when the program
    // that copied it, such as Daylayer itself, packed it in another way.
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const QImage image = QImage::fromData(png).convertToFormat(QImage::Format_RGBA8888);
    if (image.isNull()) {
        hash.addData(png);
    } else {
        hash.addData(QByteArray::number(image.width()));
        hash.addData(QByteArrayView(image.constBits(), image.sizeInBytes()));
    }
    const QString path = m_folder + u'/' + QString::fromLatin1(hash.result().toHex()) + u".png"_s;
    if (!QFileInfo::exists(path)) {
        if (!writeFile(path, png)) {
            return;
        }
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
        // The palette meets what is copied each time it opens: the same in a row counts once.
        clip.times = same->times + (same == m_clips.begin() ? 0 : clip.times);
        clip.first = same->first.isValid() ? same->first : same->copied;
        m_clips.erase(same);
    }
    clip.copied = QDateTime::currentDateTime();
    if (!clip.first.isValid()) {
        clip.first = clip.copied;
    }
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
        Clip moved = *found;
        moved.times = 0; // It is no new copy.
        add(moved);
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
    m_clips.removeIf(gone);
    QJsonArray unread;
    for (const QJsonValueConstRef value : std::as_const(m_unread)) {
        const Clip clip = clipFrom(value.toObject(), m_folder);
        if (gone(clip)) {
            forget(clip);
        } else {
            unread.append(value);
        }
    }
    m_unread = unread;
    if (needsKey()) { // The kept ones go once they can be read.
        m_forget = m_forget ? std::min(*m_forget, since) : since;
    }
    save();
}

void ClipboardHistory::clear() {
    removeSince({}); // No time is before all others.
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

QString dayGroup(const QDateTime& when, const QDateTime& now) {
    constexpr int kWeek = 7;
    constexpr int kMonth = 30;
    const qint64 days = when.date().daysTo(now.date());
    const char* name = "Older";
    if (days <= 0) {
        name = "Today";
    } else if (days == 1) {
        name = "Yesterday";
    } else if (days <= kWeek) {
        name = "Last 7 days";
    } else if (days <= kMonth) {
        name = "Last 30 days";
    }
    return QCoreApplication::translate("ClipboardHistory", name);
}

bool sequenceRestarts(const QDateTime& lastPaste, const QDateTime& newestCopy, const QDateTime& now,
                      int seconds) {
    return !lastPaste.isValid() || lastPaste.secsTo(now) > seconds || newestCopy > lastPaste;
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

void ClipboardHistory::forgetAll() {
    m_clips.clear();
    m_unread = {};
    m_forget.reset();
    QDir(vaultFolder()).removeRecursively();
    QDir(pictureFolder()).removeRecursively();
    m_folder.clear();
    m_keep = false;
    m_open = false;
    update();
}

void ClipboardHistory::update() {
    if (!preferences::paletteClipboard()) {
        return; // The feature is off: nothing new, and nothing is lost.
    }
    if (m_folder.isEmpty()) {
        if (!makePrivate(pictureFolder())) {
            return;
        }
        m_folder = pictureFolder();
    }
    const bool keep = preferences::clipboardKeep();
    if (m_keep && !keep) { // Turned off just now: what was kept goes, the clips stay.
        QDir(vaultFolder()).removeRecursively();
        m_unread = {};
        m_open = false;
    }
    m_keep = keep;
    if (prune()) {
        save();
    }
}

bool ClipboardHistory::hasVault() {
    return QFileInfo::exists(vaultFile());
}

QString ClipboardHistory::putVaultAside() {
    const QString name = vaultFolder() + u"-unreadable-"_s +
                         QDateTime::currentDateTime().toString(u"yyyy-MM-dd-HH-mm-ss"_s);
    return QDir().rename(vaultFolder(), name) ? name : QString();
}

QString ClipboardHistory::sealedName(const QString& picture) const {
    const QByteArray name = QFileInfo(picture).fileName().toUtf8();
    return QString::fromLatin1(QMessageAuthenticationCode::hash("picture name " + name, m_key,
                                                                QCryptographicHash::Sha256)
                                   .toHex()) +
           u".sealed"_s;
}

bool ClipboardHistory::sealPicture(const QString& picture) const {
    const QString name = sealedName(picture);
    const QString path = vaultFolder() + u'/' + name;
    if (QFileInfo::exists(path)) {
        return true;
    }
    const auto plain = readFile(picture);
    const QByteArray sealed = plain ? core::seal(m_key, pictureKind(name), *plain) : QByteArray();
    return !sealed.isEmpty() && writeFile(path, sealed);
}

bool ClipboardHistory::unsealPicture(const QString& picture) const {
    const QString name = sealedName(picture);
    const auto sealed = readFile(vaultFolder() + u'/' + name);
    const auto plain = sealed ? core::unseal(m_key, pictureKind(name), *sealed) : std::nullopt;
    return plain && writeFile(picture, *plain);
}

void ClipboardHistory::takeKept(const Clip& clip) {
    const auto same = std::ranges::find(m_clips, clip.key(), &Clip::key);
    if (same == m_clips.end()) {
        m_clips.append(clip);
        return;
    }
    same->pinned = same->pinned || clip.pinned;
    if (same->title.isEmpty()) {
        same->title = clip.title;
    }
}

// The history from before it was encrypted. False when something of it could not be read.
bool ClipboardHistory::loadPlain() {
    const auto bytes = readFile(plainFile());
    const QJsonDocument document = QJsonDocument::fromJson(bytes.value_or(QByteArray()));
    if (!document.isArray()) {
        return false;
    }
    const QJsonArray saved = document.array();
    // NOLINTNEXTLINE(readability-use-anyofallof): it also takes each clip.
    for (const QJsonValueConstRef value : saved) {
        const Clip clip = clipFrom(value.toObject(), m_folder);
        const QString before = vaultFolder() + u'/' + QFileInfo(clip.image).fileName();
        if (clip.image.isEmpty() ? clip.text.isEmpty() : !QFileInfo::exists(before)) {
            continue;
        }
        if (!clip.image.isEmpty()) {
            const auto picture = readFile(before);
            if (!picture || !writeFile(clip.image, *picture)) {
                return false;
            }
        }
        takeKept(clip);
    }
    return true;
}

// Removes the history from before it was encrypted, once all of it can be read back from the disk.
bool ClipboardHistory::dropPlain() const {
    const auto sealed = readFile(vaultFile());
    const bool safe = sealed && core::unseal(m_key, kListKind, *sealed).has_value() &&
                      std::ranges::all_of(m_clips, [this](const Clip& clip) {
                          if (clip.image.isEmpty()) {
                              return true;
                          }
                          const QString name = sealedName(clip.image);
                          const auto sealedPicture = readFile(vaultFolder() + u'/' + name);
                          const auto picture =
                              sealedPicture ? core::unseal(m_key, pictureKind(name), *sealedPicture)
                                            : std::nullopt;
                          return picture && picture == readFile(clip.image);
                      });
    if (!safe) {
        return false;
    }
    QDir folder(vaultFolder());
    bool gone = true;
    for (const QString& picture : folder.entryList({u"*.png"_s}, QDir::Files)) {
        gone = folder.remove(picture) && gone;
    }
    return gone && QFile::remove(plainFile()); // Last, as it says that there are some.
}

// Whether the user forgot this clip while the vault was closed. Its picture goes now.
bool ClipboardHistory::dropForgotten(const Clip& clip) const {
    if (!m_forget || clip.pinned || clip.copied < *m_forget) {
        return false;
    }
    if (!clip.image.isEmpty()) {
        QFile::remove(vaultFolder() + u'/' + sealedName(clip.image));
    }
    return true;
}

ClipboardHistory::Opened ClipboardHistory::openVault(const QByteArray& key) {
    if (!needsKey() || m_folder.isEmpty()) {
        return Opened::Yes;
    }
    if (!makePrivate(vaultFolder())) {
        return Opened::Failed;
    }
    QJsonArray kept;
    if (hasVault()) {
        const auto sealed = readFile(vaultFile());
        const auto plain = sealed ? core::unseal(key, kListKind, *sealed) : std::nullopt;
        const QJsonDocument document = QJsonDocument::fromJson(plain.value_or(QByteArray()));
        if (!document.isArray()) {
            return Opened::Unreadable;
        }
        kept = document.array();
    }
    m_key = key;
    m_unread = {};
    // shortcut: all pictures are in /run/user while Daylayer runs, as they are for a history that
    // is not kept; read each when it is shown, once that takes too much memory.
    for (const QJsonValueConstRef value : std::as_const(kept)) {
        const Clip clip = clipFrom(value.toObject(), m_folder);
        if (clip.key().isEmpty() ||
            (!clip.image.isEmpty() &&
             !QFileInfo::exists(vaultFolder() + u'/' + sealedName(clip.image)))) {
            continue;
        }
        if (dropForgotten(clip)) {
            continue;
        }
        if (!clip.image.isEmpty() && !QFileInfo::exists(clip.image) && !unsealPicture(clip.image)) {
            m_unread.append(value); // Perhaps there is no room now.
        } else {
            takeKept(clip);
        }
    }
    m_forget.reset();
    const bool hadPlain = QFileInfo::exists(plainFile());
    bool moved = !hadPlain || loadPlain();
    std::ranges::stable_sort(m_clips, std::ranges::greater(), &Clip::copied);
    m_open = true;
    prune();
    save();
    if (!m_saved) {
        return Opened::Failed;
    }
    moved = moved && (!hadPlain || dropPlain());
    return moved ? Opened::Yes : Opened::PlainLeft;
}

void ClipboardHistory::forget(const Clip& clip) const {
    if (!clip.image.isEmpty()) {
        if (m_open) {
            QFile::remove(vaultFolder() + u'/' + sealedName(clip.image));
        }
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

void ClipboardHistory::save() {
    if (!m_keep || !m_open) {
        return;
    }
    QJsonArray list = m_unread;
    m_saved = true;
    for (const Clip& clip : std::as_const(m_clips)) {
        if (!clip.image.isEmpty() && !sealPicture(clip.image)) {
            m_saved = false;
        }
        list.append(toJson(clip));
    }
    const QByteArray sealed =
        core::seal(m_key, kListKind, QJsonDocument(list).toJson(QJsonDocument::Compact));
    m_saved = !sealed.isEmpty() && writeFile(vaultFile(), sealed) && m_saved;
}

} // namespace daylayer::app
