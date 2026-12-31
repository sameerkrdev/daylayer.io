// SPDX-License-Identifier: GPL-3.0-or-later
#include "focus_time.h"

#include "app_identity.h"
#include "companion.h"
#include "launch.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QSettings>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;
using Phase = core::FocusClock::Phase;
using Event = core::FocusClock::Event;

constexpr qint64 kMinute = 60'000;
constexpr int kMoreMinutes = 5; // What "more time" adds by itself.

const QString kLast = u"focus/last"_s;             // The last session, as it was typed.
const QString kLastTime = u"focus/lastTime"_s;     // Of the form.
const QString kBannersOff = u"focus/bannersOff"_s; // Notifications are off because of focus time.

PaletteItem row(const QString& title, const QString& icon, const std::function<QString()>& run,
                After after = After::Hide) {
    return item({}, title, u"icon:"_s + icon,
                {{.title = sources::tr("Choose"), .icon = u"check"_s, .run = run, .after = after}});
}

QVariantMap field(const QString& name, const QString& title, const QString& type,
                  const QVariant& value, const QString& description = {},
                  const QVariantList& choices = {}, const QStringList& when = {}) {
    return {{u"name"_s, name},      {u"title"_s, title},       {u"type"_s, type},
            {u"value"_s, value},    {u"choices"_s, choices},   {u"description"_s, description},
            {u"required"_s, false}, {u"problem"_s, QString()}, {u"when"_s, when}};
}

// The ones that come with Daylayer and the user's own, for AppField.qml.
QVariantList categoryChoices() {
    QVariantList result;
    const auto add = [&result](const QString& name, const QString& label) {
        result.append(QVariantMap{{u"value"_s, QString(u'@' + name)}, {u"label"_s, label}});
    };
    add(u"social"_s, sources::tr("Social"));
    add(u"email"_s, sources::tr("Email"));
    add(u"games"_s, sources::tr("Games"));
    add(u"media"_s, sources::tr("Music and video"));
    add(u"news"_s, sources::tr("News"));
    add(u"browsers"_s, sources::tr("Browsers"));
    for (const core::FocusCategory& own :
         core::focusCategoriesIn(preferences::focusOwnCategories())) {
        add(own.name, own.name);
    }
    return result;
}

int minutesOf(qint64 milliseconds) {
    return static_cast<int>((milliseconds + kMinute - 1) / kMinute);
}

QString nameOf(const QString& desktopId) {
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        if (app.id == desktopId) {
            return app.entry.name;
        }
    }
    return desktopId;
}

QString what(const core::FocusPlan& plan) {
    QString text;
    if (plan.rounds > 1) {
        text = sources::tr("%1 rounds of %2 minutes, with %3-minute breaks")
                   .arg(plan.rounds)
                   .arg(plan.minutes)
                   .arg(plan.breakMinutes);
    } else if (plan.minutes > 0) {
        text = sources::tr("Focus for %1 minutes").arg(plan.minutes);
    } else {
        text = sources::tr("Focus until I finish");
    }
    return plan.goal.isEmpty() ? text : text + u": "_s + plan.goal;
}

} // namespace

FocusTime::FocusTime(ToolHost host) : m_host(std::move(host)) {
    m_time.start();
    m_tick.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, &FocusTime::tick);
    connect(&m_bar, &RecordingToolbar::recorderCommand, this, &FocusTime::onBar);
    connect(m_host.companion, &Companion::came, this, [this] {
        if (isOn()) {
            Companion::blockApps(m_blocked);
        }
    });
    connect(m_host.companion, &Companion::appBlocked, this, [this](const QString& id) {
        if (!isWorking()) {
            return;
        }
        m_attempt = id;
        if (preferences::focusBar()) {
            showBar();
        } else {
            launch::notify(tr("%1 is blocked").arg(nameOf(id)),
                           tr("Until focus time is over. Search for “Snooze a blocked app”."),
                           true);
        }
    });
    if (QSettings().value(kBannersOff).toBool()) {
        setBanners(true); // Daylayer ended during a session.
    }
}

QList<core::FocusApp> FocusTime::installed() {
    QList<core::FocusApp> result;
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        if (!app.entry.noDisplay) {
            result.append(
                {.id = app.id, .name = app.entry.name, .categories = app.entry.categories});
        }
    }
    return result;
}

