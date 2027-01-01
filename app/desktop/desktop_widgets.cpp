// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop_widgets.h"

#include "core/answers/calculator.h"
#include "core/notes/note_pages.h"
#include "core/notes/note_text.h"
#include "extensions/extensions.h"
#include "launcher/calendar.h"
#include "launcher/clipboard_history.h"
#include "launcher/companion.h"
#include "launcher/focus_time.h"
#include "launcher/launch.h"
#include "launcher/lookup.h"
#include "launcher/sources.h"
#include "notes.h"
#include "platform/linux/portal.h"
#include "widget_kinds.h"

#include <QColor>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QPointer>
#include <QQmlEngine>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrl>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

const QString kNotePage = u"notePage"_s;

// The file that a sticky note or a to-do list shows, in the notes folder. Until 2026-12-27 a note
// had the name of its file inside "Sticky" only.
QString fileOf(const core::DesktopWidget& widget) {
    if (widget.kind != u"note") {
        return widget.kind == u"todo" ? DesktopWidgets::listOf(widget.settings) : QString();
    }
    const QString old = widget.settings.value(u"noteFile").toString();
    if (widget.settings.contains(kNotePage)) {
        return widget.settings.value(kNotePage).toString();
    }
    return old.isEmpty() ? QString() : u"Sticky/"_s + old;
}

constexpr qint64 kMinute = 60'000;

// Extensions that do the same as the widgets, or as the monitor's numbers in the top bar.
struct Other {
    QLatin1StringView id;
    QLatin1StringView name;
    bool numbers = false;
};
constexpr std::array kOthers{
    Other{.id = "sticky-notes@johanan.in"_L1, .name = "Sticky Notes"_L1},
    Other{.id = "notes@maestroschan.fr"_L1, .name = "Notes"_L1},
    Other{.id = "azclock@azclock.gitlab.com"_L1, .name = "Desktop Clock"_L1},
    Other{.id = "Vitals@CoreCoding.com"_L1, .name = "Vitals"_L1, .numbers = true},
    Other{.id = "monitor@astraext.github.io"_L1, .name = "Astra Monitor"_L1, .numbers = true},
    Other{.id = "system-monitor@gnome-shell-extensions.gcampax.github.com"_L1,
          .name = "System Monitor"_L1,
          .numbers = true},
};

// As Notes has it; `chosen` is the preference, which preferences.h would give a moment too late.
QString notesFolder(const QString& chosen) {
    return chosen.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
                                  u"/Daylayer Notes"_s
                            : chosen;
}

QVariantMap labelled(const QString& value, const QString& label) {
    return {{u"value"_s, value}, {u"label"_s, label}};
}

qint64 lengthOf(const core::DesktopWidget& widget) {
    const auto own = widget.settings.value(u"length").toInteger();
    return own > 0 ? own : widget.settings.value(u"minutes").toInteger(5) * kMinute;
}

} // namespace

DesktopWidgets::DesktopWidgets(WidgetSources sources)
    : m_from(std::move(sources)),
      m_preferences(m_from.engine->singletonInstance<QObject*>("Daylayer", "Preferences")) {
    if (m_preferences != nullptr) {
        for (const char* signal :
             {SIGNAL(desktopWidgetsEnabledChanged()), SIGNAL(desktopWidgetsHiddenChanged()),
              SIGNAL(desktopWidgetsLockedChanged()), SIGNAL(notesFolderChanged())}) {
            connect(m_preferences, signal, this, SLOT(push()), Qt::QueuedConnection);
        }
    }
    if (const QObject* tokens = m_from.engine->singletonInstance<QObject*>("Daylayer", "Tokens")) {
        connect(tokens, SIGNAL(colorsChanged()), this, SLOT(push()), Qt::QueuedConnection);
    }
    connect(m_from.companion, &Companion::came, this, &DesktopWidgets::push);
    connect(m_from.companion, &Companion::widgetEvent, this, &DesktopWidgets::onEvent);
    connect(m_from.calendar, &Calendar::changed, this, [this] { sendKind(u"calendar"_s); });
    connect(m_from.lookup, &Lookup::changed, this, [this] { sendKind(u"weather"_s); });
    connect(m_from.focus, &FocusTime::applied, this, [this] { sendKind(u"focus"_s); });
    connect(m_from.focus, &FocusTime::finished, this, [this] { sendKind(u"focus"_s); });
    connect(m_from.notes, &Notes::changed, this, [this] { sendKind(u"notes"_s); });
    connect(m_from.notes, &Notes::fileMoved, this, &DesktopWidgets::followFile);
    connect(m_from.extensions, &Extensions::cardsChanged, this,
            [this] { sendKind(u"extension"_s); });
    // After the history has taken it in.
    const auto copied = [this] { sendKind(u"clipboard"_s); };
    connect(m_from.companion, &Companion::copied, this, copied, Qt::QueuedConnection);
    m_later.setSingleShot(true);
    m_later.setInterval(300ms);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_later,
            qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_later, qOverload<>(&QTimer::start));
    connect(&m_later, &QTimer::timeout, this, [this] {
        watchNotes();
        sendKind(u"note"_s);
        sendKind(u"todo"_s);
    });
    m_alarm.setSingleShot(true);
    connect(&m_alarm, &QTimer::timeout, this, &DesktopWidgets::watchTimers);
    push();
}

