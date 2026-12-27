// SPDX-License-Identifier: GPL-3.0-or-later
// What the widgets on the desktop show, one function for each kind. widgetViews.js in the companion
// draws it: {title, big, small, message, rows, buttons, rings, graphs, picture}.
#include "core/answers/answers.h"
#include "core/calendar/ical.h"
#include "core/notes/note_text.h"
#include "core/system/proc.h"
#include "desktop_widgets.h"
#include "extensions/extensions.h"
#include "launcher/calendar.h"
#include "launcher/clipboard_history.h"
#include "launcher/focus_time.h"
#include "launcher/launch.h"
#include "launcher/lookup.h"
#include "launcher/sources.h"
#include "monitor/monitor.h"
#include "notes.h"
#include "preferences.h"
#include "widget_kinds.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QLocale>
#include <QMap>
#include <QPointer>
#include <QRegularExpression>
#include <QSize>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qsizetype kMostRows = 30;
constexpr qsizetype kLongestRow = 80;

QString percent(double part) {
    return u"%1 %"_s.arg(qRound(part * 100));
}

QJsonObject button(const QString& icon, const QString& label, const QString& name,
                   const QString& action, bool main = false) {
    QJsonObject result{{u"name"_s, name}, {u"action"_s, action}, {u"main"_s, main}};
    if (icon.isEmpty()) {
        result.insert(u"label"_s, label);
    } else {
        result.insert(u"icon"_s, icon);
    }
    return result;
}

// Opens the settings of the widget, for one that needs something chosen first.
QJsonArray chooseButton() {
    return {button({}, DesktopWidgets::tr("Choose"),
                   DesktopWidgets::tr("Choose in the settings of this widget"), u"settings"_s,
                   true)};
}

// A task of a Markdown list: its sign, its tick and its text.
const QRegularExpression& taskPattern() {
    static const QRegularExpression pattern(uR"(^(\s*[-*+] \[)([ xX])(\] )(.*)$)"_s);
    return pattern;
}

QString shortened(const QString& text) {
    const QString line = text.trimmed().section(u'\n', 0, 0).simplified();
    return line.size() > kLongestRow ? line.left(kLongestRow) + u'…' : line;
}

} // namespace

QJsonObject DesktopWidgets::contentOf(const Widget& widget) {
    const WidgetKind* kind = widgetKind(widget.kind);
    if (kind == nullptr) {
        return {};
    }
    const QJsonObject settings = widgetSettings(*kind, widget.settings);
    // Those that need nothing but their settings.
    static const QHash<QString, QJsonObject (*)(const QJsonObject&)> simple{
        {u"world"_s, &DesktopWidgets::worldContent},
        {u"system"_s, &DesktopWidgets::systemContent},
        {u"shortcuts"_s, &DesktopWidgets::shortcutsContent},
        {u"quote"_s, &DesktopWidgets::quoteContent},
    };
    static const QHash<QString, QJsonObject (DesktopWidgets::*)(const QJsonObject&) const> others{
        {u"calendar"_s, &DesktopWidgets::calendarContent},
        {u"resources"_s, &DesktopWidgets::resourceContent},
        {u"weather"_s, &DesktopWidgets::weatherContent},
        {u"todo"_s, &DesktopWidgets::todoContent},
        {u"focus"_s, &DesktopWidgets::focusContent},
        {u"notes"_s, &DesktopWidgets::notesContent},
        {u"clipboard"_s, &DesktopWidgets::clipboardContent},
        {u"extension"_s, &DesktopWidgets::extensionContent},
    };
    if (const auto content = simple.value(widget.kind)) {
        return content(settings);
    }
    if (const auto content = others.value(widget.kind)) {
        return (this->*content)(settings);
    }
    if (widget.kind == u"note") {
        return noteContent(widget);
    }
    if (widget.kind == u"timer") {
        return timerContent(widget);
    }
    // These answer later.
    if (widget.kind == u"player") {
        readPlayer();
    } else if (widget.kind == u"battery") {
        readBatteries(widget.id);
    } else if (widget.kind == u"picture") {
        readPicture(widget);
    }
    return {};
}