QStringList FocusTime::appsToBlock() {
    const QList<core::FocusApp> apps = installed();
    const QString own = preferences::focusOwnCategories();
    if (preferences::focusMode() != u"allow") {
        return core::focusApps(preferences::focusBlockedApps(), own, apps);
    }
    // Everything else, but not what the desktop needs.
    QStringList allowed = core::focusApps(preferences::focusAllowedApps(), own, apps);
    allowed << QStringLiteral(DAYLAYER_APP_ID) + u".desktop"_s << u"org.gnome.Nautilus.desktop"_s
            << u"org.gnome.Settings.desktop"_s;
    QStringList result;
    for (const core::FocusApp& app : apps) {
        if (!allowed.contains(app.id) && !isOwnApp(app.id)) {
            result << app.id;
        }
    }
    return result;
}

QString FocusTime::start(const QString& typed) {
    const auto plan =
        core::parseFocus(typed, QDateTime::currentDateTime(), preferences::focusBreakMinutes());
    if (!plan) {
        return tr("Type a time, such as 50, 1h 30m, until 16:30 or 4x25, and then your goal.");
    }
    if (preferences::focusMode() == u"allow" &&
        core::focusApps(preferences::focusAllowedApps(), preferences::focusOwnCategories(),
                        installed())
            .isEmpty()) {
        return tr(
            "Only allowed apps may run, but none is. Choose them under “Start focus session”.");
    }
    if (isOn()) {
        finish(true);
    }
    QSettings().setValue(kLast, typed);
    m_snoozed.clear();
    m_quit.clear();
    m_attempt.clear();
    m_clock.start(*plan, now());
    if (preferences::focusRestoreApps()) {
        // Asked before the apps are quit, so it answers with them.
        const QStringList blocked = appsToBlock();
        m_host.companion->survey([this, blocked](const QList<Companion::Window>& windows,
                                                 const QList<Companion::Screen>&) {
            for (const Companion::Window& window : windows) {
                if (blocked.contains(window.appId) && !m_quit.contains(window.appId)) {
                    m_quit << window.appId;
                }
            }
        });
    }
    apply();
    return {};
}

QString FocusTime::toggle() {
    if (isOn()) {
        finish(true);
        return {};
    }
    return start(QSettings().value(kLast, u"25"_s).toString());
}

QString FocusTime::pause(int minutes) {
    if (!isOn()) {
        return tr("No focus time is running.");
    }
    m_clock.pause(now());
    m_pauseEnd = minutes > 0 ? now() + (minutes * kMinute) : 0;
    apply();
    return {};
}

QString FocusTime::resume() {
    if (!isOn()) {
        return tr("No focus time is running.");
    }
    m_clock.resume(now());
    m_pauseEnd = 0;
    apply();
    return {};
}

QString FocusTime::extend(int minutes) {
    if (!isOn()) {
        return tr("No focus time is running.");
    }
    if (!m_clock.extend(minutes, now())) {
        return m_clock.remaining(now()) ? tr("24 hours are the most.")
                                        : tr("It has no end: finish it when you are done.");
    }
    apply();
    return {};
}

void FocusTime::finish(bool early) {
    const int minutes = static_cast<int>(m_clock.worked(now()) / kMinute);
    const QString goal = m_clock.plan().goal;
    m_clock.stop();
    m_pauseEnd = 0;
    m_attempt.clear();
    apply();
    startAgain();
    launch::notify(
        goal.isEmpty() ? tr("Focus time is over") : tr("Focus time is over: %1").arg(goal),
        tr("You focused for %1 minutes. Notifications are on again.").arg(minutes), !early);
    emit finished(minutes);
}

// Starts the apps again that were open before (SYS-057).
void FocusTime::startAgain() {
    const QStringList quit = std::exchange(m_quit, {});
    if (quit.isEmpty()) {
        return;
    }
    m_host.companion->survey(
        [quit](const QList<Companion::Window>& windows, const QList<Companion::Screen>&) {
            for (const QString& id : quit) {
                if (std::ranges::count(windows, id, &Companion::Window::appId) == 0) {
                    (void)launch::start(sources::appCommand(u"app:"_s + id));
                }
            }
        });
}

QString FocusTime::snooze(const QString& desktopId, bool open) {
    const int minutes = preferences::focusSnoozeMinutes();
    if (!isWorking() || minutes <= 0) {
        return tr("Nothing to snooze.");
    }
    m_snoozed.insert(desktopId, now() + (minutes * kMinute));
    m_attempt.clear();
    apply();
    return open ? launch::start(sources::appCommand(u"app:"_s + desktopId)) : QString();
}