bool DesktopWidgets::on(const char* preference) const {
    return m_preferences != nullptr && m_preferences->property(preference).toBool();
}

void DesktopWidgets::setPreference(const char* name, bool value) {
    if (m_preferences != nullptr) {
        m_preferences->setProperty(name, value); // Its signal calls push().
    }
}

bool DesktopWidgets::isOn() const {
    return on("desktopWidgetsEnabled");
}

bool DesktopWidgets::load() {
    if (!m_loaded) {
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(folder);
        m_loaded = m_store.load(folder + u"/desktop-widgets.json"_s);
    }
    return m_loaded;
}

void DesktopWidgets::useFolders() {
    const QString folder = notesFolder(m_preferences->property("notesFolder").toString());
    if (m_lists.folder() != folder) {
        // The files that widgets show come along; those in the old folder stay.
        const QString before = m_lists.folder();
        for (const Widget& widget : m_store.widgets()) {
            if (const QString file = fileOf(widget); !before.isEmpty() && !file.isEmpty()) {
                const QString to = folder + u'/' + file;
                QDir().mkpath(QFileInfo(to).path());
                QFile::copy(before + u'/' + file, to); // Never over one that is there.
            }
        }
        m_lists.setFolder(folder);
    }
}

// A page was renamed or moved in the notes window.
void DesktopWidgets::followFile(const QString& from, const QString& to) {
    const QList<Widget> widgets = m_store.widgets(); // A copy: a change may alter the list.
    for (Widget widget : widgets) {
        if (!from.isEmpty() && fileOf(widget) == from) {
            widget.settings.insert(widget.kind == u"note" ? kNotePage : u"list"_s, to);
            m_store.change(widget);
            m_later.start();
        }
    }
}

QString DesktopWidgets::missing() const {
    if (!isOn()) {
        return {};
    }
    if (!Companion::isRunning()) {
        return tr("Widgets need Daylayer's GNOME extension, which is not running. Turn it on, or "
                  "log out and in once if it was just installed.");
    }
    return m_problem;
}

QJsonObject DesktopWidgets::config() const {
    QJsonObject colors;
    if (const QObject* tokens = m_from.engine->singletonInstance<QObject*>("Daylayer", "Tokens")) {
        for (const auto& [name, token] :
             {std::pair{u"accent"_s, "accentFill"}, std::pair{u"onAccent"_s, "onAccent"},
              std::pair{u"surface"_s, "surface"}, std::pair{u"canvas"_s, "canvas"},
              std::pair{u"text"_s, "text"}, std::pair{u"muted"_s, "muted"},
              std::pair{u"border"_s, "border"}, std::pair{u"error"_s, "error"}}) {
            colors.insert(name, tokens->property(token).value<QColor>().name());
        }
    }
    QJsonArray kinds;
    for (const WidgetKind& kind : widgetKinds()) {
        QJsonArray fields;
        for (const WidgetField& field : kind.fields) {
            fields.append(QJsonObject{{u"key"_s, field.key},
                                      {u"name"_s, field.name},
                                      {u"type"_s, field.type},
                                      {u"value"_s, field.value},
                                      {u"options"_s, field.options}});
        }
        kinds.append(QJsonObject{{u"kind"_s, kind.id},
                                 {u"name"_s, kind.name},
                                 {u"description"_s, kind.description},
                                 {u"sizes"_s, QJsonArray::fromStringList(kind.sizes)},
                                 {u"every"_s, kind.every},
                                 {u"fields"_s, fields},
                                 {u"example"_s, kind.example}});
    }
    QJsonArray widgets;
    const QJsonArray all = m_store.toJson();
    for (const QJsonValue value : all) {
        QJsonObject widget = value.toObject();
        // A kind that a newer Daylayer made stays in the file and off the desktop.
        if (const WidgetKind* kind = widgetKind(widget.value(u"kind").toString())) {
            widget.insert(u"settings"_s,
                          widgetSettings(*kind, widget.value(u"settings").toObject()));
            widgets.append(widget);
        }
    }
    return {{u"on"_s, true},       {u"hidden"_s, isHidden()}, {u"locked"_s, isLocked()},
            {u"colors"_s, colors}, {u"kinds"_s, kinds},       {u"widgets"_s, widgets}};
}