QJsonObject DesktopWidgets::worldContent(const QJsonObject& settings) {
    QJsonArray zones;
    QString unknown;
    const QStringList cities =
        settings.value(u"cities").toString().split(u'\n', Qt::SkipEmptyParts);
    for (const QString& city : cities) {
        const QByteArray zone = core::timeZoneOf(city);
        if (zone.isEmpty()) {
            unknown = city.trimmed();
        } else {
            zones.append(
                QJsonObject{{u"name"_s, shortened(city)}, {u"zone"_s, QString::fromLatin1(zone)}});
        }
    }
    return {{u"zones"_s, zones},
            {u"message"_s, unknown.isEmpty()
                               ? tr("Choose cities in the settings of this widget.")
                               : tr("“%1” is not known. Try a bigger city near it.").arg(unknown)}};
}

QJsonObject DesktopWidgets::calendarContent(const QJsonObject& settings) const {
    if (!settings.value(u"events").toBool()) {
        return {{u"rows"_s, QJsonArray()}};
    }
    if (!preferences::extensionOn(u"calendar"_s)) {
        return {{u"message"_s, tr("Turn on Calendar in Daylayer's settings to see your events.")}};
    }
    m_from.calendar->refreshIfOld();
    const QDateTime now = QDateTime::currentDateTime();
    const QLocale locale;
    QJsonArray rows;
    const QList<core::CalendarEvent> events = m_from.calendar->upcoming();
    for (const core::CalendarEvent& event : events) {
        constexpr int kMost = 4;
        if (event.end < now || rows.size() >= kMost) {
            continue;
        }
        const qint64 days = now.date().daysTo(event.start.toLocalTime().date());
        QString when = locale.toString(event.start.toLocalTime().date(), u"ddd d MMM"_s);
        if (days <= 0) {
            when = tr("Today");
        } else if (days == 1) {
            when = tr("Tomorrow");
        }
        if (!event.allDay) {
            when +=
                u", "_s + locale.toString(event.start.toLocalTime().time(), QLocale::ShortFormat);
        }
        rows.append(QJsonObject{{u"text"_s, shortened(event.summary)}, {u"detail"_s, when}});
    }
    return {{u"rows"_s, rows}, {u"message"_s, tr("Nothing is coming up.")}};
}

QJsonObject DesktopWidgets::resourceContent(const QJsonObject& settings) const {
    const Readings::Now& now = m_from.monitor->readNow();
    const auto wanted = [&settings](QStringView key) { return settings.value(key).toBool(); };
    const QString network =
        u"↓ %1  ↑ %2"_s.arg(Monitor::rateText(now.network.in), Monitor::rateText(now.network.out));
    QJsonArray rings;
    QJsonArray graphs;
    const auto add = [&](const QString& label, double part, const QString& text,
                         const QString& history) {
        rings.append(QJsonObject{{u"label"_s, label}, {u"part"_s, part}, {u"text"_s, text}});
        graphs.append(
            QJsonObject{{u"label"_s, label}, {u"points"_s, pointsOf(history)}, {u"text"_s, text}});
    };
    if (wanted(u"processor")) {
        add(tr("Processor"), now.processor, percent(now.processor), u"processor"_s);
    }
    if (wanted(u"memory")) {
        const double used = now.memory.usedShare();
        add(tr("Memory"), used, percent(used), u"memory"_s);
    }
    if (wanted(u"temperature") && now.temperature) {
        // Of a hundred degrees, near where processors slow down.
        rings.append(QJsonObject{{u"label"_s, tr("Temperature")},
                                 {u"part"_s, *now.temperature / 100},
                                 {u"text"_s, u"%1°"_s.arg(qRound(*now.temperature))}});
    }
    QJsonObject content;
    if (settings.value(u"style").toString() == u"graphs") {
        if (wanted(u"network")) {
            graphs.append(QJsonObject{{u"label"_s, tr("Network")},
                                      {u"points"_s, pointsOf(u"down"_s)},
                                      {u"text"_s, network}});
        }
        content.insert(u"graphs"_s, graphs);
    } else {
        content.insert(u"rings"_s, rings);
        if (wanted(u"network")) {
            content.insert(u"small"_s, network);
        }
    }
    return content;
}

// The last two minutes as shares of the highest; what is not a share already is a rate.
QJsonArray DesktopWidgets::pointsOf(const QString& history) const {
    constexpr int kPoints = 60;
    const QList<double> points = m_from.monitor->history(history, 2, kPoints);
    const double most = history == u"down" ? std::max(std::ranges::max(points), 1.0) : 1;
    QJsonArray result;
    double last = 0;
    for (const double point : points) {
        // It began later, or a reading fell between two parts.
        if (point >= 0) {
            last = point / most;
        } else if (result.isEmpty()) {
            continue;
        }
        result.append(last);
    }
    return result;
}

