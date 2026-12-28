// SPDX-License-Identifier: GPL-3.0-or-later
#include "backup.h"

#include "core/backup/backup.h"
#include "core/palette/palette_store.h"
#include "core/theme/theme.h"
#include "encryption.h"
#include "launcher/launch.h"
#include "launcher/launcher.h"
#include "launcher/sources.h"
#include "output_files.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "preferences.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QMetaProperty>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMaxFile = qint64{128} << 20;
constexpr qsizetype kSafetyCopies = 5;
constexpr qsizetype kChangesShown = 12;

// Sections that are fields of the palette's file, under the same name.
const QStringList& storeSections() {
    static const QStringList sections{
        u"aliases"_s,   u"shortcuts"_s, u"favorites"_s,     u"hidden"_s,      u"fallbacks"_s,
        u"groups"_s,    u"snippets"_s,  u"links"_s,         u"sites"_s,       u"uses"_s,
        u"reminders"_s, u"todos"_s,     u"fallbackOrder"_s, u"fallbacksOff"_s};
    return sections;
}

// Preferences that belong to the themes, and ones that say what this computer has shown already.
bool isThemePreference(const QString& name) {
    return name == u"themes" || name == u"themeLight" || name == u"themeDark";
}
bool staysHere(const QString& name) {
    // What this computer remembers of the clipboard is its own choice; one of these deletes it.
    return name == u"tourSeen" || name == u"paletteTip" || name == u"clipboardEnabled" ||
           name == u"paletteClipboard" || name == u"clipboardKeep";
}

bool goodKeys(const QString& keys) {
    constexpr qsizetype kMost = 40;
    return keys.size() <= kMost && std::ranges::all_of(keys, [](QChar c) { return c.isPrint(); });
}

// Only the user may read it: it can hold snippets and copied text.
bool writePrivate(const QString& path, const QByteArray& data) {
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) &&
           file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) && file.write(data) >= 0 &&
           file.commit();
}

QString versionNow() {
    return QCoreApplication::applicationVersion();
}

QStringList partIds(bool withPrivate) {
    QStringList ids;
    for (const core::BackupPart& part : core::backupParts()) {
        if (withPrivate || !part.isPrivate) {
            ids.append(part.id);
        }
    }
    return ids;
}

// "paletteClearQuery" becomes "Palette clear query".
QString spaced(const QString& name) {
    static const QRegularExpression capital(u"([a-z])([A-Z])"_s);
    QString text = QString(name).replace(capital, u"\\1 \\2"_s).toLower();
    if (!text.isEmpty()) {
        text[0] = text.at(0).toUpper();
    }
    return text;
}

QJsonObject clipToJson(const Clip& clip) {
    return {{u"text"_s, clip.text},     {u"copied"_s, clip.copied.toString(Qt::ISODate)},
            {u"pinned"_s, clip.pinned}, {u"files"_s, clip.files},
            {u"title"_s, clip.title},   {u"source"_s, clip.source}};
}

QList<Clip> clipsFrom(const QJsonArray& list) {
    QList<Clip> clips;
    for (const QJsonValue value : list) {
        const QJsonObject clip = value.toObject();
        clips.append(
            {.text = clip.value(u"text"_s).toString(),
             .image = {},
             .copied = QDateTime::fromString(clip.value(u"copied"_s).toString(), Qt::ISODate),
             .pinned = clip.value(u"pinned"_s).toBool(),
             .files = clip.value(u"files"_s).toBool(),
             .title = clip.value(u"title"_s).toString(),
             .source = clip.value(u"source"_s).toString()});
    }
    return clips;
}

// The themes among them that pass the check an imported theme file has to pass.
QJsonArray goodThemes(const QJsonArray& list) {
    QJsonArray good;
    for (const QJsonValue value : list) {
        const QJsonObject theme = value.toObject();
        core::ThemeColors colors;
        const QJsonObject given = theme.value(u"colors"_s).toObject();
        for (auto it = given.begin(); it != given.end(); ++it) {
            colors.insert(it.key(), it.value().toString());
        }
        const core::ReadTheme read =
            core::themeFromJson(core::themeToJson({.name = theme.value(u"name"_s).toString(),
                                                   .dark = theme.value(u"dark"_s).toBool(),
                                                   .colors = colors}));
        if (read.error.isEmpty()) {
            good.append(theme);
        }
    }
    return good;
}

QStringList scriptNames() {
    QStringList names;
    for (const QString& folder : sources::scriptFolders()) {
        names += QDir(folder).entryList(QDir::Files | QDir::Executable, QDir::Name);
    }
    names.removeDuplicates();
    return names;
}