void DesktopWidgets::push() {
    if (!Companion::isRunning()) {
        m_alarm.stop();
        if (isOn() && load()) {
            watchTimers(); // A timer goes on without its widget.
        }
        emit changed();
        return;
    }
    if (!isOn()) {
        // Only when there was something: an older companion does not know it.
        if (std::exchange(m_pushed, false)) {
            m_from.companion->setWidgets({}, [](const QString&) {});
        }
        m_alarm.stop();
        if (const QStringList watched = m_watcher.files() + m_watcher.directories();
            !watched.isEmpty()) {
            m_watcher.removePaths(watched);
        }
        m_problem.clear();
        emit changed();
        return;
    }
    if (!load()) {
        m_problem = tr("The file with your widgets cannot be read, so nothing is shown and nothing "
                       "in it is changed.");
        emit changed();
        return;
    }
    useFolders();
    watchNotes();
    watchTimers();
    m_pushed = true;
    emit changed(); // The list may be another one; what the companion says comes later.
    m_from.companion->setWidgets(config(), [this](const QString& problem) {
        m_problem = problem;
        emit changed();
        if (problem.isEmpty()) {
            sendKind();
        }
    });
}

void DesktopWidgets::sendKind(const QString& kind) {
    if (!m_pushed || !m_problem.isEmpty()) {
        return;
    }
    const QList<Widget> widgets = m_store.widgets(); // A copy: sending may change the list.
    for (const Widget& widget : widgets) {
        if (kind.isEmpty() || widget.kind == kind) {
            send(widget);
        }
    }
}

void DesktopWidgets::send(const Widget& widget) {
    const QJsonObject content = contentOf(widget);
    if (!content.isEmpty()) {
        sendContent(widget.id, content);
    }
}

void DesktopWidgets::sendContent(const QString& id, const QJsonObject& content) {
    if (Companion::isRunning()) {
        Companion::widgetData({{id, content}});
    }
}

QVariantList DesktopWidgets::kinds() {
    QVariantList result;
    for (const WidgetKind& kind : widgetKinds()) {
        result.append(QVariantMap{{u"kind"_s, kind.id},
                                  {u"name"_s, kind.name},
                                  {u"icon"_s, kind.icon},
                                  {u"description"_s, kind.description}});
    }
    return result;
}

QVariantList DesktopWidgets::widgets() const {
    QVariantList result;
    for (const Widget& widget : m_store.widgets()) {
        const WidgetKind* kind = widgetKind(widget.kind);
        if (kind == nullptr) {
            continue;
        }
        const QJsonObject settings = widgetSettings(*kind, widget.settings);
        QVariantList fields;
        for (const WidgetField& field : kind->fields) {
            fields.append(QVariantMap{{u"key"_s, field.key},
                                      {u"name"_s, field.name},
                                      {u"type"_s, field.type},
                                      {u"hint"_s, field.hint},
                                      {u"options"_s, field.options.toVariantList()},
                                      {u"value"_s, settings.value(field.key).toVariant()}});
        }
        QString title = settings.value(u"title").toString();
        if (widget.kind == u"note") {
            title = core::noteTitle(m_lists.read(fileOf(widget)).value_or(QString()));
        }
        result.append(QVariantMap{{u"id"_s, widget.id},
                                  {u"kind"_s, widget.kind},
                                  {u"name"_s, kind->name},
                                  {u"icon"_s, kind->icon},
                                  {u"title"_s, title},
                                  {u"fields"_s, fields}});
    }
    return result;
}

