// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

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
// How big a clip is: "42 characters", "3 files", or a picture's size, "800 × 600, 120 kB".
[[nodiscard]] QString sizeText(const Clip& clip);
// Whether the app with this name or desktop id is in `list`, the apps whose copies are left out,
// one per line, by name or id, in any case.
[[nodiscard]] bool appIgnored(const QString& name, const QString& id, const QString& list);

// What was copied, newest first, with pinned clips above the rest. Pictures are files in a folder
// only the user can read: under /run/user while the history lasts until Daylayer ends, and in
// Daylayer's data folder, next to the texts, while the user keeps it after a restart. Clips past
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
    // Removes the clips copied at `since` or later, but the pinned ones.
    void removeSince(const QDateTime& since);
    [[nodiscard]] QList<Clip> clips() const;
    // Puts back texts from a backup that are not there, each in its place by time.
    void merge(const QList<Clip>& clips);
    // Reads the settings again: whether there is a history, where it is kept, how many and how
    // long. Turning it off forgets every clip, files included.
    void update();
    // A paused history takes nothing in, until Daylayer ends.
    [[nodiscard]] bool paused() const { return m_paused; }
    void setPaused(bool paused) { m_paused = paused; }

private:
    void add(Clip clip);
    static void forget(const Clip& clip);
    bool prune(); // Whether it threw something away.
    void load();
    void save() const;

    QList<Clip> m_clips; // Newest first.
    QString m_folder;
    bool m_keep = false;
    bool m_paused = false;
};

} // namespace daylayer::app
