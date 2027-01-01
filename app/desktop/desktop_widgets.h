// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/desktop/widget_store.h"
#include "core/notes/note_store.h"

#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>
#include <utility>

class QQmlEngine;

namespace daylayer::app {

class Calendar;
class ClipboardHistory;
class Companion;
class Extensions;
class FocusTime;
class Lookup;
class Monitor;
class Notes;

// What the widgets show comes from the rest of Daylayer.
struct WidgetSources {
    QQmlEngine* engine = nullptr;
    Companion* companion = nullptr;
    Notes* notes = nullptr;
    Calendar* calendar = nullptr;
    Lookup* lookup = nullptr;
    FocusTime* focus = nullptr;
    ClipboardHistory* history = nullptr;
    Extensions* extensions = nullptr;
    Monitor* monitor = nullptr;
    using PlayerFound = std::function<void(const QString& service, const QVariantMap& properties)>;
    std::function<void(const PlayerFound& found)> player;
    // Opens a page of the palette, by its id.
    std::function<void(const QString& id, const QString& token)> openPage;
};

// The widgets on the desktop (NOT-120 to NOT-149, ADR 0039). The companion draws them; here is
// which there are, where, with what settings, and what they show. Their list is one file and each
// sticky note a Markdown file, so nothing is lost with the companion or GNOME. While the feature
// is off, or no widget asks, nothing here runs.
class DesktopWidgets : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(DesktopWidgetsBackend)
    QML_UNCREATABLE("Created in C++")
    // Why nothing is on the desktop, for the user; empty when all is well.
    Q_PROPERTY(QString missing READ missing NOTIFY changed)
    // Another extension with widgets on the desktop, by name; empty for none.
    Q_PROPERTY(QString other READ other NOTIFY changed)
    // One with numbers in the top bar, as the monitor has.
    Q_PROPERTY(QString otherNumbers READ otherNumbers NOTIFY changed)
    // [{id, kind, name, icon, title, fields: [{key, name, type, value, hint, options}]}]
    Q_PROPERTY(QVariantList widgets READ widgets NOTIFY changed)
    // [{kind, name, icon, description}]
    Q_PROPERTY(QVariantList kinds READ kinds CONSTANT)

public:
    // The page a to-do widget shows; the one that "todo ..." writes to until another is chosen.
    [[nodiscard]] static QString listOf(const QJsonObject& settings);
    explicit DesktopWidgets(WidgetSources sources);

    [[nodiscard]] QString missing() const;
    [[nodiscard]] QString other() const { return otherName(false); }
    [[nodiscard]] QString otherNumbers() const { return otherName(true); }
    [[nodiscard]] QVariantList widgets() const;
    [[nodiscard]] static QVariantList kinds();
    // The widget whose settings the user asked for on the desktop, once.
    Q_INVOKABLE [[nodiscard]] QString takeWanted() { return std::exchange(m_wanted, {}); }
    [[nodiscard]] bool isOn() const;
    [[nodiscard]] bool isHidden() const { return on("desktopWidgetsHidden"); }
    [[nodiscard]] bool isLocked() const { return on("desktopWidgetsLocked"); }

    // Looks for other extensions; the settings page does it when it opens.
    Q_INVOKABLE void look();
    // Turns Daylayer's GNOME extension on. A message.
    // Turns the other extension off, only when the user presses that button. A message.
    Q_INVOKABLE QString turnOffOther(bool numbers);
    // These give a message, empty when it went well.
    Q_INVOKABLE QString add(const QString& kind);
    // A sticky note with this text, shown above the windows.
    QString addNote(const QString& text);
    Q_INVOKABLE QString remove(const QString& id);
    Q_INVOKABLE QString change(const QString& id, const QString& key, const QVariant& value);
    // "edit" and "peek" bring the widgets above the windows.
    Q_INVOKABLE [[nodiscard]] QString show(const QString& what) const;
    Q_INVOKABLE void setHidden(bool hidden);
    Q_INVOKABLE void setLocked(bool locked);
    // What a field of the type "note", "card" or "apps" can be: [{value, label}].
    Q_INVOKABLE [[nodiscard]] QVariantList choicesFor(const QString& type) const;

public slots: // NOLINT(readability-redundant-access-specifiers)
    // Sends all settings and widgets to the companion, and then what they show.
    void push();

signals:
    void changed();
    // The user wants the settings of the widgets.
    void settingsWanted(const QString& activationToken);

private slots:
    void onPlayerChanged(); // NOLINT(readability-make-member-function-const): a slot.

private: // NOLINT(readability-redundant-access-specifiers)
    using Widget = core::DesktopWidget;

