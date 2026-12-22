// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QRegularExpression>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <cstdint>
#include <vector>

// What the file search needs apart from reading folders: kinds of files, ignore files, what is
// typed, and the facts a preview shows.
namespace daylayer::core {

// The order is the one Ctrl+P goes through.
enum class FileType : std::uint8_t {
    All,
    Folders,
    Files,
    Documents,
    Images,
    Videos,
    Audio,
    Archives,
    Code,
};
inline constexpr int kFileTypes = 9;

// By the name's ending; folders are only of the types All and Folders.
[[nodiscard]] bool hasType(FileType type, const QString& name, bool folder);
// The type of a file's name ending, such as Documents for "pdf"; Files when it is none of them.
[[nodiscard]] FileType typeOfEnding(const QString& ending);

// A file search as typed: "report .pdf" or "report ext:pdf" looks for names with "report" that end
// in .pdf. ".config" stays part of the name: only known endings, or ext:, filter.
struct FileQuery {
    QString words;
    QString ending; // Lower case, without the dot; empty for any.
};
[[nodiscard]] FileQuery parseFileQuery(const QString& typed);

// Lines of ignore files, as in .gitignore: "*.log", "build/", "/notes/old", "docs/**/draft",
// "!keep.log", "# comment". Each file speaks for the folder it is in; later lines win.
class IgnoreRules {
public:
    // `folder`: where the file is, without a trailing slash; "" for the root of the file system.
    void add(const QString& text, const QString& folder);
    // `path` is absolute.
    [[nodiscard]] bool leavesOut(const QString& path, bool folder) const;
    [[nodiscard]] bool isEmpty() const { return m_rules.empty(); }

private:
    struct Rule {
        QRegularExpression pattern;
        QString folder;
        bool negated = false;
        bool foldersOnly = false;
        bool anchored = false; // Matches the path below `folder`, not only the name.
    };
    std::vector<Rule> m_rules;
};

// The line for an ignore file at the root that leaves out exactly `path`: "~/" and the rest for a
// path in `home`, the path itself otherwise, with * ? [ \ # ! escaped.
[[nodiscard]] QString ignoreLine(const QString& path, const QString& home);
// The global ignore file's text with "~/" at the start of a line read as `home`.
[[nodiscard]] QString expandHome(const QString& text, const QString& home);

// A folder up from a typed path: "~/Documents/work/" and "~/Documents/work" give "~/Documents/";
// "~/" gives the folder that holds the home folder. Empty when nothing is above.
[[nodiscard]] QString folderUp(const QString& typed, const QString& home);
// `path` with the home folder as "~".
[[nodiscard]] QString homeShortened(const QString& path, const QString& home);

// For the screenshots page: "date:today", "date:yesterday", "date:week" (7 days) and
// "date:month" (30 days) keep what was made then; "name:x" must be in the name, "text:x" in `text`,
// what was read in the picture, and other words in one of them.
[[nodiscard]] bool fitsCaptureQuery(const QString& query, const QString& name, const QDate& made,
                                    const QDate& today, const QString& text = {});

// What a preview lists about a file, as [{label, value}] for PalettePreview.qml.
struct FileFacts {
    QString name;
    QString where;    // The folder, with "~" for the home folder.
    QString kind;     // Such as "PDF document" or "Folder".
    qint64 size = -1; // Bytes; -1 for a folder.
    int items = -1;   // In a folder; -1 when not known.
    QSize dimensions; // Of a picture; invalid otherwise.
    QDateTime created;
    QDateTime modified;
};
[[nodiscard]] QVariantList fileMetadata(const FileFacts& facts);

} // namespace daylayer::core