QVariantList DesktopWidgets::choicesFor(const QString& type) const {
    QVariantList result;
    if (type == u"note") {
        const QList<Notes::Found> notes = m_from.notes->search({});
        for (const Notes::Found& found : notes) {
            result.append(labelled(found.note.file, found.note.title.isEmpty() ? found.note.file
                                                                               : found.note.title));
        }
    } else if (type == u"card") {
        const QVariantList cards = m_from.extensions->cards();
        for (const QVariant& card : cards) {
            const QVariantMap about = card.toMap();
            result.append(labelled(about.value(u"id"_s).toString(),
                                   about.value(u"name"_s).toString() + u": "_s +
                                       about.value(u"title"_s).toString()));
        }
    } else if (type == u"apps") {
        const QList<sources::InstalledEntry> entries = sources::desktopEntries();
        for (const sources::InstalledEntry& app : entries) {
            if (!app.entry.noDisplay) {
                result.append(labelled(u"app:"_s + app.id, app.entry.name));
            }
        }
        std::ranges::sort(result, [](const QVariant& a, const QVariant& b) {
            return a.toMap()
                       .value(u"label"_s)
                       .toString()
                       .localeAwareCompare(b.toMap().value(u"label"_s).toString()) < 0;
        });
    }
    return result;
}

QString DesktopWidgets::otherName(bool numbers) const {
    const auto* const found = std::ranges::find_if(kOthers, [this, numbers](const Other& one) {
        return one.numbers == numbers && m_active.contains(QString(one.id));
    });
    return found == kOthers.cend() ? QString() : QString(found->name);
}

void DesktopWidgets::look() {
    launch::run({.command = {u"gnome-extensions"_s, u"list"_s, u"--active"_s},
                 .input = {},
                 .directory = {}},
                this, [this](const QString& text, bool ok) {
                    m_active = ok ? text.split(u'\n') : QStringList();
                    emit changed();
                });
}

QString DesktopWidgets::turnOffOther(bool numbers) {
    const QString name = otherName(numbers);
    const auto* const found =
        std::ranges::find_if(kOthers, [&name](const Other& one) { return name == one.name; });
    if (found == kOthers.cend()) {
        return {};
    }
    bool ok = false;
    const QString text =
        launch::output({u"gnome-extensions"_s, u"disable"_s, QString(found->id)}, ok);
    if (!ok) {
        return tr("GNOME could not turn it off: %1").arg(text);
    }
    m_active.removeAll(QString(found->id));
    emit changed();
    return tr("%1 is off. You can turn it on again in the Extensions app.").arg(name);
}

QString DesktopWidgets::add(const QString& kind) {
    const WidgetKind* known = widgetKind(kind);
    if (known == nullptr || !load()) {
        return tr("The widget could not be added.");
    }
    if (m_store.widgets().size() >= core::WidgetStore::kMost) {
        return tr("There are %1 widgets already.").arg(core::WidgetStore::kMost);
    }
    const QString id = m_store.add({.id = {},
                                    .kind = kind,
                                    .size = known->sizes.value(0, u"free"_s),
                                    .settings = {},
                                    .places = {},
                                    .last = {}});
    push();
    return id.isEmpty() ? tr("The list of your widgets could not be saved.") : QString();
}

QString DesktopWidgets::addNote(const QString& text) {
    if (const QString problem = add(u"note"_s); !problem.isEmpty()) {
        return problem;
    }
    const core::DesktopWidget note = m_store.widgets().constLast();
    saveNote(note, text, {});
    if (const auto saved = m_store.find(note.id)) {
        settleNote(*saved);
    }
    push();
    return show(u"note"_s);
}

QString DesktopWidgets::remove(const QString& id) {
    const auto widget = m_store.find(id);
    const bool removed = m_store.remove(id);
    push();
    if (widget && widget->kind == u"note" && removed) {
        return tr("Its text stays in your notes folder, under Sticky.");
    }
    return removed ? QString() : tr("The list of your widgets could not be saved.");
}

QString DesktopWidgets::change(const QString& id, const QString& key, const QVariant& value) {
    auto widget = m_store.find(id);
    const WidgetKind* kind = widget ? widgetKind(widget->kind) : nullptr;
    if (!widget || kind == nullptr) {
        return tr("This widget is gone.");
    }
    const auto field = std::ranges::find(kind->fields, key, &WidgetField::key);
    if (field == kind->fields.cend()) {
        return {};
    }
    QJsonValue now = value.toString();
    if (field->value.isBool()) {
        now = value.toBool();
    } else if (field->value.isDouble()) {
        now = value.toInt();
    }
    widget->settings.insert(key, now);
    if (widget->kind == u"timer") {
        for (const QString& state : {u"length"_s, u"started"_s, u"passed"_s}) {
            widget->settings.remove(state); // It begins again.
        }
    }
    if (!m_store.change(*widget)) {
        return tr("The list of your widgets could not be saved.");
    }
    push();
    return {};
}