    [[nodiscard]] QString otherName(bool numbers) const;
    [[nodiscard]] bool on(const char* preference) const;
    void setPreference(const char* name, bool value);
    [[nodiscard]] QJsonObject config() const;
    // Reads the file when it was not read yet; false when it cannot be.
    bool load();

    void onEvent(const QJsonObject& event);
    void addFrom(const QJsonObject& event);
    void onWidgetEvent(Widget widget, const QString& what, const QJsonObject& event);
    void onAct(const Widget& widget, const QString& action, const QString& value,
               const QString& token);
    // Sends what these show; all of them when `kind` is empty.
    void sendKind(const QString& kind = {});
    void send(const Widget& widget);
    static void sendContent(const QString& id, const QJsonObject& content);

    // What a widget shows now; empty when it is sent later.
    [[nodiscard]] QJsonObject contentOf(const Widget& widget);
    [[nodiscard]] static QJsonObject worldContent(const QJsonObject& settings);
    [[nodiscard]] static QJsonObject systemContent(const QJsonObject& settings);
    [[nodiscard]] static QJsonObject shortcutsContent(const QJsonObject& settings);
    [[nodiscard]] static QJsonObject quoteContent(const QJsonObject& settings);
    [[nodiscard]] QJsonObject calendarContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject resourceContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject weatherContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject todoContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject focusContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject notesContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject clipboardContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonObject extensionContent(const QJsonObject& settings) const;
    [[nodiscard]] QJsonArray pointsOf(const QString& history) const;
    void readPlayer();
    void readBatteries(const QString& id);
    void readPicture(const Widget& widget);

    // Sticky notes: files of their own in the notes folder.
    [[nodiscard]] QJsonObject noteContent(const Widget& widget);
    void saveNote(const Widget& widget, const QString& text, const QString& base);
    void settleNote(const Widget& widget);
    // Where the pictures of a note's text are, made small; those that are not yet come later.
    [[nodiscard]] QJsonObject picturesOf(const Widget& widget, const QString& text);
    void openFrom(const Widget& widget, const QString& action, const QString& value,
                  const QString& token);
    // A picture for the note: this PNG, or one that the user chooses.
    void addPicture(const Widget& widget, const QByteArray& png);
    void watchNotes();
    void setNoteFile(const QString& id, const QString& file);
    void useFolders();
    void followFile(const QString& from, const QString& to);

    void copyClip(const QString& hash) const;
    // Names a clip without its text.
    [[nodiscard]] static QString hashOf(const QString& text);
    static void openShortcut(const QJsonObject& settings, const QString& item);
    void tickTask(const Widget& widget, const QString& value);
    void timerAct(const Widget& widget, const QString& action);
    [[nodiscard]] static QJsonObject timerContent(const Widget& widget);
    // Waits for the timer that is over first, and tells of those that are.
    void watchTimers();

    WidgetSources m_from;
    QObject* m_preferences;
    core::WidgetStore m_store;
    bool m_loaded = false;
    bool m_pushed = false; // The companion has widgets from here.
    core::NoteStore m_lists;
    QFileSystemWatcher m_watcher;
    QTimer m_later; // Files change several times at once.
    QTimer m_alarm;
    QString m_problem;
    QString m_wanted;     // An id, for the settings page.
    QStringList m_active; // GNOME's extensions that are on.
    QString m_player;     // Its name on the bus.
    bool m_followsPlayers = false;
};

} // namespace daylayer::app