void FocusTime::tick() {
    if (m_pauseEnd > 0 && now() >= m_pauseEnd) {
        m_pauseEnd = 0;
        launch::notify(tr("Ready to focus again?"),
                       tr("Your pause is over. Go on from the bar or with “Focus time”."), true);
    }
    switch (m_clock.advance(now())) {
    case Event::Over:
        finish(false);
        return;
    case Event::BreakStarted:
        launch::notify(
            tr("Time for a break"),
            tr("%1 minutes. Focus time goes on by itself.").arg(m_clock.plan().breakMinutes), true);
        break;
    case Event::WorkStarted:
        launch::notify(
            tr("Round %1 of %2").arg(m_clock.round()).arg(m_clock.plan().rounds),
            m_clock.plan().goal.isEmpty() ? tr("The break is over.") : m_clock.plan().goal, true);
        break;
    case Event::None:
        break;
    }
    apply();
}

void FocusTime::apply() {
    m_snoozed.removeIf([this](const auto& it) { return it.value() <= now(); });
    QStringList blocked = isWorking() ? appsToBlock() : QStringList();
    blocked.removeIf([this](const QString& id) { return m_snoozed.contains(id); });
    if (blocked != m_blocked) {
        m_blocked = blocked;
        Companion::blockApps(m_blocked);
    }
    setBanners(!isWorking());
    // The next moment at which something changes.
    qint64 next = -1;
    const auto consider = [&next](qint64 wait) { next = next < 0 ? wait : std::min(next, wait); };
    if (isOn() && !m_clock.isPaused()) {
        // Without an end it stops after a day, which one look an hour finds.
        consider(m_clock.remaining(now()).value_or(60 * kMinute));
    }
    if (m_pauseEnd > 0) {
        consider(m_pauseEnd - now());
    }
    for (const qint64 until : std::as_const(m_snoozed)) {
        consider(until - now());
    }
    if (next < 0) {
        m_tick.stop();
    } else {
        m_tick.start(static_cast<int>(std::max<qint64>(next, 0)) + 1);
    }
    showBar();
    emit applied();
}

// shortcut: it turns notifications on after a session only if they were on before, and does not
// notice when the user changes them meanwhile.
void FocusTime::setBanners(bool on) {
    QSettings settings;
    if (on != settings.value(kBannersOff).toBool()) {
        return; // Nothing to give back, or off already.
    }
    const QString schema = u"org.gnome.desktop.notifications"_s;
    const QString key = u"show-banners"_s;
    if (!on) {
        bool ok = false;
        const QString shown = launch::output({u"gsettings"_s, u"get"_s, schema, key}, ok);
        if (!ok || shown != u"true") {
            return; // The user had them off.
        }
    }
    const QString problem =
        launch::start({u"gsettings"_s, u"set"_s, schema, key, on ? u"true"_s : u"false"_s});
    if (!problem.isEmpty()) {
        qWarning().noquote() << problem;
        return;
    }
    settings.setValue(kBannersOff, !on);
}

// The bar.

void FocusTime::showBar() {
    if (!isOn() || !preferences::focusBar()) {
        m_bar.hide();
        return;
    }
    const std::optional<qint64> left = m_clock.remaining(now());
    ToolbarState state;
    state.options = {{u"source"_s, u"focus"_s},
                     {u"goal"_s, m_clock.plan().goal},
                     {u"paused"_s, m_clock.isPaused()},
                     {u"onBreak"_s, m_clock.phase() == Phase::Break},
                     {u"timed"_s, left.has_value()},
                     {u"seconds"_s, (left ? *left : m_clock.worked(now())) / 1000},
                     {u"round"_s, m_clock.round()},
                     {u"rounds"_s, m_clock.plan().rounds},
                     {u"blocked"_s, m_attempt.isEmpty() ? QString() : nameOf(m_attempt)},
                     {u"snooze"_s, preferences::focusSnoozeMinutes()}};
    m_bar.show(state);
}