QString DesktopWidgets::show(const QString& what) const {
    if (!isOn()) {
        return tr("Turn on Desktop widgets in the settings first.");
    }
    if (const QString problem = missing(); !problem.isEmpty()) {
        return problem;
    }
    m_from.companion->showWidgets(what, [](bool shown) {
        if (!shown) {
            launch::notify(tr("The widgets cannot be shown now"),
                           tr("Something else has the keyboard, or there is no widget yet."));
        }
    });
    return {};
}

void DesktopWidgets::setHidden(bool hidden) {
    setPreference("desktopWidgetsHidden", hidden);
}

void DesktopWidgets::setLocked(bool locked) {
    setPreference("desktopWidgetsLocked", locked);
}

void DesktopWidgets::onEvent(const QJsonObject& event) {
    if (!isOn() || !load()) {
        return;
    }
    const QString what = event.value(u"event").toString();
    if (what == u"wanted") {
        const QJsonArray ids = event.value(u"ids").toArray();
        for (const QJsonValue id : ids) {
            if (const auto widget = m_store.find(id.toString())) {
                send(*widget);
            }
        }
        return;
    }
    if (what == u"lock") {
        setLocked(event.value(u"on").toBool());
        return;
    }
    if (what == u"hide") {
        setHidden(event.value(u"on").toBool());
        return;
    }
    if (what == u"settings") {
        m_wanted = event.value(u"id").toString();
        emit settingsWanted(event.value(u"token").toString());
        return;
    }
    if (what == u"add") {
        addFrom(event);
        return;
    }
    if (const auto widget = m_store.find(event.value(u"id").toString())) {
        onWidgetEvent(*widget, what, event);
    }
}

void DesktopWidgets::addFrom(const QJsonObject& event) {
    const WidgetKind* kind = widgetKind(event.value(u"kind").toString());
    if (kind == nullptr) {
        return;
    }
    const QJsonObject place = event.value(u"place").toObject();
    const QString id = m_store.add({.id = {},
                                    .kind = kind->id,
                                    .size = kind->sizes.value(0, u"free"_s),
                                    .settings = {},
                                    .places = {},
                                    .last = {}});
    if (!id.isEmpty() && !place.isEmpty()) {
        m_store.place(id, event.value(u"setup").toString(), place);
    }
    if (id.isEmpty()) {
        launch::notify(tr("The widget could not be added"),
                       tr("There are too many widgets, or their list could not be saved."));
    }
    push();
}

// What the companion has done already: it is only kept here, not sent back.
void DesktopWidgets::onWidgetEvent(Widget widget, const QString& what, const QJsonObject& event) {
    if (what == u"place") {
        m_store.place(widget.id, event.value(u"setup").toString(),
                      event.value(u"place").toObject());
    } else if (what == u"size") {
        widget.size = event.value(u"size").toString();
        m_store.change(widget);
        send(widget);
    } else if (what == u"desktop") {
        widget.desktop = event.value(u"desktop").toInt();
        m_store.change(widget);
    } else if (what == u"set") {
        (void)change(widget.id, event.value(u"key").toString(), event.value(u"value").toString());
    } else if (what == u"remove") {
        const QString file = fileOf(widget);
        m_store.remove(widget.id);
        if (event.value(u"trash").toBool() && !file.isEmpty() && !m_lists.moveToTrash(file)) {
            launch::notify(tr("The note is not in the trash"),
                           tr("It could not be moved there. It is still in your notes folder."));
        }
        watchNotes();
        emit changed();
    } else if (what == u"note") {
        saveNote(widget, event.value(u"text").toString(), event.value(u"base").toString());
    } else if (what == u"noteDone") {
        settleNote(widget);
    } else if (what == u"notePicture") {
        addPicture(widget, QByteArray::fromBase64(event.value(u"png").toString().toLatin1()));
    } else if (what == u"act") {
        onAct(widget, event.value(u"action").toString(), event.value(u"value").toString(),
              event.value(u"token").toString());
    }
}

