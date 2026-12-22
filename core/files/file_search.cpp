// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_search.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>
#include <QVariantMap>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("palette", text);
}

const QHash<QString, FileType>& endings() {
    static const QHash<QString, FileType> table = [] {
        QHash<QString, FileType> result;
        const auto add = [&result](FileType type, const QStringList& names) {
            for (const QString& name : names) {
                result.insert(name, type);
            }
        };
        add(FileType::Documents,
            {u"pdf"_s,  u"doc"_s,  u"docx"_s,  u"odt"_s,     u"rtf"_s, u"txt"_s,  u"md"_s,
             u"tex"_s,  u"epub"_s, u"xls"_s,   u"xlsx"_s,    u"ods"_s, u"csv"_s,  u"ppt"_s,
             u"pptx"_s, u"odp"_s,  u"pages"_s, u"numbers"_s, u"key"_s, u"djvu"_s, u"org"_s});
        add(FileType::Images,
            {u"png"_s, u"jpg"_s,  u"jpeg"_s, u"gif"_s,  u"webp"_s, u"bmp"_s, u"svg"_s,
             u"tif"_s, u"tiff"_s, u"heic"_s, u"heif"_s, u"avif"_s, u"ico"_s, u"xcf"_s,
             u"psd"_s, u"kra"_s,  u"raw"_s,  u"cr2"_s,  u"nef"_s,  u"dng"_s, u"jxl"_s});
        add(FileType::Videos, {u"mp4"_s, u"mkv"_s, u"webm"_s, u"avi"_s, u"mov"_s, u"wmv"_s,
                               u"flv"_s, u"m4v"_s, u"mpg"_s, u"mpeg"_s, u"3gp"_s, u"ogv"_s});
        add(FileType::Audio, {u"mp3"_s, u"wav"_s, u"flac"_s, u"ogg"_s, u"oga"_s, u"opus"_s,
                              u"m4a"_s, u"aac"_s, u"wma"_s, u"aiff"_s, u"mid"_s, u"midi"_s});
        add(FileType::Archives,
            {u"zip"_s, u"tar"_s, u"gz"_s, u"tgz"_s, u"bz2"_s, u"xz"_s, u"zst"_s, u"7z"_s, u"rar"_s,
             u"iso"_s, u"deb"_s, u"rpm"_s, u"dmg"_s, u"apk"_s, u"jar"_s});
        add(FileType::Code,
            {u"c"_s,      u"h"_s,    u"cpp"_s,    u"hpp"_s,   u"cc"_s,  u"cxx"_s,   u"py"_s,
             u"js"_s,     u"mjs"_s,  u"cjs"_s,    u"ts"_s,    u"tsx"_s, u"jsx"_s,   u"java"_s,
             u"kt"_s,     u"rs"_s,   u"go"_s,     u"rb"_s,    u"php"_s, u"cs"_s,    u"swift"_s,
             u"sh"_s,     u"bash"_s, u"zsh"_s,    u"fish"_s,  u"lua"_s, u"pl"_s,    u"r"_s,
             u"scala"_s,  u"dart"_s, u"sql"_s,    u"html"_s,  u"css"_s, u"scss"_s,  u"json"_s,
             u"yaml"_s,   u"yml"_s,  u"toml"_s,   u"xml"_s,   u"qml"_s, u"cmake"_s, u"vue"_s,
             u"svelte"_s, u"ini"_s,  u"gradle"_s, u"ipynb"_s, u"zig"_s, u"hs"_s,    u"ex"_s});
        return result;
    }();
    return table;
}

QString endingOf(const QString& name) {
    const qsizetype dot = name.lastIndexOf(u'.');
    return dot <= 0 ? QString() : name.sliced(dot + 1).toLower();
}

// A glob of an ignore file as a regular expression for the whole path below its folder.
QString globToRegex(const QString& glob) {
    QString result;
    for (qsizetype at = 0; at < glob.size(); ++at) {
        const QChar c = glob.at(at);
        if (c == u'\\' && at + 1 < glob.size()) {
            result += QRegularExpression::escape(glob.at(++at));
        } else if (glob.sliced(at).startsWith(u"**/"_s) && (at == 0 || glob.at(at - 1) == u'/')) {
            result += u"(?:.*/)?"_s;
            at += 2;
        } else if (glob.sliced(at).startsWith(u"**"_s)) {
            result += u".*"_s;
            ++at;
        } else if (c == u'*') {
            result += u"[^/]*"_s;
        } else if (c == u'?') {
            result += u"[^/]"_s;
        } else if (const qsizetype end = glob.indexOf(u']', at + 2); c == u'[' && end > 0) {
            QString inside = glob.sliced(at + 1, end - at - 1);
            if (inside.startsWith(u'!')) {
                inside[0] = u'^';
            }
            result += u'[' + inside.replace(u"\\"_s, u"\\\\"_s) + u']';
            at = end;
        } else {
            result += QRegularExpression::escape(c);
        }
    }
    return result;
}

} // namespace

FileType typeOfEnding(const QString& ending) {
    return endings().value(ending.toLower(), FileType::Files);
}

bool hasType(FileType type, const QString& name, bool folder) {
    switch (type) {
    case FileType::All:
        return true;
    case FileType::Folders:
        return folder;
    case FileType::Files:
        return !folder;
    default:
        return !folder && typeOfEnding(endingOf(name)) == type;
    }
}