void FocusTime::onBar(const QByteArray& command) {
    QString problem;
    if (command == "focus pause") {
        problem = pause(0);
    } else if (command == "focus resume") {
        problem = resume();
    } else if (command == "focus more") {
        problem = extend(kMoreMinutes);
    } else if (command == "focus finish" && isOn()) {
        finish(true);
    } else if (command == "focus snooze" && !m_attempt.isEmpty()) {
        const QString id = m_attempt;
        problem = snooze(id, true);
    } else if (command == "focus dismiss") {
        m_attempt.clear();
        showBar();
    }
    if (!problem.isEmpty()) {
        launch::notify(tr("Focus time"), problem);
    }
}

// The palette.

QString FocusTime::status() const {
    const std::optional<qint64> left = m_clock.remaining(now());
    QString text = left ? tr("%1 minutes left").arg(minutesOf(*left))
                        : tr("%1 minutes so far").arg(m_clock.worked(now()) / kMinute);
    if (m_clock.plan().rounds > 1) {
        text += u" · "_s + tr("round %1 of %2").arg(m_clock.round()).arg(m_clock.plan().rounds);
    }
    if (m_clock.isPaused()) {
        text += u" · "_s + tr("paused");
    } else if (m_clock.phase() == Phase::Break) {
        text += u" · "_s + tr("break");
    }
    return text;
}

QList<PaletteItem> FocusTime::sessionRows() {
    QList<PaletteItem> result;
    const auto stay = [this](const std::function<QString()>& run) {
        return [this, run] {
            const QString problem = run();
            m_host.model->refresh();
            return problem;
        };
    };
    if (m_clock.isPaused()) {
        result << row(tr("Go on"), u"play"_s, [this] { return resume(); });
    } else {
        result << row(tr("Pause"), u"pause"_s, [this] { return pause(0); });
        for (const int minutes : {5, 10, 15, 30}) {
            result << row(tr("Pause and remind me in %1 minutes").arg(minutes), u"pause"_s,
                          [this, minutes] { return pause(minutes); });
        }
    }
    result.first().subtitle = status();
    if (m_clock.remaining(now())) {
        for (const int minutes : {5, 15, 30}) {
            result << row(tr("Add %1 minutes").arg(minutes), u"plus"_s,
                          stay([this, minutes] { return extend(minutes); }), After::Stay);
        }
    }
    PaletteItem goal = row(
        m_clock.plan().goal.isEmpty() ? tr("Set a goal...") : tr("Change the goal..."), u"pen"_s,
        [this] {
            m_host.ask(tr("What are you focusing on?"), tr("Such as: write the report"),
                       [this](const QString& text) {
                           m_clock.setGoal(text.trimmed());
                           showBar();
                           m_host.model->refresh();
                           return QString();
                       },
                       {});
            return QString();
        },
        After::Stay);
    goal.subtitle = m_clock.plan().goal;
    result << goal;
    result << row(
        tr("Edit focus session..."), u"sliders"_s,
        [this] {
            m_host.model->pushPage(sessionForm());
            return QString();
        },
        After::Stay);
    if (!m_blocked.isEmpty() && preferences::focusSnoozeMinutes() > 0) {
        result << row(
            tr("Snooze a blocked app..."), u"bell"_s,
            [this] {
                m_host.model->pushPage({.title = tr("Snooze a blocked app"),
                                        .placeholder = tr("Search blocked apps"),
                                        .items = [this](const QString&) { return snoozeRows(); }});
                return QString();
            },
            After::Stay);
    }
    result << row(tr("Finish focus time"), u"check"_s, [this] {
        finish(true);
        return QString();
    });
    return result;
}

