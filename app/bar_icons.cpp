// SPDX-License-Identifier: GPL-3.0-or-later
#include "bar_icons.h"

#include "core/ai/chat_habits.h"
#include "launcher/clip_data.h"
#include "launcher/launch.h"
#include "launcher/launcher.h"
#include "preferences.h"

#include <QDateTime>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QStyleHints>
#include <QTimer>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

struct Feature {
    const char* id;
    const char* title;
    const char* icon; // In the icon themes of GNOME, Ubuntu and KDE.
};
constexpr std::array kFeatures{
    Feature{.id = "clipboard",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Clipboard history"),
            .icon = "edit-paste-symbolic"},
    Feature{.id = "notes",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Notes"),
            .icon = "accessories-text-editor-symbolic"},
    Feature{.id = "monitor",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Resource monitor"),
            .icon = "power-profile-performance-symbolic"},
    Feature{.id = "calendar",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Calendar"),
            .icon = "x-office-calendar-symbolic"},
    Feature{.id = "screenshot",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Screenshots"),
            .icon = "camera-photo-symbolic"},
    Feature{.id = "look",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Customise"),
            .icon = "preferences-desktop-appearance-symbolic"},
    Feature{.id = "focus",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Focus time"),
            .icon = "alarm-symbolic"},
    Feature{.id = "ai",
            .title = QT_TRANSLATE_NOOP("BarIcons", "AI"),
            .icon = "user-available-symbolic"},
    Feature{.id = "desktopWidgets",
            .title = QT_TRANSLATE_NOOP("BarIcons", "Widgets"),
            .icon = "view-grid-symbolic"},
};

// One short line of a text.
QString shortened(const QString& text) {
    constexpr qsizetype kMost = 48;
    const QString line = text.left(4 * kMost).simplified();
    return line.size() > kMost ? line.left(kMost - 1) + u'\u2026' : line;
}

} // namespace

BarIcons::BarIcons(Launcher& launcher, Run run) : m_launcher(launcher), m_run(std::move(run)) {}

QStringList BarIcons::features() {
    QStringList ids;
    for (const Feature& feature : kFeatures) {
        ids.append(QString::fromLatin1(feature.id));
    }
    return ids;
}

void BarIcons::update() {
    for (const Feature& feature : kFeatures) {
        const QString id = QString::fromLatin1(feature.id);
        if (!preferences::extensionOn(id) || !preferences::barIcon(id)) {
            m_icons.erase(id);
            continue;
        }
        std::unique_ptr<TrayIcon>& icon = m_icons[id];
        if (!icon) {
            icon = std::make_unique<TrayIcon>(
                TrayIcon::About{.id = u"daylayer-"_s + id,
                                .title = tr(feature.title),
                                .icon = QString::fromLatin1(feature.icon)},
                nullptr, [this, id] { return menuOf(id); });
            icon->setWanted(true);
        }
    }
    updateAwake();
}

void BarIcons::updateAwake() {
    const QString id = u"awake"_s;
    if (!m_launcher.isAwake()) {
        m_icons.erase(id);
        return;
    }
    std::unique_ptr<TrayIcon>& icon = m_icons[id];
    if (!icon) {
        icon = std::make_unique<TrayIcon>(
            TrayIcon::About{.id = u"daylayer-awake"_s,
                            .title = tr("Awake mode is on"),
                            .icon = QIcon::hasThemeIcon(u"my-caffeine-on-symbolic"_s)
                                        ? u"my-caffeine-on-symbolic"_s
                                        : u"weather-clear-symbolic"_s},
            nullptr, [this] {
                return QList<Entry>{{.title = tr("Awake mode is on"), .run = {}},
                                    {.title = m_launcher.awakeUntil(), .run = {}},
                                    Entry{},
                                    // Later: turning it off deletes the icon whose menu this is.
                                    {.title = tr("Let the computer sleep again"),
                                     .run =
                                         [this](const QString&) {
                                             QTimer::singleShot(0, &m_launcher,
                                                                &Launcher::letSleep);
                                         }},
                                    entry(tr("Choose how long"), u"page.awake"_s)};
            });
        icon->setWanted(true);
    }
}