QString defaultFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
           u"/Daylayer backups"_s;
}

} // namespace

Backup::Backup(QQmlEngine& engine, core::PaletteStore& store, PaletteModel& palette,
               Launcher& launcher, QObject* parent)
    : QObject(parent), m_engine(engine), m_store(store), m_palette(palette), m_launcher(launcher) {
    using namespace std::chrono_literals;
    connect(&m_schedule, &QTimer::timeout, this, [this] { runSchedule(); });
    m_schedule.start(1h);
    QTimer::singleShot(1min, this, [this] { runSchedule(); });
}

bool Backup::canEncrypt() {
    return encryption::available();
}

QVariantList Backup::parts() {
    const QHash<QString, std::pair<QString, QString>> texts{
        {u"settings"_s, {tr("Settings"), tr("Everything in this window, extensions included")}},
        {u"names"_s, {tr("Aliases"), {}}},
        {u"keys"_s, {tr("Keys"), tr("Of Daylayer and of commands")}},
        {u"favorites"_s,
         {tr("Favourites and groups"),
          tr("Also hidden commands, and what typed text is used for")}},
        {u"snippets"_s, {tr("Snippets"), {}}},
        {u"links"_s, {tr("Quick links"), tr("Also your own sites to search")}},
        {u"themes"_s, {tr("Themes"), tr("Yours, and which ones are in use")}},
        {u"scripts"_s,
         {tr("List of scripts"), tr("Their names only. Copy the scripts folder yourself")}},
        {u"clipboard"_s,
         {tr("Clipboard history"),
          tr("Texts and file paths, not pictures. Set a passphrase, or anyone "
             "with the file can read them")}},
        {u"personal"_s,
         {tr("What you did"), tr("Reminders, to-do list, pinned answers, what you use often")}}};
    QVariantList list;
    for (const core::BackupPart& part : core::backupParts()) {
        list.append(QVariantMap{{u"id"_s, part.id},
                                {u"title"_s, texts.value(part.id).first},
                                {u"description"_s, texts.value(part.id).second},
                                {u"isPrivate"_s, part.isPrivate}});
    }
    return list;
}

QJsonObject Backup::preferenceValues(bool themes) const {
    const QObject* preferences = m_engine.singletonInstance<QObject*>("Daylayer", "Preferences");
    QJsonObject values;
    if (preferences == nullptr) {
        return values;
    }
    const QMetaObject* meta = preferences->metaObject();
    // From the file's own properties on; those before are of QML's Settings.
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        const QString name = QString::fromLatin1(meta->property(i).name());
        if (isThemePreference(name) == themes && !staysHere(name)) {
            values.insert(name, QJsonValue::fromVariant(meta->property(i).read(preferences)));
        }
    }
    return values;
}

void Backup::setPreferences(const QJsonObject& values) {
    auto* preferences = m_engine.singletonInstance<QObject*>("Daylayer", "Preferences");
    if (preferences == nullptr) {
        return;
    }
    for (auto it = values.begin(); it != values.end(); ++it) {
        preferences->setProperty(it.key().toLatin1().constData(), it.value().toVariant());
    }
}

QJsonObject Backup::collect(const QString& part) const {
    QJsonObject sections;
    const QJsonObject data = m_store.data();
    for (const core::BackupPart& known : core::backupParts()) {
        for (const QString& section : known.lists + known.objects) {
            if (known.id == part && storeSections().contains(section)) {
                sections.insert(section, data.value(section));
            }
        }
    }
    const QSettings settings;
    if (part == u"settings") {
        sections.insert(u"preferences"_s, preferenceValues(false));
    } else if (part == u"keys") {
        QJsonObject keys;
        for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
            keys.insert(shortcut.id, preferences::shortcutKeys(shortcut));
        }
        sections.insert(u"builtIn"_s, keys);
    } else if (part == u"themes") {
        QJsonObject chosen = preferenceValues(true);
        const QJsonValue own = chosen.take(u"themes"_s);
        sections.insert(u"themes"_s, QJsonDocument::fromJson(own.toString().toUtf8()).array());
        sections.insert(u"chosen"_s, chosen);
    } else if (part == u"scripts") {
        sections.insert(u"scripts"_s, QJsonArray::fromStringList(scriptNames()));
    } else if (part == u"clipboard") {
        QJsonArray clips;
        const QList<Clip> all = m_launcher.history().clips();
        for (const Clip& clip : all) {
            if (clip.image.isEmpty()) {
                clips.append(clipToJson(clip));
            }
        }
        sections.insert(u"clips"_s, clips);
    } else if (part == u"personal") {
        sections.insert(u"calculator"_s,
                        QJsonArray::fromStringList(m_launcher.calculations().pinnedLines()));
        sections.insert(
            u"emoji"_s,
            QJsonObject{{u"uses"_s, settings.value(u"emoji/uses"_s).toString()},
                        {u"words"_s, settings.value(u"emoji/words"_s).toString()},
                        {u"pinned"_s, QJsonArray::fromStringList(
                                          settings.value(u"emoji/pinned"_s).toStringList())}});
    }
    return sections;
}

