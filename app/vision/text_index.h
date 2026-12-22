// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

namespace daylayer::app {

// The text in screenshots and copied pictures, to find them by it (AI-005). Off until the user
// turns it on (preferences::readerIndex()); turning it off forgets everything. It is kept in one
// file that only the user can read. The text of pictures under /run/user, which are those of a
// clipboard history that ends with Daylayer, stays in memory.
class TextIndex : public QObject {
    Q_OBJECT

public:
    explicit TextIndex(QObject* parent = nullptr);

    // The pictures to know the text of; those that are gone are forgotten. New ones are read one
    // after the other, and changed() follows each.
    void setPictures(const QStringList& paths);
    [[nodiscard]] QString textOf(const QString& path) const;
    [[nodiscard]] int size() const { return static_cast<int>(m_entries.size()); }
    // Forgets everything. The pictures are read again when setPictures() has them next.
    void clear();

signals:
    void changed();

private:
    struct Entry {
        QString text;
        qint64 modified = 0; // The file's, in milliseconds.
    };
    void readNext();
    void load();
    void save() const;

    QHash<QString, Entry> m_entries; // By path.
    QStringList m_waiting;
    bool m_reading = false;
};

} // namespace daylayer::app