QList<TrayIcon::Entry> BarIcons::menuOf(const QString& feature) {
    if (feature == u"clipboard") {
        return clipboard();
    }
    if (feature == u"notes") {
        return notes();
    }
    if (feature == u"monitor") {
        return monitor();
    }
    if (feature == u"calendar") {
        return calendar();
    }
    if (feature == u"screenshot") {
        return capture();
    }
    if (feature == u"look") {
        return look();
    }
    if (feature == u"focus") {
        return focus();
    }
    if (feature == u"ai") {
        return ai();
    }
    return widgets();
}

TrayIcon::Entry BarIcons::entry(const QString& title, const QString& id) const {
    return {.title = title, .run = [this, id](const QString& token) {
                m_run(id, token);
                if (id.startsWith(u"desk.")) { // The companion shows widgets, no window does.
                    Companion::started(token);
                }
            }};
}

QList<TrayIcon::Entry> BarIcons::clipboard() {
    constexpr qsizetype kClips = 10;
    QList<Entry> result;
    for (const Clip& clip : m_launcher.history().clips().first(
             std::min(kClips, m_launcher.history().clips().size()))) {
        QString title = clip.title;
        if (title.isEmpty()) {
            title = clip.image.isEmpty() ? clip.text : tr("Picture, %1").arg(sizeText(clip));
        }
        result.append({.title = shortened(title), .run = [this, clip](const QString& token) {
                           paste(clip);
                           Companion::started(token);
                       }});
    }
    if (result.isEmpty()) {
        result.append({.title = tr("Nothing copied yet"), .run = {}});
    }
    result << Entry{} << entry(tr("Open the clipboard history"), u"clipboard"_s);
    return result;
}

// The menu belongs to the panel: Daylayer has no window then, so the companion copies.
void BarIcons::paste(const Clip& clip) {
    const std::optional<ClipData> data = clipData(clip);
    if (!data) {
        launch::notify(tr("It could not be copied"), tr("The picture is gone."), true);
        return;
    }
    m_launcher.companion().pasteThis(data->type, data->data, [this] { m_run(u"clipboard"_s, {}); });
}

QList<TrayIcon::Entry> BarIcons::notes() {
    constexpr qsizetype kNotes = 8;
    const QList<Notes::Found> found = m_launcher.notes().search({});
    QList<Entry> result;
    for (const auto& [note, excerpt, pin] : found.first(std::min(kNotes, found.size()))) {
        result.append(
            {.title = shortened(note.title), .run = [this, file = note.file](const QString& token) {
                 m_launcher.notes().show(file, token);
             }});
    }
    if (!result.isEmpty()) {
        result.append(Entry{});
    }
    result << entry(tr("New note"), u"notes.new"_s) << entry(tr("Today's note"), u"notes.today"_s);
    if (preferences::extensionOn(u"desktopWidgets"_s)) {
        result << entry(tr("New sticky note"), u"desk.note"_s);
    }
    result << entry(tr("Show or hide the notes window"), u"notes.toggle"_s);
    return result;
}

QList<TrayIcon::Entry> BarIcons::monitor() {
    Monitor& monitor = m_launcher.monitor();
    (void)monitor.readNow();
    const QVariantMap now = monitor.now();
    const auto text = [&now](const QString& name) { return now.value(name).toString(); };
    QList<Entry> result{
        {.title = tr("Processor: %1").arg(text(u"processor"_s)), .run = {}},
        {.title = tr("Memory: %1").arg(text(u"memoryText"_s)), .run = {}},
    };
    if (!text(u"temperature"_s).isEmpty()) {
        result.append({.title = tr("Temperature: %1").arg(text(u"temperature"_s)), .run = {}});
    }
    result.append({.title = tr("Network: %1").arg(text(u"network"_s)), .run = {}});
    result << Entry{} << entry(tr("Open the resource monitor"), u"page.monitor"_s);
    return result;
}