QJsonObject Backup::collect(const QStringList& parts) const {
    QJsonObject result;
    for (const QString& part : parts) {
        result.insert(part, collect(part));
    }
    return result;
}

namespace {

// The clips of the backup are added to what is there: clips copied since are not thrown away.
QJsonArray addedClips(QJsonArray clips, const QJsonArray& wanted) {
    QSet<QString> texts;
    for (const QJsonValue clip : std::as_const(clips)) {
        texts.insert(clip[u"text"_s].toString());
    }
    for (const QJsonValue clip : wanted) {
        const QString text = clip[u"text"_s].toString();
        if (!text.isEmpty() && !texts.contains(text)) {
            texts.insert(text);
            clips.append(clip);
        }
    }
    return clips;
}

} // namespace

QJsonObject Backup::completed(const QString& part, const QJsonObject& given) const {
    const QJsonObject now = collect(part);
    QJsonObject result = now;
    for (auto it = given.begin(); it != given.end(); ++it) {
        result.insert(it.key(), it.value());
    }
    // Settings that this version does not have, or of another kind, stay out.
    for (const QString& section : {u"preferences"_s, u"builtIn"_s, u"chosen"_s, u"emoji"_s}) {
        if (!now.contains(section)) {
            continue;
        }
        QJsonObject values = now.value(section).toObject();
        const QJsonObject wanted = given.value(section).toObject();
        for (auto it = wanted.begin(); it != wanted.end(); ++it) {
            if (values.contains(it.key()) && values.value(it.key()).type() == it.value().type() &&
                (section != u"builtIn" || goodKeys(it.value().toString()))) {
                values.insert(it.key(), it.value());
            }
        }
        result.insert(section, values);
    }
    if (part == u"themes") {
        result.insert(u"themes"_s, goodThemes(result.value(u"themes"_s).toArray()));
    } else if (part == u"keys") {
        QJsonArray shortcuts;
        const QJsonArray wanted = result.value(u"shortcuts"_s).toArray();
        for (const QJsonValue shortcut : wanted) {
            if (goodKeys(shortcut[u"keys"_s].toString())) {
                shortcuts.append(shortcut);
            }
        }
        result.insert(u"shortcuts"_s, shortcuts);
    } else if (part == u"clipboard") {
        result.insert(u"clips"_s, addedClips(now.value(u"clips"_s).toArray(),
                                             given.value(u"clips"_s).toArray()));
    }
    return result;
}

void Backup::apply(const QString& part, const QJsonObject& sections) {
    QSettings settings;
    if (part == u"settings") {
        QJsonObject values = sections.value(u"preferences"_s).toObject();
        // A backup from before emoji and focus time were features of their own.
        for (const QString& feature : {u"emojiEnabled"_s, u"focusEnabled"_s}) {
            if (values.contains(u"everydayEnabled") && !values.contains(feature)) {
                values.insert(feature, values.value(u"everydayEnabled"));
            }
        }
        // And from before translation was.
        if (values.contains(u"webEnabled") && !values.contains(u"translateEnabled")) {
            values.insert(u"translateEnabled"_s, values.value(u"webEnabled"));
        }
        // And from before snippets and quick links were.
        for (const auto& [feature, was] : {std::pair(u"snippetsEnabled"_s, u"emojiEnabled"_s),
                                           std::pair(u"linksEnabled"_s, u"webEnabled"_s)}) {
            if (values.contains(was) && !values.contains(feature)) {
                values.insert(feature, values.value(was));
            }
        }
        setPreferences(values);
    } else if (part == u"keys") {
        const QJsonObject keys = sections.value(u"builtIn"_s).toObject();
        for (auto it = keys.begin(); it != keys.end(); ++it) {
            settings.setValue(u"shortcuts/"_s + it.key(), it.value().toString());
        }
    } else if (part == u"themes") {
        QJsonObject values = sections.value(u"chosen"_s).toObject();
        values.insert(u"themes"_s,
                      QString::fromUtf8(QJsonDocument(sections.value(u"themes"_s).toArray())
                                            .toJson(QJsonDocument::Compact)));
        setPreferences(values);
    } else if (part == u"clipboard") {
        m_launcher.history().merge(clipsFrom(sections.value(u"clips"_s).toArray()));
    } else if (part == u"personal") {
        m_launcher.calculations().pinLines(
            sections.value(u"calculator"_s).toVariant().toStringList(),
            QDateTime::currentDateTime());
        const QJsonObject emoji = sections.value(u"emoji"_s).toObject();
        settings.setValue(u"emoji/uses"_s, emoji.value(u"uses"_s).toString());
        settings.setValue(u"emoji/words"_s, emoji.value(u"words"_s).toString());
        settings.setValue(u"emoji/pinned"_s, emoji.value(u"pinned"_s).toVariant().toStringList());
    }
}