void DesktopWidgets::onAct(const Widget& widget, const QString& action, const QString& value,
                           const QString& token) {
    const QString& kind = widget.kind;
    if (kind == u"calculator") {
        const auto result = core::calculate(value);
        sendContent(widget.id, {{u"expression"_s, value},
                                {u"result"_s, result ? core::formatGrouped(*result) : QString()},
                                {u"plain"_s, result ? core::formatNumber(*result) : QString()}});
    } else if (kind == u"timer") {
        timerAct(widget, action);
    } else if (kind == u"todo") {
        tickTask(widget, value);
        send(widget);
    } else if (kind == u"player") {
        const QHash<QString, QString> methods{
            {u"previous"_s, u"Previous"_s}, {u"play"_s, u"PlayPause"_s}, {u"next"_s, u"Next"_s}};
        if (!m_player.isEmpty() && methods.contains(action)) {
            QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
                m_player, u"/org/mpris/MediaPlayer2"_s, u"org.mpris.MediaPlayer2.Player"_s,
                methods.value(action)));
            onPlayerChanged();
        }
    } else if (kind == u"focus") {
        if (action == u"end") {
            m_from.focus->finish(true);
        } else if (const QString problem = m_from.focus->start(
                       QString::number(widget.settings.value(u"minutes").toInt(25)));
                   !problem.isEmpty()) {
            launch::notify(tr("Focus time has not started"), problem);
        }
        send(widget);
    } else if (kind == u"note") {
        openFrom(widget, action, value, token);
    } else if (kind == u"notes") {
        if (action == u"new") {
            m_from.notes->run(u"notes.new"_s, token);
        } else {
            m_from.notes->show(value, token);
        }
    } else if (kind == u"clipboard") {
        copyClip(value);
    } else if (kind == u"shortcuts") {
        openShortcut(widget.settings, value);
    } else if (kind == u"extension") {
        m_from.openPage(widget.settings.value(u"card").toString(), token);
    }
}

void DesktopWidgets::copyClip(const QString& hash) const {
    const QList<Clip> clips = m_from.history->clips();
    const auto clip = std::ranges::find(
        clips, hash, [](const Clip& one) { return DesktopWidgets::hashOf(one.key()); });
    if (clip != clips.cend()) {
        launch::copy(clip->text);
    }
}

QString DesktopWidgets::hashOf(const QString& text) {
    return QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex());
}

void DesktopWidgets::openShortcut(const QJsonObject& settings, const QString& item) {
    // Only what the user put there.
    if (!settings.value(u"items").toString().split(u'\n').contains(item)) {
        return;
    }
    const QString folder = u"folder:"_s;
    const QString problem = item.startsWith(folder)
                                ? launch::open(QUrl::fromLocalFile(item.sliced(folder.size())))
                                : launch::start(sources::appCommand(item));
    if (!problem.isEmpty()) {
        launch::notify(tr("It could not be opened"), problem);
    }
}

// Sticky notes.

void DesktopWidgets::setNoteFile(const QString& id, const QString& file) {
    if (auto widget = m_store.find(id)) {
        widget->settings.insert(kNotePage, file);
        if (!m_store.change(*widget)) {
            launch::notify(tr("Your widgets could not be saved"),
                           tr("The note itself is safe: %1").arg(m_lists.path(file)), true);
        }
    }
}

QJsonObject DesktopWidgets::noteContent(const Widget& widget) {
    const QString file = fileOf(widget);
    if (file.isEmpty()) {
        return {{u"text"_s, QString()}};
    }
    if (const auto text = m_lists.read(file)) {
        return {{u"text"_s, *text}, {u"pictures"_s, picturesOf(widget, *text)}};
    }
    // Without a text: the companion goes on showing the one it has.
    return {{u"warning"_s, QFileInfo::exists(m_lists.path(file))
                               ? tr("The file of this note cannot be read.")
                               : tr("The file of this note is gone. What you write makes it "
                                    "again.")}};
}

void DesktopWidgets::saveNote(const Widget& widget, const QString& text, const QString& base) {
    useFolders();
    const QString file = fileOf(widget);
    if (file.isEmpty() && text.trimmed().isEmpty()) {
        sendContent(widget.id, {{u"text"_s, text}}); // Nothing was written yet: no file.
        return;
    }
    const core::NoteStore::Saved saved = m_lists.save(file, text, base, u"Sticky"_s);
    if (!saved.ok) {
        sendContent(widget.id, {{u"failed"_s, true},
                                {u"warning"_s, tr("Not saved: the notes folder cannot be written. "
                                                  "It is tried again.")}});
        return;
    }
    if (saved.file != file) {
        setNoteFile(widget.id, saved.file);
    }
    QJsonObject content{{u"text"_s, text}, {u"pictures"_s, picturesOf(widget, text)}};
    if (!saved.conflict.isEmpty()) {
        content.insert(u"warning"_s, tr("Another program changed this note too. Its text is in "
                                        "“%1”.")
                                         .arg(QFileInfo(saved.conflict).fileName()));
    }
    sendContent(widget.id, content);
    watchNotes();
}

