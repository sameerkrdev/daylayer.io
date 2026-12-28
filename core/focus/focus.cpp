// SPDX-License-Identifier: GPL-3.0-or-later
#include "focus.h"

#include <QRegularExpression>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMinute = 60'000;
constexpr int kMostRounds = 12;

// Desktop categories by the name of ours (freedesktop.org Desktop Menu Specification).
const QHash<QString, QStringList>& categoryTable() {
    static const QHash<QString, QStringList> table{
        {u"social"_s, {u"instantmessaging"_s, u"chat"_s, u"ircclient"_s, u"contactmanagement"_s}},
        {u"email"_s, {u"email"_s}},
        {u"games"_s, {u"game"_s}},
        {u"media"_s, {u"player"_s, u"music"_s, u"tv"_s}},
        {u"news"_s, {u"news"_s, u"feed"_s}},
        {u"browsers"_s, {u"webbrowser"_s}}};
    return table;
}

QString goalOf(const QString& text) {
    static const QRegularExpression lead(u"^(?:to|on|for)\\s+"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    return text.trimmed().remove(lead);
}

// Minutes until the clock next shows what `match` caught.
std::optional<int> minutesUntil(const QRegularExpressionMatch& match, const QDateTime& now) {
    int hour = match.captured(1).toInt();
    const QString half = match.captured(3).toLower();
    if (!half.isEmpty()) {
        if (hour < 1 || hour > 12) {
            return std::nullopt;
        }
        hour = (hour % 12) + (half == u"pm" ? 12 : 0);
    }
    const QTime time(hour, match.captured(2).toInt());
    if (!time.isValid()) {
        return std::nullopt;
    }
    QDateTime end(now.date(), time);
    if (end <= now) {
        end = end.addDays(1);
    }
    return static_cast<int>((now.msecsTo(end) + kMinute - 1) / kMinute);
}

void addMatching(QStringList& ids, const QString& line, const QList<FocusApp>& installed) {
    const QStringList wanted =
        line.startsWith(u'@') ? categoryTable().value(line.sliced(1)) : QStringList();
    for (const FocusApp& app : installed) {
        const QString id = app.id.toLower();
        const bool named = app.name.toLower() == line || id == line || id == line + u".desktop";
        const bool grouped = std::ranges::any_of(app.categories, [&wanted](const QString& name) {
            return wanted.contains(name.toLower());
        });
        if ((named || grouped) && !ids.contains(app.id)) {
            ids.append(app.id);
        }
    }
}

} // namespace

std::optional<FocusPlan> parseFocus(const QString& text, const QDateTime& now, int breakMinutes) {
    constexpr auto kNoCase = QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression rounds(
        u"^(\\d{1,2})\\s*x\\s*(\\d{1,4})(?:\\s*/\\s*(\\d{1,3}))?(?:\\s+(.*))?$"_s, kNoCase);
    static const QRegularExpression noLimit(u"^no limit(?:\\s+(.*))?$"_s, kNoCase);
    static const QRegularExpression until(
        u"^until\\s+(\\d{1,2})(?:[:.](\\d{2}))?\\s*(am|pm)?(?:\\s+(.*))?$"_s, kNoCase);
    static const QRegularExpression length(
        u"^(?:for\\s+)?(?:(\\d+(?:\\.\\d+)?)\\s*(?:hours?|hrs?|h)(?=\\d|\\b))?\\s*"
        "(?:(\\d+)\\s*(?:minutes?|mins?|m)?\\b)?(?:\\s+(.*))?$"_s,
        kNoCase);
    const QString typed = text.simplified();
    if (typed.isEmpty()) {
        return std::nullopt;
    }
    FocusPlan plan{.goal = {}, .breakMinutes = breakMinutes};
    if (const auto match = rounds.match(typed); match.hasMatch()) {
        plan.rounds = match.captured(1).toInt();
        plan.minutes = match.captured(2).toInt();
        if (match.hasCaptured(3)) {
            plan.breakMinutes = match.captured(3).toInt();
        }
        plan.goal = goalOf(match.captured(4));
        const int total = plan.rounds * (plan.minutes + plan.breakMinutes);
        return plan.rounds >= 1 && plan.rounds <= kMostRounds && plan.minutes >= 1 &&
                       plan.breakMinutes >= 1 && total <= kMostFocusMinutes
                   ? std::optional(plan)
                   : std::nullopt;
    }
    if (const auto match = noLimit.match(typed); match.hasMatch()) {
        plan.goal = goalOf(match.captured(1));
        return plan;
    }
    if (const auto match = until.match(typed); match.hasMatch()) {
        const std::optional<int> minutes = minutesUntil(match, now);
        plan.minutes = minutes.value_or(0);
        plan.goal = goalOf(match.captured(4));
        return minutes ? std::optional(plan) : std::nullopt;
    }
    if (const auto match = length.match(typed); match.hasCaptured(1) || match.hasCaptured(2)) {
        const double minutes = (match.captured(1).toDouble() * 60) + match.captured(2).toInt();
        plan.minutes = static_cast<int>(std::min<double>(minutes, kMostFocusMinutes + 1));
        plan.goal = goalOf(match.captured(3));
        return plan.minutes >= 1 && plan.minutes <= kMostFocusMinutes ? std::optional(plan)
                                                                      : std::nullopt;
    }
    plan.goal = goalOf(typed);
    return plan;
}