QVariantMap Backup::save(const QStringList& parts, const QString& passphrase) {
    QStringList known = partIds(true);
    known.removeIf([&parts](const QString& id) { return !parts.contains(id); });
    if (known.isEmpty()) {
        return {{u"error"_s, tr("Tick something to put in the backup.")}};
    }
    QByteArray data = core::writeBackup(collect(known), versionNow(), QDateTime::currentDateTime());
    if (!passphrase.isEmpty()) {
        const encryption::Result locked = encryption::lock(data, passphrase);
        if (!locked.error.isEmpty()) {
            return {{u"error"_s, locked.error}};
        }
        data = locked.data;
    }
    const QString path =
        outputPath({}, QStandardPaths::DownloadLocation, {},
                   passphrase.isEmpty() ? u" backup.json"_s : u" backup.json.gpg"_s);
    if (!writePrivate(path, data)) {
        return {{u"error"_s, tr("Could not write %1.").arg(path)}};
    }
    return {{u"path"_s, path}};
}

void Backup::choose() {
    platform::chooseFile(this, tr("Choose a backup"), false,
                         [this](const QUrl& url) { emit chosen(url.toLocalFile()); });
}

QString Backup::describe(const QString& section, const QString& label) const {
    if (section == u"preferences" || section == u"chosen") {
        return spaced(label);
    }
    for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
        if (section == u"builtIn" && shortcut.id == label) {
            return shortcut.description;
        }
    }
    const QString title = m_palette.titleOf(label); // Of a command's id.
    constexpr qsizetype kMost = 60;
    return title.isEmpty() ? label.simplified().left(kMost) : title;
}

QVariantMap Backup::shownPart(QVariantMap part, const QJsonObject& given) const {
    const QString id = part.value(u"id"_s).toString();
    QString note;
    if (id == u"scripts") {
        QStringList missing = given.value(u"scripts"_s).toVariant().toStringList();
        const QStringList here = scriptNames();
        missing.removeIf([&here](const QString& name) { return here.contains(name); });
        note = missing.isEmpty()
                   ? tr("All of them are here.")
                   : tr("Not here: %1. Copy these files yourself.").arg(missing.join(u", "_s));
    } else if (id == u"clipboard" && !preferences::paletteClipboard()) {
        note = tr("The clipboard history is off, so nothing is put back.");
    }
    const QList<core::BackupChange> changes =
        id == u"scripts" ? QList<core::BackupChange>()
                         : core::backupChanges(collect(id), completed(id, given));
    QVariantList lines;
    for (const core::BackupChange& change :
         changes.first(std::min(changes.size(), kChangesShown))) {
        using Kind = core::BackupChange::Kind;
        const QString changed = change.kind == Kind::Changed ? u"~"_s : u"−"_s;
        lines.append(QVariantMap{{u"sign"_s, change.kind == Kind::Added ? u"+"_s : changed},
                                 {u"text"_s, describe(change.section, change.label)},
                                 {u"detail"_s, change.detail}});
    }
    part.insert(u"note"_s, note);
    part.insert(u"count"_s, changes.size());
    part.insert(u"changes"_s, lines);
    return part;
}

QVariantMap Backup::open(const QString& path, const QString& passphrase) {
    m_opened = {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxFile) {
        return {{u"error"_s, tr("Could not read the file.")}};
    }
    QByteArray data = file.readAll();
    // Ours start with "{"; anything else can only be a locked one.
    if (!data.trimmed().startsWith('{')) {
        if (passphrase.isEmpty()) {
            return {{u"locked"_s, true}};
        }
        const encryption::Result unlocked = encryption::unlock(data, passphrase);
        if (!unlocked.error.isEmpty()) {
            return {{u"locked"_s, true}, {u"error"_s, unlocked.error}};
        }
        data = unlocked.data;
    }
    const core::BackupFile backup = core::readBackup(data);
    if (!backup.error.isEmpty()) {
        return {{u"error"_s, backup.error}};
    }
    m_opened = backup.parts;
    QVariantList shown;
    const QVariantList all = parts();
    for (const QVariant& entry : all) {
        const QVariantMap part = entry.toMap();
        const QString id = part.value(u"id"_s).toString();
        if (m_opened.contains(id)) {
            shown.append(shownPart(part, m_opened.value(id).toObject()));
        }
    }
    return {{u"created"_s, QLocale().toString(backup.created, QLocale::ShortFormat)},
            {u"parts"_s, shown}};
}