PalettePage FocusTime::sessionForm() {
    const bool on = isOn();
    const QString mode = preferences::focusMode() == u"allow" ? u"allow"_s : u"block"_s;
    const bool sites = preferences::browserSiteMode() != u"off";
    QVariantList fields{field(u"goal"_s, tr("Goal"), u"text"_s,
                              on ? m_clock.plan().goal : QString(),
                              tr("What you want to get done. You see it on the timer bar."))};
    if (!on) {
        fields << field(u"time"_s, tr("Time"), u"text"_s,
                        QSettings().value(kLastTime, u"25"_s).toString(),
                        tr("Such as 50, 1h 30m, until 16:30, or 4x25/5 for rounds with breaks. "
                           "Empty for no end."));
    }
    const QVariantList modes{
        QVariantMap{{u"value"_s, u"block"_s}, {u"label"_s, tr("Block some")}},
        QVariantMap{{u"value"_s, u"allow"_s}, {u"label"_s, tr("Allow only some")}}};
    fields << field(u"mode"_s, tr("Apps and websites"), u"choice"_s, mode,
                    tr("Blocked apps are asked to close. Needs Daylayer's GNOME extension."), modes)
           << field(u"blocked"_s, tr("Blocked apps and categories"), u"apps"_s,
                    preferences::focusBlockedApps(), {}, categoryChoices(), {u"mode"_s, u"block"_s})
           << field(u"allowed"_s, tr("Allowed apps and categories"), u"apps"_s,
                    preferences::focusAllowedApps(),
                    tr("Daylayer, Files and the desktop's settings are always allowed."),
                    categoryChoices(), {u"mode"_s, u"allow"_s})
           << field(u"sites"_s, tr("Websites"), u"lines"_s,
                    sites ? preferences::browserSites() : QString(),
                    tr("One per line, such as youtube.com: blocked, or the only ones allowed. "
                       "Empty leaves websites alone. Needs Daylayer's browser extension."));
    return {.title = on ? tr("Edit focus session") : tr("Start focus session"),
            .placeholder = tr("Tab goes to the form, Ctrl+Enter starts"),
            .items = [](const QString&) { return QList<PaletteItem>(); },
            .filtered = false,
            .cover = {{u"kind"_s, u"form"_s},
                      {u"title"_s, tr("Focus session")},
                      {u"fields"_s, fields},
                      {u"submit"_s, on ? tr("Save") : tr("Start")}},
            .onCover =
                [this](const QString& event, const QVariant& value) {
                    return event == u"submit" ? submitSession(value.toMap()) : QString();
                }};
}

QString FocusTime::submitSession(const QVariantMap& values) {
    const QString goal = values.value(u"goal"_s).toString().simplified();
    const QString time = values.value(u"time"_s).toString().simplified();
    const bool on = isOn();
    if (!on && !core::isFocusTime(time, QDateTime::currentDateTime())) {
        return tr("Give a time such as 50, 1h 30m, until 16:30, 4x25/5 or no limit.");
    }
    const QString mode = values.value(u"mode"_s).toString();
    const QString allowed = values.value(u"allowed"_s).toString();
    if (mode == u"allow" &&
        core::focusApps(allowed, preferences::focusOwnCategories(), installed()).isEmpty()) {
        return tr("Add the apps that may run.");
    }
    m_host.setPreference(u"focusMode"_s, mode);
    m_host.setPreference(u"focusBlockedApps"_s, values.value(u"blocked"_s));
    m_host.setPreference(u"focusAllowedApps"_s, allowed);
    const QString sites = values.value(u"sites"_s).toString().trimmed();
    if (!sites.isEmpty()) {
        m_host.setPreference(u"browserSites"_s, sites);
    }
    m_host.setPreference(u"browserSiteMode"_s, sites.isEmpty() ? u"off"_s : mode);
    if (on) {
        m_clock.setGoal(goal);
        apply();
    } else {
        QSettings().setValue(kLastTime, time);
        if (const QString problem = start((time.isEmpty() ? u"no limit"_s : time) + u' ' + goal);
            !problem.isEmpty()) {
            return problem;
        }
    }
    m_host.model->popPage();
    m_host.hide();
    return {};
}

PalettePage FocusTime::categoryForm(const core::FocusCategory& before) {
    const QVariantList fields{field(u"name"_s, tr("Name"), u"text"_s, before.name),
                              field(u"apps"_s, tr("Apps"), u"apps"_s, before.apps.join(u'\n'))};
    return {.title =
                before.name.isEmpty() ? tr("Create focus category") : tr("Edit focus category"),
            .placeholder = tr("Tab goes to the form, Ctrl+Enter saves"),
            .items = [](const QString&) { return QList<PaletteItem>(); },
            .filtered = false,
            .cover = {{u"kind"_s, u"form"_s},
                      {u"title"_s, tr("Focus category")},
                      {u"fields"_s, fields},
                      {u"submit"_s, tr("Save")}},
            .onCover =
                [this, name = before.name](const QString& event, const QVariant& value) {
                    return event == u"submit" ? submitCategory(name, value.toMap()) : QString();
                }};
}