QJsonObject DesktopWidgets::systemContent(const QJsonObject& /*settings*/) {
    QJsonArray rows;
    const QVariantList volumes = Monitor::volumes();
    for (const QVariant& volume : volumes) {
        const QVariantMap about = volume.toMap();
        rows.append(QJsonObject{{u"icon"_s, u"drive-harddisk-symbolic"_s},
                                {u"text"_s, about.value(u"name"_s).toString()},
                                {u"detail"_s, about.value(u"text"_s).toString()},
                                {u"part"_s, about.value(u"part"_s).toDouble()}});
    }
    return {{u"title"_s, tr("On for %1").arg(core::uptimeText(Readings::uptime()))},
            {u"rows"_s, rows}};
}

QJsonObject DesktopWidgets::weatherContent(const QJsonObject& settings) const {
    const QString place = settings.value(u"place").toString().trimmed();
    if (place.isEmpty()) {
        return {{u"title"_s, tr("Weather")},
                {u"message"_s, tr("Choose a place. Its name is then sent to open-meteo.com.")},
                {u"buttons"_s, chooseButton()}};
    }
    const QStringList lines = m_from.lookup->weatherNow(place);
    if (lines.isEmpty()) {
        return {{u"title"_s, place}, {u"message"_s, tr("Asking open-meteo.com...")}};
    }
    if (lines.size() == 1) {
        return {{u"title"_s, place}, {u"message"_s, lines.constFirst()}};
    }
    // "3°C, cloudy" and "1°C to 7°C".
    return {{u"title"_s, place},
            {u"big"_s, lines.constFirst().section(u',', 0, 0)},
            {u"small"_s, lines.constFirst().section(u',', 1).trimmed() + u'\n' + lines.at(1)}};
}

QString DesktopWidgets::listOf(const QJsonObject& settings) {
    const QString chosen = settings.value(u"list").toString();
    return chosen.isEmpty() ? Notes::kTodoPage + u".md" : chosen;
}

QJsonObject DesktopWidgets::todoContent(const QJsonObject& settings) const {
    m_from.notes->flush();
    const std::optional<QString> text = m_lists.read(listOf(settings));
    if (!text && settings.value(u"list").toString().isEmpty()) {
        return {{u"title"_s, tr("To-do list")},
                {u"message"_s, tr("Type “todo buy milk” in the palette, or choose a note.")},
                {u"buttons"_s, chooseButton()}};
    }
    if (!text) {
        return {{u"title"_s, tr("To-do list")},
                {u"message"_s, tr("The note with this list is gone or cannot be read.")},
                {u"buttons"_s, chooseButton()}};
    }
    QJsonArray rows;
    qsizetype done = 0;
    const QStringList lines = text->split(u'\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QRegularExpressionMatch task = taskPattern().match(lines.at(i));
        if (!task.hasMatch()) {
            continue;
        }
        const bool ticked = task.capturedView(2) != u" ";
        done += ticked ? 1 : 0;
        if ((!ticked || settings.value(u"done").toBool()) && rows.size() < kMostRows) {
            rows.append(QJsonObject{{u"text"_s, shortened(task.captured(4))},
                                    {u"checked"_s, ticked},
                                    {u"action"_s, u"tick"_s},
                                    {u"value"_s, u"%1:%2"_s.arg(i).arg(hashOf(lines.at(i)))}});
        }
    }
    QJsonObject content{{u"title"_s, core::noteTitle(*text)}, {u"rows"_s, rows}};
    if (rows.isEmpty()) {
        content.insert(u"message"_s, done > 0 ? tr("Everything is done.")
                                              : tr("This note has no tasks. Write one as “- [ ] "
                                                   "Buy bread”."));
    }
    return content;
}

void DesktopWidgets::tickTask(const Widget& widget, const QString& value) {
    const QString file = listOf(widget.settings);
    // What is typed in the notes window goes first.
    if (!m_from.notes->flush()) {
        return;
    }
    const std::optional<QString> text = m_lists.read(file);
    if (!text) {
        return;
    }
    QStringList lines = text->split(u'\n');
    const qsizetype at = value.section(u':', 0, 0).toLongLong();
    // The very line that was shown; if the note changed since, it is shown anew instead.
    if (at < 0 || at >= lines.size() || hashOf(lines.at(at)) != value.section(u':', 1)) {
        return;
    }
    const QRegularExpressionMatch task = taskPattern().match(lines.at(at));
    if (!task.hasMatch()) {
        return;
    }
    const QString tick = task.capturedView(2) == u" " ? u"x"_s : u" "_s;
    lines[at] = task.captured(1) + tick + task.captured(3) + task.captured(4);
    if (!m_lists.save(file, lines.join(u'\n'), *text).ok) {
        launch::notify(tr("Not ticked"), tr("The note could not be saved."));
    }
}