QVariantMap Backup::restore(const QStringList& parts) {
    // What is there now goes into a file first; without it nothing is changed.
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                           u"/daylayer/backups"_s;
    const QString copy =
        outputPath(folder, QStandardPaths::GenericDataLocation, {}, u" before restoring.json"_s);
    // Clips are only added to, and are never in a plain file that nobody asked for (ADR 0031).
    QStringList saved = partIds(true);
    saved.removeAll(u"clipboard"_s);
    if (!writePrivate(
            copy, core::writeBackup(collect(saved), versionNow(), QDateTime::currentDateTime()))) {
        return {{u"error"_s,
                 tr("Nothing was changed: the present state could not be saved to %1.").arg(copy)}};
    }
    const QStringList copies = QDir(folder).entryList({u"Daylayer * before restoring.json"_s},
                                                      QDir::Files, QDir::Name | QDir::Reversed);
    for (const QString& old : copies.mid(kSafetyCopies)) {
        QFile::remove(folder + u'/' + old);
    }
    QJsonObject data = m_store.data();
    QList<std::pair<QString, QJsonObject>> chosen;
    for (auto it = m_opened.constBegin(); it != m_opened.constEnd(); ++it) {
        if (parts.contains(it.key())) {
            chosen.append({it.key(), completed(it.key(), it.value().toObject())});
        }
    }
    for (const auto& [part, sections] : std::as_const(chosen)) {
        for (auto it = sections.begin(); it != sections.end(); ++it) {
            if (storeSections().contains(it.key())) {
                data.insert(it.key(), it.value());
            }
        }
        apply(part, sections);
    }
    m_store.restore(data);
    m_opened = {};
    emit restored();
    return {{u"saved"_s, copy}};
}

void Backup::showInFolder(const QString& path) {
    static_cast<void>(launch::showInFolder(path));
}

void Backup::setStatus(const QString& status) {
    if (status != m_status) {
        m_status = status;
        emit statusChanged();
    }
}

void Backup::runSchedule(bool now) {
    const QString every = preferences::backupEvery();
    if (every == u"off" && !now) {
        return;
    }
    const QString chosen = preferences::backupFolder();
    const QString folder = chosen.isEmpty() ? defaultFolder() : chosen;
    // A chosen folder that is not there may be a drive that is not plugged in: not made anew.
    if (!QFileInfo(folder).isDir() && (!chosen.isEmpty() || !QDir().mkpath(folder))) {
        const QString problem = tr("No backup was made: %1 is not there.").arg(folder);
        if (problem != m_status) { // Told once.
            launch::notify(tr("Daylayer backup"), problem);
        }
        setStatus(problem);
        return;
    }
    const QString host = QSysInfo::machineHostName();
    const QDateTime time = QDateTime::currentDateTime();
    const QDir dir(folder);
    const QDateTime newest = core::newestBackup(dir.entryList(QDir::Files), host);
    const auto last = [](const QDateTime& when) {
        return tr("Last backup: %1").arg(QLocale().toString(when, QLocale::ShortFormat));
    };
    const QDateTime due =
        every == u"monthly" ? newest.addMonths(1) : newest.addDays(every == u"daily" ? 1 : 7);
    if (!now && newest.isValid() && newest <= time && due > time) {
        setStatus(last(newest));
        return;
    }
    // The folder may be synced elsewhere, so nothing private goes there.
    const QString path = dir.filePath(core::scheduledBackupName(host, time));
    if (!writePrivate(path, core::writeBackup(collect(partIds(false)), versionNow(), time))) {
        const QString problem = tr("Could not write a backup into %1.").arg(folder);
        if (problem != m_status) {
            launch::notify(tr("Daylayer backup"), problem);
        }
        setStatus(problem);
        return;
    }
    constexpr int kMostKept = 100;
    const QStringList old = core::backupsPast(dir.entryList(QDir::Files), host,
                                              std::clamp(preferences::backupKeep(), 1, kMostKept));
    for (const QString& name : old) {
        QFile::remove(dir.filePath(name));
    }
    setStatus(last(time));
}

} // namespace daylayer::app