FileQuery parseFileQuery(const QString& typed) {
    FileQuery result;
    QStringList words;
    for (const QString& word : typed.split(u' ', Qt::SkipEmptyParts)) {
        if (word.startsWith(u"ext:"_s, Qt::CaseInsensitive) && word.size() > 4) {
            result.ending = word.sliced(4).toLower().remove(u'.');
        } else if (word.size() > 1 && word.startsWith(u'.') &&
                   endings().contains(word.sliced(1).toLower())) {
            result.ending = word.sliced(1).toLower();
        } else {
            words << word;
        }
    }
    result.words = words.join(u' ');
    return result;
}

void IgnoreRules::add(const QString& text, const QString& folder) {
    for (QString line : text.split(u'\n')) {
        // Trailing spaces end a line, unless escaped.
        while (line.endsWith(u' ') && !line.endsWith(u"\\ "_s)) {
            line.chop(1);
        }
        if (line.isEmpty() || line.startsWith(u'#')) {
            continue;
        }
        Rule rule;
        rule.folder = folder;
        if (line.startsWith(u'!')) {
            rule.negated = true;
            line.remove(0, 1);
        }
        if (line.endsWith(u'/')) {
            rule.foldersOnly = true;
            line.chop(1);
        }
        rule.anchored = line.contains(u'/');
        if (line.startsWith(u'/')) {
            line.remove(0, 1);
        }
        if (line.isEmpty()) {
            continue;
        }
        rule.pattern.setPattern(QRegularExpression::anchoredPattern(globToRegex(line)));
        rule.pattern.optimize();
        m_rules.push_back(std::move(rule));
    }
}

bool IgnoreRules::leavesOut(const QString& path, bool folder) const {
    bool result = false;
    const QString name = path.section(u'/', -1);
    for (const Rule& rule : m_rules) {
        if (result == !rule.negated || (rule.foldersOnly && !folder) ||
            !path.startsWith(rule.folder + u'/')) {
            continue; // Would change nothing, or does not apply here.
        }
        const QString below = path.sliced(rule.folder.size() + 1);
        if (rule.pattern.match(rule.anchored ? below : name).hasMatch()) {
            result = !rule.negated;
        }
    }
    return result;
}

QString ignoreLine(const QString& path, const QString& home) {
    QString escaped;
    for (const QChar c : path) {
        if (c == u'*' || c == u'?' || c == u'[' || c == u'\\') {
            escaped += u'\\';
        }
        escaped += c;
    }
    if (path.startsWith(home + u'/')) {
        return u"~/"_s + escaped.sliced(home.size() + 1);
    }
    return escaped; // Starts with "/", so # and ! cannot start the line.
}

QString expandHome(const QString& text, const QString& home) {
    static const QRegularExpression start(u"^(!?)~/"_s, QRegularExpression::MultilineOption);
    return QString(text).replace(start, u"\\1"_s + home + u'/');
}

QString homeShortened(const QString& path, const QString& home) {
    return path == home || path.startsWith(home + u'/') ? u'~' + path.sliced(home.size()) : path;
}

QString folderUp(const QString& typed, const QString& home) {
    QString path = typed.startsWith(u'~') ? home + typed.sliced(1) : typed;
    while (path.endsWith(u'/')) {
        path.chop(1);
    }
    if (path.isEmpty() || !path.startsWith(u'/')) {
        return {};
    }
    const QString up = path.first(path.lastIndexOf(u'/'));
    return homeShortened(up, home) + u'/';
}

bool fitsCaptureQuery(const QString& query, const QString& name, const QDate& made,
                      const QDate& today, const QString& text) {
    constexpr int kWeek = 7;
    constexpr int kMonth = 30;
    for (QString word : query.split(u' ', Qt::SkipEmptyParts)) {
        if (word.startsWith(u"date:"_s, Qt::CaseInsensitive)) {
            const QString when = word.sliced(5).toLower();
            const qint64 age = made.daysTo(today);
            const bool fits = (when == u"today" && age == 0) ||
                              (when == u"yesterday" && age == 1) ||
                              (when == u"week" && age >= 0 && age < kWeek) ||
                              (when == u"month" && age >= 0 && age < kMonth);
            if (!fits) {
                return false;
            }
            continue;
        }
        const bool nameOnly = word.startsWith(u"name:"_s, Qt::CaseInsensitive);
        const bool textOnly = word.startsWith(u"text:"_s, Qt::CaseInsensitive);
        if (nameOnly || textOnly) {
            word = word.sliced(5);
        }
        if ((textOnly || !name.contains(word, Qt::CaseInsensitive)) &&
            (nameOnly || !text.contains(word, Qt::CaseInsensitive))) {
            return false;
        }
    }
    return true;
}

QVariantList fileMetadata(const FileFacts& facts) {
    const QLocale locale;
    QVariantList result;
    const auto add = [&result](const QString& label, const QString& value) {
        if (!value.isEmpty()) {
            result.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
        }
    };
    add(tr("Name"), facts.name);
    add(tr("Where"), facts.where);
    add(tr("Kind"), facts.kind);
    if (facts.size >= 0) {
        add(tr("Size"), locale.formattedDataSize(facts.size, 1, QLocale::DataSizeSIFormat));
    }
    if (facts.items >= 0) {
        add(tr("Contains"), facts.items == 1 ? tr("1 item") : tr("%1 items").arg(facts.items));
    }
    if (facts.dimensions.isValid()) {
        add(tr("Dimensions"),
            u"%1 × %2"_s.arg(facts.dimensions.width()).arg(facts.dimensions.height()));
    }
    if (facts.created.isValid()) {
        add(tr("Created"), locale.toString(facts.created, QLocale::ShortFormat));
    }
    if (facts.modified.isValid()) {
        add(tr("Modified"), locale.toString(facts.modified, QLocale::ShortFormat));
    }
    return result;
}

} // namespace daylayer::core