QJsonObject DesktopWidgets::focusContent(const QJsonObject& settings) const {
    if (!m_from.focus->isOn()) {
        return {{u"title"_s, tr("Focus time")},
                {u"big"_s, tr("%1 min").arg(settings.value(u"minutes").toInt())},
                {u"buttons"_s,
                 QJsonArray{button({}, tr("Start"), tr("Start focus time"), u"start"_s, true)}}};
    }
    const QString goal = m_from.focus->goal();
    return {{u"title"_s, goal.isEmpty() ? tr("Focus time") : shortened(goal)},
            {u"message"_s, m_from.focus->status()},
            {u"buttons"_s, QJsonArray{button({}, tr("End"), tr("End focus time"), u"end"_s)}}};
}

QJsonObject DesktopWidgets::notesContent(const QJsonObject& /*settings*/) const {
    QJsonArray rows;
    const QList<Notes::Found> notes = m_from.notes->search({});
    for (const Notes::Found& found : notes) {
        constexpr int kMost = 8;
        if (rows.size() < kMost) {
            rows.append(QJsonObject{
                {u"icon"_s, u"text-x-generic-symbolic"_s},
                {u"text"_s,
                 shortened(found.note.title.isEmpty() ? found.note.file : found.note.title)},
                {u"action"_s, u"open"_s},
                {u"value"_s, found.note.file}});
        }
    }
    return {{u"title"_s, tr("Notes")},
            {u"rows"_s, rows},
            {u"buttons"_s, QJsonArray{button({}, tr("New note"), tr("New note"), u"new"_s)}}};
}

QJsonObject DesktopWidgets::clipboardContent(const QJsonObject& /*settings*/) const {
    if (!preferences::extensionOn(u"clipboard"_s)) {
        return {{u"title"_s, tr("Copied")},
                {u"message"_s, tr("Turn on Clipboard history in Daylayer's settings first.")}};
    }
    QJsonArray rows;
    const QList<Clip> clips = m_from.history->clips();
    for (const Clip& clip : clips) {
        constexpr int kMost = 8;
        if (!clip.text.trimmed().isEmpty() && rows.size() < kMost) {
            rows.append(
                QJsonObject{{u"icon"_s, u"edit-copy-symbolic"_s},
                            {u"text"_s, shortened(clip.title.isEmpty() ? clip.text : clip.title)},
                            {u"action"_s, u"copy"_s},
                            {u"value"_s, hashOf(clip.key())}});
        }
    }
    QJsonObject content{{u"title"_s, tr("Copied")}, {u"rows"_s, rows}};
    if (rows.isEmpty()) {
        content.insert(u"message"_s, tr("Nothing yet."));
    }
    return content;
}

QJsonObject DesktopWidgets::shortcutsContent(const QJsonObject& settings) {
    const QStringList items = settings.value(u"items").toString().split(u'\n', Qt::SkipEmptyParts);
    if (items.isEmpty()) {
        return {{u"message"_s, tr("Choose apps and folders.")}, {u"buttons"_s, chooseButton()}};
    }
    const QList<sources::InstalledEntry> apps = sources::desktopEntries();
    QJsonArray rows;
    for (const QString& item : items) {
        const QString what = item.section(u':', 1);
        QJsonObject row{{u"action"_s, u"open"_s}, {u"value"_s, item}};
        if (item.startsWith(u"folder:")) {
            row.insert(u"icon"_s, u"folder-symbolic"_s);
            row.insert(u"text"_s, QFileInfo(what).fileName());
        } else {
            const auto app = std::ranges::find(apps, what, &sources::InstalledEntry::id);
            if (app == apps.cend()) {
                continue; // It was removed.
            }
            row.insert(u"app"_s, what);
            row.insert(u"text"_s, app->entry.name);
        }
        if (rows.size() < kMostRows) {
            rows.append(row);
        }
    }
    return {{u"rows"_s, rows}};
}