// Names the file after the note's first line, once writing it is done.
void DesktopWidgets::settleNote(const Widget& widget) {
    const QString file = fileOf(widget);
    const auto text = file.isEmpty() ? std::nullopt : m_lists.read(file);
    if (!text) {
        return;
    }
    const QString name = m_lists.settleName(file, core::noteTitle(*text));
    if (name != file) {
        setNoteFile(widget.id, name);
    }
    watchNotes();
    emit changed();
}

QJsonObject DesktopWidgets::picturesOf(const Widget& widget, const QString& text) {
    constexpr int kWidest = 1200; // As wide as a note may well be, on a sharp screen.
    const QString folder = QFileInfo(m_lists.path(fileOf(widget))).path();
    const QString cache =
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/desktop-widgets"_s;
    QJsonObject result;
    QStringList kept;
    QList<std::pair<QString, QString>> missing; // The picture, and where it goes.
    const QStringList lines = text.split(u'\n');
    for (const QString& line : lines) {
        const QString target = core::notePicture(line);
        const QString source =
            target.isEmpty() ? QString() : core::noteImage(target, folder, m_lists.folder());
        if (source.isEmpty()) {
            continue;
        }
        const qint64 changed = QFileInfo(source).lastModified().toMSecsSinceEpoch();
        const QString name =
            widget.id + u'-' + hashOf(source + QString::number(changed)).first(16) + u".png"_s;
        const QString small = cache + u'/' + name;
        kept << name;
        if (const QSize size = QImageReader(small).size(); size.isValid()) {
            result.insert(target, QJsonObject{{u"path"_s, small},
                                              {u"width"_s, size.width()},
                                              {u"height"_s, size.height()}});
        } else if (!QFileInfo::exists(small)) {
            missing.emplaceBack(source, small);
        }
    }
    const QStringList old = QDir(cache).entryList({widget.id + u"-*.png"_s}, QDir::Files);
    for (const QString& name : old) {
        if (!kept.contains(name)) {
            QFile::remove(cache + u'/' + name);
        }
    }
    if (missing.isEmpty()) {
        return result;
    }
    QThreadPool::globalInstance()->start([self = QPointer(this), id = widget.id, cache, missing] {
        QDir().mkpath(cache);
        QFile::setPermissions(cache, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        bool made = true;
        for (const auto& [source, small] : missing) {
            QImageReader reader(source);
            reader.setAutoTransform(true);
            if (const QSize whole = reader.size(); whole.width() > kWidest) {
                reader.setScaledSize(whole.scaled(kWidest, whole.height(), Qt::KeepAspectRatio));
            }
            QSaveFile file(small); // An empty one says that it cannot be read.
            const bool open = file.open(QIODevice::WriteOnly);
            (void)(open && reader.read().save(&file, "PNG"));
            made = open && file.commit() && made;
        }
        if (!made) {
            return; // Asking again would only fail again.
        }
        QMetaObject::invokeMethod(qApp, [self, id] {
            if (!self.isNull()) {
                if (const auto now = self->m_store.find(id)) {
                    self->send(*now);
                }
            }
        });
    });
    return result;
}

void DesktopWidgets::openFrom(const Widget& widget, const QString& action, const QString& value,
                              const QString& token) {
    const QString file = fileOf(widget);
    if (action == u"open") {
        m_from.notes->show(file, token);
        return;
    }
    if (action == u"page") {
        const QString page = core::findPage(value, m_lists.notes());
        if (page.isEmpty()) {
            launch::notify(tr("There is no page “%1”").arg(value),
                           tr("Open the note in Notes to make it."));
        } else {
            m_from.notes->show(page, token);
        }
        return;
    }
    // Web addresses, and the files that Notes shows too; never a program.
    QUrl url(value);
    if (url.scheme() != u"https" && url.scheme() != u"http" && url.scheme() != u"mailto") {
        const QString folder = QFileInfo(m_lists.path(file)).path();
        const QStringList files =
            core::noteFiles(u"![](%1) [x](%1)"_s.arg(value), folder, m_lists.folder());
        url = files.isEmpty() ? QUrl() : QUrl::fromLocalFile(files.constFirst());
    }
    const QString problem =
        url.isEmpty() ? tr("The link leads to no web page, picture or file.") : launch::open(url);
    if (!problem.isEmpty()) {
        launch::notify(tr("It could not be opened"), problem);
    }
}

void DesktopWidgets::addPicture(const Widget& widget, const QByteArray& png) {
    if (png.isEmpty()) {
        platform::chooseFile(this, tr("Add a picture"), false, [id = widget.id](const QUrl& url) {
            sendContent(id, {{u"insert"_s, Notes::fileLink(url, true)}});
        });
        return;
    }
    const QString name = u"picture-"_s +
                         QDateTime::currentDateTime().toString(u"yyyy-MM-dd-HHmmss-zzz"_s) +
                         u".png"_s;
    const QString folder = m_lists.folder() + u"/pictures"_s;
    const QImage picture = QImage::fromData(png, "PNG");
    if (picture.isNull() || !QDir().mkpath(folder) || !picture.save(folder + u'/' + name)) {
        launch::notify(tr("The picture was not added"), tr("Could not write to %1.").arg(folder));
        return;
    }
    // A new note is in the folder "Sticky" once it is saved.
    const QString file = fileOf(widget);
    const QString up = u"../"_s.repeated(file.isEmpty() ? 1 : file.count(u'/'));
    sendContent(widget.id, {{u"insert"_s, u"![%1](%2pictures/%3)"_s.arg(tr("Picture"), up, name)}});
}

// Other programs may change the files of notes and to-do lists.
void DesktopWidgets::watchNotes() {
    QStringList wanted;
    if (const QString sticky = m_lists.folder() + u"/Sticky"_s; QFileInfo::exists(sticky)) {
        wanted << sticky;
    }
    for (const Widget& widget : m_store.widgets()) {
        const QString file = fileOf(widget);
        const QString path = m_lists.path(file);
        if ((widget.kind == u"note" || widget.kind == u"todo") && !file.isEmpty() &&
            QFileInfo::exists(path)) {
            wanted << path;
        }
    }
    const QStringList now = m_watcher.files() + m_watcher.directories();
    QStringList old;
    for (const QString& path : now) {
        if (!wanted.contains(path)) {
            old << path;
        } else {
            wanted.removeAll(path);
        }
    }
    if (!old.isEmpty()) {
        m_watcher.removePaths(old);
    }
    if (!wanted.isEmpty()) {
        m_watcher.addPaths(wanted);
    }
}

// Timers.

void DesktopWidgets::timerAct(const Widget& widget, const QString& action) {
    Widget now = widget;
    const qint64 at = QDateTime::currentMSecsSinceEpoch();
    const qint64 started = now.settings.value(u"started").toInteger();
    const qint64 passed = now.settings.value(u"passed").toInteger();
    if (action == u"start" && started == 0) {
        now.settings.insert(u"started"_s, at);
    } else if (action == u"pause" && started > 0) {
        now.settings.insert(u"passed"_s, passed + std::max<qint64>(at - started, 0));
        now.settings.remove(u"started"_s);
    } else if (action == u"reset") {
        now.settings.remove(u"started"_s);
        now.settings.remove(u"passed"_s);
    } else if (action == u"less" || action == u"more") {
        constexpr qint64 kLongest = 600 * kMinute;
        now.settings.insert(u"length"_s,
                            std::clamp(lengthOf(now) + (action == u"more" ? kMinute : -kMinute),
                                       kMinute, kLongest));
    } else {
        return;
    }
    m_store.change(now);
    sendContent(now.id, timerContent(now));
    watchTimers();
}

QJsonObject DesktopWidgets::timerContent(const Widget& widget) {
    return {{u"mode"_s, widget.settings.value(u"mode").toString(u"timer"_s)},
            {u"length"_s, lengthOf(widget)},
            {u"started"_s, widget.settings.value(u"started").toInteger()},
            {u"passed"_s, widget.settings.value(u"passed").toInteger()}};
}

void DesktopWidgets::watchTimers() {
    m_alarm.stop();
    const qint64 at = QDateTime::currentMSecsSinceEpoch();
    qint64 next = -1;
    const QList<Widget> widgets = m_store.widgets();
    for (Widget widget : widgets) {
        const qint64 started = widget.settings.value(u"started").toInteger();
        if (widget.kind != u"timer" || started == 0 ||
            widget.settings.value(u"mode").toString() == u"stopwatch") {
            continue;
        }
        const qint64 length = lengthOf(widget);
        const qint64 left = length - widget.settings.value(u"passed").toInteger() - (at - started);
        if (left > 0) {
            next = next < 0 ? left : std::min(next, left);
            continue;
        }
        widget.settings.remove(u"started"_s);
        widget.settings.remove(u"passed"_s);
        m_store.change(widget);
        sendContent(widget.id, timerContent(widget));
        launch::notify(tr("The timer is over"), tr("%1 minutes have passed.").arg(length / kMinute),
                       true);
    }
    if (next > 0) {
        m_alarm.start(std::chrono::milliseconds(next));
    }
}

} // namespace daylayer::app