bool isFocusTime(const QString& text, const QDateTime& now) {
    const std::optional<FocusPlan> plan = parseFocus(text, now, 1);
    return text.isEmpty() || (plan && plan->goal.isEmpty());
}

void FocusClock::start(const FocusPlan& plan, qint64 now) {
    m_plan = plan;
    m_round = 1;
    m_worked = 0;
    begin(Phase::Work, plan.minutes, now);
}

void FocusClock::begin(Phase phase, int minutes, qint64 now) {
    m_phase = phase;
    m_paused = false;
    // Without an end, it ends after a day.
    m_length = qint64{minutes == 0 ? kMostFocusMinutes : minutes} * kMinute;
    m_since = now;
}

void FocusClock::pause(qint64 now) {
    if (m_phase == Phase::Off || m_paused) {
        return;
    }
    m_worked = worked(now);
    m_length -= spent(now);
    m_paused = true;
}

void FocusClock::resume(qint64 now) {
    m_since = m_paused ? now : m_since;
    m_paused = false;
}

bool FocusClock::extend(int minutes, qint64 now) {
    const std::optional<qint64> left = remaining(now);
    if (!left || *left + (minutes * kMinute) > kMostFocusMinutes * kMinute) {
        return false;
    }
    m_length += minutes * kMinute;
    return true;
}

std::optional<qint64> FocusClock::remaining(qint64 now) const {
    if (m_phase == Phase::Off || (m_phase == Phase::Work && m_plan.minutes == 0)) {
        return std::nullopt;
    }
    return std::max<qint64>(0, m_length - spent(now));
}

qint64 FocusClock::worked(qint64 now) const {
    return m_worked + (m_phase == Phase::Work ? std::min(spent(now), m_length) : 0);
}

FocusClock::Event FocusClock::advance(qint64 now) {
    if (m_phase == Phase::Off || m_paused || m_length - spent(now) > 0) {
        return Event::None;
    }
    m_worked = worked(now);
    if (m_phase == Phase::Break) {
        ++m_round;
        begin(Phase::Work, m_plan.minutes, now);
        return Event::WorkStarted;
    }
    if (m_round < m_plan.rounds) {
        begin(Phase::Break, m_plan.breakMinutes, now);
        return Event::BreakStarted;
    }
    // Kept until stop(), for worked().
    m_since = now;
    m_length = 0;
    return Event::Over;
}

QStringList focusCategories() {
    return {u"social"_s, u"email"_s, u"games"_s, u"media"_s, u"news"_s, u"browsers"_s};
}

QStringList focusApps(const QString& lines, const QString& own, const QList<FocusApp>& installed) {
    QHash<QString, QStringList> ownCategories;
    for (const QString& line : own.toLower().split(u'\n')) {
        const QString name = line.section(u':', 0, 0).trimmed();
        for (const QString& app : line.section(u':', 1).split(u',', Qt::SkipEmptyParts)) {
            ownCategories[u'@' + name].append(app.trimmed());
        }
    }
    QStringList result;
    for (const QString& raw : lines.toLower().split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        const auto category = ownCategories.constFind(line);
        for (const QString& entry :
             category == ownCategories.cend() ? QStringList{line} : *category) {
            addMatching(result, entry, installed);
        }
    }
    return result;
}

QList<FocusCategory> focusCategoriesIn(const QString& own) {
    QList<FocusCategory> result;
    for (const QString& line : own.split(u'\n')) {
        const qsizetype colon = line.indexOf(u':');
        FocusCategory category{.name = line.first(std::max<qsizetype>(colon, 0)).trimmed(),
                               .apps = {}};
        if (category.name.isEmpty()) {
            continue;
        }
        for (const QString& app : line.sliced(colon + 1).split(u',')) {
            if (!app.trimmed().isEmpty()) {
                category.apps.append(app.trimmed());
            }
        }
        result.append(category);
    }
    return result;
}

QString withFocusCategory(const QString& own, const QString& before,
                          const FocusCategory& category) {
    QList<FocusCategory> all = focusCategoriesIn(own);
    const auto old = std::ranges::find(all, before, &FocusCategory::name);
    if (old != all.end()) {
        *old = category;
    } else {
        all.append(category);
    }
    QStringList lines;
    for (const FocusCategory& one : std::as_const(all)) {
        if (!one.name.isEmpty()) {
            lines.append(one.name + u": "_s + one.apps.join(u", "));
        }
    }
    return lines.join(u'\n');
}

CategoryName checkCategoryName(const QString& name, const QString& own) {
    if (name.trimmed().isEmpty()) {
        return CategoryName::Empty;
    }
    if (name.contains(u':') || name.contains(u'\n') || name.contains(u'@')) {
        return CategoryName::Signs;
    }
    const auto same = [&name](const QString& other) {
        return other.compare(name.trimmed(), Qt::CaseInsensitive) == 0;
    };
    const QList<FocusCategory> all = focusCategoriesIn(own);
    return std::ranges::any_of(focusCategories(), same) ||
                   std::ranges::any_of(all, same, &FocusCategory::name)
               ? CategoryName::Taken
               : CategoryName::Good;
}

} // namespace daylayer::core