QJsonObject DesktopWidgets::quoteContent(const QJsonObject& settings) {
    const QStringList own = settings.value(u"lines").toString().split(u'\n', Qt::SkipEmptyParts);
    const qint64 day = QDate::currentDate().toJulianDay();
    return {{u"message"_s, own.isEmpty() ? quoteOf(day) : own.at(day % own.size()).trimmed()}};
}

QJsonObject DesktopWidgets::extensionContent(const QJsonObject& settings) const {
    const QString id = settings.value(u"card").toString();
    if (id.isEmpty()) {
        return {{u"message"_s, tr("Choose a card.")}, {u"buttons"_s, chooseButton()}};
    }
    m_from.extensions->refreshCards({id});
    const PaletteItem card = m_from.extensions->card(id);
    if (card.title.isEmpty()) {
        return {{u"message"_s, tr("The extension of this card is off or was removed.")}};
    }
    return {{u"title"_s, card.subtitle},
            {u"message"_s, card.title},
            {u"buttons"_s, QJsonArray{button({}, tr("Open"), tr("Open"), u"open"_s)}}};
}

// NOLINTNEXTLINE(readability-make-member-function-const): a slot.
void DesktopWidgets::onPlayerChanged() {
    // Players tell several changes at once, and some only a little later.
    QTimer::singleShot(300ms, this, &DesktopWidgets::readPlayer);
}

void DesktopWidgets::readPlayer() {
    const QList<Widget>& widgets = m_store.widgets();
    if (std::ranges::count(widgets, u"player"_s, &Widget::kind) == 0 || !isOn()) {
        return;
    }
    if (!std::exchange(m_followsPlayers, true)) {
        QDBusConnection::sessionBus().connect(
            QString(), u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s,
            u"PropertiesChanged"_s, this, SLOT(onPlayerChanged()));
    }
    m_from.player([this](const QString& service, const QVariantMap& properties) {
        m_player = service;
        QJsonObject content{{u"title"_s, tr("Now playing")}, {u"message"_s, tr("Nothing")}};
        if (!service.isEmpty()) {
            const PaletteItem row = sources::player(service, properties);
            const bool playing = properties.value(u"PlaybackStatus"_s).toString() == u"Playing";
            content = {
                {u"title"_s, shortened(row.kind.section(u',', 0, 0))},
                {u"message"_s, shortened(row.title)},
                {u"small"_s, shortened(row.subtitle)},
                {u"buttons"_s,
                 QJsonArray{
                     button(u"media-skip-backward-symbolic"_s, {}, tr("Previous"), u"previous"_s),
                     button(playing ? u"media-playback-pause-symbolic"_s
                                    : u"media-playback-start-symbolic"_s,
                            {}, playing ? tr("Pause") : tr("Play"), u"play"_s, true),
                     button(u"media-skip-forward-symbolic"_s, {}, tr("Next"), u"next"_s)}}};
        }
        const QList<Widget> all = m_store.widgets();
        for (const Widget& widget : all) {
            if (widget.kind == u"player") {
                sendContent(widget.id, content);
            }
        }
    });
}

// UPower knows this computer's battery and those of wireless devices.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one question after the other.
void DesktopWidgets::readBatteries(const QString& id) {
    const QDBusConnection bus = QDBusConnection::systemBus();
    const QString service = u"org.freedesktop.UPower"_s;
    const auto ask = [this, bus](const QDBusMessage& call, const auto& done) {
        constexpr int kTimeoutMs = 2000;
        auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, kTimeoutMs), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
            watcher->deleteLater();
            done(watcher->reply());
        });
    }; // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): the watcher has a parent.
    const auto show = [this, id](const QJsonArray& rows) {
        QJsonObject content{{u"rows"_s, rows}};
        if (rows.isEmpty()) {
            content.insert(u"message"_s, tr("No battery was found."));
        }
        sendContent(id, content);
    };
    ask(QDBusMessage::createMethodCall(service, u"/org/freedesktop/UPower"_s, service,
                                       u"EnumerateDevices"_s),
        [ask, show, service](const QDBusMessage& reply) {
            const auto devices = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().value(0));
            if (devices.isEmpty()) {
                show({});
                return;
            }
            struct Found {
                qsizetype waiting = 0;
                QMap<QString, QJsonObject> rows; // By path, for one order each time.
            };
            auto found = std::make_shared<Found>();
            found->waiting = devices.size();
            for (const QDBusObjectPath& device : devices) {
                QDBusMessage question = QDBusMessage::createMethodCall(
                    service, device.path(), u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
                question << u"org.freedesktop.UPower.Device"_s;
                ask(question, [found, show, path = device.path()](const QDBusMessage& answer) {
                    const auto about = qdbus_cast<QVariantMap>(answer.arguments().value(0));
                    constexpr uint kPlug = 1;
                    constexpr uint kCharging = 1;
                    const uint type = about.value(u"Type"_s).toUInt();
                    if (type > kPlug && about.value(u"IsPresent"_s, true).toBool()) {
                        const double part = about.value(u"Percentage"_s).toDouble() / 100;
                        const bool own = about.value(u"PowerSupply"_s).toBool();
                        const QString model = about.value(u"Model"_s).toString().trimmed();
                        const bool charging = about.value(u"State"_s).toUInt() == kCharging;
                        found->rows.insert(
                            path,
                            {{u"icon"_s, u"battery-symbolic"_s},
                             {u"text"_s, own || model.isEmpty() ? tr("Battery") : shortened(model)},
                             {u"detail"_s,
                              charging ? tr("%1, charging").arg(percent(part)) : percent(part)},
                             {u"level"_s, part}});
                    }
                    if (--found->waiting == 0) {
                        QJsonArray rows;
                        for (const QJsonObject& row : std::as_const(found->rows)) {
                            rows.append(row);
                        }
                        show(rows);
                    }
                });
            }
        });
}

