// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

namespace daylayer::core {

// A focus session as the user asked for it.
struct FocusPlan {
    QString goal;
    int minutes = 0; // Of each round; 0 for as long as the user likes.
    int rounds = 1;
    int breakMinutes = 5; // Between rounds.

    bool operator==(const FocusPlan&) const = default;
};
constexpr int kMostFocusMinutes = 24 * 60;

// Reads "50 write the report", "1h 30m", "until 16:30 mail", "4x25/5 study" (rounds, minutes and
// the break between them), and "no limit" or a goal alone, which have no end. Empty for a time it
// cannot keep.
[[nodiscard]] std::optional<FocusPlan> parseFocus(const QString& text, const QDateTime& now,
                                                  int breakMinutes);

// Whether `text` is only a time that parseFocus() reads, or empty.
[[nodiscard]] bool isFocusTime(const QString& text, const QDateTime& now);

// Runs a plan. Times are milliseconds of a clock that stands still while the computer sleeps, so
// a session waits for it to wake.
class FocusClock {
public:
    enum class Phase : std::uint8_t { Off, Work, Break };
    enum class Event : std::uint8_t { None, BreakStarted, WorkStarted, Over };

    void start(const FocusPlan& plan, qint64 now);
    void pause(qint64 now);
    void resume(qint64 now);
    // Makes this round or break longer. False when it has no end or would pass 24 hours.
    bool extend(int minutes, qint64 now);
    void stop() { m_phase = Phase::Off; }
    void setGoal(const QString& goal) { m_plan.goal = goal; }

    [[nodiscard]] const FocusPlan& plan() const { return m_plan; }
    [[nodiscard]] Phase phase() const { return m_phase; }
    [[nodiscard]] bool isPaused() const { return m_paused; }
    [[nodiscard]] int round() const { return m_round; }
    // Of this round or break; nothing when it has no end.
    [[nodiscard]] std::optional<qint64> remaining(qint64 now) const;
    // Focused so far, without breaks and pauses.
    [[nodiscard]] qint64 worked(qint64 now) const;
    // Goes on to the next round or break when this one is over.
    Event advance(qint64 now);

private:
    void begin(Phase phase, int minutes, qint64 now);
    [[nodiscard]] qint64 spent(qint64 now) const { return m_paused ? 0 : now - m_since; }

    FocusPlan m_plan;
    Phase m_phase = Phase::Off;
    bool m_paused = false;
    int m_round = 1;
    qint64 m_length = 0; // Left of this phase at m_since.
    qint64 m_since = 0;
    qint64 m_worked = 0; // Until m_since.
};

struct FocusApp {
    QString id; // The .desktop file name.
    QString name;
    QStringList categories; // From the .desktop file.
};
// Groups of apps that come with Daylayer, found by what the apps say they are: "social",
// "email", "games", "media", "news" and "browsers".
[[nodiscard]] QStringList focusCategories();
// The user's own categories, one per line, as "Work: Firefox, Files".
struct FocusCategory {
    QString name;
    QStringList apps;

    bool operator==(const FocusCategory&) const = default;
};
[[nodiscard]] QList<FocusCategory> focusCategoriesIn(const QString& own);
// `own` with `category` in place of the one called `before`, or as a new one when that is empty.
// Without a name, `before` goes.
[[nodiscard]] QString withFocusCategory(const QString& own, const QString& before,
                                        const FocusCategory& category);
// Why a category cannot have this name, or nothing. `own` are the other ones.
enum class CategoryName : std::uint8_t { Good, Empty, Signs, Taken };
[[nodiscard]] CategoryName checkCategoryName(const QString& name, const QString& own);
// The ids of the apps that `lines` name: an app's name, its .desktop file name with or without
// ".desktop", or "@" and a category. `own` holds the user's own categories, one per line, as
// "Work: Firefox, Files". Case does not matter.
[[nodiscard]] QStringList focusApps(const QString& lines, const QString& own,
                                    const QList<FocusApp>& installed);

} // namespace daylayer::core
