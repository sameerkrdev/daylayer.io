// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/focus/focus.h"
#include "palette_item.h"
#include "recording_toolbar.h"
#include "tool_host.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>

namespace daylayer::app {

// Focus time (SYS-016, SYS-036, SYS-050 to SYS-057): notifications are off and apps are blocked
// while the user works, not in breaks and pauses. Blocking running apps needs the companion.
class FocusTime : public QObject {
    Q_OBJECT

public:
    explicit FocusTime(ToolHost host);

    // The palette's "Focus time" page and snooze page.
    [[nodiscard]] QList<PaletteItem> pages();
    // Start or finish, pause and so on, for shortcuts.
    [[nodiscard]] QList<PaletteItem> commands();
    // Whether `desktopId` is not to start now.
    // Lets it run for a few minutes, and starts it with `open`.
    QString snooze(const QString& desktopId, bool open);
    [[nodiscard]] bool blocks(const QString& desktopId) const {
        return m_blocked.contains(desktopId);
    }
    [[nodiscard]] bool isOn() const { return m_clock.phase() != core::FocusClock::Phase::Off; }
    // Not in a break or a pause.
    [[nodiscard]] bool isWorking() const {
        return m_clock.phase() == core::FocusClock::Phase::Work && !m_clock.isPaused();
    }
    [[nodiscard]] QString goal() const { return m_clock.plan().goal; }
    [[nodiscard]] QString status() const; // "12 minutes left".
    void finish(bool early);
    // `typed` as core::parseFocus() reads it. A problem, or nothing.
    QString start(const QString& typed);

signals:
    void finished(int minutes);
    // What rests may have changed: a session, a break or a pause began or ended.
    void applied();

private:
    [[nodiscard]] qint64 now() const { return m_time.elapsed(); }
    QString toggle();
    // For `minutes`, after which it reminds; 0 for until the user goes on.
    QString pause(int minutes);
    QString resume();
    QString extend(int minutes);
    void tick();
    // Makes notifications, the blocked apps, the bar and the timer fit the session.
    void apply();
    void showBar();
    void onBar(const QByteArray& command);
    static void setBanners(bool on);
    [[nodiscard]] static QList<core::FocusApp> installed();
    // The apps to block now, by the settings.
    [[nodiscard]] static QStringList appsToBlock();
    void startAgain();
    [[nodiscard]] QList<PaletteItem> rows(const QString& query);
    [[nodiscard]] QList<PaletteItem> sessionRows();
    [[nodiscard]] QList<PaletteItem> snoozeRows();
    // The form to start a session, or to change the one that runs.
    [[nodiscard]] PalettePage sessionForm();
    QString submitSession(const QVariantMap& values);
    // The form for one of the user's own categories, `before`; for a new one when that is empty.
    [[nodiscard]] PalettePage categoryForm(const core::FocusCategory& before);
    QString submitCategory(const QString& before, const QVariantMap& values);
    [[nodiscard]] QList<PaletteItem> categoryRows();
    void deleteCategory(const QString& name);
    // Puts `now` where the lists of apps name the category `before`.
    void renameInLists(const QString& before, const QString& now) const;

    ToolHost m_host;
    core::FocusClock m_clock;
    QElapsedTimer
        m_time; // Stands still while the computer sleeps, as Linux's monotonic clock does.
    QTimer m_tick;
    qint64 m_pauseEnd = 0; // When to remind; 0 for never.
    QStringList m_blocked;
    QHash<QString, qint64> m_snoozed; // Until when.
    QStringList m_quit;               // Apps that were open and got blocked.
    QString m_attempt;                // The blocked app that was started last, for the bar.
    RecordingToolbar m_bar;
};

} // namespace daylayer::app