// One picture of the folder, turned the right way and made small enough here: GNOME Shell would
// have to keep the whole photo in its memory.
void DesktopWidgets::readPicture(const Widget& widget) {
    const QString folder = widget.settings.value(u"folder").toString();
    const QStringList files =
        folder.isEmpty()
            ? QStringList()
            : QDir(folder).entryList({u"*.jpg"_s, u"*.jpeg"_s, u"*.png"_s, u"*.webp"_s},
                                     QDir::Files, QDir::Name | QDir::IgnoreCase);
    if (files.isEmpty()) {
        sendContent(widget.id,
                    {{u"message"_s, folder.isEmpty() ? tr("Choose a folder.")
                                                     : tr("There are no pictures in this folder.")},
                     {u"buttons"_s, chooseButton()}});
        return;
    }
    const qint64 minutes = std::max(widget.settings.value(u"minutes").toInt(30), 1);
    const qint64 turn = QDateTime::currentSecsSinceEpoch() / 60 / minutes;
    const QString source = folder + u'/' + files.at(turn % files.size());
    // As SIZES in the companion's places.js.
    const QSize shape(widget.size == u"small" ? 160 : 336, widget.size == u"large" ? 336 : 160);
    const QString key =
        hashOf(source + widget.size +
               QString::number(QFileInfo(source).lastModified().toMSecsSinceEpoch()))
            .first(16);
    const QString cache =
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/desktop-widgets"_s;
    const QString target = cache + u'/' + widget.id + u'-' + key + u".png"_s;
    const auto show = [this, id = widget.id, name = QFileInfo(source).completeBaseName(), target] {
        sendContent(id, {{u"picture"_s, target}, {u"name"_s, tr("Picture, %1").arg(name)}});
    };
    if (QFileInfo::exists(target)) {
        show();
        return;
    }
    QThreadPool::globalInstance()->start(
        [self = QPointer(this), id = widget.id, source, shape, cache, target, show] {
            QImageReader reader(source);
            reader.setAutoTransform(true);
            constexpr int kSharp = 2; // For screens with twice the dots.
            const QSize whole = reader.size();
            const QSize wanted = whole.scaled(shape * kSharp, Qt::KeepAspectRatioByExpanding);
            if (whole.isValid() && wanted.width() < whole.width()) {
                reader.setScaledSize(wanted);
            }
            const QImage picture = reader.read();
            // Only the last one of a widget is kept.
            QDir kept(cache);
            kept.mkpath(u"."_s);
            QFile::setPermissions(cache, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
            const QStringList old = kept.entryList({id + u"-*.png"_s}, QDir::Files);
            for (const QString& file : old) {
                kept.remove(file);
            }
            const bool made = !picture.isNull() && picture.save(target);
            QMetaObject::invokeMethod(qApp, [self, id, made, show] {
                if (self.isNull()) {
                    return;
                }
                if (made) {
                    show();
                } else {
                    sendContent(id, {{u"message"_s, tr("This picture cannot be shown.")}});
                }
            });
        });
}

} // namespace daylayer::app
