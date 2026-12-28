// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_item.h"
#include "tool_host.h"

#include <QObject>
#include <QTimer>
#include <QtQmlIntegration>

namespace daylayer::app {

// For the settings pages: Caps Lock as Hyper (SYS-059), the yearly counts, and telling the rest of
// Daylayer that a setting it acts on has changed.
class DesktopExtras : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Whether this desktop has GNOME's keyboard options.
    Q_PROPERTY(bool hasHyper READ hasHyper CONSTANT)
    // Whether the desktop shows icons of running programs in its panel now.
    Q_PROPERTY(bool hasTray READ hasTray CONSTANT)
    // The features that can have an icon of their own there.
    Q_PROPERTY(QStringList barIcons READ barIcons CONSTANT)
    Q_PROPERTY(bool hyper READ hyper WRITE setHyper NOTIFY hyperChanged)

public:
    explicit DesktopExtras(QObject* parent = nullptr);

    [[nodiscard]] static bool hasHyper();
    [[nodiscard]] static bool hasTray();
    [[nodiscard]] static QStringList barIcons();
    [[nodiscard]] static bool hyper();
    void setHyper(bool on);
    // Deletes the counts. A message for the user.
    Q_INVOKABLE static QString clearYear();
    // Call it after changing a setting; the settings are saved a moment later.
    Q_INVOKABLE void changed() { m_later.start(); }
    // Emoji for a word after ":", as [{text, name}]: see emojiFor().
    Q_INVOKABLE [[nodiscard]] static QVariantList emoji(const QString& word, int most = 8);
    // When the sun rises and sets today at a place, or why that is not known.
    // The installed apps for an AppField: [{value, label, icon}], by name.
    Q_INVOKABLE [[nodiscard]] static QVariantList apps();
    Q_INVOKABLE [[nodiscard]] static QString sunText(const QString& place);

signals:
    void hyperChanged();
    void settingsChanged();

private:
    QTimer m_later;
};

namespace extras {

// Counts of the palette's use, for "My year" (SYS-063). Only while the user has turned it on.
void countOpened();
void countUsed(const QString& id, const QString& title);
void countFocus(int minutes);

// Pages: the volume of each app that plays (SYS-060), games (SYS-064) and the year (SYS-063);
// and Caps Lock as Hyper, on and off.
[[nodiscard]] QList<PaletteItem> commands(const ToolHost& host);

} // namespace extras

// Turns the dark appearance on and off at the times in the settings (SYS-061), or with the sun
// (SYS-113). In between, the user's own choice stays.
class DarkSchedule : public QObject {
    Q_OBJECT

public:
    DarkSchedule();
    // Reads the settings again.
    void update();

private:
    void check();

    QTimer m_next;
    QString m_settings; // As they were at the last update().
    int m_last = -1;    // What it set last: 1 for dark; -1 for nothing yet.
};

} // namespace daylayer::app