QString FocusTime::submitCategory(const QString& before, const QVariantMap& values) {
    const core::FocusCategory category{
        .name = values.value(u"name"_s).toString().simplified(),
        .apps = values.value(u"apps"_s).toString().split(u'\n', Qt::SkipEmptyParts)};
    const QString own = preferences::focusOwnCategories();
    switch (core::checkCategoryName(category.name, core::withFocusCategory(own, before, {}))) {
    case core::CategoryName::Empty:
        return tr("Give it a name.");
    case core::CategoryName::Signs:
        return tr("A name has no colon and no @.");
    case core::CategoryName::Taken:
        return tr("There is a category with this name.");
    case core::CategoryName::Good:
        break;
    }
    if (category.apps.isEmpty()) {
        return tr("Add an app.");
    }
    m_host.setPreference(u"focusOwnCategories"_s, core::withFocusCategory(own, before, category));
    if (!before.isEmpty()) {
        renameInLists(before, category.name);
    }
    apply();
    m_host.model->popPage();
    m_host.model->refresh();
    return tr("Saved. Choose it when you start a focus session.");
}

void FocusTime::renameInLists(const QString& before, const QString& now) const {
    for (const auto& [name, text] :
         {std::pair(u"focusBlockedApps"_s, preferences::focusBlockedApps()),
          std::pair(u"focusAllowedApps"_s, preferences::focusAllowedApps())}) {
        QStringList lines = text.split(u'\n', Qt::SkipEmptyParts);
        for (QString& line : lines) {
            if (line.trimmed().compare(u'@' + before, Qt::CaseInsensitive) == 0) {
                line = now.isEmpty() ? QString() : u'@' + now;
            }
        }
        lines.removeAll(QString());
        m_host.setPreference(name, lines.join(u'\n'));
    }
}

void FocusTime::deleteCategory(const QString& name) {
    m_host.setPreference(u"focusOwnCategories"_s,
                         core::withFocusCategory(preferences::focusOwnCategories(), name, {}));
    renameInLists(name, {});
    apply();
    m_host.model->refresh();
}

QList<PaletteItem> FocusTime::categoryRows() {
    QList<PaletteItem> result;
    for (const core::FocusCategory& own :
         core::focusCategoriesIn(preferences::focusOwnCategories())) {
        PaletteItem one = item({}, own.name, u"icon:layers"_s,
                               {{.title = tr("Edit"),
                                 .icon = u"pen"_s,
                                 .run =
                                     [this, own] {
                                         m_host.model->pushPage(categoryForm(own));
                                         return QString();
                                     },
                                 .after = After::Stay},
                                {.title = tr("Delete"),
                                 .icon = u"trash"_s,
                                 .run =
                                     [this, name = own.name] {
                                         deleteCategory(name);
                                         return QString();
                                     },
                                 .after = After::Delete,
                                 .keys = u"Ctrl+X"_s}});
        one.subtitle = own.apps.join(u", ");
        result << one;
    }
    result << row(
        tr("Create focus category"), u"plus"_s,
        [this] {
            m_host.model->pushPage(categoryForm({}));
            return QString();
        },
        After::Stay);
    return result;
}

QList<PaletteItem> FocusTime::snoozeRows() {
    QList<PaletteItem> result;
    const int minutes = preferences::focusSnoozeMinutes();
    for (const core::FocusApp& app : installed()) {
        if (minutes > 0 && blocks(app.id)) {
            result << row(tr("%1, for %2 minutes").arg(app.name).arg(minutes), u"bell"_s,
                          [this, id = app.id] { return snooze(id, true); });
        }
    }
    if (result.isEmpty()) {
        result << item({}, minutes > 0 ? tr("No app is blocked now.") : tr("Snoozing is off."),
                       u"icon:info"_s, {});
    }
    return result;
}