QList<TrayIcon::Entry> BarIcons::calendar() {
    m_launcher.calendar().refreshIfOld(); // Shown the next time.
    const QDateTime now = QDateTime::currentDateTime();
    QList<Entry> result;
    for (const core::CalendarEvent& event : m_launcher.calendar().events()) {
        if (event.start.date() > now.date() || event.end <= now) {
            continue;
        }
        const QString what = event.summary.isEmpty() ? tr("Event") : event.summary;
        QString title =
            event.allDay
                ? tr("All day: %1").arg(what)
                : QLocale().toString(event.start.time(), QLocale::ShortFormat) + u"  "_s + what;
        std::function<void(const QString&)> run;
        if (!event.link.isEmpty()) {
            title = tr("Join %1").arg(title);
            run = [link = event.link](const QString&) {
                const QString problem = launch::open(QUrl(link));
                if (!problem.isEmpty()) {
                    launch::notify(tr("The meeting could not be opened"), problem, true);
                }
            };
        }
        result.append({.title = shortened(title), .run = std::move(run)});
    }
    if (result.isEmpty()) {
        result.append({.title = tr("Nothing more today"), .run = {}});
    }
    result << Entry{} << entry(tr("Open the schedule"), u"page.schedule"_s)
           << entry(tr("New event"), u"page.new-event"_s);
    return result;
}

QList<TrayIcon::Entry> BarIcons::capture() {
    QList<Entry> result{entry(tr("Take a screenshot"), u"capture-screenshot"_s)};
    if (preferences::recordingEnabled()) {
        result << entry(tr("Start or stop recording"), u"capture-record"_s);
    }
    if (preferences::extensionOn(u"reader"_s)) {
        result << entry(tr("Copy text from the screen"), u"read-text"_s);
    }
    if (preferences::extensionOn(u"colorPicker"_s) || preferences::extensionOn(u"developer"_s)) {
        result << entry(tr("Pick a colour from the screen"), u"palette.pick-color"_s);
    }
    return result;
}

QList<TrayIcon::Entry> BarIcons::look() {
    const bool dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    return {dark ? entry(tr("Light appearance"), u"system.light"_s)
                 : entry(tr("Dark appearance"), u"system.dark"_s),
            entry(tr("Turn on Night Light"), u"system.night-light-on"_s),
            entry(tr("Turn off Night Light"), u"system.night-light-off"_s), Entry{},
            entry(tr("Open Customise"), u"look.open"_s)};
}

QList<TrayIcon::Entry> BarIcons::focus() {
    if (!m_launcher.focus().isOn()) {
        return {entry(tr("Start focus time as last time"), u"focus.toggle"_s),
                entry(tr("Choose the time and goal"), u"page.focus"_s)};
    }
    return {{.title = m_launcher.focus().status(), .run = {}},
            Entry{},
            entry(tr("Pause or go on"), u"focus.pause"_s),
            entry(tr("Add 5 minutes"), u"focus.extend"_s),
            entry(tr("Finish"), u"focus.toggle"_s)};
}

QList<TrayIcon::Entry> BarIcons::ai() {
    constexpr qsizetype kChats = 6;
    m_launcher.ai().loadChats();
    const QList<core::Chat> chats = core::recentChats(m_launcher.ai().keptChats());
    QList<Entry> result{entry(tr("Ask a question"), u"page.ask"_s),
                        entry(tr("Open the chats"), u"ai.chat"_s)};
    if (!chats.isEmpty()) {
        result.append(Entry{});
    }
    for (const core::Chat& chat : chats.first(std::min(kChats, chats.size()))) {
        result.append({.title = shortened(chat.title.isEmpty() ? tr("New chat") : chat.title),
                       .run = [this, id = chat.id](const QString& token) {
                           m_launcher.ai().openWindow(id, {}, token);
                       }});
    }
    return result;
}

QList<TrayIcon::Entry> BarIcons::widgets() {
    return {entry(tr("Show widgets above the windows"), u"desk.peek"_s),
            entry(tr("New sticky note"), u"desk.note"_s), entry(tr("Edit widgets"), u"desk.edit"_s),
            entry(m_launcher.desktopWidgets().isHidden() ? tr("Show the widgets again")
                                                         : tr("Hide all widgets"),
                  u"desk.hide"_s)};
}

} // namespace daylayer::app
