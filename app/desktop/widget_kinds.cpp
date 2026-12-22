// SPDX-License-Identifier: GPL-3.0-or-later
#include "widget_kinds.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("widgets", text);
}

QJsonArray choices(const QList<std::pair<QJsonValue, QString>>& list) {
    QJsonArray result;
    for (const auto& [value, label] : list) {
        result.append(QJsonObject{{u"value"_s, value}, {u"label"_s, label}});
    }
    return result;
}

WidgetField flag(const QString& key, const QString& name, bool on) {
    return {.key = key, .name = name, .type = u"switch"_s, .value = on};
}

WidgetField choice(const QString& key, const QString& name, const QJsonValue& value,
                   const QList<std::pair<QJsonValue, QString>>& list) {
    return {
        .key = key, .name = name, .type = u"choice"_s, .value = value, .options = choices(list)};
}

QJsonObject ring(double part, const QString& label, const QString& text) {
    return {{u"part"_s, part}, {u"label"_s, label}, {u"text"_s, text}};
}

QJsonObject row(const QString& icon, const QString& text, const QString& detail = {}) {
    return {{u"icon"_s, icon}, {u"text"_s, text}, {u"detail"_s, detail}};
}

// Those that come first in the gallery: notes, time and numbers.
QList<WidgetKind> firstKinds() {
    const QStringList all{u"small"_s, u"medium"_s, u"large"_s};
    return {
        {.id = u"note"_s,
         .name = tr("Sticky note"),
         .icon = u"note"_s,
         .description = tr("A coloured note to write on, saved in your notes folder"),
         .sizes = {},
         .fields = {choice(u"color"_s, tr("Colour"), u"lemon"_s,
                           {{u"lemon"_s, tr("Lemon")},
                            {u"peach"_s, tr("Peach")},
                            {u"rose"_s, tr("Rose")},
                            {u"lilac"_s, tr("Lilac")},
                            {u"sky"_s, tr("Sky")},
                            {u"mint"_s, tr("Mint")}}),
                    choice(u"textSize"_s, tr("Size of the text"), u"normal"_s,
                           {{u"small"_s, tr("Small")},
                            {u"normal"_s, tr("Normal")},
                            {u"large"_s, tr("Large")}})},
         .example = {{u"text"_s, tr("**Today**\n- [x] Water the plants\n- [ ] Call Mum")}}},
        {.id = u"clock"_s,
         .name = tr("Clock"),
         .icon = u"timer"_s,
         .description = tr("The time, with hands or in digits"),
         .sizes = {u"small"_s, u"medium"_s},
         .fields = {choice(u"style"_s, tr("Look"), u"digital"_s,
                           {{u"digital"_s, tr("Digits")}, {u"analogue"_s, tr("Hands")}}),
                    flag(u"seconds"_s, tr("Show the seconds"), false)},
         .example = {{u"settings"_s, QJsonObject{{u"style"_s, u"analogue"_s}}}}},
        {.id = u"world"_s,
         .name = tr("World clock"),
         .icon = u"theme"_s,
         .description = tr("The time in several cities"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .fields = {{.key = u"cities"_s,
                     .name = tr("Cities"),
                     .type = u"lines"_s,
                     .value = u"London\nNew York\nTokyo"_s,
                     .hint = tr("One city or country on each line")}},
         .example = {{u"zones"_s,
                      QJsonArray{
                          QJsonObject{{u"name"_s, u"London"_s}, {u"zone"_s, u"Europe/London"_s}},
                          QJsonObject{{u"name"_s, u"Tokyo"_s}, {u"zone"_s, u"Asia/Tokyo"_s}}}}}},
        {.id = u"calendar"_s,
         .name = tr("Calendar"),
         .icon = u"calendar"_s,
         .description = tr("The month, and what comes next in your calendars"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .every = 600,
         .fields = {flag(u"events"_s, tr("Show the next events"), true)}},
        {.id = u"calculator"_s,
         .name = tr("Calculator"),
         .icon = u"calculator"_s,
         .description = tr("Works with the mouse and with the number keys"),
         .sizes = {u"large"_s}},
        {.id = u"resources"_s,
         .name = tr("Resources"),
         .icon = u"power"_s,
         .description = tr("How busy the processor, memory and network are"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .every = 2,
         .fields = {choice(u"style"_s, tr("Look"), u"rings"_s,
                           {{u"rings"_s, tr("Rings")}, {u"graphs"_s, tr("Graphs")}}),
                    flag(u"processor"_s, tr("Processor"), true),
                    flag(u"memory"_s, tr("Memory"), true),
                    flag(u"temperature"_s, tr("Temperature"), true),
                    flag(u"network"_s, tr("Network"), true)},
         .example = {{u"rings"_s, QJsonArray{ring(0.23, tr("Processor"), u"23 %"_s),
                                             ring(0.58, tr("Memory"), u"58 %"_s)}}}},
        {.id = u"system"_s,
         .name = tr("Disks and uptime"),
         .icon = u"folder"_s,
         .description = tr("The space on your disks, and how long the computer has been on"),
         .sizes = {u"medium"_s, u"large"_s},
         .every = 60,
         .example = {{u"title"_s, tr("On for 3 hours")},
                     {u"rows"_s, QJsonArray{QJsonObject{{u"icon"_s, u"drive-harddisk-symbolic"_s},
                                                        {u"text"_s, tr("This computer")},
                                                        {u"part"_s, 0.4}}}}}},
        {.id = u"battery"_s,
         .name = tr("Batteries"),
         .icon = u"power"_s,
         .description = tr("Of this computer, and of mice, keyboards and headphones"),
         .sizes = {u"small"_s, u"medium"_s},
         .every = 60,
         .example = {{u"rows"_s, QJsonArray{QJsonObject{{u"icon"_s, u"battery-symbolic"_s},
                                                        {u"text"_s, tr("Battery")},
                                                        {u"detail"_s, u"81 %"_s},
                                                        {u"level"_s, 0.81}}}}}},
    };
}

QList<WidgetKind> otherKinds() {
    return {
        {.id = u"weather"_s,
         .name = tr("Weather"),
         .icon = u"weather"_s,
         .description = tr("For a place you choose; its name is sent to open-meteo.com"),
         .sizes = {u"small"_s, u"medium"_s},
         .every = 1800,
         .fields = {{.key = u"place"_s,
                     .name = tr("Place"),
                     .type = u"text"_s,
                     .value = QString(),
                     .hint = tr("While this is empty nothing is asked. With a place, its name is "
                                "sent to open-meteo.com every half hour while the widget is in "
                                "sight")}},
         .example = {{u"title"_s, u"Lisbon"_s}, {u"big"_s, u"21°C"_s}, {u"small"_s, tr("sunny")}}},
        {.id = u"player"_s,
         .name = tr("Now playing"),
         .icon = u"sound"_s,
         .description = tr("What a music or video app plays, with buttons"),
         .sizes = {u"medium"_s, u"small"_s},
         .every = 30,
         .example = {{u"title"_s, tr("Now playing")}, {u"message"_s, tr("A song")}}},
        {.id = u"todo"_s,
         .name = tr("To-do list"),
         .icon = u"tasks"_s,
         .description = tr("The tasks of one of your notes, to tick off"),
         .sizes = {u"small"_s, u"medium"_s, u"large"_s},
         .every = 60,
         .fields = {{.key = u"list"_s, .name = tr("Note"), .type = u"note"_s, .value = QString()},
                    flag(u"done"_s, tr("Show what is done"), false)},
         .example = {{u"rows"_s,
                      QJsonArray{QJsonObject{{u"text"_s, tr("Buy bread")}, {u"checked"_s, true}},
                                 QJsonObject{{u"text"_s, tr("Post the letter")},
                                             {u"checked"_s, false}}}}}},
        {.id = u"countdown"_s,
         .name = tr("Countdown"),
         .icon = u"star"_s,
         .description = tr("The days until a date"),
         .sizes = {u"small"_s, u"medium"_s},
         .fields =
             {{.key = u"title"_s, .name = tr("What for"), .type = u"text"_s, .value = QString()},
              {.key = u"date"_s,
               .name = tr("Date"),
               .type = u"date"_s,
               .value = QString(),
               .hint = tr("Year, month and day, such as 2027-06-21")}},
         .example = {{u"settings"_s,
                      QJsonObject{{u"title"_s, tr("Holiday")}, {u"date"_s, u"2030-07-01"_s}}}}},
        {.id = u"timer"_s,
         .name = tr("Timer"),
         .icon = u"bell"_s,
         .description = tr("A timer that tells you when it is over, or a stopwatch"),
         .sizes = {u"small"_s, u"medium"_s},
         .fields = {choice(u"mode"_s, tr("Kind"), u"timer"_s,
                           {{u"timer"_s, tr("Timer")}, {u"stopwatch"_s, tr("Stopwatch")}}),
                    choice(u"minutes"_s, tr("Length"), 5,
                           {{1, tr("1 minute")},
                            {3, tr("3 minutes")},
                            {5, tr("5 minutes")},
                            {10, tr("10 minutes")},
                            {15, tr("15 minutes")},
                            {25, tr("25 minutes")},
                            {45, tr("45 minutes")},
                            {60, tr("1 hour")}})}},
        {.id = u"focus"_s,
         .name = tr("Focus time"),
         .icon = u"pause"_s,
         .description = tr("Starts focus time and shows what is left"),
         .sizes = {u"small"_s, u"medium"_s},
         .every = 30,
         .fields = {choice(
             u"minutes"_s, tr("Length"), 25,
             {{25, tr("25 minutes")}, {50, tr("50 minutes")}, {90, tr("90 minutes")}})},
         .example = {{u"title"_s, tr("Focus time")}, {u"big"_s, tr("25 min")}}},
        {.id = u"notes"_s,
         .name = tr("Quick notes"),
         .icon = u"note"_s,
         .description = tr("Your notes, to open with a click"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .every = 60,
         .example = {{u"title"_s, tr("Notes")},
                     {u"rows"_s, QJsonArray{row(u"text-x-generic-symbolic"_s, tr("Ideas"))}}}},
        {.id = u"clipboard"_s,
         .name = tr("Clipboard"),
         .icon = u"clipboard"_s,
         .description = tr("What you copied last, to copy again with a click. Anyone who sees your "
                           "desktop sees it"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .example = {{u"title"_s, tr("Copied")},
                     {u"rows"_s, QJsonArray{row(u"edit-copy-symbolic"_s, u"daylayer.io"_s)}}}},
        {.id = u"shortcuts"_s,
         .name = tr("Shortcuts"),
         .icon = u"grid"_s,
         .description = tr("Apps and folders to open with a click"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .fields = {{.key = u"items"_s,
                     .name = tr("Apps and folders"),
                     .type = u"apps"_s,
                     .value = QString()}},
         .example = {{u"rows"_s, QJsonArray{row(u"folder-symbolic"_s, tr("Documents")),
                                            row(u"folder-symbolic"_s, tr("Downloads"))}}}},
        {.id = u"picture"_s,
         .name = tr("Pictures"),
         .icon = u"image"_s,
         .description = tr("The pictures of a folder, one after the other"),
         .sizes = {u"medium"_s, u"small"_s, u"large"_s},
         .every = 60,
         .fields =
             {{.key = u"folder"_s, .name = tr("Folder"), .type = u"folder"_s, .value = QString()},
              choice(u"minutes"_s, tr("Next picture"), 30,
                     {{1, tr("Every minute")},
                      {5, tr("Every 5 minutes")},
                      {30, tr("Every half hour")},
                      {1440, tr("Every day")}})},
         .example = {{u"message"_s, tr("Your pictures")}}},
        {.id = u"quote"_s,
         .name = tr("Line of the day"),
         .icon = u"text"_s,
         .description = tr("A thought for the day, or your own lines"),
         .sizes = {u"medium"_s, u"small"_s},
         .every = 1800,
         .fields = {{.key = u"lines"_s,
                     .name = tr("Your own lines"),
                     .type = u"lines"_s,
                     .value = QString(),
                     .hint = tr("One on each line; empty for Daylayer's")}},
         .example = {{u"message"_s, quoteOf(0)}}},
        {.id = u"extension"_s,
         .name = tr("Extension card"),
         .icon = u"layers"_s,
         .description = tr("A card of an extension you installed in Daylayer"),
         .sizes = {u"small"_s, u"medium"_s},
         .every = 60,
         .fields = {{.key = u"card"_s, .name = tr("Card"), .type = u"card"_s, .value = QString()}},
         .example = {{u"title"_s, tr("Extension")}, {u"message"_s, tr("Its card")}}},
    };
}

} // namespace

const QList<WidgetKind>& widgetKinds() {
    static const QList<WidgetKind> kinds = firstKinds() + otherKinds();
    return kinds;
}

const WidgetKind* widgetKind(const QString& id) {
    const QList<WidgetKind>& kinds = widgetKinds();
    const auto kind = std::ranges::find(kinds, id, &WidgetKind::id);
    return kind == kinds.cend() ? nullptr : &*kind;
}

QJsonObject widgetSettings(const WidgetKind& kind, const QJsonObject& settings) {
    QJsonObject result;
    for (const WidgetField& field : kind.fields) {
        const QJsonValue value = settings.value(field.key);
        result.insert(field.key, value.type() == field.value.type() ? value : field.value);
    }
    return result;
}

QString quoteOf(qint64 day) {
    // Written for Daylayer.
    static constexpr std::array kLines{
        QT_TRANSLATE_NOOP("widgets", "Start with the part you can finish before lunch."),
        QT_TRANSLATE_NOOP("widgets", "A short walk is also work on the problem."),
        QT_TRANSLATE_NOOP("widgets", "Write it down; your head is for having ideas."),
        QT_TRANSLATE_NOOP("widgets", "The first version only has to exist."),
        QT_TRANSLATE_NOOP("widgets", "Ask the simple question first."),
        QT_TRANSLATE_NOOP("widgets", "One thing at a time is faster than it looks."),
        QT_TRANSLATE_NOOP("widgets", "Leave the place a little tidier than you found it."),
        QT_TRANSLATE_NOOP("widgets", "Rest is part of the plan."),
        QT_TRANSLATE_NOOP("widgets", "Small steps still arrive."),
        QT_TRANSLATE_NOOP("widgets", "Say no to one thing today."),
        QT_TRANSLATE_NOOP("widgets", "What would make this easy?"),
        QT_TRANSLATE_NOOP("widgets", "Done today is better than perfect next month."),
        QT_TRANSLATE_NOOP("widgets", "Thank someone who helped you this week."),
        QT_TRANSLATE_NOOP("widgets", "Look out of the window for a minute."),
        QT_TRANSLATE_NOOP("widgets", "Learn one thing that has no use yet."),
        QT_TRANSLATE_NOOP("widgets", "Close the tabs you will never read."),
    };
    return tr(kLines.at(static_cast<std::size_t>(day % std::ssize(kLines))));
}

} // namespace daylayer::app