QList<PaletteItem> FocusTime::rows(const QString& query) {
    if (isOn()) {
        QList<PaletteItem> result = sessionRows();
        result.removeIf([&query](const PaletteItem& one) {
            return !one.title.contains(query, Qt::CaseInsensitive);
        });
        return result;
    }
    const bool allow = preferences::focusMode() == u"allow";
    const bool blocks = !preferences::focusBlockedApps().trimmed().isEmpty();
    QString effect = tr("No notifications until then");
    if (allow) {
        effect = tr("Only allowed apps and no notifications until then");
    } else if (blocks) {
        effect = tr("No notifications and no blocked apps until then");
    }
    QStringList choices{query};
    if (query.isEmpty()) {
        const QString last = QSettings().value(kLast).toString();
        choices = {last, u"25"_s, u"50"_s, u"90"_s, u"4x25"_s, u"no limit"_s};
        choices.removeAll(QString());
        choices.removeDuplicates();
    }
    QList<PaletteItem> result;
    if (query.isEmpty()) {
        result << row(
            tr("Start focus session..."), u"sliders"_s,
            [this] {
                m_host.model->pushPage(sessionForm());
                return QString();
            },
            After::Stay);
        result.last().subtitle = tr("Choose the time, apps and websites in a form");
    }
    for (const QString& typed : std::as_const(choices)) {
        const auto plan =
            core::parseFocus(typed, QDateTime::currentDateTime(), preferences::focusBreakMinutes());
        if (plan) {
            PaletteItem one = row(what(*plan), u"timer"_s, [this, typed] { return start(typed); });
            one.subtitle = effect;
            result << one;
        }
    }
    result << item({}, tr("Type a time and your goal: 50 write the report, until 16:30, 4x25/5"),
                   u"icon:info"_s, {});
    return result;
}

QList<PaletteItem> FocusTime::pages() {
    QList<PaletteItem> result;
    result << m_host.pageCommand(u"focus"_s, u"timer"_s, {u"pomodoro do not disturb concentrate"_s},
                                 {.title = tr("Focus time"),
                                  .placeholder = tr("50 write the report, until 16:30, 4x25/5"),
                                  .items = [this](const QString& query) { return rows(query); },
                                  .filtered = false});
    if (isOn()) {
        result.last().subtitle = status();
    }
    result << m_host.pageCommand(u"focus-session"_s, u"timer"_s,
                                 {u"concentrate block apps websites form edit start"_s},
                                 sessionForm())
           << m_host.pageCommand(u"focus-category"_s, u"plus"_s, {u"new group of apps block"_s},
                                 categoryForm({}))
           << m_host.pageCommand(u"focus-categories"_s, u"layers"_s,
                                 {u"edit delete groups of apps block"_s},
                                 {.title = tr("Search focus categories"),
                                  .placeholder = tr("Search focus categories"),
                                  .items = [this](const QString&) { return categoryRows(); }});
    return result;
}

QList<PaletteItem> FocusTime::commands() {
    QList<PaletteItem> result;
    const auto add = [&result](const QString& id, const QString& title, const QString& icon,
                               const QString& keywords, const std::function<QString()>& run) {
        PaletteItem command = item(u"focus."_s + id, title, u"icon:"_s + icon,
                                   {{.title = tr("Run"), .icon = u"play"_s, .run = run}});
        command.kind = tr("Focus time");
        command.keywords = keywords.split(u' ');
        result << command;
    };
    add(u"toggle"_s, tr("Start focus time as last time, or finish it"), u"timer"_s,
        u"toggle concentrate pomodoro stop"_s, [this] { return toggle(); });
    // Also `daylayer run focus.start time=50 goal="write the report"` (SYS-070).
    add(u"start"_s, tr("Start focus time for..."), u"timer"_s, u"concentrate pomodoro goal"_s,
        [this] { return start(QSettings().value(kLast, u"25"_s).toString()); });
    result.last().fields = {{.name = tr("Time"), .optional = true},
                            {.name = tr("Goal"), .optional = true}};
    result.last().runFields = [this](const QStringList& values) {
        const QString time = values.value(0).simplified();
        const QString goal = values.value(1).simplified();
        if (!core::isFocusTime(time, QDateTime::currentDateTime())) {
            return tr("Give a time such as 50, 1h 30m, until 16:30, 4x25/5 or no limit.");
        }
        return start((time.isEmpty() ? u"no limit"_s : time) + u' ' + goal);
    };
    add(u"pause"_s, tr("Pause focus time or go on"), u"pause"_s, u"resume break continue"_s,
        [this] { return m_clock.isPaused() ? resume() : pause(0); });
    add(u"extend"_s, tr("Add 5 minutes to focus time"), u"plus"_s, u"extend more longer"_s,
        [this] { return extend(kMoreMinutes); });
    result << m_host.pageCommand(u"focus-snooze"_s, u"bell"_s,
                                 {u"focus unblock allow for a moment"_s},
                                 {.title = tr("Snooze a blocked app"),
                                  .placeholder = tr("Search blocked apps"),
                                  .items = [this](const QString&) { return snoozeRows(); }});
    return result;
}

} // namespace daylayer::app
