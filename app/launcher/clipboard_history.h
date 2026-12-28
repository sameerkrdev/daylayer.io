// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace daylayer::app {

// One copy: a text, copied files, or a picture kept as a PNG file.
struct Clip {
    QString text;  // For copied files, their paths, one per line.
    QString image; // The PNG's path; empty for a text.
    QDateTime copied;
    bool pinned = false;
    bool files = false;
    // A name the user gave it, and the app it was copied from where the companion reports it.
    // GCC's -Wmissing-field-initializers wants the {} in designated initializers that skip them.
    QString title{};
    QString source{};
    // The text as the app formatted it, when it did (CLP-061).
    QString html{};
    QString rtf{};
    int times = 1;     // It was copied.
    QDateTime first{}; // When it was copied first, where that is known.

    // What tells clips apart: the text, or the picture's file.
    [[nodiscard]] QString key() const { return image.isEmpty() ? text : image; }
};

// For a text that is only a colour (#rgb, #rrggbb, #rrggbbaa, rgb(), rgba(), hsl(), hsla()): it
// as "#aarrggbb", which QML reads. Empty for any other text.
[[nodiscard]] QString colourOf(const QString& text);
// Whether a text is only a web link.
[[nodiscard]] bool isLink(const QString& text);
// Whether a text is only an email address.
[[nodiscard]] bool isEmail(const QString& text);
// How long ago `when` was: "Just now", "5 min ago", "3 h ago", "Yesterday", "4 days ago", or the
// date.
[[nodiscard]] QString agoText(const QDateTime& when, const QDateTime& now);
// The day of `when` as a heading: "Today", "Yesterday", "Last 7 days", "Last 30 days" or "Older".
[[nodiscard]] QString dayGroup(const QDateTime& when, const QDateTime& now);
// Whether pasting clips one after another (ADR 0046) starts at the newest again: the first time,
// `seconds` after the last one, and when something was copied since.
[[nodiscard]] bool sequenceRestarts(const QDateTime& lastPaste, const QDateTime& newestCopy,
                                    const QDateTime& now, int seconds);
// How big a clip is: "42 characters", "3 files", or a picture's size, "800 × 600, 120 kB".
[[nodiscard]] QString sizeText(const Clip& clip);
// Whether the app with this name or desktop id is in `list`, the apps whose copies are left out,
// one per line, by name or id, in any case.
[[nodiscard]] bool appIgnored(const QString& name, const QString& id, const QString& list);

// What was copied, newest first, with pinned clips above the rest. Texts are in memory and pictures
// are files under /run/user, which is memory too, only the user can read and Daylayer empties when
// it starts. While the user keeps the history after a restart, all of it is also in Daylayer's data
// folder, encrypted (ADR 0031): once openVault() was given the key, and never before. Clips past
// the count or age the user chose are thrown away; pinned ones never are.
class ClipboardHistory {
public:
    ClipboardHistory();

    // `source` is the app it was copied from; empty when that is not known.
    void addText(const QString& text, const QString& source = {}, const QString& html = {},
                 const QString& rtf = {});
    void addImage(const QByteArray& png, const QString& source = {});
    // Local files, by their paths.
    void addFiles(const QStringList& paths, const QString& source = {});
    void remove(const QString& key);
    void setPinned(const QString& key, bool pinned);
    // Puts a clip at the top, as if it was copied now.
    void moveToTop(const QString& key);
    // An empty title takes the name away.
    void setTitle(const QString& key, const QString& title);
    // Removes all clips but the pinned ones.
    void clear();
    // Pinned clips and what is on the disk too, which needs no key.
    void forgetAll();
    // Removes the clips copied at `since` or later, but the pinned ones.
    void removeSince(const QDateTime& since);
    [[nodiscard]] QList<Clip> clips() const;
    // Puts back texts from a backup that are not there, each in its place by time.
    void merge(const QList<Clip>& clips);
    // Reads the settings again: whether there is a history, where it is kept, how many and how
    // long. Turning it off forgets every clip, files included.
    void update();
    // Whether the user keeps the history after a restart and openVault() has not succeeded yet.
    [[nodiscard]] bool needsKey() const { return m_keep && !m_open; }
    // Whether an encrypted history is on the disk.
    [[nodiscard]] static bool hasVault();
    enum class Opened : quint8 {
        Yes,
        Unreadable, // Another key made it, or it is damaged. Nothing was changed.
        PlainLeft,  // It works, but the unencrypted history of before could not be moved yet.
        Failed,     // The folder cannot be written.
    };
    // Reads what was kept and keeps the history from now on. An unencrypted history of before is
    // encrypted, read back, and only then deleted (CLP-073).
    Opened openVault(const QByteArray& key);
    // Moves an encrypted history that cannot be read to a folder beside it, whose name it returns;
    // empty when that failed.
    static QString putVaultAside();
    // Whether the last writing worked.
    [[nodiscard]] bool isSaved() const { return m_saved; }
    // A paused history takes nothing in, until Daylayer ends.
    [[nodiscard]] bool paused() const { return m_paused; }
    void setPaused(bool paused) { m_paused = paused; }

private:
    void add(Clip clip);
    void forget(const Clip& clip) const;
    bool prune(); // Whether it threw something away.
    void save();
    // The name of a picture's file in the vault. It is made with the key, so that nobody can look
    // for a picture they know.
    [[nodiscard]] QString sealedName(const QString& picture) const;
    [[nodiscard]] bool sealPicture(const QString& picture) const;
    [[nodiscard]] bool unsealPicture(const QString& picture) const;
    [[nodiscard]] bool loadPlain();
    [[nodiscard]] bool dropPlain() const;
    [[nodiscard]] bool dropForgotten(const Clip& clip) const;
    // Adds a clip that was kept, unless it was copied again before the vault was open.
    void takeKept(const Clip& clip);

    QList<Clip> m_clips; // Newest first.
    QString m_folder;    // For pictures; empty while the history is off.
    QByteArray m_key;
    QJsonArray m_unread; // Kept pictures that could not be read now; they are not thrown away.
    // Unpinned clips since then were removed before the vault could be opened.
    std::optional<QDateTime> m_forget;
    bool m_keep = false;
    bool m_open = false; // The vault was read, so it may be written.
    bool m_saved = true;
    bool m_paused = false;
};

} // namespace daylayer::app
