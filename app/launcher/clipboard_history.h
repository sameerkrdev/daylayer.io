// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>

namespace daylayer::app {

// One copy: a text, or a picture kept as a PNG file.
struct Clip {
    QString text;
    QString image; // The PNG's path; empty for a text.
    QDateTime copied;
    bool pinned = false;

    // What tells clips apart: the text, or the picture's file.
    [[nodiscard]] QString key() const { return image.isEmpty() ? text : image; }
};

// For a text that is only a colour (#rgb, #rrggbb, #rrggbbaa, rgb(), rgba(), hsl(), hsla()): it
// as "#aarrggbb", which QML reads. Empty for any other text.
[[nodiscard]] QString colourOf(const QString& text);
// Whether a text is only a web link.
[[nodiscard]] bool isLink(const QString& text);

// What was copied, newest first, with pinned clips above the rest. Pictures are files in a folder
// only the user can read: under /run/user while the history lasts until Daylayer ends, and in
// Daylayer's data folder, next to the texts, while the user keeps it after a restart. Clips past
// the count or age the user chose are thrown away; pinned ones never are.
class ClipboardHistory {
public:
    ClipboardHistory();

    void addText(const QString& text);
    void addImage(const QByteArray& png);
    void remove(const QString& key);
    void setPinned(const QString& key, bool pinned);
    // Removes all clips but the pinned ones.
    void clear();
    [[nodiscard]] QList<Clip> clips() const;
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
