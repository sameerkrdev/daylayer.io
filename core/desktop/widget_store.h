// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

namespace daylayer::core {

// A widget on the desktop (NOT-120). What `settings` holds depends on its kind.
struct DesktopWidget {
    QString id;
    QString kind;
    QString size;    // "small", "medium" or "large"; a note has a size of its own in its places.
    int desktop = 0; // The only GNOME desktop that has it, from 1; 0 for all.
    QJsonObject settings;
    QJsonObject places; // By the names of the connected monitors: {screen, x, y, width, height}.
    QJsonObject last;   // Where it was last.
};

// The widgets and where they are, in one file. Its places are only as the companion sent them.
class WidgetStore {
public:
    static constexpr qsizetype kMost = 60;

    // Reads the file. One that is damaged is put aside and not written over. False when it is
    // there and could not be read or put aside; then nothing is saved.
    bool load(const QString& path);

    [[nodiscard]] const QList<DesktopWidget>& widgets() const { return m_widgets; }
    [[nodiscard]] std::optional<DesktopWidget> find(const QString& id) const;
    // For the companion, and for the file.
    [[nodiscard]] QJsonArray toJson() const;

    // Each writes the file; false when that failed. The id of a new widget, empty when there are
    // too many.
    QString add(DesktopWidget widget);
    bool remove(const QString& id);
    // Replaces the widget with this id.
    bool change(const DesktopWidget& widget);
    // The place that the companion told, for these monitors.
    bool place(const QString& id, const QString& setup, const QJsonObject& place);

private:
    [[nodiscard]] bool save() const;

    QString m_path;
    QList<DesktopWidget> m_widgets;
};

} // namespace daylayer::core
